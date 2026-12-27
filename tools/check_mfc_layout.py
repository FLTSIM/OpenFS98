#!/usr/bin/env python3
"""Every number of src/platform/mfc/fs98mfc_layout.h against the retail files (Story 2.2). Needs orig/ and cd/, no wine.

    python3 -B tools/check_mfc_layout.py [--self-test]

Input: the rows of docs/modules/mfc42-layout-witnesses.md, each with a file, an address, its bytes and what they read as. For each row
the bytes and the reading are taken from the retail file again, and the number (a size, a field's or slot's offset, a slot count) is
worked out from that reading, not from the row's own text. Then:
- a row whose bytes, reading or number do not match the file is a failure;
- the row names what its number belongs to (`Proves`: a size, a member or a constant), and the header's asserts and the rows must agree
  on name and number, so a number without a row, a row without a number, or two members that changed places, is a failure; so is a named struct member or enum constant without an assert;
- the header must compile, which ties each struct and constant to its assert.
"""
import sys
sys.dont_write_bytecode = True
import re
import struct
import subprocess
from pathlib import Path
import module_flags
from dialogmap import Fs98Pe

ROOT = Path(__file__).resolve().parent.parent
HEADER = ROOT / 'src/platform/mfc/fs98mfc_layout.h'
ROWS = ROOT / 'docs/modules/mfc42-layout-witnesses.md'
FILES = {'mfc42.dll': 'cd/mfc42.dll', 'SIMSUI.DLL': 'orig/SIMSUI.DLL', 'FLTSIM98.EXE': 'orig/FLTSIM98.EXE'}
CC = ['i686-w64-mingw32-gcc', *module_flags.FLAGS, '-std=c99', '-Wall', '-Wextra', '-Werror', '-fsyntax-only', '-x', 'c', '-']

# rows whose instruction does not hold the number itself: what to take off it (the object's own address or place)
BIAS = {
    0x204771f6: 0x18, 0x204771fe: 0x18,         # a CFileException at esp+0x18, after a push
    0x204771d5: 0x14,                           # the same one at esp+0x14; its last field is the 4-byte CString at +0x10
    0x2047181d: 0x20491390, 0x2047174f: 0x20491390,     # the font list
    0x20479b2d: 0x5c,                           # the array inside the font
    0x40175a: 0x4185c8, 0x4020c7: 0x4185c8, 0x401e16: 0x4185c8,     # the application object
}
# rows of the records: address -> [(kind, class, number from (n: the operand or dword, va))]
MAP, ENTRY, CLASS, TYPES, CATCH, THROW = 0x5f49c390, 0x5f49fa38, 0x204900b8, 0x5f4b2c90, 0x5f4afc78, 0x5f4b2ca8
DATA, EXT = 'String data', 'AFX_EXTENSION_MODULE'
RECORDS = {
    0x5f401417: [('field', 'CString', lambda n, va: n), ('size', 'CString', lambda n, va: n + 4)],      # #540 writes this one dword
    0x204728a2: [('field', DATA, lambda n, va: 0xc - n)],       # [text-8]
    0x5f4033b5: [('size', DATA, lambda n, va: n - 1)],          # the terminating 0
    0x5f4033be: [('field', DATA, lambda n, va: n)], 0x5f4033c9: [('field', DATA, lambda n, va: n)],
    0x5f4033cc: [('field', DATA, lambda n, va: n)], 0x5f4033d0: [('size', DATA, lambda n, va: n)],
    0x5f405624: [('field', DATA, lambda n, va: 0xc - n)],       # [text-0xc]
    0x5f40141d: [('image', 'Empty string', lambda n, va: n - 0x5f400000)],
    0x5f40289b: [('image', 'Empty string', lambda n, va: n - 0x5f400000)],
    0x5f41aea8: [('image', 'Empty string', lambda n, va: n - 0x5f400000)],
    0x5f40ab85: [('field', 'Module state', lambda n, va: n)],
    0x223c101b: [('size', EXT, lambda n, va: n - 0x223cc138)],  # the datum after the record
    MAP: [('field', 'Message map', lambda n, va: va - MAP)],
    MAP + 4: [('field', 'Message map', lambda n, va: va - MAP), ('size', 'Message map', lambda n, va: n - MAP)],    # its entries follow it
    0x5f49fa90: [('size', 'Message-map entry', lambda n, va: (va - 0x10 - ENTRY) / 3 if n == 0 else None)],
    0x5f49fa78: [('size', 'Message-map entry', lambda n, va: (va - 0x10 - ENTRY) / 2 if n else None)],
    CLASS: [('field', 'CRuntimeClass', lambda n, va: 0), ('size', 'CRuntimeClass', lambda n, va: n - CLASS)],       # its name follows it
    THROW + 0xc: [('field', 'ThrowInfo', lambda n, va: va - THROW)],
    TYPES: [('field', 'List of types', lambda n, va: va - TYPES)],
    TYPES + 0xc: [('field', 'List of types', lambda n, va: va - TYPES - 2 * 4)],        # the third
    0x5f4c8110: [('field', 'Type name record', lambda n, va: va - 0x5f4c8108)],
    0x22414150: [('field', 'Type name record', lambda n, va: va - 0x22414148)],
    # CSimsDialog's vtable at 20485ef0: slot 53 is the last of CDialog's, slot 54 the first of its own
    0x20485fc4: [('slots', 'CDialog', lambda n, va: (va - 0x20485ef0) / 4 + 1)],
    0x20485fc8: [('slots', 'CDialog', lambda n, va: (va - 0x20485ef0) / 4)],
    0x22313b18: [('slots', 'CDialog', lambda n, va: n / 4)],
}
RECORDS.update({ENTRY + o: [('field', 'Message-map entry', lambda n, va: va - ENTRY)] for o in range(0, 0x18, 4)})
RECORDS.update({CLASS + o: [('field', 'CRuntimeClass', lambda n, va: va - CLASS)] for o in range(4, 0x18, 4)})
RECORDS.update({CATCH + o: [('field', 'Catchable type', lambda n, va: va - CATCH)] for o in range(0, 0x18, 4)})
# facts without a number of the header: AFX_CLASSINIT's contract, and the first half of the extension record's size
FACTS = {0x20476ad0, 0x20476ad5, 0x5f40ab71, 0x5f40ab81, 0x5f40ab94, 0x5f4096ac, 0x5f4096af, 0x223c1047}


class Retail:
    def __init__(self, name):
        path = ROOT / FILES.get(name, 'orig/English/' + name)
        self.path, self.pe = path, Fs98Pe(path)
        self.base = self.pe.uiBase
        self.relocations = set()
        rva, size = self.pe.directory(5)
        o = self.pe.file_offset(rva)
        end = o + size
        while o < end:
            page, n = struct.unpack_from('<II', self.pe.byData, o)
            if n < 8:
                break
            for (word,) in struct.iter_unpack('<H', self.pe.byData[o + 8:o + n]):
                if word >> 12 == 3:
                    self.relocations.add(self.base + page + (word & 0xfff))
            o += n

    def raw(self, va, n):
        o = self.pe.file_offset(va - self.base, n)
        return self.pe.byData[o:o + n]

    def dword(self, va):
        return struct.unpack('<I', self.raw(va, 4))[0]

    def instruction(self, va):
        """(bytes, text) of the one instruction at va"""
        out = subprocess.run(['i686-w64-mingw32-objdump', '-d', '-Mintel', '-w', '--start-address=%d' % va, '--stop-address=%d' % (va + 16),
                              str(self.path)], capture_output=True, text=True, check=True).stdout
        m = re.search(r'^\s*%x:\t([0-9a-f ]+?)\s*\t(.*)$' % va, out, re.M)
        return m[1].strip(), re.sub(r'\s+', ' ', m[2].split(' <')[0]).strip()

    def code_pointers(self, va):
        """how many relocated pointers into .text stand in a row at va"""
        text = next(s for s in self.pe.aSections if s['name'] == '.text')
        low, n = self.base + text['rva'], 0
        while va + 4 * n in self.relocations and low <= self.dword(va + 4 * n) < low + text['virtual_size']:
            n += 1
        return n


def operand(text):
    """the number an instruction uses: a displacement (its size without the sign), else an absolute address, else an immediate; 0 for [reg]"""
    m = re.search(r'\[\w+(?:[+-]0x([0-9a-f]+))?\]|ds:0x([0-9a-f]+)', text)
    if m:
        return int(m[1] or m[2] or '0', 16)
    numbers = re.findall(r'0x([0-9a-f]+)', text)
    return int(numbers[-1], 16) if numbers else None


def parse_rows(text):
    section, rows = '', []
    for line in text.splitlines():
        if line.startswith('## '):
            section = line[3:]
        cells = [c.strip() for c in line.strip('|').split('|')]
        if line.startswith('| ') and len(cells) == 7 and cells[0] != 'Item':
            rows.append((section, cells[0], cells[1], int(cells[2].strip('`'), 16), cells[3], cells[4].strip('`'), re.findall('`(.+?)`', cells[5])))
    return rows


def name_of(expression):
    """an assert's sizeof, offsetof or constant, as the rows write it"""
    m = re.fullmatch(r'sizeof\(struct fs98mfc_(\w+)\)|offsetof\(struct fs98mfc_(\w+), (\w+)\)|FS98MFC_(\w+)', ' '.join(expression.split()))
    return expression if not m else 'sizeof ' + m[1] if m[1] else m[4] or m[2] + '.' + m[3]


def witness(retail, row, cache):
    """what one row proves, as [(kind, class, name, number)], or raises ValueError"""
    found = numbers(retail, row, cache)
    if len(found) != len(row[6]):
        raise ValueError('it proves %d numbers and names %d' % (len(found), len(row[6])))
    return [(kind, cls, name, n) for (kind, cls, n), name in zip(found, row[6])]


def numbers(retail, row, cache):
    section, item, name, va, want_bytes, want_text = row[:6]
    if name not in retail:
        retail[name] = Retail(name)
    file = retail[name]
    regular = re.fullmatch(r'(.+?) (\+?)(0x[0-9a-f]+|\d+)( slots)?', item)
    if (name, va) in cache:
        kind, got_bytes, got_text, n = cache[name, va]
    else:
        if want_text.endswith('code pointers'):
            n = file.code_pointers(va)
            kind, got_bytes, got_text = 'v', '`%08x` to `%08x`' % (va, va + 4 * n - 4), '%d code pointers' % n
        elif want_text.startswith("'"):
            text = file.pe.c_string(va - file.base)
            kind, got_bytes, got_text, n = 's', file.raw(va, 8).hex(' ') + ' ...', repr(text), None
        elif re.fullmatch('0x[0-9a-f]+', want_text):
            n = file.dword(va)
            kind, got_bytes, got_text = 'd', file.raw(va, 4).hex(' '), '%#x' % n
        else:
            got_bytes, got_text = file.instruction(va)
            kind, n = 'i', operand(got_text)
        cache[name, va] = kind, got_bytes, got_text, n
    if (got_bytes, got_text) != (want_bytes, want_text):
        raise ValueError('the file has %s, %s' % (got_bytes, got_text))
    if va in RECORDS and section in ('Records', 'Vtables'):
        found = [(k, c, f(n, va)) for k, c, f in RECORDS[va]]
    elif va in FACTS:
        return []
    elif section == 'Sizes' and regular:
        found = [('size', regular[1], n - BIAS.get(va, 0) + (4 if va == 0x204771d5 else 0))]
    elif kind == 'v' and regular:
        found = [('slots', regular[1], n)]
    elif regular and regular[2]:
        found = [('slot' if section == 'Vtables' else 'field', regular[1], n - BIAS.get(va, 0))]
    else:
        raise ValueError('no rule reads a number out of this row')
    if regular and (regular[2] or va not in RECORDS) and not any(int(regular[3], 0) == x for _, _, x in found):
        raise ValueError('the file gives %s' % found)
    return found


def check(header, rows, cache, compile_it=True):
    """the list of failures"""
    bad, proven, retail = [], set(), {}
    for row in rows:
        try:
            proven.update(witness(retail, row, cache))
        except ValueError as e:
            bad.append('%s at %08x in %s: %s' % (row[1], row[3], row[2], e))
    code = re.sub(r'/\*.*?\*/', '', header, flags=re.S)
    asserts = re.findall(r'_Static_assert\((.+?) == (\w+), "(\w+) ([^"]+)"\);', code)
    if len(asserts) != code.count('_Static_assert('):
        bad.append('an assert of the header has another form')
    said = {(kind, cls, name_of(e), int(n, 0)) for e, n, kind, cls in asserts}
    bad += ['the header says %s %s %s %#x: no row shows it' % x for x in sorted(said - proven)]
    bad += ['the rows show %s %s %s %#x: the header does not say it' % (k, c, name, int(n)) for k, c, name, n in sorted(proven - said)]
    tested = {' '.join(a[0].split()) for a in asserts}
    for name, body in re.findall(r'^struct (\w+) \{(.*?)^\};', code, re.S | re.M):
        for i, declaration in enumerate(body.split(';')[:-1]):
            member = re.search(r'(\w+)(?:\[\w*\])?$', declaration)[1]
            if member.startswith('unknown_') or member == 'vtable' or (i == 0 and declaration.split()[0] == 'struct'):
                continue        # storage nobody has read; the vtable and the base class are at 0
            if 'offsetof(struct %s, %s)' % (name, member) not in tested:
                bad.append('struct %s: %s has no assert' % (name, member))
    for body in re.findall(r'^enum \{(.*?)^\};', code, re.S | re.M):
        bad += ['%s has no assert' % c for c in re.findall(r'(FS98MFC_\w+) =', body) if c not in tested]
    if compile_it:
        done = subprocess.run(CC, input=header, capture_output=True, text=True)
        if done.returncode:
            bad.append('the header does not compile: ' + done.stderr.strip().splitlines()[0])
    return bad


def self_test(header, rows, cache):
    def must(name, bad, *words):
        if not any(all(w in b for w in words) for b in bad):
            sys.exit('self-test: %s was not caught as expected: %s' % (name, bad))

    def edit(old, new):
        if header.count(old) != 1:
            sys.exit('self-test: %r is not in the header once' % old)
        return header.replace(old, new)

    # one wrong number of each kind in the assert: the build fails on it, and the rows contradict it without the compiler
    for name, old, new in (
            ('size', 'sizeof(struct fs98mfc_check_list_box) == 0x48', 'sizeof(struct fs98mfc_check_list_box) == 0x40'),
            ('field', 'offsetof(struct fs98mfc_wnd, window) == 0x20', 'offsetof(struct fs98mfc_wnd, window) == 0x1c'),
            ('slot', 'FS98MFC_WND_DESTROY_WINDOW == 0x60', 'FS98MFC_WND_DESTROY_WINDOW == 0x64'),
            ('slots', 'FS98MFC_SLOTS_DIALOG == 54', 'FS98MFC_SLOTS_DIALOG == 53'),
            ('record', 'offsetof(struct fs98mfc_message_entry, handler) == 0x14', 'offsetof(struct fs98mfc_message_entry, handler) == 0x18')):
        must(name + ' (build)', check(edit(old, new), [], cache), 'does not compile')
        must(name + ' (rows)', check(edit(old, new), rows, cache, False), 'the header says', 'no row')
    # both the declaration and its assert wrong together: only the rows can see it
    both = edit('uint32_t unknown_04[7];\n    uint32_t window;\n    uint32_t unknown_24[7];', 'uint32_t unknown_04[6];\n    uint32_t window;\n    uint32_t unknown_24[8];')
    both = both.replace('offsetof(struct fs98mfc_wnd, window) == 0x20', 'offsetof(struct fs98mfc_wnd, window) == 0x1c')
    bad = check(both, rows, cache)
    must('a wrong field that compiles', bad, 'the header says', 'no row')
    if any('compile' in b for b in bad):
        sys.exit('self-test: %s' % bad)
    # two members or constants that changed places, with their asserts: the header compiles and has the same numbers
    for name, first, second in (('swapped fields', 'output', 'attribute'), ('swapped slots', 'FS98MFC_DIALOG_ON_OK', 'FS98MFC_DIALOG_ON_CANCEL')):
        swapped = re.sub(r'\b(%s|%s)\b' % (first, second), lambda m: second if m[0] == first else first, header)
        bad = check(swapped, rows, cache)
        must(name, bad, 'the header says', 'no row')
        if any('compile' in b for b in bad):
            sys.exit('self-test: %s' % bad)
    must('a member without an assert', check(edit('    uint32_t attribute;', '    uint32_t attribute;\n    uint32_t extra;'), rows, cache, False), 'extra has no assert')
    must('a constant without an assert', check(edit('FS98MFC_WND_DELETE = 0x4,', 'FS98MFC_WND_DELETE = 0x4, FS98MFC_NEW = 1,'), rows, cache, False), 'FS98MFC_NEW has no assert')
    # rows: a wrong byte, a wrong number in the item, another class, another address, a missing row
    i = next(i for i, r in enumerate(rows) if r[1] == 'CWnd +0x20' and r[2] == 'mfc42.dll')
    for name, k, value, words in (('a wrong byte', 4, '89 7e 24', ('the file has',)), ('a wrong number', 1, 'CWnd +0x24', ('the file gives',)),
                                  ('another class', 1, 'CObject +0x20', ('the header does not say',)), ('another address', 3, rows[i][3] + 3, ('the file has',))):
        row = list(rows[i])
        row[k] = value
        must(name, check(header, rows[:i] + [tuple(row)] + rows[i + 1:], cache, False), *words)
    must('a missing row', check(header, [r for r in rows if r[1] != 'CClientDC 0x14'], cache, False), 'the header says size CClientDC sizeof client_dc')
    print('check_mfc_layout: self-test passed')


def main():
    if sys.argv[1:] not in ([], ['--self-test']):
        sys.exit(__doc__)
    header, rows, cache = HEADER.read_text(), parse_rows(ROWS.read_text()), {}
    bad = check(header, rows, cache)
    if len(rows) != 217:
        bad.append('%d rows, not 217' % len(rows))
    for b in bad:
        print('FAIL', b)
    if bad:
        return 1
    if sys.argv[1:]:
        self_test(header, rows, cache)
    print('mfc layout: %d witnesses, %d asserts, ok' % (len(rows), header.count('_Static_assert(') - 1))      # one in the comment
    return 0


if __name__ == '__main__':
    sys.exit(main())
