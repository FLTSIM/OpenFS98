#!/usr/bin/env python3
"""Cleanup 6e8 (spec-cleanup-6e8-cset-install-proof.md): prove the cset= and ptrs= slots are installed at attach.

tools/check_data_image.py proves each `cset=` slot is zero in the file image and each `ptrs=` entry against retail,
but nothing proves the DLL's attach code stores them: deleting the C assignment still passes.  This script loads each
of the three built --mixed modules (HG2D, G3D, MAIN; rows of tools/data_images.txt) under Wine in a private prefix,
lets DllMain(DLL_PROCESS_ATTACH) run through tools/difftest/csetprobe.c, reads back the image window (the ImportTable
export minus the row's off=, the row's len=) and checks, per module:

  A. cset=: every listed slot's live word is non-zero and word - base lies inside a section of the same DLL whose
     characteristics include IMAGE_SCN_MEM_EXECUTE (0x20000000).
  B. ptrs=: every *_DATA_POINTER entry's live word equals img + target.
  C. other writes (informational): the DLL's base relocations applied inside the window to the file bytes with
     delta = base - ImageBase, then every 4-byte-aligned offset where live differs and that is neither a cset= nor a
     ptrs= slot: the count and the first 10 offsets.  Does not change the exit status.

Usage: tools/check_cset_install.py [--self-test] [--bin DIR] [--only M] [--mutants] [--keep]
--only M is repeatable.  --mutants builds six mutants in a scratch tree (git archive HEAD plus an orig symlink,
cmake win32-retail, one step target per module) and proves each check fails naming the right slot; a mutant that
fails to build is a tool bug.  Exit 0 only when A and B pass for every module checked.  Needs Wine and Xvfb for
anything but --self-test: its own fresh prefix under a temp dir and its own Xvfb on a free :2NN display.
"""
import importlib.util
import os
import re
import shutil
import struct
import subprocess
import sys
import tempfile
import time

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(ROOT, "tools"))
_spec = importlib.util.spec_from_file_location("check_data_image", os.path.join(ROOT, "tools", "check_data_image.py"))
cdi = importlib.util.module_from_spec(_spec)
_spec.loader.exec_module(cdi)

MODULES = ("HG2D", "G3D", "MAIN")
MEM_EXECUTE = 0x20000000
PROBE_SRC = os.path.join(ROOT, "tools", "difftest", "csetprobe.c")

# --- the pure parts (also covered by --self-test) -------------------------------------------

def exe_ranges(b):
    """[(rva, rva + max(vsize, rawsize))] of the PE's sections whose characteristics include IMAGE_SCN_MEM_EXECUTE."""
    pe = struct.unpack_from("<I", b, 0x3C)[0]
    n = struct.unpack_from("<H", b, pe + 6)[0]
    s0 = pe + 24 + struct.unpack_from("<H", b, pe + 20)[0]
    out = []
    for i in range(n):
        o = s0 + 40 * i
        vs, rva, rs, _ = struct.unpack_from("<IIII", b, o + 8)
        if struct.unpack_from("<I", b, o + 36)[0] & MEM_EXECUTE:
            out.append((rva, rva + max(vs, rs)))
    return out

def apply_relocations(window, rel_offsets, delta):
    """The window with every HIGHLOW relocation offset's word raised by delta (what the loader would leave)."""
    w = bytearray(window)
    for t in rel_offsets:
        struct.pack_into("<I", w, t, struct.unpack_from("<I", w, t)[0] + delta)
    return bytes(w)

def cset_problem(module, slots, live, base, execs):
    """A: an error string unless every slot's live word is non-zero and word - base lies in an executable section."""
    for off in slots:
        w = struct.unpack_from("<I", live, off)[0]
        if not w:
            return "%s: cset= slot +0x%08x is zero in the live image" % (module, off)
        if not any(lo <= w - base < hi for lo, hi in execs):
            return "%s: cset= slot +0x%08x holds 0x%08x, which is not an executable address of the module (base 0x%08x)" % (module, off, w, base)
    return None

def ptrs_problem(module, entries, live, img):
    """B: an error string unless every (form, at, target) entry's live word equals img + target."""
    for form, at, target in entries:
        w = struct.unpack_from("<I", live, at)[0]
        if w != img + target:
            return "%s: ptrs= entry +0x%08x holds 0x%08x, the list wants 0x%08x (img 0x%08x + target 0x%08x)" % (module, at, w, img + target, img, target)
    return None

def other_writes(file_window, rel_offsets, live, vs, delta, skip):
    """(offsets, error): every 4-byte-aligned offset where live differs from the relocated file bytes and the offset is
    not in skip (a cset= or ptrs= slot)."""
    if len(live) != len(file_window):
        return None, "the live window is %d bytes, the file window %d" % (len(live), len(file_window))
    want = apply_relocations(file_window, rel_offsets, delta)
    return [t for t in range(0, vs - 3, 4) if want[t:t + 4] != live[t:t + 4] and t not in skip], None

# --- one module ------------------------------------------------------------------------------

def module_row(module):
    rows = cdi.read_manifest(os.path.join(ROOT, "tools", "data_images.txt"))
    for row in rows:
        if isinstance(row, dict) and row["module"] == module:
            if not (row["mixed"] and row["cset"] and row["ptrs"] and not row["at"]):
                raise SystemExit("%s: the manifest row is not a --mixed row with cset=, ptrs= and no at=" % module)
            return row
    raise SystemExit("%s: no row in tools/data_images.txt" % module)

def check_module(module, dll, wine):
    """(info, errA, errB): info has cset/ptrs counts, the other-writes list and the base/image numbers; errA and
    errB the failures of checks A and B (None when each passes); the run's err is errA or errB."""
    row = module_row(module)
    b, imagebase, dirs, secs = cdi.load(dll)
    start = cdi.export(b, dirs, secs) - row["off"]
    vs = row["len"]
    file_window = cdi.read_rva(b, secs, start, vs)
    slots = cdi.parse_cset(row["cset"])
    ptrs_path = row["ptrs"][0]
    if not os.path.isabs(ptrs_path):
        ptrs_path = os.path.join(ROOT, ptrs_path)
    entries, err = cdi.parse_ptrs(ptrs_path)
    if err:
        return None, err
    ptrs = [e for e in entries if len(e) == 3 and e[0].endswith("_DATA_POINTER")]
    rels = [r - start for r in cdi.targets(b, dirs, secs) if start <= r and r + 4 <= start + vs]
    base, live = wine.probe(dll, start, vs)
    delta = base - imagebase
    err_a = cset_problem(module, slots, live, base, exe_ranges(b))
    err_b = ptrs_problem(module, ptrs, live, base + start)
    info = dict(cset=len(slots), ptrs=len(ptrs), base=base, image_rva=start, image_len=vs, delta=delta, diffs=None)
    if not err_a and not err_b:
        skip = set(slots) | {e[1] for e in ptrs}
        diffs, err_c = other_writes(file_window, rels, live, vs, delta, skip)
        info["diffs"] = diffs
        err_a = err_a or err_c
    return info, err_a, err_b

def report(module, info, err):
    if err:
        print(err)
        return False
    print("%s: cset %d/%d installed, ptrs %d/%d installed, other writes %d"
          % (module, info["cset"], info["cset"], info["ptrs"], info["ptrs"], len(info["diffs"])))
    if info["diffs"]:
        print("    other writes at %s" % ", ".join("+0x%08x" % t for t in info["diffs"][:10]))
    return True

# --- Wine, one private prefix and one Xvfb per run -------------------------------------------

class Wine:
    def __init__(self, keep):
        self.keep = keep
        self.tmp = tempfile.mkdtemp(prefix="cset6e8-")
        self.prefix = os.path.join(self.tmp, "prefix")
        self.display = None
        for nn in range(210, 300):
            if not os.path.exists("/tmp/.X11-unix/X%d" % nn):
                self.display = nn
                break
        if self.display is None:
            raise SystemExit("no free Xvfb display in :210..:299")
        self.xvfb = None
        self.env = dict(os.environ, WINEPREFIX=self.prefix, WINEDEBUG="-all", DISPLAY=":%d" % self.display)
        self.xvfb = subprocess.Popen(["Xvfb", ":%d" % self.display, "-nolisten", "tcp"],
                                     stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        deadline = time.time() + 15
        while not os.path.exists("/tmp/.X11-unix/X%d" % self.display) and time.time() < deadline:
            time.sleep(0.1)
        if not os.path.exists("/tmp/.X11-unix/X%d" % self.display):
            raise SystemExit("Xvfb :%d did not come up" % self.display)
        self.run(["wineboot", "-i"], timeout=300, capture=True)
        self.run(["wine", "reg", "add", r"HKCU\Software\Wine\WineDbg", "/v", "ShowCrashDialog",
                  "/t", "REG_DWORD", "/d", "0", "/f"], timeout=60, capture=True)
        exe = os.path.join(self.tmp, "csetprobe.exe")
        subprocess.run(["i686-w64-mingw32-gcc", "-O1", "-o", exe, PROBE_SRC], check=True)

    def run(self, argv, timeout=None, capture=False):
        p = subprocess.run(argv, env=self.env, timeout=timeout,
                           stdout=subprocess.PIPE if capture else None, stderr=subprocess.STDOUT if capture else None)
        return p

    def probe(self, dll, rva, length):
        """(base, live bytes): the DLL copied into the temp dir, loaded, its window dumped."""
        out = os.path.join(self.tmp, "live_%08x.bin" % rva)
        shutil.copyfile(dll, os.path.join(self.tmp, os.path.basename(dll)))
        p = self.run(["timeout", "120", "wine", os.path.join(self.tmp, "csetprobe.exe"),
                      os.path.join(self.tmp, os.path.basename(dll)), "0x%x" % rva, str(length), out],
                     timeout=150, capture=True)
        text = p.stdout.decode("utf-8", "replace")
        m = re.search(r"^base 0x([0-9a-fA-F]+)\s*$", text, re.M)  # wine's stdout is CRLF
        if p.returncode != 0 or not m:
            raise SystemExit("the probe failed on %s (exit %s): %s" % (dll, p.returncode, text.strip()))
        if len(open(out, "rb").read()) != length:
            raise SystemExit("the probe's window on %s is short" % dll)
        return int(m.group(1), 16), open(out, "rb").read()

    def cleanup(self):
        # `wineserver -w` is a tool, not a `wine` subcommand: `wine wineserver -w` makes wine
        # ShellExecute a nonexistent file (noise, rc 1) and never waits. Wait, never -k.
        self.run(["wineserver", "-w"], timeout=120, capture=True)
        if self.xvfb is not None:
            self.xvfb.kill()  # only the PID we started
            self.xvfb.wait()
            try:
                os.remove("/tmp/.X11-unix/X%d" % self.display)  # our own killed server's socket
            except OSError:
                pass
        if not self.keep:
            shutil.rmtree(self.tmp, ignore_errors=True)

# --- mutants --------------------------------------------------------------------------------

def step_target(module):
    """The ofs_step target whose OUTPUTS include bin/<module>.DLL, counted the way cmake/OpenFS98.cmake counts."""
    text = open(os.path.join(ROOT, "cmake", "steps", "all.cmake")).read()
    n = 0
    for m in re.finditer(r"ofs_step\(", text):
        seg = text[m.end():text.find("COMMANDS", m.end())]
        files = re.search(r"OUTPUTS\s+(.*?)\s*\n", seg, re.S).group(1).split()
        if "bin/%s.DLL" % module in files:
            return "ofs_all_step_%d" % n
        n += len(files)
    raise SystemExit("%s: no build step outputs bin/%s.DLL" % (module, module))

# (module, kind, file, old, new, the slot the check must fail on)
# MAIN's services table stores at MAIN_LINKAGE (0xc0) + slot, so the deleted
# { 0xc4, flight_open } entry leaves image offset 0xc0 + 0xc4 = 0x184 zeroed.
MUTANTS = [
    ("HG2D", "cset", "src/hg2d/hg2d.c",
     "        WORD(0x38 + 0x20) = ADDRESS(draw_nop);\n", "", 0x58),
    ("G3D", "cset", "src/g3d/g3d.c",
     "    for (i = 0; i < 20; i++)\n        M32(D + G3D_LINKAGE + 0x18 + 4 * i) = (uint32_t)(uintptr_t)services[i];",
     "    for (i = 0; i < 19; i++)\n        M32(D + G3D_LINKAGE + 0x18 + 4 * i) = (uint32_t)(uintptr_t)services[i];", 0xbc),
    ("MAIN", "cset", "src/main/main.c",
     "        { 0xc4, (void *)flight_open },\n", "", 0x184),
    ("G3D", "ptrs", "src/g3d/g3d.c",
     "    for (i = 0; i < sizeof data_pointers / sizeof data_pointers[0]; i++)\n        M32(D + data_pointers[i].at) = D + data_pointers[i].to;\n    for (i = 0; i < sizeof code_targets",
     "    for (i = 1; i < sizeof data_pointers / sizeof data_pointers[0]; i++)\n        M32(D + data_pointers[i].at) = D + data_pointers[i].to;\n    for (i = 0; i < sizeof code_targets", 0x12a),
    ("MAIN", "ptrs", "src/main/main.c",
     "    for (i = 0; i < sizeof data_pointers / sizeof data_pointers[0]; i++)\n        M32(D + data_pointers[i].at) = D + data_pointers[i].to;",
     "    for (i = 1; i < sizeof data_pointers / sizeof data_pointers[0]; i++)\n        M32(D + data_pointers[i].at) = D + data_pointers[i].to;", 0x1b0),
    ("HG2D", "ptrs", "src/hg2d/hg2d.c",
     "#define HG2D_DATA_POINTER(at, target) WORD(at) = ADDRESS(hg2d_image + (target));",
     "#define HG2D_DATA_POINTER(at, target) if ((at) != 0x000c4) WORD(at) = ADDRESS(hg2d_image + (target));", 0xc4),
]

def run_mutants(wine, only):
    tree = os.path.join(wine.tmp, "tree")
    os.makedirs(tree)
    subprocess.run("git archive HEAD | tar -x -C %s" % tree, shell=True, cwd=ROOT, check=True)
    os.symlink(os.path.realpath(os.path.join(ROOT, "orig")), os.path.join(tree, "orig"))
    build = os.path.join(tree, "build", "win32-retail")
    subprocess.run(["cmake", "-S", tree, "-B", build,
                    "-DCMAKE_TOOLCHAIN_FILE=cmake/toolchains/win32-retail.cmake"], check=True,
                   stdout=subprocess.DEVNULL)
    caught = 0
    for module, kind, rel, old, new, slot in MUTANTS:
        if only and module not in only:
            continue
        path = os.path.join(tree, rel)
        text = open(path).read()
        if text.count(old) != 1:
            print("%s %s mutant: TOOL BUG: the anchor occurs %d times in %s" % (module, kind, text.count(old), rel))
            continue
        open(path, "w").write(text.replace(old, new))
        try:
            target = step_target(module)
            p = subprocess.run(["cmake", "--build", build, "--target", target, "-j", str(os.cpu_count())],
                               stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
            if p.returncode != 0:
                print("%s %s mutant: TOOL BUG: the build failed (a mutant that does not build is not counted)" % (module, kind))
                tail = p.stdout.decode("utf-8", "replace").strip().split("\n")[-5:]
                for line in tail:
                    print("    %s" % line)
                continue
            dll = os.path.join(tree, "bin", "%s.DLL" % module)  # the generators write only into bin/
            info, err_a, err_b = check_module(module, dll, wine)
            want = "+0x%08x" % slot
            # caught: the mutant's own check fails naming the deleted store's slot, and the other one still passes
            ok = ((err_a is not None and kind == "cset" and want in err_a and err_b is None)
                  or (err_b is not None and kind == "ptrs" and want in err_b and err_a is None))
            print("%s %s mutant: %s (slot +0x%08x)%s" % (module, kind, "caught" if ok else "MISSED", slot,
                                                          "" if ok else ": cset=%s ptrs=%s" % (err_a, err_b)))
            caught += ok
        finally:
            open(path, "w").write(text)
    total = len([m for m in MUTANTS if not only or m[0] in only])
    print("mutants: %d of %d caught" % (caught, total))
    return caught == total

# --- self-test ------------------------------------------------------------------------------

def self_test():
    slots = cdi.parse_cset("0x70..0xbc")
    assert slots == list(range(0x70, 0xbd, 4)) and len(slots) == 20, "0x70..0xbc must give 20 slots"
    # relocation application on a toy buffer
    toy = bytearray(b"\x01\x00\x00\x00" * 4)
    toy[4:8] = struct.pack("<I", 0x100)
    toy[12:16] = struct.pack("<I", 0x200)
    got = apply_relocations(bytes(toy), [4, 12], 0x1000)
    assert struct.unpack_from("<I", got, 4)[0] == 0x1100 and struct.unpack_from("<I", got, 12)[0] == 0x1200
    assert struct.unpack_from("<I", got, 0)[0] == 1 and struct.unpack_from("<I", got, 8)[0] == 1
    # check A on synthetic live windows: one passing, one with a zero cset slot, one out of an executable section
    base, execs = 0x10000000, [(0x1000, 0x2000)]
    good = bytearray(16)
    good[4:8] = struct.pack("<I", base + 0x1500)
    good[8:12] = struct.pack("<I", base + 0x1fff)
    assert cset_problem("T", [4, 8], bytes(good), base, execs) is None
    zero = bytearray(good)
    zero[8:12] = bytes(4)
    err = cset_problem("T", [4, 8], bytes(zero), base, execs)
    assert err is not None and "+0x00000008" in err, err
    far = bytearray(good)
    far[4:8] = struct.pack("<I", base + 0x3000)
    err = cset_problem("T", [4, 8], bytes(far), base, execs)
    assert err is not None and "+0x00000004" in err, err
    # check B on synthetic live windows: passing and one wrong pointer
    entries = [("HG2D_DATA_POINTER", 0x000c4, 0x030a0)]
    img = base + 0x0
    good = bytearray(0x4000)
    good[0xc4:0xc8] = struct.pack("<I", img + 0x030a0)
    assert ptrs_problem("T", entries, bytes(good), img) is None
    bad = bytearray(good)
    bad[0xc4:0xc8] = struct.pack("<I", img + 0x030a4)
    err = ptrs_problem("T", entries, bytes(bad), img)
    assert err is not None and "+0x000000c4" in err, err
    # other_writes: a relocated slot matches, a stray write is listed, cset/ptrs slots excluded
    filew = bytearray(b"\x00" * 16)
    filew[4:8] = struct.pack("<I", 0)
    live = bytearray(apply_relocations(bytes(filew), [4], 0x1000))
    live[12:16] = struct.pack("<I", 0xdead)
    diffs, err = other_writes(bytes(filew), [4], bytes(live), 16, 0x1000, {4})
    assert err is None and diffs == [12], diffs
    print("cset install: self-test passed")
    return 0

# --- main ------------------------------------------------------------------------------------

def main(argv):
    args = argv[1:]
    if "--self-test" in args:
        return self_test()
    bin_dir = "bin"
    only = []
    keep = False
    mutants = False
    i = 0
    while i < len(args):
        a = args[i]
        if a == "--bin":
            i += 1
            bin_dir = args[i]
        elif a == "--only":
            i += 1
            only.append(args[i].upper())
        elif a == "--mutants":
            mutants = True
        elif a == "--keep":
            keep = True
        else:
            raise SystemExit("unknown argument %s" % a)
        i += 1
    for m in only:
        if m not in MODULES:
            raise SystemExit("--only %s: not one of %s" % (m, ", ".join(MODULES)))
    wine = Wine(keep)
    try:
        if mutants:
            return 0 if run_mutants(wine, only) else 1
        passed = 0
        targets = [m for m in MODULES if not only or m in only]
        for module in targets:
            info, err_a, err_b = check_module(module, os.path.join(bin_dir, "%s.DLL" % module), wine)
            passed += report(module, info, err_a or err_b)
        print("cset install: %d of %d modules pass" % (passed, len(targets)))
        return 0 if passed == len(targets) else 1
    finally:
        wine.cleanup()

if __name__ == "__main__":
    sys.exit(main(sys.argv))