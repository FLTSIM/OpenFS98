#!/usr/bin/env python3
"""What the native SIMSUI.DLL needs from retail's image, beyond its code.

    python3 -B tools/gen_simsui_native.py [--check] [objects...]

Build mode (no flag, the build recipes) reads only the bytes the resource view keeps (the headers,
the export directory, the relocation directory's entries and the resources, tools/resource_view.py,
pinned per file by tools/resource_pins.txt) and writes the three payload files. `--check` keeps
every assert — the .rdata/.data image copy, the relocation-target classification and thunk_import's
.text reads — and writes nothing under bin/.

SIMSUI exports data as well as code (vtables, message maps, runtime classes, statics), and
its code reaches its own data at retail's RVAs (fs98_simsui_image). The native DLL carries an
image of retail's .rdata and .data (and .data's zero tail), from RVA 0x15000, in which every
pointer retail's relocations list is made ours at load:

  a pointer into that image   -> the same RVA in our copy
  a pointer to a routine      -> our transliteration of it, from the harness's operation table
                                 (tools/difftest/simsui_operations.inc), so a routine bound here
                                 is one that simsuidiff verifies
  a pointer to an import thunk -> the import itself (an MFC base class's virtual)
  a pointer to an unwind funclet or C++ EH table entry -> 0 (only retail's own code used them)

Counts the image's pointers and checks that each is bound (the table of what each becomes,
src/simsui/simsui_native_tables.inc, is committed source, once written here). The image itself is
committed C (src/simsui/simsui_image.inc, checked against retail by tools/check_data_image.py, `bound=`).
Writes, as payload under bin/ (never tracked): bin/simsui-native/simsui_labels.h (a symbol for each exported
datum, for src/simsui/simsui_image.c), simsui.def (every export at retail's ordinal: routines bound to
ours, data to the image) and simsui.res (retail's resources but its version). With objects
given, the .def's routine names are the symbols nm finds in them (stdcall's @n included).
"""
from pathlib import Path
import argparse
import re
import struct
import subprocess
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
from dialogmap import Fs98Pe, SurveyError  # noqa: E402
import resource_view  # noqa: E402

IMAGE = 'orig/SIMSUI.DLL'
BASE = 0x20470000
START = 0x15000                  # .rdata's start: the image runs from here to .data's end
OPERATIONS = 'tools/difftest/simsui_operations.inc'
TABLES = 'src/simsui/simsui_tables.inc'
DIRECTORY = Path('bin/simsui-native')
OPERATION = re.compile(r'OPV?\(0x([0-9a-f]+), (\w+)')
FUNCTION = re.compile(r'SIMSUI_FUNCTION\((0x[0-9a-f]+), (\d+), (\d), "([^"]*)"\)')
IMPORT = re.compile(r'SIMSUI_IMPORT\((\d+), (\w+), "([^"]+)", "([^"]+)", (0x[0-9a-f]+),')


def resource_name(name):
    if isinstance(name, int):
        if name > 0xffff:
            raise SurveyError('resource ordinal exceeds WORD')
        return struct.pack('<HH', 0xffff, name)
    return name.encode('utf-16-le') + b'\0\0'


def c_string(pe, rva):
    """a NUL-ended string, read a byte at a time (the last ones end a section's file bytes)"""
    out = bytearray()
    while True:
        byte = pe.read_bytes(pe.file_offset(rva + len(out), 1), 1)[0]
        if not byte:
            return out.decode()
        out.append(byte)


def relocations(pe):
    """every HIGHLOW relocation's RVA"""
    directory = pe.read_uint32(pe.read_uint32(0x3c) + 0xa0)
    size = pe.read_uint32(pe.read_uint32(0x3c) + 0xa4)
    sites = []
    at = 0
    while at < size:
        page = pe.read_uint32(pe.file_offset(directory + at, 4))
        block = pe.read_uint32(pe.file_offset(directory + at + 4, 4))
        for index in range((block - 8) // 2):
            entry = struct.unpack('<H', pe.read_bytes(pe.file_offset(directory + at + 8 + index * 2, 2), 2))[0]
            if entry >> 12 == 3:
                sites.append(page + (entry & 0xfff))
        at += block
    return sites


def main():
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument('--check', action='store_true',
                        help='every assert against retail (the image copy, the relocation classification); writes nothing')
    parser.add_argument('objects', nargs='*', help='the built objects whose nm symbols name the .def routines (the build recipe)')
    args = parser.parse_args()
    resource_view.check_pin(IMAGE)
    pe = Fs98Pe(IMAGE)
    if pe.uiBase != BASE:
        raise SurveyError(f'{IMAGE}: image base moved')
    text = next(section for section in pe.aSections if section['name'] == '.text')
    data = next(section for section in pe.aSections if section['name'] == '.data')
    end = data['rva'] + data['virtual_size']
    end = (end + 15) & ~15

    ours = {}
    for rva, name in OPERATION.findall(Path(OPERATIONS).read_text()):
        ours.setdefault(int(rva, 16), 'fs98_simsui_' + name)
    tables = Path(TABLES).read_text()
    imports = {int(slot, 16): int(index) for index, _, _, _, slot in IMPORT.findall(tables)}
    functions = {int(rva, 16): name for rva, _, _, name in FUNCTION.findall(tables)}

    sites = relocations(pe)   # the relocation directory's entries: the sites, not their target words
    counts = {'data': 0, 'code': 0, 'import': 0, 'none': 0}
    unbound = []
    image = None
    if args.check:
        def thunk_import(rva):
            offset = pe.file_offset(rva, 6)
            if pe.read_bytes(offset, 2) != b'\xff\x25':
                return None
            return imports.get(pe.read_uint32(offset + 2) - BASE)

        # the image: retail's bytes, its zero tail
        image = bytearray(end - START)
        for section in pe.aSections:
            if section['rva'] >= START and section['rva'] < end:
                size = min(section['raw_size'], section['virtual_size'], end - section['rva'])
                image[section['rva'] - START:section['rva'] - START + size] = pe.read_bytes(section['raw_offset'], size)

        text_end = text['rva'] + text['virtual_size']
        for site in sorted(sites):
            if not START <= site < end:
                continue
            value = struct.unpack_from('<I', image, site - START)[0]
            target = value - BASE
            if START <= target < end + 0x10:
                counts['data'] += 1
            elif text['rva'] <= target < text_end:
                index = thunk_import(target)
                if index is not None:
                    counts['import'] += 1
                elif target in ours:
                    counts['code'] += 1
                elif target >= 0x13560 or target in (0x131f3, 0x13270, 0x1327d, 0x1337f):
                    counts['none'] += 1
                else:
                    unbound.append((site, target))
            else:
                raise SurveyError(f'{site:#x}: a pointer to {value:#x}, outside the image')
    if unbound:
        raise SurveyError('routines the harness does not verify, in the image: ' +
                          ', '.join(f'{site:#x}->{target:#x}' for site, target in unbound))

    # the exports
    exports = pe.exports()
    ordinal_base = pe.read_uint32(pe.file_offset(pe.read_uint32(pe.read_uint32(0x3c) + 0x78) + 0x10, 4))
    directory = pe.read_uint32(pe.read_uint32(0x3c) + 0x78)
    functions_rva = pe.read_uint32(pe.file_offset(directory + 0x1c, 4))
    count = pe.read_uint32(pe.file_offset(directory + 0x14, 4))
    ordinal_of = {}
    for index in range(count):
        rva = pe.read_uint32(pe.file_offset(functions_rva + index * 4, 4))
        ordinal_of.setdefault(rva, []).append(ordinal_base + index)
    names_rva = pe.read_uint32(pe.file_offset(directory + 0x20, 4))
    ordinals_rva = pe.read_uint32(pe.file_offset(directory + 0x24, 4))
    named = pe.read_uint32(pe.file_offset(directory + 0x18, 4))
    export_rows = []
    for index in range(named):
        name_rva = pe.read_uint32(pe.file_offset(names_rva + index * 4, 4))
        name = c_string(pe, name_rva)
        ordinal = struct.unpack('<H', pe.read_bytes(pe.file_offset(ordinals_rva + index * 2, 2), 2))[0]
        rva = pe.read_uint32(pe.file_offset(functions_rva + ordinal * 4, 4))
        export_rows.append((name, ordinal + ordinal_base, rva))
    if len(export_rows) != len(exports):
        raise SurveyError('export count')

    symbols = {}
    for path in args.objects:
        listing = subprocess.run(['i686-w64-mingw32-nm', '-g', '--defined-only', path], check=True,
                                 capture_output=True, text=True).stdout
        for line in listing.splitlines():
            parts = line.split()
            if len(parts) == 3 and parts[1] == 'T':
                symbol = parts[2][1:] if parts[2].startswith('_') else parts[2]
                symbols[symbol.split('@')[0]] = symbol

    # the exported data's labels, assembled in simsui_image.c's own unit (a COFF alias cannot name an undefined symbol)
    labels = ['/* Generated by tools/gen_simsui_native.py: the exported data\'s labels within fs98_simsui_block. */', '__asm__(']
    labelled = set()
    definitions = ['LIBRARY SIMSUI.DLL', 'EXPORTS']
    missing = []
    for name, ordinal, rva in sorted(export_rows, key=lambda row: row[1]):
        if START <= rva < end:
            label = f'_fs98_simsui_datum_{rva:x}'
            if label not in labelled:
                labelled.add(label)
                labels += [f'    ".globl {label}\\n"', f'    ".set {label}, _fs98_simsui_block + {rva - START:#x}\\n"']
            definitions.append(f'    {name} = {label[1:]} @{ordinal} DATA')
        else:
            routine = ours.get(rva)
            if routine is None:
                missing.append(f'{name} ({rva:#x})')
                continue
            definitions.append(f'    {name} = {symbols.get(routine, routine)} @{ordinal}')
    if missing:
        raise SurveyError('exported routines the harness does not verify: ' + ', '.join(missing))

    resources = bytearray(struct.pack('<IIHHHHIHHII', 0, 32, 0xffff, 0, 0xffff, 0, 0, 0, 0, 0, 0))
    for resource in pe.resources():
        if resource['type'] == 16:
            continue  # not the retail company's version resource
        names = resource_name(resource['type']) + resource_name(resource['id'])
        names += b'\0' * (-len(names) % 4)
        header = struct.pack('<II', resource['size'], 8 + len(names) + 16)
        header += names + struct.pack('<IHHII', 0, 0x1030, resource['language'], 0, 0)
        resources += header
        resources += pe.read_bytes(pe.file_offset(resource['rva'], resource['size']), resource['size'])
        resources += b'\0' * (-len(resources) % 4)
    if not args.check:
        DIRECTORY.mkdir(parents=True, exist_ok=True)
        (DIRECTORY / 'simsui_labels.h').write_text('\n'.join(labels + [');']) + '\n')
        (DIRECTORY / 'simsui.def').write_text('\n'.join(definitions) + '\n')
        (DIRECTORY / 'simsui.res').write_bytes(resources)
    if args.check:
        print(f'{counts}; {len(export_rows)} exports; image {len(image):#x} bytes')
    else:
        print(f'{sum(1 for site in sites if START <= site < end)} relocations in the image; {len(export_rows)} exports')
    return 0


if __name__ == '__main__':
    sys.exit(main())
