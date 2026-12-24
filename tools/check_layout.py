#!/usr/bin/env python3
"""Second, separate check of the 418 -> 446 map: it works out its own from the bytes of both files and compares every entry.

  python3 -IB tools/check_layout.py ORIG418 ORIG446 MAPS [--list | --planted] [MODULE...]

It shares no code with address_map.py; the addresses our tree uses come from address_scan.py and computed_addresses.py. The two .text sections are
lined up as bytes, with absolute addresses, call and jump distances blanked (addresses at relocation sites; in the EXE, which
has none, any dword inside the image). A 20-byte window that occurs once in each file joins two places, and the join grows both
ways while the bytes agree. It grows a little too far, by chance, where changed code begins: so a joined byte counts only with
MARGIN joined ones before and after it. A jump table that a joined operand names is joined slot by slot, if both have as many.
What lies in another 446 function than the callers and pointers lead to is dropped again.
  Code: an import stub is the stub of the same DLL and name. Else an address is where all operands, calls, table entries and pointers that name it lead in 446. If they disagree or there are
  none: where its own bytes are, or unbroken equal bytes from a joined one inside the same function, with the same calls and jumps.
  Data: the section starts and what operands and pointers name, as wide as an instruction reads or writes it; between two such places
  that moved alike, equal bytes. If operands disagree, more than half decide; in the EXE a lone one that both sides contradict is none.
This is worked out without the map and the table, so no row can change it, and a place that contradicts it is always an error.
The map must say the same of every byte of .data and .rdata, and of every code address in it or named here. It must cover both
sections with ranges and named gaps, in order, inside the section, to the end of it.
What differs must be exactly the rows of address_map_446.tsv, and each of those must still occur:
  operand     446 has another address at this operand, or it is none (at418, at446; what 446 has, what the map says)
  entry       the bytes of this code address went elsewhere: address, where they are, what the map says
  order       a string 446 merged into an earlier one: address, place
  unverified  nothing here supports the map's place (data: exactly `size` bytes); a person has read it. Printed every time
  check only  the map has no place; this is where it leads
  neither     an operand or call names it, and neither has a place
  no place    our tree writes it down and the map has no place; where it leads here, if anywhere, and each use: file and line text
The last four are decisions: the list is exact, and a lost place or an unproven one is an error until a person adds its row.
--list prints these rows as found. --planted changes every entry of the map and prints which changes are not noticed; also with the table's rows made to match.
"""
import bisect, collections, csv, json, os, struct, sys
sys.dont_write_bytecode = True; sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from address_scan import MODULES, scan
from computed_addresses import computed
WINDOW, MARGIN = 20, 12
# pairs the matcher made or could make, and the places that are wrong then: four callers of the throttle limits as those of the
# magneto limits (it did); two equal span tails
MISTAKES = {'CONTROLS': ({0x20678135: 0x2067ab29, 0x20678142: 0x2067ab95, 0x2067814f: 0x2067ac01, 0x2067815c: 0x2067ac6d}, [0x20678169]),
            'HG2D': ({0x2075ef83: 0x2076ebf3, 0x2075efe1: 0x2076eb95}, [0x2075ef83, 0x2075efe1])}
MODRM = {*range(0x80, 0x8e), 0xc0, 0xc1, 0xc6, 0xc7, *range(0xd0, 0xd4), 0xf6, 0xf7, 0xfe, 0xff}      # one-byte opcodes; the odd ones are not byte-wide
# from reviews: two autopilot commands as the new, shorter handlers in front of them, and an instruction of the first; the import stub
# of DirectDrawEnumerateA as what its three callers call in 446
WRONG = {'CONTROLS': {0x20675e12: 0x20677bec, 0x20675e97: 0x20677c85, 0x20675e19: 0x20677bf3}, 'HOST': {0x414c42: 0x4122a0}}
ELSEWHERE = {'G3D': (0x206fc44f, 0x206fc453, 0x206ec3b8)}          # a 446 jump, another destination for it, and the place that needs the right one
NARROW = {'HG2D': (0x207949af, 0x20797f49, 0x20797f4a, 0x20797f4b)}      # the rest of a word and of a dword that our tree uses
COLUMNS = ('kind', 'at418', 'at446', 'a418', 'a446', 'size', 'map', 'uses')
DATA = ('.data', '.rdata')


class PE:
    def __init__(self, path):
        with open(path, 'rb') as f: d = f.read()
        u = lambda o: struct.unpack_from('<I', d, o)[0]
        pe = u(60); n, = struct.unpack_from('<H', d, pe + 6); oh, = struct.unpack_from('<H', d, pe + 20)
        self.base = u(pe + 24 + 28); size = u(pe + 24 + 56); self.m = bytearray(size); self.sec = {}
        for i in range(n):
            s = pe + 24 + oh + 40 * i; vs, va, rs, rp = struct.unpack_from('<4I', d, s + 8)
            self.sec[d[s:s + 8].rstrip(b'\0').decode()] = (self.base + va, self.base + va + max(vs, 1)); k = min(rs, size - va); self.m[va:va + k] = d[rp:rp + k]
        self.end = self.base + size; self.rel = set(); r, z = struct.unpack_from('<II', d, pe + 24 + 96 + 40); o = r
        while o < r + z:
            page, sz = struct.unpack_from('<II', self.m, o)
            if not sz: break
            self.rel |= {self.base + page + (w & 4095) for w in struct.unpack_from(f'<{(sz - 8) // 2}H', self.m, o + 8) if w >> 12 == 3}
            o += sz
        self.blank(); self.stubs = {}; slots = {}; o, = struct.unpack_from('<I', d, pe + 24 + 96 + 8); s = lambda x: self.m[x:self.m.index(0, x)].decode()
        r = lambda x: struct.unpack_from('<I', self.m, x)[0]
        while o and r(o + 12):                                    # imports: DLL and name or number of each slot
            i = 0
            while n := r((r(o) or r(o + 16)) + i): slots[self.base + r(o + 16) + i] = s(r(o + 12)).lower(), n if n >> 31 else s(n + 2); i += 4
            o += 20
        for x, v in self.op.items():                              # jmp [slot]
            if v in slots and self.m[x - self.base - 2:x - self.base] == b'\xff\x25': self.stubs.setdefault(slots[v], []).append(x - 2)

    def blank(self):
        """self.t: .text without its addresses; self.op, self.call, self.far (calls and long jumps): site -> address."""
        t0, t1 = self.sec['.text']; t = bytearray(self.m[t0 - self.base:t1 - self.base]); self.op, self.call, self.far = {}, {}, {}; i = 0
        address = lambda x: x in self.rel if self.rel else x <= t1 - 4 and t0 <= self.w(x) < self.end
        while i <= len(t) - 4:
            va = t0 + i
            if i < len(t) - 4 and (t[i] in (0xe8, 0xe9) or t[i] & 0xf0 == 0x80 and i and t[i - 1] == 0x0f) and not any(map(address, range(va + 1, va + 5))):
                y = (va + 5 + struct.unpack_from('<I', t, i + 1)[0]) & 0xffffffff
                if t0 <= y < t1:
                    self.far[va + 1] = y
                    if t[i] == 0xe8: self.call[va + 1] = y
                    t[i + 1:i + 5] = bytes(4); i += 5; continue
            if address(va): self.op[va] = self.w(va); t[i:i + 4] = bytes(4); i += 4; continue
            i += 1
        self.t = bytes(t); self.starts = set(self.op.values()); self.functions = sorted({t0, *(x for x in [*self.op.values(), *self.call.values()] if t0 <= x < t1)})

    def w(self, va): return struct.unpack_from('<I', self.m, va - self.base)[0]
    def where(self, a): return next((n for n, (x, y) in self.sec.items() if x <= a < y), None)
    def function(self, a): i = bisect.bisect_right(self.functions, a); return (*self.functions[i - 1:i + 1], self.sec['.text'][1])[:2]
    def width(self, s):
        """How many bytes at the plain address in this operand the instruction reads or writes; 0 if its bytes leave a doubt."""
        a, b, c = self.m[s - self.base - 3:s - self.base]; wide = 2 if (b if c & 0xfc == 0xa0 else a) == 0x66 else 4
        if c & 0xfc == 0xa0: return 0 if b in MODRM or b in (0xb6, 0xb7, 0xbe, 0xbf) else wide if c & 1 else 1      # mov al/ax/eax; or [reg+address]
        if c & 0xc7 != 5: return 0
        if a == 0x0f: return {0xb6: 1, 0xbe: 1, 0xb7: 2, 0xbf: 2}.get(b, 0)
        if b in (0xd8, 0xd9, 0xdc, 0xdd): return (8 if b & 4 else 4) if not b & 1 or c < 0x20 else 0
        return 0 if b == 0x8d or not (b in MODRM or b < 0x40 and b & 7 < 4) else wide if b & 1 else 1

    def pointer(self, a): return a in self.rel if self.rel else a % 4 == 0 and self.where(self.w(a)) is not None


def joins(A, B, margin=MARGIN):
    """418 address -> 446 address for each byte of .text that is joined with that many joined bytes on both sides."""
    def once(t):
        c = {}
        for i in range(len(t) - WINDOW + 1):
            k = t[i:i + WINDOW]; c[k] = -1 if k in c else i
        return {k: i for k, i in c.items() if i >= 0 and len(set(k)) > 5}
    b = once(B.t); j = {}
    for k, i in sorted(once(A.t).items(), key=lambda x: x[1]):
        n = b.get(k)
        if n is None or j.get(i) == n and j.get(i + WINDOW - 1) == n + WINDOW - 1: continue
        while i and n and A.t[i - 1] == B.t[n - 1] and i - 1 not in j: i -= 1; n -= 1
        while i < len(A.t) and n < len(B.t) and A.t[i] == B.t[n]: j[i] = n; i += 1; n += 1
    for _ in range(3):                      # again between two joined places, where repeats can be told apart by their order
        ks = sorted(j)
        for x, y in zip([-1] + ks, ks + [len(A.t)]):
            u, w = j.get(x, -1), j.get(y, len(B.t))
            if y - x < WINDOW or not WINDOW < w - u < 1 << 18: continue
            oa, ob = collections.defaultdict(list), collections.defaultdict(list)
            for t, lo, hi, o in ((A.t, x + 1, y, oa), (B.t, u + 1, w, ob)):
                for i in range(lo, hi - WINDOW + 1): o[t[i:i + WINDOW]].append(i)
            for k, l in oa.items():         # the same number of repeats on both sides: pair them in order
                if len(l) == len(ob.get(k, ())) <= 64 and len(set(k)) > 5:
                    for i, h in zip(l, ob[k]):
                        for o in range(WINDOW): j.setdefault(i + o, h + o)
        if len(j) == len(ks): break
    before, after = {}, {}
    for a in sorted(j): before[a] = before[a - 1] + 1 if j.get(a - 1) == j[a] - 1 else 0 if a or j[a] else MARGIN      # .text starts there in both
    for a in sorted(j, reverse=True): after[a] = after[a + 1] + 1 if j.get(a + 1) == j[a] + 1 else 0
    return {a + A.sec['.text'][0]: b + B.sec['.text'][0] for a, b in j.items() if before[a] >= margin <= after[a]}


class Own:
    """What the bytes say. leads: address -> {446 address: [(418 site, 446 site)]}; joined: code bytes; data: byte -> its place."""
    def __init__(self, A, B, margin=MARGIN):                   # without a margin: tools/check_delta_446.py
        self.A, self.B = A, B; self.stubs = {}; self.joined = self.raw = joins(A, B, margin); back = {b: a for a, b in self.joined.items()}
        self.collect(); named = {a: b for a, l in self.leads.items() if A.where(a) == '.text' for b in l}      # also by a pointer in the data
        A.functions, B.functions = {*A.functions, *named}, {*B.functions, *named.values()}      # one file may name a start that the other does not
        A.functions, B.functions = sorted(A.functions | {back[p] for p in B.functions if p in back}), sorted(B.functions | {self.joined[p] for p in A.functions if p in self.joined})
        if margin:                                                # again without what is joined to another function than callers and pointers lead to
            for k, l in A.stubs.items():                          # an import stub is the one of the same import, whatever its callers do
                if len(l) == len(B.stubs.get(k, ())) == 1: self.stubs[l[0]] = B.stubs[k][0]
            self.joined = {**self.joined, **{a + i: b + i for a, b in self.stubs.items() for i in range(6)}}
            self.joined = {a: b for a, b in self.joined.items() if self.pair(a, b) is not False}; self.collect()

    def collect(self):
        A, B = self.A, self.B; self.leads = collections.defaultdict(lambda: collections.defaultdict(list))
        self.size = collections.Counter(); self.sites = []; self.sites_seen = set(); self.data = {}
        for ours, theirs in ((A.op, B.op), (A.call, B.call)):
            for s, v in ours.items():
                t = self.joined.get(s)
                if t in theirs and self.joined.get(s + 3) == t + 3: self.lead(s, t, v, theirs[t])
        for s in DATA:
            if s in A.sec: self.leads[A.sec[s][0]][B.sec[s][0]]
        n = -1
        while n != len(self.sites):
            n = len(self.sites); self.data = self.layout()
            for a, b in [(a, b) for a in self.leads if A.where(a) == '.text' for b in [self.place(a)] if b]: self.table(a, b)
            for a, b in self.data.items():
                if A.pointer(a) and B.pointer(b) and self.data.get(a + 3) == b + 3: self.lead(a, b, A.w(a), B.w(b))
        self.named = {*A.op.values(), *A.call.values(), *self.leads}

    def lead(self, s, t, v, w):
        if (s, t, v, w) in self.sites_seen: return
        self.sites_seen.add((s, t, v, w)); self.sites.append((s, t, v, w)); self.leads[v][w].append((s, t))
        if self.A.where(s) == '.text': self.size[v] = max(self.size[v], self.A.width(s))

    def place(self, a):
        """Where this address is in 446: the one place that all operands and pointers lead to; else, of code, the one its own bytes support;
        else the one that more than half of them lead to. Never what the map or the table says."""
        if a in self.stubs: return self.stubs[a]
        l = self.leads.get(a, {}); most = max(l, key=lambda b: len(l[b]), default=None)
        if len(l) == 1: return most
        if self.A.where(a) == '.text':
            b = self.content(a, set(l))
            if b: return b
        return most if l and 2 * len(l[most]) > sum(map(len, l.values())) else None

    def content(self, a, by=(), above=()):
        """The only place that the bytes of the address support, of these or of all near joined bytes."""
        by = [b for b in by or {self.joined[x] + a - x for x in range(a - 63, a + 64) if x in self.joined} if self.inside(a, b, above)]
        return by[0] if len(by) == 1 else None

    def pair(self, a, b):
        """Whether a's function is b's in the other file; None if nothing leads to its start."""
        p = self.A.function(a)[0]; to = {*self.leads.get(p, ()), *([self.joined[p]] if p in self.joined else [])}
        return self.B.function(b)[0] in to if to else None

    def inside(self, a, b, above=()):
        """b is in the function that corresponds to a's (both start at the same place), and a is joined to it; or unbroken equal bytes join both
        to a proven byte, without leaving the function in either file, and every call and long jump on the way leads to the same place. Where one leads must be
        known by itself: by a joined byte, an operand, or its own surroundings (`above`: what is being asked already, and proves nothing)."""
        A, B = self.A, self.B; d = b - a; (p, q), (u, v) = A.function(a), B.function(b); t0, t1 = A.sec['.text'][0], B.sec['.text'][0]
        lo = hi = a
        while hi < q and hi + d < v and A.t[hi - t0] == B.t[hi + d - t1]: hi += 1
        while lo > p and lo + d > u and A.t[lo - 1 - t0] == B.t[lo - 1 + d - t1]: lo -= 1
        near = lambda x: x + d if lo <= x < hi else self.joined.get(x) or next(iter(self.leads[x])) if x in self.joined or len(self.leads.get(x, ())) == 1 else None if x in above else self.content(x, (), (*above, a))
        if not {None: lo == p and p + d == u}.get(self.pair(a, b), self.pair(a, b)): return False
        return self.joined.get(a) == b or any(self.joined.get(x) == x + d for x in range(lo, hi)) and \
            all(B.far.get(s + d) == near(x) != None for s in range(lo, hi - 3) for x in [A.far.get(s)] if x)

    def table(self, a, b):
        x, y = ([o for o in range(p, p + 4096, 4)] for p in (a, b))
        size = lambda im, l: next((i for i, s in enumerate(l) if s not in im.op or i and s in im.starts or im.where(im.op[s]) != '.text'), 0)
        n = size(self.A, x)
        if n == size(self.B, y):
            for s, t in zip(x[:n], y): self.lead(s, t, self.A.op[s], self.B.op[t])

    def near(self, a, b):
        """For --planted: equal bytes join a to b and both to a proven byte, whatever lies between."""
        A, B = self.A, self.B; s, t = a - A.sec['.text'][0], b - B.sec['.text'][0]
        return any(self.raw.get(a + o) == b + o and A.t[s + min(o, 0):s + max(o, 0) + 1] == B.t[t + min(o, 0):t + max(o, 0) + 1] for o in range(-63, 64) if s >= 63 <= t)

    def layout(self):
        A, B, out = self.A, self.B, {}
        for s in DATA:
            if s not in A.sec: continue
            (lo, hi), (_, hi446) = A.sec[s], B.sec[s]; at = {v: b for v in self.leads if lo <= v < hi for b in [self.place(v)] if b}; at[hi] = hi446; ks = sorted(at)
            if not A.rel:                                         # a guess: a lone operand is none if it moved unlike the places around it that more name
                sure = [v for v in ks if sum(map(len, self.leads.get(v, {}).values())) != 1]
                for p, q in zip(sure, sure[1:]):
                    for v in ks[ks.index(p) + 1:ks.index(q)]:
                        if at[p] - p == at[q] - q != at[v] - v: del at[v]
            ks = sorted(at)[:-1]
            for p, q in zip(ks, ks[1:] + [hi]):
                d = at[p] - p; out.update((a, a + d) for a in range(p, min(q, p + max(self.size[p], 1))))
                if at[q] - q == d and self.equal(p, q, d): out.update((a, a + d) for a in range(p, q))
        return out

    def equal(self, p, q, d):
        A, B, a = self.A, self.B, p
        while a < q:
            if A.pointer(a) and B.pointer(a + d) and a + 4 <= q:
                if A.where(A.w(a)) != B.where(B.w(a + d)): return False
                a += 4; continue
            if (a in A.rel) != (a + d in B.rel) or A.m[a - A.base] != B.m[a + d - B.base]: return False
            a += 1
        return True


def num(x): return int(x, 16)
def uses(found): return ' | '.join(sorted(f'{f}: {text}' for f, _, _, text in found))
def expand(ranges, code): return {a: a + d for p, q, d in ranges for a in range(p, q)}, code


BY_HAND = ('unverified', 'check only', 'neither', 'no place')      # only a person decides that these may be so; --planted does not make them


def found(own, need, data, code):
    """Every difference between the map and the bytes, as rows; what no row can excuse comes as text. All start with the address."""
    A, out = own.A, set(); row = lambda key, *r: out.add((key, tuple(x if isinstance(x, str) else hex(x) if x else '' for x in r) + ('',) * (8 - len(r))))
    place = lambda a: code.get(a) if A.where(a) == '.text' else data.get(a)
    for s, t, v, w in own.sites:
        if place(v) not in (None, w): row(v, 'operand', s, t, v, w, '', place(v))
    for a in {*code, *(v for v in {*own.named, *need} if A.where(v) == '.text')}:
        y, z = code.get(a), own.place(a); w = {*own.leads.get(a, ()), *([own.joined[a]] if a in own.joined else [z] if z else [])}
        if y and own.joined.get(a) not in (None, y): row(a, 'entry', '', '', a, own.joined[a], '', y)
        if y and z and y != z: out.add((a, f'{a:#x} is at {z:#x}, the map says {y:#x}'))
        if y and not z: row(a, 'unverified', '', '', a, y)
        if a not in own.named and a not in need: out.add((a, f'code address {a:#x}: neither the file nor our tree names it'))
        if not y: row(a, 'no place' if a in need else 'check only' if w else 'neither', '', '', a, ','.join(map(hex, sorted(w))), '', '', uses(need.get(a, ())))
    for a in need:
        if A.where(a) != '.text' and a not in data: row(a, 'no place', '', '', a, '', '', '', uses(need[a]))
    last = None
    for a in sorted({*data, *own.data}):
        y, z = data.get(a), own.data.get(a)
        if y == z: continue
        if y and z: out.add((a, f'byte {a:#x} is at {z:#x}, the map says {y:#x}')); continue
        if y and own.place(a) not in (None, y): out.add((a, f'{a:#x} leads elsewhere, the map says {y:#x}'))
        kind = 'unverified' if y else 'check only'; b = y or z
        if last and last[:3] == (kind, a - 1, b - 1): out.discard((last[4], last[5])); p, r = last[4], last[3]
        else: p, r = a, b
        rec = (kind, '', '', hex(p), hex(r), hex(a - p + 1), '', ''); out.add((p, rec)); last = (kind, a, b, r, p, rec)
    return out


def structure(A, B, ranges, gaps):
    """Ranges and gaps tile both sections; ranges stay in theirs, in order, and end where it ends."""
    out = set(); parts = sorted([*ranges, *((p, q, None) for p, q in gaps)])
    for s in DATA:
        if s not in A.sec: continue
        o, hi = A.sec[s]; end = B.sec[s][0]
        for p, q, d in (x for x in parts if A.where(x[0]) == s):
            if p != o or q <= p: out.add((p, f'{s}: {o:#x} to {p:#x} is in no range or gap, or in two'))
            o = q
            if d is None: continue
            if B.where(p + d) != s or q + d > B.sec[s][1] or q == hi and q + d != B.sec[s][1]: out.add((p, f'range {p:#x} does not fit in {s}'))
            if p + d < end: out.add((p, ('order', '', '', hex(p), hex(p + d), '', '', '')))
            else: end = q + d
        if o != hi: out.add((o, f'{s}: nothing is said about {o:#x} to {hi:#x}'))
    return out | {(p, f'range {p:#x} is in no data section') for p, _, _ in parts if A.where(p) not in DATA}


def planted(own, ranges, gaps, code, need, listed, check, relisted, build):
    """Wrong maps. Entries are judged one by one, so one run changes all of them (every second one, to exchange neighbours) and each must be named."""
    missed = 0; data = expand(ranges, code)[0]; tried = collections.Counter(); outside = own.B.end + 0x1000
    def all_of(kind, want, **wrong):
        nonlocal missed
        errors = check(**wrong); got = {a for a, _ in errors}; rows = [(num(r[-5]), num(r[-3])) for _, r in errors if isinstance(r, tuple) and r[-3]]
        no = [a for a in want if a not in got and not any(p <= a < p + n for p, n in rows)]; tried[kind] += len(want); missed += len(no)
        if no: print(f'    NOT NOTICED: {kind}: {len(no)} of {len(want)}:', *map(hex, no[:6]))
    def exchanged(m, first):
        ks = sorted(m)[first:]; pairs = [(x, y) for x, y in zip(ks[::2], ks[1::2]) if m[x] != m[y]]
        return {**m, **{x: m[y] for x, y in pairs}, **{y: m[x] for x, y in pairs}}, [a for p in pairs for a in p]
    for name, m in (('code', code), ('data', data)):
        for d in (1, -1, 4, 8): all_of(f'every {name} place moved', m, **{name: {a: b + d for a, b in m.items()}})
        all_of(f'every {name} place outside', m, **{name: dict.fromkeys(m, outside)})
        for first in (0, 1): w, want = exchanged(m, first); all_of(f'{name} neighbours exchanged', want, **{name: w})
        all_of(f'every {name} place lost', m, **{name: {-1: -1}})
    more = [a + 1 for a in code if a + 1 not in code and a + 1 not in own.leads]
    all_of('a code place added', more, code={**code, **{a: code[a - 1] + 1 for a in more}})
    more = [a for p, q in gaps for a in range(p, q)]; place = {a: a + max(r for r in ranges if r[0] <= a)[2] for a in more}
    all_of('a data place added', more, data={**data, **place})
    more = [a for a in {*more, *(a + 1 for a in code if a + 1 not in code)} if a not in need]
    all_of('our tree uses an address without a place', more, need={**need, **dict.fromkeys(more, ())})
    for i, c in enumerate(COLUMNS):                               # each field of each listed row
        w = {r: r[:i] + (r[i] + ' x' if c in ('kind', 'uses') else hex(num(r[i].split(',')[0]) + 1),) + r[i + 1:] for r in listed if r[i]}
        if w: all_of(f'listed {c} changed', [num(r[3]) for r in w], listed={w.get(r, r) for r in listed})
    all_of('listed row lost', [num(r[3]) for r in listed], listed=set())
    again = [num(r[3]) for r in listed if r[0] == 'no place']
    if again: all_of('an address without a place is used once more', again, need={**need, **{a: [*need[a], ('new.c', 0, '', f'x = {a:#x};')] for a in again}})
    # the same mistake in the map and in the table, as if a person had listed what the check found
    def reviewed(kind, want, **wrong): all_of(kind + ', and its rows', want, **wrong, **relisted(**wrong))
    alike = lambda a: own.A.t[a - own.A.sec['.text'][0]:][:64]
    ks = sorted(code, key=lambda a: (alike(a), a))
    for first in (0, 1):
        pairs = [(x, y) for x, y in zip(ks[first::2], ks[first + 1::2])]
        reviewed('code exchanged with the most similar', [a for p in pairs for a in p], code={**code, **{x: code[y] for x, y in pairs}, **{y: code[x] for x, y in pairs}})
    for name, m in (('code', code), ('data', data)): reviewed(f'every {name} place lost', m, **{name: {-1: -1}})
    reviewed('a data place added', place, data={**data, **place})
    # where equal bytes around it also join it to another place, across a function's start or not
    other = [(a, b) for a in code for b in {own.raw[x] + a - x for x in range(a - 63, a + 64) if x in own.raw} - {code[a]} if own.near(a, b)]
    while other: w = dict(other); other = [x for x in other if w[x[0]] != x[1]]; reviewed('code where equal bytes also lead', w, code={**code, **w})
    if own.name in WRONG: w = WRONG[own.name]; reviewed('a wrong place from a review', w, code={**code, **w}, need={**need, **{a: need.get(a, ()) for a in w}})
    if own.name in ELSEWHERE:
        s, x, a = ELSEWHERE[own.name]; far = own.B.far; own.B.far = {**far, s: x}; reviewed('a jump that leads elsewhere', [a]); own.B.far = far
    if own.name in NARROW: reviewed('a variable without its last bytes', NARROW[own.name], data={a: b for a, b in data.items() if a not in NARROW[own.name]})
    if own.name in MISTAKES: wrong, want = MISTAKES[own.name]; reviewed('a mistake in the pairing, built', want, **build(wrong))
    def one(kind, r=ranges, g=gaps):
        nonlocal missed
        tried[kind] += 1
        if not check(ranges=r, gaps=g): missed += 1; print(f'    NOT NOTICED: {kind}')
    for i, (p, q, d) in enumerate(ranges):
        put = lambda *new: sorted([*ranges[:i], *new, *ranges[i + 1:]])
        for n in (-8, -4, -1, 1, 4, 8):
            one('range moved', put((p, q, d + n))); one('range starts elsewhere', put((p + n, q, d))); one('range ends elsewhere', put((p, q + n, d)))
        one('range lost', put()); one('range turned into a gap', put(), sorted([*gaps, (p, q)]))
    for g in gaps: one('gap lost', ranges, [x for x in gaps if x != g])
    one('no data at all', [], []); one('no gaps at all', ranges, [])
    print(f'    planted: {sum(tried.values())} tried, {missed} not noticed; {dict(tried)}')
    return missed > 0


def main():
    options = [x for x in sys.argv[1:] if x.startswith('--')]; orig418, orig446, maps, *names = [x for x in sys.argv[1:] if not x.startswith('--')]; failed = 0
    with open(os.path.dirname(os.path.abspath(__file__)) + '/address_map_446.tsv') as f: table = list(csv.DictReader(f, delimiter='\t', quoting=csv.QUOTE_NONE))
    def entries(m): return {'ranges': [(num(p), num(q), d) for p, q, d in m['ranges']], 'gaps': [(num(p), num(q)) for p, q, _ in m['gaps']], 'code': {num(a): num(b) for a, b in m['code'].items()}}
    for name in names or MODULES:
        mine = [r for r in table if r['module'] == name]; listed = {tuple(r[c] for c in COLUMNS) for r in mine if r['kind'] != 'pin'}
        A, B = PE(f'{orig418}/{MODULES[name]}'), PE(f'{orig446}/{MODULES[name]}'); own = Own(A, B); own.name = name
        with open(f'{maps}/{name}.json') as f: m = entries(json.load(f))
        ranges, gaps, code = m.values(); need = scan([A.sec[s] for s in ('.text', *DATA) if s in A.sec]); sums, others = computed(name, A.sec['.data'][0]); beside = sorted(a for a in sums if A.where(a) != '.data')
        for a in sums.keys() - beside: need[a] = need.get(a, set()) | sums[a]
        def rows(ranges=ranges, gaps=gaps, code=code, need=need, data=None):
            """{(address, what is wrong or must be listed)}"""
            return found(own, need, data or expand(ranges, code)[0], code) | structure(A, B, ranges, gaps)
        def check(listed=listed, **wrong):
            got = rows(**wrong)
            return {x for x in got if x[1] not in listed} | {(num(r[3]), ('listed, but not so', *r)) for r in listed - {x[1] for x in got}}
        def relisted(**wrong):
            """The table made to match a wrong map. The rows that need a decision stay as a person wrote them."""
            return {'listed': {r for r in listed if r[0] in BY_HAND} | {r for _, r in rows(**wrong) if isinstance(r, tuple) and r[0] not in BY_HAND}}
        def build(wrong):
            import address_map
            return entries(address_map.Map(name, orig418, orig446, wrong).result())
        if '--list' in options:
            for _, r in sorted(x for x in rows() if isinstance(x[1], tuple)): print(name, *r, sep='\t')
            continue
        bad = check() | {(0, f'{r["kind"]} {r["a418"]}: no reason given') for r in mine if not r['why']}; failed |= bool(bad)
        data = {a for a in need if A.where(a) != '.text'}; text = need.keys() - data
        print(f'{name}: {len(bad)} errors; {len(own.sites)} operands and pointers, {len(ranges)} ranges, {len(code)} code addresses agree; our tree uses {len(data)} data addresses, {len(sums) - len(beside)} of them by computing them (outside .data, so where a run or a loop starts: {" ".join(map(hex, beside)) or "none"}; into other objects: {dict(others)}), {sum(a in own.leads for a in data)} of them named by an operand or pointer here, '
              f'and {len(text)} code addresses, {sum(code.get(a) in own.leads.get(a, ()) or a in own.joined for a in text)} seen here; listed: {dict(collections.Counter(r[0] for r in listed))}; '
              f'UNVERIFIED: {" ".join(sorted(r[3] for r in listed if r[0] == "unverified")) or "none"}')
        for _, x in sorted(bad, key=str)[:40]: print('   ', x)
        if '--planted' in options and not bad: failed |= planted(own, ranges, gaps, code, need, listed, check, relisted, build)
    return failed


if __name__ == '__main__': sys.exit(main())
