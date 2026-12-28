#!/usr/bin/env python3
"""The built MFC42.DLL (src/platform/mfc) against the binaries. No wine; needs orig/ and cd/.

    python3 -B tools/check_mfc42.py [--abi-off] [DLL]   default bin/MFC42.DLL
    python3 -B tools/check_mfc42.py --self-test         builds a right DLL and broken ones; each broken one must fail

The DLL: a PE32 DLL for i386, whole, its sections and data directories where the headers say, its entry point in code; 240 exports
without names; base 5f300000, no dynamic base, no resources. The ordinals of the finished slices (DONE, rows of docs/modules/mfc42.md)
are functions in its code; every other one is a forward to its own number in MFC42CD.DLL. With --abi-off all 240 forward. It imports
MFC42CD.DLL #1168 (and #567) and only the functions of ALLOWED. The numbers must be the union of what the ten retail binaries import, exports of
cd/mfc42.dll, and the rows of the table, which may not repeat one. A private function row (mfc_private.h) whose owner slice is done
fails."""
import os, re, shutil, struct, subprocess, sys, tempfile

from impscan import PE, u16, u32
import norm_pe

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
RETAIL = ["orig/FLTSIM98.EXE", "orig/SIMSUI.DLL"] + ["orig/English/%s" % n for n in (
    "Alerts.DLL", "Flights.DLL", "Help.DLL", "mpdialog.dll", "Options.DLL", "Sim.DLL", "Views.DLL", "World.DLL")]
CD, DOC, DEF = "cd/mfc42.dll", "docs/modules/mfc42.md", "src/platform/mfc/mfc42.def"
PRIVATE = "src/platform/mfc/mfc_private.h"
SOURCES = ["src/platform/mfc/%s.c" % n for n in ("mfc42", "mfc_private", "mfc_memory", "mfc_cstring",
                                               "mfc_object", "mfc_array", "mfc_exception", "mfc_tls", "mfc_state",
                                               "mfc_extension", "mfc_cmdtarget", "mfc_app", "mfc_exports", "mfc_reach")]
DONE = ["2.3a", "2.3b", "2.4a", "2.4b", "2.4c"]                 # the slices whose ordinals are ours
ALLOWED = {
    "MFC42CD.DLL": {567, 1168, 2864},
    "msvcrt.dll": {"malloc", "free", "memcpy", "memset", "vsprintf", "atoi", "_ismbcdigit", "_mbclen", "_mbsinc", "_mbschr", "_mbsstr",
                   "_mbspbrk", "wcslen", "_CxxThrowException", "__CxxFrameHandler", "memcmp",
                   "?terminate@@YAXXZ", "_strdup", "_mbsrchr"},
    "KERNEL32.dll": {"InterlockedIncrement", "InterlockedDecrement", "lstrlenA", "FindResourceA", "IsBadReadPtr", "IsBadWritePtr",
                     "GetModuleHandleA", "GetModuleFileNameA", "CreateFileA", "ReadFile", "CloseHandle",   # the last five: the load check
                     "LocalAlloc", "LocalFree", "LocalReAlloc", "GlobalAlloc", "GlobalReAlloc", "GlobalHandle", "GlobalLock", "GlobalUnlock",
                     "TlsAlloc", "TlsGetValue", "TlsSetValue", "InitializeCriticalSection", "EnterCriticalSection", "LeaveCriticalSection",
                     "GetVersion", "SetErrorMode", "GetCurrentThread", "GetCurrentThreadId", "FreeLibrary", "FindClose", "FindFirstFileA",   # 2.4c's
                     "GetVolumeInformationA", "GetFullPathNameA", "GlobalFlags", "GlobalFree", "GlobalDeleteAtom", "WritePrivateProfileStringA",
                     "lstrcatA", "lstrcpyA", "lstrcpynA"},
    "USER32.dll": {"LoadStringA", "UnhookWindowsHookEx", "SetWindowsHookExA", "CallNextHookEx", "SetCursor", "GetCursorPos",
                   "GetActiveWindow", "PostMessageA", "UnregisterClassA", "CharUpperA", "wsprintfA"}}
COUNT, BASE = 240, 0x5f300000


def text(pe, rva):
    o = pe.off(rva)
    return pe.b[o:pe.b.index(b"\0", o)].decode("latin1")


def exports(pe):
    """{ordinal: rva}, {ordinal: name}, {ordinal: forward text}"""
    eva, esz = u32(pe.b, pe.ddir), u32(pe.b, pe.ddir + 4)
    if not eva:
        return {}, {}, {}
    o = pe.off(eva)
    first, nf, nn = u32(pe.b, o + 16), u32(pe.b, o + 20), u32(pe.b, o + 24)
    af, an, ao = (pe.off(u32(pe.b, o + k)) for k in (28, 32, 36))
    rvas = {first + i: u32(pe.b, af + 4 * i) for i in range(nf) if u32(pe.b, af + 4 * i)}
    names = {first + u16(pe.b, ao + 2 * i): text(pe, u32(pe.b, an + 4 * i)) for i in range(nn)}
    return rvas, names, {n: text(pe, r) for n, r in rvas.items() if eva <= r < eva + esz}


def imports(pe):
    """[(dll, ordinal or name)]"""
    out, iva = [], u32(pe.b, pe.ddir + 8)
    o = pe.off(iva) if iva else None
    while o is not None and u32(pe.b, o + 12):
        dll, t = text(pe, u32(pe.b, o + 12)), pe.off(u32(pe.b, o) or u32(pe.b, o + 16))
        while u32(pe.b, t):
            v = u32(pe.b, t)
            out.append((dll, v & 0xffff if v >> 31 else text(pe, v + 2)))
            t += 4
        o += 20
    return out


def import_tables(pe):
    """errors in what the loader reads and writes to bind the imports; imports() reads the names and numbers"""
    iva, isize, tva, tsize = (u32(pe.b, pe.ddir + k) for k in (8, 12, 96, 100))
    flags = lambda n: u32(pe.b, pe.ddir + u16(pe.b, pe.ddir - 100) - 96 + 40 * n + 36)

    def words(rva, n, what, lo=0, hi=1 << 32):
        """n dwords, all of them in one section's bytes of the file and between lo and hi"""
        for k, (vsize, va, size, at) in enumerate(pe.secs):
            if at and va <= rva and rva + 4 * n <= va + min(vsize, size):
                if rva % 4 or rva < lo or rva + 4 * n > hi:
                    break
                return struct.unpack_from("<%dI" % n, pe.b, at + rva - va), k
        raise ValueError("%s at %08x is not where it can be read" % (what, rva))

    def table(rva, what):
        out = []
        while not out or out[-1]:
            out.append(words(rva + 4 * len(out), 1, what)[0][0])
        return out

    try:
        n, spans = 0, []
        while True:
            lookup, stamp, chain, name, address = words(iva + 20 * n, 5, "import descriptor %d" % n, iva, iva + isize)[0]
            if not (lookup or stamp or chain or name or address):
                break
            if stamp or chain:
                raise ValueError("import descriptor %d is bound" % n)
            numbers = table(lookup, "the import lookup table")
            if not any(at and va <= name < va + min(vsize, size) and b"\0" in pe.b[at + name - va:at + min(vsize, size)]
                       for vsize, va, size, at in pe.secs):
                raise ValueError("the import name at %08x is not in the file" % name)
            slots, sec = words(address, len(numbers), "the import address table")
            if list(slots) != numbers:
                raise ValueError("the import address table at %08x is not a copy of the lookup table" % address)
            if not flags(sec) & 0x80000000:
                raise ValueError("the import address table at %08x is in a read-only section" % address)
            if not tva <= address <= address + 4 * len(numbers) <= tva + tsize:
                raise ValueError("data directory 12, %#x bytes at %08x, is not the import address table" % (tsize, tva))
            if address == lookup:
                raise ValueError("one table is both the import lookup and address table")
            n += 1
    except ValueError as x:
        return [str(x)]
    return []


def headers(b):
    """what keeps an image from loading, or lets it load wrong: raises ValueError, or gives errors"""
    pe, opt, nsec, table = norm_pe.check(b)
    errs, entry, code = [], u32(b, opt + 16), False
    align, falign, image, head, ndirs = (u32(b, opt + k) for k in (32, 36, 56, 60, 92))
    if u16(b, pe + 4) != 0x14c or not u16(b, pe + 22) & 0x2000:
        errs.append("not a DLL for i386")
    if (align, falign) != (0x1000, 0x200):
        raise ValueError("alignments %#x and %#x, not 0x1000 and 0x200" % (align, falign))
    if ndirs != 16 or table - opt != 96 + 8 * 16:
        raise ValueError("%d data directories in %d bytes, not 16" % (ndirs, table - opt))
    if head % falign or not table + 40 * nsec <= head <= len(b):
        raise ValueError("SizeOfHeaders %#x" % head)
    up = lambda n: (n + align - 1) & -align
    end, filed, spans = up(head), head, []      # where the next section starts in memory, and at the earliest in the file
    for s in range(table, table + 40 * nsec, 40):
        name = b[s:s + 8].rstrip(b"\0").decode("latin1")
        vsize, rva, size, at = (u32(b, s + k) for k in (8, 12, 16, 20))
        if rva != end or not vsize:
            raise ValueError("section %s is %#x bytes at %08x, not at %08x" % (name, vsize, rva, end))
        end = up(rva + vsize)
        if at:                                  # .bss has a size and no place in the file
            if at + size > len(b):
                raise ValueError("section %s is cut off" % name)
            if at % falign or size % falign or at < filed or size > end - rva:
                raise ValueError("section %s has %#x bytes of the file at %#x" % (name, size, at))
            filed = at + size
        elif size:
            raise ValueError("section %s has %#x bytes nowhere in the file" % (name, size))
        spans.append((rva, rva + vsize))
        code |= bool(at) and rva <= entry < rva + min(vsize, size) and bool(u32(b, s + 36) & 0x20000000)
    if image != end:
        raise ValueError("SizeOfImage %#x, but the sections end at %#x" % (image, end))
    for i in range(ndirs):
        rva, size = u32(b, opt + 96 + 8 * i), u32(b, opt + 100 + 8 * i)
        places = spans + [(1, head)] * (i == 11)        # bound imports sit in the headers
        if (rva or size) and (i == 4 or not size or not any(lo <= rva and rva + size <= hi for lo, hi in places)):
            raise ValueError("data directory %d, %#x bytes at %08x, is not in a section" % (i, size, rva))    # 4, a signature, has a file offset
    if not code:
        errs.append("the entry point %08x is not in code" % entry)
    return errs


def check(dll, root=ROOT, abi_off=False, private=None):
    """the errors, a list of strings"""
    missing = [p for p in [dll] + [os.path.join(root, f) for f in RETAIL + [CD, DOC]] if not os.path.isfile(p)]
    if missing:
        return ["missing " + p for p in missing]
    with open(dll, "rb") as f:
        b = f.read()
    try:
        errs = headers(b)
    except ValueError as x:
        return ["not a whole PE32 image: %s" % x]
    pe = PE(dll)
    rvas, names, forwards = exports(pe)
    if len(rvas) != COUNT:
        errs.append("%d exports, not %d" % (len(rvas), COUNT))
    errs += ["#%d has a name: %s" % n for n in sorted(names.items())]
    table = open(os.path.join(root, DOC)).read()
    story = {int(n): s for n, s in re.findall(r"(?m)^\| (\d+) \|.*\| ([\d.]+\w?) \|$", table)}
    ours = set() if abi_off else {n for n, s in story.items() if s in DONE}
    text_spans = [(va, va + vsize) for vsize, va, size, at in pe.secs if at and va <= u32(pe.b, u32(pe.b, 0x3c) + 24 + 16) < va + vsize]
    for n in sorted(rvas):
        if n in ours:
            if n in forwards or not any(lo <= rvas[n] < hi for lo, hi in text_spans):
                errs.append("#%d is of a finished slice, but not a function in our code" % n)
        elif forwards.get(n) != "MFC42CD.#%d" % n:
            errs.append("#%d is %s, not a forward to its own number" % (n, forwards.get(n, "no forward")))
    private = open(os.path.join(root, PRIVATE)).read() if private is None else private
    rows_private = re.findall(r'X\((FUNCTION|STORAGE), (\w+), 0x[0-9a-f]+, "([\d.]+\w?)"\)', private)
    if not rows_private:
        errs.append("%s has no table" % PRIVATE)
    errs += ["private function %s: its owner %s is done" % (name, owner) for kind, name, owner in rows_private
             if kind == "FUNCTION" and any(forwards.get(n) != "MFC42CD.#%d" % n for n, s in story.items() if s == owner and n in rvas)]
    broken = import_tables(pe)
    errs += broken
    got = [] if broken else imports(pe)
    if ("MFC42CD.DLL", 1168) not in got and not broken:
        errs.append("does not import MFC42CD.DLL #1168")
    errs += ["imports %s %r, which the CD's bodies do not call" % x for x in got if x[1] not in ALLOWED.get(x[0], ())]
    if pe.base != BASE:
        errs.append("base %08x, not %08x" % (pe.base, BASE))
    if u16(pe.b, pe.ddir - 96 + 70) & 0x40:
        errs.append("dynamic base is on")
    if u32(pe.b, pe.ddir + 2 * 8):
        errs.append("it has resources")

    used = {n for f in RETAIL for d, n in imports(PE(os.path.join(root, f))) if d.upper() == "MFC42.DLL"}
    rows = [int(n) for n in re.findall(r"(?m)^\| (\d+) \|", table)]
    errs += ["%s: #%d has %d rows" % (DOC, n, rows.count(n)) for n in sorted(set(rows)) if rows.count(n) > 1]
    for what, numbers in (("the ten binaries import", used), (DOC + " lists", set(rows))):
        if numbers != set(rvas):
            errs.append("%s: %r missing from the DLL, %r only in it" % (what, sorted(numbers - set(rvas), key=str), sorted(set(rvas) - numbers)))
    absent = set(rvas) - set(exports(PE(os.path.join(root, CD)))[0])
    if absent:
        errs.append("%s does not export %r" % (CD, sorted(absent)))
    return errs


STUB = """#include <stdint.h>
__declspec(dllimport) void *__stdcall fs98_mfc42cd_anchor(void);
void *(__stdcall *volatile fs98_mfc42cd_keep)(void);
int __stdcall DllMain(void *instance, uint32_t reason, void *reserved)
{
    (void)instance; (void)reserved;
    if (reason == 1)
        fs98_mfc42cd_keep = fs98_mfc42cd_anchor;
    return 1;
}
"""


def build(d, change, *flags, stub=False, abi_off=False):
    """MFC42.DLL in d with the build's flags (cmake/steps/all.cmake) and a changed .def; None if the linker refuses it. A stub is
    2.1's DLL, forwards alone and one import, for the image checks"""
    import module_flags
    include = os.path.join(ROOT, "include")
    if abi_off:                     # a copy where fs98/retail_abi.h is empty, for the .def and the C alike
        include = os.path.join(d, "include")
        shutil.copytree(os.path.join(ROOT, "include/fs98"), os.path.join(include, "fs98"))
        open(os.path.join(include, "fs98/retail_abi.h"), "w").close()
    sources = [os.path.join(ROOT, p) for p in SOURCES]
    if stub:
        sources = [os.path.join(d, "stub.c")]
        with open(sources[0], "w") as f:
            f.write(STUB)
    pre = subprocess.run(["i686-w64-mingw32-gcc", "-E", "-P", "-x", "assembler-with-cpp", "-I" + include,
                          *([] if abi_off or stub else ["-include", "fs98/retail_abi.h"]), os.path.join(ROOT, DEF)],
                         check=True, capture_output=True, text=True).stdout
    new = change(pre)
    anchor, lib, defs, dll = (os.path.join(d, n) for n in ("a.def", "liba.a", "m.def", "MFC42.DLL"))
    with open(anchor, "w") as f:
        f.write("LIBRARY MFC42CD.DLL\nEXPORTS\n    fs98_mfc42cd_anchor@0 @1168 NONAME\n    fs98_mfc42cd_567 @567 NONAME\n    fs98_mfc42cd_2864 @2864 NONAME\n")
    with open(defs, "w") as f:
        f.write(new)
    subprocess.run(["i686-w64-mingw32-dlltool", "-d", anchor, "-l", lib], check=True)
    term = os.path.join(d, "libterm.a")
    with open(os.path.join(d, "term.def"), "w") as f:
        f.write("LIBRARY msvcrt.dll\nEXPORTS\n    fs98_msvcrt_terminate == ?terminate@@YAXXZ\n")
    subprocess.run(["i686-w64-mingw32-dlltool", "-d", os.path.join(d, "term.def"), "-l", term], check=True)
    p = subprocess.run(["i686-w64-mingw32-gcc", *module_flags.FLAGS, "-std=c99", "-O2", "-fno-builtin", "-fno-tree-loop-distribute-patterns",
                        "-I" + include, "-shared", "-nostdlib", "-Wl,--entry=_DllMain@12", "-Wl,--disable-dynamicbase",
                        "-Wl,--image-base=0x5f300000", *flags, "-o", dll, *sources, defs, lib, term,
                        *([] if stub else ["-lmsvcrt", "-lkernel32", "-luser32", "-lgcc"])], capture_output=True, text=True)
    return (dll, "") if p.returncode == 0 else (None, p.stderr)


def self_test():
    row = '    fwd354 = "MFC42CD.#354" @354 NONAME\n'
    ours = '    fs98mfc_export_540 @540 NONAME\n'
    cases = [
        ("unchanged", lambda s: s, None),
        ("a forward to a wrong number", lambda s: s.replace('"MFC42CD.#354"', '"MFC42CD.#350"'), "#354 is MFC42CD.#350"),
        ("a forward to another DLL", lambda s: s.replace('"MFC42CD.#354"', '"MFC42.#354"'), "#354 is MFC42.#354"),
        ("a missing row", lambda s: s.replace(row, ""), "239 exports"),
        ("a doubled row, second number", lambda s: s + row.replace("fwd354", "again").replace("@354", "@539"), "241 exports"),
        ("a named export", lambda s: s.replace(row, row.replace(" NONAME", "")), "#354 has a name"),
        ("a finished ordinal left forwarding", lambda s: s.replace(ours, '    fwd540 = "MFC42CD.#540" @540 NONAME\n'), "#540 is of a finished slice"),
        ("an unfinished ordinal of ours", lambda s: s.replace(row, '    other = fs98mfc_export_540 @354 NONAME\n'), "#354 is no forward"),
        ("another base", lambda s: s, "base 5f200000", "-Wl,--image-base=0x5f200000"),
        ("dynamic base", lambda s: s, "dynamic base is on", "-Wl,--dynamicbase")]
    for what, change, want, *flags in cases:
        with tempfile.TemporaryDirectory() as d:
            dll, err = build(d, change, *flags)
            assert dll, (what, err)
            errs = check(dll)
            assert errs == [] if want is None else any(want in x for x in errs), (what, errs)
            print("%s: %s" % (what, errs[0][:100] if errs else "passes"))
    with tempfile.TemporaryDirectory() as d:     # ABI off: all forward, the bodies still compile
        dll, err = build(d, lambda s: s, "-Werror", "-Wall", "-Wextra", abi_off=True)
        assert dll and check(dll, abi_off=True) == [], (err, check(dll, abi_off=True))
        print("abi off: passes")
    with tempfile.TemporaryDirectory() as d:     # the private table's owner rule
        dll, _ = build(d, lambda s: s)
        table = open(os.path.join(ROOT, PRIVATE)).read()
        errs = check(dll, private=table.replace('    X(STORAGE, empty_data', '    X(FUNCTION, lock, 0x1271, "2.3a") X(STORAGE, empty_data'))
        assert errs == ["private function lock: its owner 2.3a is done"], errs
        print("a private row whose owner is done:", errs[0])
    with tempfile.TemporaryDirectory() as d:     # images no loader would run
        dll, _ = build(d, lambda s: s, stub=True)
        good = open(dll, "rb").read()
        opt = u32(good, 0x3c) + 24
        put = lambda at, v, size=4: good[:at] + v.to_bytes(size, "little") + good[at + size:]
        first = opt + u16(good, opt - 4)         # .text's header; .rdata's follows
        whole = PE(dll)
        desc = whole.off(u32(good, opt + 104))
        lookup, slots = (whole.off(u32(good, desc + k)) for k in (0, 16))
        idata = next(s for s in range(first, first + 40 * 7, 40) if good[s:s + 6] == b".idata")
        bss = next(va for _, va, _, at in whole.secs if not at)
        for what, b, want in (("SizeOfImage 0", put(opt + 56, 0), "SizeOfImage 0x0"),
                              ("SizeOfImage a page short", put(opt + 56, u32(good, opt + 56) - 0x1000), "SizeOfImage"),
                              ("no data directories", put(opt + 92, 0), "0 data directories"),
                              ("too many data directories", put(opt + 92, 17), "17 data directories"),
                              ("a short optional header", put(opt - 4, 216, 2), "in 216 bytes"),
                              ("another section alignment", put(opt + 32, 0x2000), "alignments"),
                              ("another file alignment", put(opt + 36, 0x1000), "alignments"),
                              ("SizeOfHeaders 0", put(opt + 60, 0), "SizeOfHeaders 0x0"),
                              ("SizeOfHeaders past the file", put(opt + 60, 0x100000), "SizeOfHeaders 0x100000"),
                              ("a section moved in memory", put(first + 52, 0x1000), "section .rdata is"),
                              ("a section with no size", put(first + 8, 0), "section .text is 0x0 bytes"),
                              ("a section too large in memory", put(first + 8, 0x7fffffff), "section .rdata is"),
                              ("a section over the headers in the file", put(first + 20, 0x200), "section .text has"),
                              ("a section at an odd place in the file", put(first + 20, 0x401), "section .text has"),
                              ("more of the file than the section holds", put(first + 16, 0x2000), "section .text has"),
                              ("a section nowhere in the file", put(first + 20, 0), "nowhere in the file"),
                              ("a directory outside the image", put(opt + 96, 0x100000), "data directory 0"),
                              ("a directory longer than its section", put(opt + 100, 0x9000), "data directory 0"),
                              ("a directory of no size", put(opt + 100, 0), "data directory 0"),
                              ("a signature", put(opt + 96 + 32, 0x1000), "data directory 4"),
                              ("FirstThunk 0xffffffff", put(desc + 16, 0xffffffff), "the import address table at ffffffff"),
                              ("FirstThunk 0", put(desc + 16, 0), "the import address table at 00000000"),
                              ("an import directory of 1 byte", put(opt + 108, 1), "import descriptor 0"),
                              ("an import directory without its last, empty descriptor", put(opt + 108, 20), "import descriptor 1"),
                              ("a second import descriptor of rubbish", put(desc + 20, 0x1234), "import lookup table at 00001234"),
                              ("an import name in .bss", put(desc + 12, bss), "the import name at %08x" % bss),
                              ("an import name outside", put(desc + 12, 0xffffff), "the import name at 00ffffff"),
                              ("a bound import", put(desc + 4, 1), "import descriptor 0 is bound"),
                              ("no lookup table", put(desc, 0), "the import lookup table at 00000000"),
                              ("a lookup table without an end", good[:lookup + 4] + b"\1" * (u32(good, idata + 8) - 0x2c) + good[lookup + u32(good, idata + 8) - 0x28:],
                               "the import lookup table at 0000d0"),
                              ("an address table without its end", put(slots + 4, 1), "is not a copy"),
                              ("an address table elsewhere in .idata", put(desc + 16, u32(good, desc + 16) + 4), "is not a copy"),
                              ("an address table at an odd place", put(desc + 16, u32(good, desc + 16) + 1), "the import address table at"),
                              ("one table for both", put(desc, u32(good, desc + 16)), "one table is both"),
                              ("a read-only address table", put(idata + 36, 0x40000040), "read-only section"),
                              ("data directory 12 elsewhere", put(opt + 96 + 96, u32(good, opt + 104)), "data directory 12"),
                              ("an entry point outside", put(opt + 16, 0xffffffff), "entry point ffffffff"),
                              ("no entry point", put(opt + 16, 0), "entry point 00000000"),
                              ("an entry point in the export table", put(opt + 16, u32(good, opt + 96)), "is not in code"),
                              ("not a DLL", put(opt - 2, u16(good, opt - 2) & ~0x2000, 2), "not a DLL"),
                              ("PE32+", put(opt, 0x20b, 2), "not PE32"),
                              ("cut short", good[:0x800], "is cut off"),
                              ("empty", b"", "no MZ header")):
            with open(dll, "wb") as f:
                f.write(b)
            errs = check(dll)
            assert any(want in x for x in errs), (what, errs)
            print("%s: %s" % (what, errs[0][:100]))
    with tempfile.TemporaryDirectory() as d:     # the same number twice: the linker is the check, no DLL comes out
        dll, err = build(d, lambda s: s + row.replace("fwd354", "again"))
        assert dll is None and "ordinal used twice: 354" in err, err
        print("a doubled row, same number: the linker refuses it")
    with tempfile.TemporaryDirectory() as d:     # a tree without orig/ and cd/, and one with a doubled row in the document
        dll, _ = build(d, lambda s: s)
        errs = check(dll, d)
        assert len(errs) == len(RETAIL) + 2 and all(x.startswith("missing ") for x in errs), errs
        print("no orig/ or cd/: %d files named" % len(errs))
        for n in ("orig", "cd"):
            os.symlink(os.path.realpath(os.path.join(ROOT, n)), os.path.join(d, n))
        os.makedirs(os.path.join(d, "docs/modules"))
        os.makedirs(os.path.join(d, os.path.dirname(PRIVATE)))
        os.symlink(os.path.join(ROOT, PRIVATE), os.path.join(d, PRIVATE))
        doc = open(os.path.join(ROOT, DOC)).read()
        line = re.search(r"(?m)^\| 540 \|.*\n", doc).group(0)
        with open(os.path.join(d, DOC), "w") as f:
            f.write(doc.replace(line, line * 2))
        errs = check(dll, d)
        assert errs == [DOC + ": #540 has 2 rows"], errs
        print("a doubled row in the document:", errs[0])
    print("check_mfc42: self-test passed")


def main():
    args = sys.argv[1:]
    if args == ["--self-test"]:
        return self_test()
    abi_off = args[:1] == ["--abi-off"]
    args = args[abi_off:]
    errs = check(args[0] if args else os.path.join(ROOT, "bin/MFC42.DLL"), abi_off=abi_off)
    for e in errs:
        print("error:", e)
    print("mfc42: %s" % ("FAIL" if errs else "%d ordinals, %s, ok" % (COUNT, "all forwards to MFC42CD.DLL" if abi_off else "%s ours, the rest forwards to MFC42CD.DLL" % "+".join(DONE))))
    sys.exit(1 if errs else 0)


if __name__ == "__main__":
    main()
