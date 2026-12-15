#!/usr/bin/env python3
"""The scrubbed resource view of a retail PE: the bytes the resource: generators' build mode may read.

    python3 -B tools/resource_view.py --write-pins   # rewrite tools/resource_pins.txt from the reference orig/

scrub_pe() keeps the headers (offset 0 to SizeOfHeaders, including the section table and the
optional header's fields), the resource tree (every directory, entry, name string and data blob,
walked by file offset — the whole .rsrc section is not kept blindly), the export directory range
(data directory 0, VirtualAddress/Size) and the base relocation directory range (data directory 5);
every other byte is 0xA5, the file size kept. A file that does not parse as a PE32 is filled whole
(the caller decides). This is the same view tools/check_resource_scripts.py scrubs orig/ with
(cleanup 6e7), imported back from here.

Cleanup 6e9: view_sha256() is the sha256 of that view, and check_pin() is the build-time pressing
gate the resource: generators call on every retail file they read, against the committed
tools/resource_pins.txt (one line per file, sorted; --write-pins regenerates it from the
reference orig/). The pin reads only kept bytes, so a scrubbed copy of a file hashes the same as
the file itself and check_resource_scripts.py's scrubbed run passes it too. Two distinct
failures: a file whose view changed fails with "<path>: resource view differs from
tools/resource_pins.txt (another pressing?)", and a file with no pin line fails with
"<path>: no pin line in tools/resource_pins.txt (run python3 -B tools/resource_view.py
--write-pins)". check_pin(path, root=None) resolves the input file and the pins file under
`root` when given (cleanup 6e10, for gen_sim1_native.py's absolute-path input); with no root
the behaviour is the default's.
"""
import argparse
import hashlib
import struct
import sys
from pathlib import Path

FILL = 0xA5
ROOT = Path(__file__).resolve().parents[1]
PINS = ROOT / 'tools' / 'resource_pins.txt'
# The retail files the 17 resource: generators read at build time (cleanup 6e9 for the four
# narrowed ones, cleanup 6e10 for the other thirteen): every CD gauge, SIMSUI.DLL, the eight
# English runtime DLLs, FLTSIM98.EXE, Modules/MAIN.DLL, Sim/SIM1.sim and the eleven manifest MDLs
# (src/mdl/mdl_manifest.json's installed fields). Pinned one line per file, sorted; --write-pins
# regenerates from the reference and fails when a literal path matches no file.
PINNED = ('orig/Gauges/*.GAU', 'orig/SIMSUI.DLL',
          'orig/English/Alerts.DLL', 'orig/English/Flights.DLL', 'orig/English/Help.DLL',
          'orig/English/Options.DLL', 'orig/English/Sim.DLL', 'orig/English/Views.DLL',
          'orig/English/World.DLL', 'orig/English/mpdialog.dll',
          'orig/FLTSIM98.EXE', 'orig/Modules/MAIN.DLL', 'orig/Sim/SIM1.sim',
          'orig/Aircraft/B737_400/model/BOEING737-400_N.MDL',
          'orig/Aircraft/Bell206B/model/BELL_206B_JETRANGER_N.MDL',
          'orig/Aircraft/C182/MODEL.RG/CESSNA182RRG_N.MDL',
          'orig/Aircraft/C182/model/CESSNA182S_N.MDL',
          'orig/Aircraft/Extra300/model/EXTRA300S_N.MDL',
          'orig/Aircraft/Lear45/model/LEAR45_N.MDL',
          'orig/Aircraft/Schweizr/model/SCHWEIZER2_32_N.MDL',
          'orig/Aircraft/Sopcamel/model/SOPWITHCAMEL_N.MDL',
          'orig/Aircraft/C182/MODEL.RG/CESSNA182RRG_C.MDL',
          'orig/Aircraft/C182/model/CESSNA182S_C.MDL',
          'orig/Aircraft/Extra300/model/EXTRA300S_C.MDL')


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


def view_sha256(path):
    """sha256 of the scrubbed view of `path`; a non-PE is filled whole."""
    data = Path(path).read_bytes()
    try:
        scrubbed, _, _ = scrub_pe(data)
    except NotPE:
        scrubbed = fill_whole(data)
    return hashlib.sha256(scrubbed).hexdigest()


def check_pin(path, root=None):
    """The build-time pressing pin: fail closed unless `path`'s scrubbed view is the pinned one.
    With `root`, both the input file and tools/resource_pins.txt resolve under that root; with
    None the paths are the defaults they are called with."""
    key = str(path)
    if key.startswith('./'):
        key = key[2:]
    base = Path(root) if root is not None else Path('.')
    file = base / 'tools' / 'resource_pins.txt'
    pins = {}
    if file.is_file():
        for line in file.read_text().splitlines():
            if line.strip() and not line.startswith('#'):
                pinned, _, sha = line.partition(' ')
                pins[pinned] = sha
    if key not in pins:
        raise SystemExit(f'{key}: no pin line in tools/resource_pins.txt (run python3 -B tools/resource_view.py --write-pins)')
    if pins[key] != view_sha256(base / key):
        raise SystemExit(f'{key}: resource view differs from tools/resource_pins.txt (another pressing?)')


def write_pins():
    """Rewrite tools/resource_pins.txt: one line per retail file the resource: generators read, sorted."""
    missing = [p for p in PINNED if '*' not in p and not (ROOT / p).is_file()]
    if missing:
        raise SystemExit('PINNED literal matches no file: ' + ', '.join(missing))
    names = sorted({p.relative_to(ROOT) for pattern in PINNED for p in ROOT.glob(pattern)})
    if not names:
        raise SystemExit('no retail files to pin (is orig/ present next to the tool?)')
    PINS.write_text(''.join(f'{p} {view_sha256(ROOT / p)}\n' for p in names))
    print(f'resource_view: {len(names)} pins written to {PINS.relative_to(ROOT)}')
    return 0


def main(argv):
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument('--write-pins', action='store_true',
                        help='rewrite tools/resource_pins.txt from the reference orig/')
    args = parser.parse_args(argv)
    if args.write_pins:
        return write_pins()
    parser.error('nothing to do: use --write-pins (the module is imported by the generators)')


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))