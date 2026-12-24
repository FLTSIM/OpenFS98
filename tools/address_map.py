#!/usr/bin/env python3
"""The 6.10.418 -> 6.10.446 address map of the modules Patch Set 1 changes. Fails closed.

  python3 -IB tools/address_map.py ORIG418 ORIG446 OUT [MODULE...]       writes OUT/<MODULE>.json

Evidence for a place, each only from functions whose instructions are the same in both files, or from stretches already accepted:
  an operand that names it, a relocated word that points to it, the PE export table.
Data is accepted between two neighbours that moved alike when every byte between is equal (relocated words by their targets).
Without that it is accepted only itself, as wide as the instructions of the same functions read or write it, or as its pin says. Of the code, every address is mapped that our tree or an operand, call, table or pointer names: by the
evidence above, as an instruction of a function that is the same, or in eight or more equal instructions of a changed one.
Two different places for one address are a conflict: it has none, unless a `pin` in address_map_446.tsv settles it.
The JSON is the one table of accepted addresses: ranges (start, end, distance), gaps (start, end, why), code (418: 446).
"""
import bisect, collections, csv, difflib, json, os, re, sys
sys.dont_write_bytecode = True; sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from address_scan import MODULES, scan
from fsdelta import Image, match
DATA = ('.data', '.rdata')


def rows(module):
    with open(os.path.dirname(os.path.abspath(__file__)) + '/address_map_446.tsv') as f:
        return [r for r in csv.DictReader(f, delimiter='\t', quoting=csv.QUOTE_NONE) if r['module'] == module]


def operands(f): return [x for t, r in zip(f.text, f.refs) if not re.match(r'(j|loop)\w* 0x', t) for x in r]      # not the jumps


class Map:
    WIDE = {'BYTE': 1, 'al': 1, 'WORD': 2, 'ax': 2, 'DWORD': 4, 'eax': 4, 'QWORD': 8, 'TBYTE': 10}

    def __init__(self, name, orig418, orig446, wrong={}):         # wrong: pairs of code addresses, from a test
        A, B = self.A, self.B = Image(f'{orig418}/{MODULES[name]}'), Image(f'{orig446}/{MODULES[name]}')
        pins = [r for r in rows(name) if r['kind'] == 'pin']; self.pins = {int(r['a418'], 16): int(r['a446'], 16) for r in pins}
        self.width = collections.Counter({int(r['a418'], 16): int(r['size'], 16) for r in pins if r['size']})      # 418 address: bytes of the variable
        self.match = match(A, B)[0]                               # a pin to another function (not a table, which has no instructions) corrects the pair
        self.match = {a: self.pins[a] if self.pins.get(a) in B.f and B.f[self.pins[a]].n else b for a, b in self.match.items()} | {a: b for a, b in wrong.items() if a in A.f}; self.wrong = wrong
        self.same = {a: b for a, b in self.match.items() if A.f[a].h == B.f[b].h}
        self.places = collections.defaultdict(set)                # address: every place the evidence gives it
        for a, b in self.same.items():
            for x, y in zip(operands(A.f[a]), operands(B.f[b])): self.places[x].add(y)
            for t in A.f[a].text:
                m = re.search(r'(\w+) PTR ds:(0x[0-9a-f]+)', t) or re.match(r'mov (al|ax|eax),ds:(0x[0-9a-f]+)$', t) or re.match(r'mov ds:(?=0x[0-9a-f]+,(\w+)$)(0x[0-9a-f]+)', t)
                if m: self.width[int(m[2], 16)] = max(self.width[int(m[2], 16)], self.WIDE.get(m[1], 1))
        for x, y in zip(sorted(A.exports), sorted(B.exports)): self.places[x].add(y)
        n = 0
        while n != sum(map(len, self.places.values())):           # an accepted range holds pointers, and they are evidence
            n = sum(map(len, self.places.values())); self.settle()
            for p, q, d in self.ranges:
                for a in range(p, max(q - 3, p + 1)):
                    if A.isref(a) and B.isref(a + d) and self.section(A, A.d(a)) == self.section(B, B.d(a + d)): self.places[A.d(a)].add(B.d(a + d))
        stubs = [{I.imports[I.d(v + 2)]: v for f in I.f.values() for v, t in zip(f.vas, f.text) if t.startswith('jmp ') and I.m[v - I.base:v - I.base + 2] == b'\xff\x25' and I.d(v + 2) in I.imports} for I in (A, B)]
        self.stubs = {a: stubs[1][k] for k, a in stubs[0].items() if k in stubs[1]}      # an import stub is the one of the same import, whatever its callers do
        self.map_code(scan([A.sec['.text'][:2]]))

    def section(self, im, a): return next((n for n, (x, y, _) in im.sec.items() if x <= a < y), None)

    def place(self, a):
        """The one place all evidence agrees on."""
        if a in self.pins: return self.pins[a]
        p = self.places.get(a, ())
        return next(iter(p)) if len(p) == 1 and self.section(self.A, a) == self.section(self.B, min(p)) else None

    def settle(self):
        self.ranges, self.gaps = [], []
        for s in DATA:
            if s not in self.A.sec: continue
            lo, hi, _ = self.A.sec[s]; lo446, hi446, _ = self.B.sec[s]
            self.places[lo].add(lo446)                            # the PE header
            ks = sorted(a for a in {*self.places, *self.pins} if lo <= a < hi)
            for p, q in zip(ks, ks[1:] + [hi]):
                y, z = self.place(p), hi446 if q == hi else self.place(q)
                why = 'conflicting evidence' if y is None or z is None else 'neighbours moved differently' if z - q != y - p else self.differ(p, y, q - p)
                if y is None: self.gaps.append((p, q, why)); continue
                end = min(q, p + max(self.width[p], 1)) if why else q
                if self.ranges and self.ranges[-1][1:] == (p, y - p): self.ranges[-1] = (self.ranges[-1][0], end, y - p)
                else: self.ranges.append((p, end, y - p))
                if end < q: self.gaps.append((end, q, why))
        self.ranges.sort(); self.gaps.sort()

    def differ(self, a, b, n):
        """Why these n bytes are not the same object in both files, or None."""
        A, B = self.A, self.B; o = 0
        while o < n:
            if A.reloc and A.isref(a + o) != B.isref(b + o): return f'relocation on one side at {a + o:#x}'
            if A.isref(a + o) and B.isref(b + o):
                x, y = A.d(a + o), B.d(b + o); z = self.match.get(x) if A.intext(x) else self.place(x)
                if z not in (None, y) or self.section(A, x) != self.section(B, y): return f'another pointer at {a + o:#x}'
                o += 4; continue
            if A.m[a + o - A.base] != B.m[b + o - B.base]: return f'bytes differ at {a + o:#x}'
            o += 1

    def map_code(self, ours):
        A, B = self.A, self.B; inside = {}
        for a, b in self.match.items():
            f, g = A.f[a], B.f[b]
            if a in self.same: inside.update({a: b, **dict(zip(f.vas, g.vas))}); continue
            for x, y, n in difflib.SequenceMatcher(None, f.tok, g.tok, autojunk=False).get_matching_blocks():
                if n >= 8: inside.update(zip(f.vas[x:x + n], g.vas[y:y + n]))
            inside.pop(a, None)                                   # 446 may enter it elsewhere: only a pointer or a call says where
        inside.update({a: b for a, b in self.wrong.items() if a not in A.f})
        named = {*ours, *self.places, *self.pins, *map(A.d, A.reloc)} | {x for f in A.f.values() for x in operands(f)} | {x for t in A.tables.values() if not isinstance(t, bytes) for x in t}
        self.code = {}; self.no_code = {}
        for a in sorted(filter(A.intext, named)):
            p = {self.pins[a]} if a in self.pins else {self.stubs[a]} if a in self.stubs else self.places.get(a, set()) | {inside[a]} if a in inside else self.places.get(a, set())
            if len(p) == 1 and B.intext(min(p)): self.code[a] = min(p)
            else: self.no_code[a] = 'conflicting evidence' if p else 'no evidence'

    def at(self, a):
        """The place of a 418 address in 446, or None. The resolver: what the JSON says, the header is tested against."""
        if self.A.intext(a): return self.code.get(a)
        i = bisect.bisect_right(self.ranges, (a, float('inf'))) - 1
        return a + self.ranges[i][2] if i >= 0 and a < self.ranges[i][1] else None

    def result(self):
        return {'ranges': [[hex(p), hex(q), d] for p, q, d in self.ranges], 'gaps': [[hex(p), hex(q), w] for p, q, w in self.gaps], 'code': {hex(a): hex(b) for a, b in self.code.items()}}


def main(orig418, orig446, out, *modules):
    os.makedirs(out, exist_ok=True)
    for m in modules or MODULES:
        M = Map(m, orig418, orig446); why = collections.Counter(M.no_code.values())
        with open(f'{out}/{m}.json', 'w') as f:
            json.dump(M.result(), f, indent=0)
        ours = scan([M.A.sec[s][:2] for s in ('.text', *DATA) if s in M.A.sec]); no = [hex(a) for a in sorted(ours) if M.at(a) is None]
        print(f'{m}: {len(M.same)} functions the same, {len(M.match) - len(M.same)} changed; {len(M.ranges)} ranges, {len(M.gaps)} gaps, {len(M.code)} code addresses, without a place {dict(why)}; our tree uses {len(ours)}, without a place {no}')


if __name__ == '__main__': main(*sys.argv[1:])
