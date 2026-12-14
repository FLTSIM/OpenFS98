#!/usr/bin/env python3
"""Cleanup 6e7: check that the resource: generators read only resources.

    python3 -B tools/check_resource_scripts.py [--self-test] [--only SCRIPT]... [--keep]

For every resource: script of tools/raw_dumps_allowed.txt (the 17 rows; each script's build command
comes from cmake/steps/*.cmake and cmake/targets.cmake, cited per script below), run it twice in
scratch trees made from `git archive HEAD` (nothing in the worktree is written): once against the
real orig/, once against a scrubbed copy of orig/ in which every byte the script is not allowed to
read is overwritten with 0xA5. A PE keeps these byte ranges and gets 0xA5 everywhere else: the
headers (offset 0 to SizeOfHeaders), the resource directory tree (every directory, entry, name
string and data blob, walked by file offset — the whole .rsrc section is not kept blindly), the
export directory range (data directory 0, VirtualAddress/Size) and the base relocation directory
range (data directory 5); the file size is kept. A file that does not parse as a PE is filled whole
with 0xA5 and the report says so. Only the files the script reads are scrubbed: the orig/ paths
from its command line and its source's orig/ literals, plus the orig/ references of the tools/
modules it imports (a helper's own CLI default — dialogmap.py's --orig — pulls the whole orig/ into
most scripts' scrub set; scrubbing files the script never reads cannot change the verdict, it only
makes the check stricter).

The outputs of the two runs — the files new or changed under the tree after the run, and stdout —
are compared. Both runs reuse one tree path, so embedded absolute paths match; the scrub tree's
path is normalised to the real orig/ path in the compared bytes (a generator that resolves its
orig/ inputs writes that path into its output), and a PE output is compared as tools/norm_pe.py
compares identical builds (its COFF timestamp, checksum and export-directory timestamp differ
between rebuilds; a recipe's `mkdir -p bin` step, not the script, provides the bin/ directory, so
the tool creates the bin/ parents of the command's output tokens before each run).

Verdicts, per script: `resources only` (every runnable recipe succeeds on both sides and the
outputs are byte-identical); `reads more` (the scrubbed run fails, or an output differs — the
failing assertion or the first differing byte's offset is recorded); `not runnable standalone` (no
recipe runs against the real orig/ — a script that needs a built artifact under bin/ lands here;
no build is run to provide one). A script with more than one recipe runs each one; a recipe that
cannot run does not hide the other recipes' verdict and is named in the detail.

This slice records; it fixes nothing and changes no allowlist line. Exit 0 only when every script
is `resources only` — a non-zero exit is the expected result if a claim is false.
`--self-test` builds a tiny PE in memory (one section holding a resource tree with one data entry,
an export directory and a reloc block, plus .data bytes) and asserts the scrub keeps exactly the
header, resource, export and reloc bytes and fills the rest, and that a non-PE input is filled
whole; no orig/ is needed.
"""
import argparse
import os
import re
import shlex
import shutil
import struct
import subprocess
import sys
import tempfile
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import norm_pe  # noqa: E402  (the identity gate's normaliser, for PE outputs only)

ROOT = Path(__file__).resolve().parents[1]
REAL_ORIG = (ROOT / 'orig').resolve()
FILL = 0xA5
TIMEOUT = 300

# The 17 resource: scripts of tools/raw_dumps_allowed.txt and their build commands, taken from the
# cmake recipes (each recipe is a [==[ ... ]==] string). @SIMSUI_OBJECTS@ resolves, as
# cmake/OpenFS98.cmake:20 does, to bin/simsui-native/<unit>.o per src/simsui/sources.txt row:
# those objects are build artifacts, so that recipe is not runnable standalone.
SCRIPTS = {
    'gen_alerts_runtime.py': ['python3 -B tools/gen_alerts_runtime.py'],  # cmake/steps/all.cmake:293
    'gen_flights_runtime.py': ['python3 -B tools/gen_flights_runtime.py'],  # cmake/steps/all.cmake:341
    'gen_gauges.py': ['python3 -B tools/gen_gauges.py',  # cmake/steps/all.cmake:417
                      'python3 -B tools/gen_gauges.py --check'],  # cmake/targets.cmake:1047
    'gen_help_runtime.py': ['python3 -B tools/gen_help_runtime.py'],  # cmake/steps/all.cmake:305
    'gen_host_resources.py': ['python3 -B tools/gen_host_resources.py bin/host-rt/host.res'],  # all.cmake:464
    'gen_main_bitmap.py': ['python3 -B tools/gen_main_bitmap.py orig/Modules/MAIN.DLL bin/main_kneeboard.bmp'],  # all.cmake:159
    'build_mdls.py': ['PYTHONDONTWRITEBYTECODE=1 python3 tools/build_mdls.py'],  # all.cmake:443
    'gen_mdl_crash.py': ['PYTHONDONTWRITEBYTECODE=1 python3 tools/gen_mdl_crash.py'],  # all.cmake:444
    'gen_mpdialog_runtime.py': ['python3 -B tools/gen_mpdialog_runtime.py'],  # all.cmake:352
    'gen_options_runtime.py': ['python3 -B tools/gen_options_runtime.py'],  # all.cmake:371
    'gen_sim1_native.py': ['python3 -B tools/gen_sim1_native.py'],  # all.cmake:452
    'gen_sim_runtime.py': ['python3 -B tools/gen_sim_runtime.py'],  # all.cmake:317
    'gen_simsui_native.py': ['python3 -B tools/gen_simsui_native.py',  # all.cmake:388
                             'python3 -B tools/gen_simsui_native.py %s bin/simsui-native/simsui_native.o'],  # all.cmake:392
    'gen_suction_data.py': ['python3 -B tools/gen_suction_data.py'],  # cmake/targets.cmake:63
    'gen_views_runtime.py': ['python3 -B tools/gen_views_runtime.py'],  # all.cmake:329
    'gen_warning_data.py': ['python3 -B tools/gen_warning_data.py'],  # targets.cmake:60
    'gen_world_runtime.py': ['python3 -B tools/gen_world_runtime.py'],  # all.cmake:282
}


def simsui_objects():
    """@SIMSUI_OBJECTS@ as cmake/OpenFS98.cmake:20 builds it: bin/simsui-native/<unit>.o per sources.txt row."""
    units = (ROOT / 'src/simsui/sources.txt').read_text().split()
    return ' '.join('bin/simsui-native/' + Path(u).stem + '.o' for u in units)


def commands(script):
    return [c % simsui_objects() if '%s' in c else c for c in SCRIPTS[script]]


# ---- the PE scrub --------------------------------------------------------------------------------

class NotPE(ValueError):
    pass


def _u16(data, off):
    return struct.unpack_from('<H', data, off)[0]


def _u32(data, off):
    return struct.unpack_from('<I', data, off)[0]


def merge(ranges):
    """Sort and merge (offset, size) pairs into disjoint, sorted, non-empty ranges."""
    out = []
    for off, size in sorted(ranges):
        if size <= 0:
            continue
        if out and off <= out[-1][0] + out[-1][1]:
            out[-1] = (out[-1][0], max(out[-1][1], off + size - out[-1][0]))
        else:
            out.append((off, size))
    return out


def scrub_pe(data):
    """The bytes with everything but the headers, the resource tree, the export directory range and
    the reloc directory range filled with 0xA5. Returns (scrubbed, kept ranges, note); raises
    NotPE when the file does not parse as a PE32 (the caller fills such a file whole)."""
    if len(data) < 0x40 or data[:2] != b'MZ':
        raise NotPE('no MZ header')
    pe = _u32(data, 0x3c)
    if pe + 24 > len(data) or data[pe:pe + 4] != b'PE\0\0':
        raise NotPE('no PE signature')
    nsec, osize = _u16(data, pe + 6), _u16(data, pe + 20)
    opt = pe + 24
    if _u16(data, opt) != 0x10b:
        raise NotPE('not PE32')
    if osize < 96 or opt + osize + 40 * nsec > len(data):
        raise NotPE('headers out of bounds')
    soh = _u32(data, opt + 60)
    ndir = min(_u32(data, opt + 92), 16)
    if soh > len(data) or opt + 96 + ndir * 8 > len(data):
        raise NotPE('optional header out of bounds')
    dirs = [(_u32(data, opt + 96 + 8 * i), _u32(data, opt + 100 + 8 * i)) for i in range(ndir)]
    secs = []
    for i in range(nsec):
        s = opt + osize + 40 * i
        secs.append((_u32(data, s + 12), _u32(data, s + 16), _u32(data, s + 20)))  # va, raw size, ptr

    def off(rva, size):
        if 0 <= rva and rva + size <= soh:  # the headers are file-offset-identity (dialogmap.py's file_offset)
            return rva
        for va, raw_size, ptr in secs:
            if va <= rva and rva + size <= va + raw_size:
                return ptr + rva - va
        raise NotPE(f'RVA {rva:#x}+{size:#x} has no file-backed bytes')

    ranges = []

    def keep(rva, size):
        if size > 0:
            ranges.append((off(rva, size), size))

    def walk(rva, root, depth):
        """The resource directory tree: directories, entries, name strings, data entries and blobs.
        Every name/target offset is relative to the root directory's RVA, as dialogmap.py's Fs98Pe.resources() reads them."""
        if depth > 8:
            raise NotPE('resource tree too deep')
        at = off(rva, 16)
        keep(rva, 16)
        count = _u16(data, at + 12) + _u16(data, at + 14)
        if count > 4096:
            raise NotPE('too many resource entries')
        for i in range(count):
            entry = rva + 16 + 8 * i
            nameid, target = _u32(data, off(entry, 4)), _u32(data, off(entry + 4, 4))
            keep(entry, 8)
            if nameid & 0x80000000:
                no = root + (nameid & 0x7fffffff)
                nlen = _u16(data, off(no, 2))
                if nlen > 0x10000:
                    raise NotPE('resource name too long')
                keep(no, 2 + 2 * nlen)
            if target & 0x80000000:
                walk(root + (target & 0x7fffffff), root, depth + 1)
            else:
                de = root + target
                keep(de, 16)
                keep(_u32(data, off(de, 4)), _u32(data, off(de + 4, 4)))

    keep(0, soh)
    if ndir > 0 and dirs[0][0]:
        keep(*dirs[0])
    if ndir > 2 and dirs[2][0]:
        walk(dirs[2][0], dirs[2][0], 0)
    if ndir > 5 and dirs[5][0]:
        keep(*dirs[5])
    out = bytearray(bytes([FILL]) * len(data))
    for at, size in ranges:
        out[at:at + size] = data[at:at + size]
    return bytes(out), merge(ranges), 'PE'


def fill_whole(data):
    return bytes([FILL]) * len(data)


# ---- the self-test ------------------------------------------------------------------------------

def toy_pe():
    """A tiny PE32, one section at RVA 0x1000 (file offset 0x400, size 0xb10) holding:
    a resource tree at 0x1000 (root directory, one name string, type and id directories, one data
    entry and its 8-byte blob), an export directory at 0x1700 with its arrays and name string
    (outside the directory's declared size, so the scrub must fill them), a reloc block at 0x1a00,
    and filler at 0x1b00 that must be filled. Returns (bytes, kept (file offset, size) pairs)."""
    soh, va, ptr, sec_size = 0x400, 0x1000, 0x400, 0xb10
    data = bytearray(soh + sec_size)
    data[0:2] = b'MZ'
    struct.pack_into('<I', data, 0x3c, 0x40)
    data[0x40:0x44] = b'PE\0\0'
    struct.pack_into('<H', data, 0x46, 1)        # NumberOfSections
    struct.pack_into('<H', data, 0x54, 224)      # SizeOfOptionalHeader
    opt = 0x58
    struct.pack_into('<H', data, opt, 0x10b)
    struct.pack_into('<I', data, opt + 60, soh)  # SizeOfHeaders
    struct.pack_into('<I', data, opt + 92, 16)   # NumberOfRvaAndSizes
    struct.pack_into('<II', data, opt + 96, 0x1700, 40)          # 0: exports
    struct.pack_into('<II', data, opt + 96 + 16, 0x1000, 0x600)  # 2: resources
    struct.pack_into('<II', data, opt + 96 + 40, 0x1a00, 12)     # 5: relocs
    soff = opt + 224
    data[soff:soff + 8] = b'.rsrc\0\0\0'
    struct.pack_into('<IIII', data, soff + 8, sec_size, va, sec_size, ptr)

    def w(rva, blob):
        at = ptr + rva - va
        data[at:at + len(blob)] = blob

    # the export directory (40 bytes) and its arrays and name string (all outside the size 40)
    w(0x1700, struct.pack('<IIHHIIIIIII', 0, 0, 0, 0, 0, 1, 0, 1, 0x1800, 0x1808, 0x1804))
    w(0x1800, struct.pack('<I', 0x1234))
    w(0x1804, struct.pack('<I', 0x1900))
    w(0x1808, struct.pack('<H', 0))
    w(0x1900, b'EXPNAME\0')
    # the resource tree: root directory (named=1, id=1), name string, type directory, id directory,
    # data entry, blob; every offset relative to the root at 0x1000 (the section start)
    w(0x1000, struct.pack('<IIHHHH', 0, 0, 0, 0, 1, 1))
    w(0x1010, struct.pack('<II', 0x80000100, 0x80000200))
    w(0x1018, struct.pack('<II', 2, 0x80000300))
    w(0x1100, struct.pack('<H', 4) + 'TEST'.encode('utf-16-le'))
    w(0x1200, struct.pack('<IIHHHH', 0, 0, 0, 0, 0, 1))
    w(0x1210, struct.pack('<II', 2, 0x80000300))
    w(0x1300, struct.pack('<IIHHHH', 0, 0, 0, 0, 0, 1))
    w(0x1310, struct.pack('<II', 101, 0x400))
    w(0x1400, struct.pack('<IIII', 0x1500, 8, 0, 0))
    w(0x1500, bytes(range(8)))
    # the reloc block: one page, two HIGHLOW entries
    w(0x1a00, struct.pack('<II', 0, 12) + struct.pack('<HH', 0x3010, 0x3020))
    # filler past every kept range
    w(0x1b00, bytes([0x5a]) * 16)
    kept = [(0, soh),                      # the headers
            (0x400, 32), (0x500, 10),      # resource root directory, name string
            (0x600, 24), (0x700, 24),      # type directory, id directory
            (0x800, 16), (0x900, 8),       # data entry, blob
            (0xb00, 40),                   # export directory
            (0xe00, 12)]                   # reloc block
    return bytes(data), kept


def self_test():
    data, kept = toy_pe()
    scrubbed, ranges, note = scrub_pe(data)
    assert note == 'PE'
    assert len(scrubbed) == len(data), 'the scrub keeps the file size'
    assert merge(ranges) == merge(kept), f'kept ranges differ: {ranges} vs {kept}'
    expected = bytearray(bytes([FILL]) * len(data))
    for at, size in kept:
        expected[at:at + size] = data[at:at + size]
    assert bytes(scrubbed) == bytes(expected), 'the scrub keeps exactly the header, resource, export and reloc bytes'
    f = lambda rva: 0x400 + rva - 0x1000
    assert scrubbed[f(0x1500):f(0x1500) + 8] == bytes(range(8)), 'the resource blob is kept'
    assert set(scrubbed[f(0x1800):f(0x1900) + 8]) == {FILL}, 'the export arrays and name string are filled'
    assert set(scrubbed[f(0x1b00):f(0x1b10)]) == {FILL}, 'the filler is filled'
    # a PE without resource, export or reloc directories keeps only its headers
    bare = bytearray(data)
    struct.pack_into('<II', bare, 0x58 + 96, 0, 0)
    struct.pack_into('<II', bare, 0x58 + 96 + 16, 0, 0)
    struct.pack_into('<II', bare, 0x58 + 96 + 40, 0, 0)
    scrubbed, ranges, note = scrub_pe(bytes(bare))
    assert note == 'PE' and merge(ranges) == [(0, 0x400)], f'directory-less PE: {ranges}'
    assert set(scrubbed[0x400:]) == {FILL}, 'the section is filled'
    # a non-PE is not a PE at all
    for bad in (b'', b'not a PE file at all', b'MZ' + bytes(0x3c) + b'XXXX' + bytes(0x100)):
        try:
            scrub_pe(bad)
        except NotPE:
            pass
        else:
            raise AssertionError(f'scrub_pe accepted a non-PE: {bad[:8]!r}')
    assert fill_whole(b'abc') == bytes([FILL]) * 3
    print('check_resource_scripts: self-test passed')
    return 0


# ---- which files a script reads -----------------------------------------------------------------

LIT = re.compile(r"orig/[A-Za-z0-9_./\-]+")
BARE = re.compile(r"""Path\(\s*['"]orig['"]\s*\)""")
IMPORT = re.compile(r"^(?:from|import)\s+([A-Za-z_]\w*)", re.M)


def discover(script, seen):
    """The orig/ references of a script's source and of the tools/ modules it imports."""
    refs = set()
    src = (ROOT / 'tools' / script).read_text(encoding='utf-8', errors='replace')
    refs.update(m.group(0).rstrip('.,;:)]') for m in LIT.finditer(src))
    if BARE.search(src):
        refs.add('orig')
    for m in IMPORT.finditer(src):
        mod = m.group(1)
        if mod not in seen and (ROOT / 'tools' / f'{mod}.py').is_file():
            seen.add(mod)
            refs |= discover(mod + '.py', seen)
    return refs


def command_refs(cmds):
    refs = set()
    for cmd in cmds:
        for tok in shlex.split(cmd):
            if tok == 'orig' or tok.startswith('orig/'):
                refs.add(tok.rstrip('.,;:)]'))
    return refs


def resolve(refs):
    """The orig/-relative file paths the references cover: a file itself, every file under a directory."""
    files = set()
    for ref in refs:
        rel = ref[5:] if ref.startswith('orig/') else ''
        p = REAL_ORIG / rel if rel else REAL_ORIG
        if p.is_dir():
            files.update(str(f.relative_to(REAL_ORIG)) for f in p.rglob('*') if f.is_file())
        elif p.is_file():
            files.add(rel)
    return files


def build_scrubbed(dest, files):
    """A copy of orig/ with the same relative paths: the files in `files` scrubbed (a non-PE filled
    whole), every other file a symlink to the real one. Returns the non-PE names it filled."""
    nonpe = []
    for dirpath, dirnames, filenames in os.walk(REAL_ORIG):
        rel_dir = os.path.relpath(dirpath, REAL_ORIG)
        (dest / rel_dir).mkdir(parents=True, exist_ok=True)
        for name in sorted(filenames):
            rel = name if rel_dir == '.' else os.path.join(rel_dir, name)
            src = os.path.join(dirpath, name)
            dst = dest / rel
            if rel in files:
                blob = open(src, 'rb').read()
                try:
                    scrubbed, _, _ = scrub_pe(blob)
                except NotPE:
                    scrubbed = fill_whole(blob)
                    nonpe.append(rel)
                dst.write_bytes(scrubbed)
            else:
                os.symlink(src, dst)
    return nonpe


# ---- running ------------------------------------------------------------------------------------

def extract(tree):
    """A fresh scratch tree from git archive HEAD (nothing in the worktree is written)."""
    if tree.exists():
        shutil.rmtree(tree)
    tree.parent.mkdir(parents=True, exist_ok=True)
    tree.mkdir()
    subprocess.run(f'git -C {ROOT} archive HEAD | tar -xf - -C {tree}', shell=True, check=True)


def output_dirs(cmds, tree):
    """Create the bin/ parents of the command's output tokens: the cmake steps run `mkdir -p bin`
    before the script (cmake/steps/all.cmake), so the wiring, not the script, provides the directory."""
    for cmd in cmds:
        for tok in shlex.split(cmd):
            if tok.startswith('bin/'):
                (tree / tok).parent.mkdir(parents=True, exist_ok=True)


def snapshot(tree):
    out = {}
    for dirpath, dirnames, filenames in os.walk(tree):
        dirnames[:] = sorted(d for d in dirnames if d != 'orig')  # never descend through the orig symlink
        for name in filenames:
            p = os.path.join(dirpath, name)
            st = os.stat(p)
            out[os.path.relpath(p, tree)] = (st.st_mtime_ns, st.st_size)
    return out


def new_outputs(tree, before):
    out = {}
    for dirpath, dirnames, filenames in os.walk(tree):
        dirnames[:] = sorted(d for d in dirnames if d != 'orig')
        for name in filenames:
            p = os.path.join(dirpath, name)
            rel = os.path.relpath(p, tree)
            st = os.stat(p)
            if rel not in before or before[rel] != (st.st_mtime_ns, st.st_size):
                out[rel] = open(p, 'rb').read()
    return out


def run_commands(cmds, tree):
    results = []
    for cmd in cmds:
        try:
            r = subprocess.run(cmd, shell=True, cwd=tree, timeout=TIMEOUT, capture_output=True)
            results.append((r.returncode, r.stdout, r.stderr))
        except subprocess.TimeoutExpired:
            results.append((124, b'', f'timed out after {TIMEOUT}s'.encode()))
    return results


def last_line(blob):
    lines = [line for line in blob.decode('latin-1').splitlines() if line.strip()]
    return (lines[-1] if lines else '<no output>')[:200]


def normalise(blob, sdir):
    """The orig/ symlink target, then — for a PE output — what differs between identical builds
    (tools/norm_pe.py's zero_common: the COFF timestamp, the checksum, the export-directory
    timestamp): a rebuild stamps a new time into the image, which is not what this check compares."""
    blob = blob.replace(str(sdir).encode(), str(REAL_ORIG).encode())
    try:
        return norm_pe.norm(bytearray(blob))
    except (ValueError, struct.error):
        return blob


def judge(cmds, res_a, res_b, out_a, out_b, sdir, inputs, nonpe):
    """(verdict, detail) from the two runs' results and outputs."""
    ran = [i for i, r in enumerate(res_a) if r[0] == 0]
    notes = [f'recipe {i + 1} not runnable standalone: {last_line(res_a[i][2])}'
             for i, r in enumerate(res_a) if r[0] != 0]
    suffix = ('; ' + '; '.join(notes)) if notes else ''
    if not ran:
        i = next(i for i, r in enumerate(res_a) if r[0] != 0)
        return 'not runnable standalone', f'recipe {i + 1} failed against real orig/: {last_line(res_a[i][2])}'
    for i in ran:
        if res_b[i][0] != 0:
            return 'reads more', f'recipe {i + 1} failed against scrubbed orig/: {last_line(res_b[i][2])}{suffix}'
    if set(out_a) != set(out_b):
        missing = sorted(set(out_a) - set(out_b))
        extra = sorted(set(out_b) - set(out_a))
        return 'reads more', ('outputs differ: missing ' + ', '.join(missing) if missing
                              else 'outputs differ: extra ' + ', '.join(extra)) + suffix
    for rel in sorted(out_a):
        a, b = normalise(out_a[rel], sdir), normalise(out_b[rel], sdir)
        if a != b:
            n = min(len(a), len(b))
            at = next((i for i in range(n) if a[i] != b[i]), n)
            return 'reads more', f'{rel} differs at +0x{at:x}' + suffix
    for i in ran:
        a, b = res_a[i][1], normalise(res_b[i][1], sdir)
        if a != b:
            n = min(len(a), len(b))
            at = next((i2 for i2 in range(n) if a[i2] != b[i2]), n)
            return 'reads more', f'recipe {i + 1} stdout differs at +0x{at:x}' + suffix
    if len(inputs) == 1 and 'orig' in inputs:
        what = f'all of orig/ ({len(inputs)} files)'
    elif len(inputs) <= 3:
        what = ', '.join(sorted(inputs))
    else:
        what = f'{len(inputs)} files'
    extra = f', {len(nonpe)} non-PE filled whole' if nonpe else ''
    return 'resources only', f'{len(out_a)} outputs identical, {what} scrubbed{extra}' + suffix


def check_script(script, base):
    cmds = commands(script)
    refs = discover(script, {script}) | command_refs(cmds)
    inputs = resolve(refs)
    stem = script[:-3]
    sdir = base / stem / 'scrubbed'
    tree = base / stem / 'tree'
    nonpe = build_scrubbed(sdir, inputs)
    # run against the real orig/
    extract(tree)
    os.symlink(REAL_ORIG, tree / 'orig')
    output_dirs(cmds, tree)
    before = snapshot(tree)
    res_a = run_commands(cmds, tree)
    out_a = new_outputs(tree, before)
    # run against the scrubbed orig/, in a fresh tree at the same path (embedded absolute paths match)
    extract(tree)
    os.symlink(sdir, tree / 'orig')
    output_dirs(cmds, tree)
    before = snapshot(tree)
    res_b = run_commands(cmds, tree)
    out_b = new_outputs(tree, before)
    verdict, detail = judge(cmds, res_a, res_b, out_a, out_b, sdir, inputs, nonpe)
    return verdict, detail


# ---- main ---------------------------------------------------------------------------------------

def main(argv):
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument('--self-test', action='store_true', help='check the scrub on a tiny in-memory PE (no orig/ needed)')
    parser.add_argument('--only', action='append', default=[], metavar='SCRIPT', help='check one script (repeatable; with or without .py)')
    parser.add_argument('--keep', action='store_true', help='keep the scratch trees and print where they are')
    args = parser.parse_args(argv)
    if args.self_test:
        return self_test()
    if not REAL_ORIG.is_dir():
        print('check_resource_scripts: no orig/ next to the tool', file=sys.stderr)
        return 2
    scripts = sorted(SCRIPTS)
    if args.only:
        wanted = {o if o.endswith('.py') else o + '.py' for o in args.only}
        unknown = wanted - set(SCRIPTS)
        if unknown:
            parser.error(f'unknown script(s): {", ".join(sorted(unknown))}')
        scripts = [s for s in scripts if s in wanted]
    base = Path(tempfile.mkdtemp(prefix='check_resource_scripts-'))
    counts = {'resources only': 0, 'reads more': 0, 'not runnable standalone': 0}
    try:
        for script in scripts:
            verdict, detail = check_script(script, base)
            counts[verdict] += 1
            print(f'{script}: {verdict}  ({detail})', flush=True)
            if not args.keep:
                shutil.rmtree(base / script[:-3], ignore_errors=True)
    finally:
        if args.keep:
            print(f'scratch trees kept in {base}')
        else:
            shutil.rmtree(base, ignore_errors=True)
    print(f'resource scripts: {counts["resources only"]} resources only, '
          f'{counts["reads more"]} reads more, {counts["not runnable standalone"]} not runnable standalone')
    return 0 if counts['resources only'] == len(scripts) else 1


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
