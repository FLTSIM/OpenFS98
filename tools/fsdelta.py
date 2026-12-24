#!/usr/bin/env python3
"""Pairs the functions of two builds of one FS98 PE32 module. Used by address_map.py.

Instructions come from objdump. Address operands (from .reloc; for an image without
relocations, any dword inside the image) are replaced by '@', internal jumps by '~' plus an
instruction-count distance, so moved code compares equal. match() pairs the functions, compare() lists what differs
between the pairs: code, references and data.
"""
import bisect, collections, difflib, hashlib, os, re, struct, subprocess, tempfile

u32 = lambda b, o: struct.unpack_from('<I', b, o)[0]
u16 = lambda b, o: struct.unpack_from('<H', b, o)[0]
PAD = re.compile(r'^(nop|int3|(lea|mov)\s+(e..),\[?(ds:)?\3(\+eiz\*1)?(\+0x0)?\]?|xchg\s+ax,ax)$')
HEX = re.compile(r'0x[0-9a-f]+')


class Image:
    def __init__(self, path, data=None):
        b = self.b = data or open(path, 'rb').read()
        e = u32(b, 0x3c); n = u16(b, e + 6); opt = e + 24
        self.base = u32(b, opt + 28); self.link = u32(b, e + 8)
        self.entry = self.base + u32(b, opt + 16)
        size = u32(b, opt + 56); self.end = self.base + size
        self.m = bytearray(size); self.sec = {}
        so = opt + u16(b, e + 20)
        for i in range(n):
            o = so + 40 * i
            name = b[o:o + 8].rstrip(b'\0').decode('latin1')
            vs, va, rs, ro = struct.unpack_from('<4I', b, o + 8)
            raw = b[ro:ro + min(rs, vs or rs)]
            self.m[va:va + len(raw)] = raw
            self.sec[name] = (self.base + va, self.base + va + (vs or rs), len(raw))
        self.t0, self.t1, _ = self.sec['.text']
        self.t1 = min(self.t1, self.t0 + self.sec['.text'][2])
        dd = opt + 96
        self.reloc = set()
        rva, sz = u32(b, dd + 40), u32(b, dd + 44)
        p = rva
        while rva and p < rva + sz:
            page, bs = u32(self.m, p), u32(self.m, p + 4)
            if bs < 8: break
            for q in range(p + 8, p + bs, 2):
                w = u16(self.m, q)
                if w >> 12 == 3: self.reloc.add(self.base + page + (w & 4095))
            p += bs
        self.imports = {}
        d = u32(b, dd + 8)
        while d and u32(self.m, d + 12):
            dll = self.cs(u32(self.m, d + 12)); ilt = u32(self.m, d) or u32(self.m, d + 16); iat = u32(self.m, d + 16)
            i = 0
            while (v := u32(self.m, ilt + 4 * i)):
                self.imports[self.base + iat + 4 * i] = dll.lower() + ':' + (f'#{v & 0xffff}' if v >> 31 else self.cs(v + 2))
                i += 1
            d += 20
        self.exports = []
        ex = u32(b, dd)
        if ex:
            self.exports = [self.base + u32(self.m, u32(self.m, ex + 28) + 4 * i) for i in range(u32(self.m, ex + 20))]
        self.disasm()

    def cs(self, rva):
        return self.m[rva:self.m.index(0, rva)].decode('latin1')

    def d(self, va):
        return u32(self.m, va - self.base) if self.base <= va <= self.end - 4 else 0

    def isref(self, va):
        if self.reloc: return va in self.reloc
        return self.base + 0x1000 <= self.d(va) < self.end

    def intext(self, v): return self.t0 <= v < self.t1

    def disasm(self):
        text = bytearray(self.m[self.t0 - self.base:self.t1 - self.base])
        self.regions = []
        self.tables = {}  # va -> list of targets, or bytes
        while True:
            ins = self.sweep(text)
            new = {}
            starts = {i[0] for i in ins}
            for va, ln, t in ins:
                m = re.search(r'(jmp|call)\s+DWORD PTR (?:ds:)?\[(?:e..\+)?e..\*4\+(0x[0-9a-f]+)\]', t)
                if m and self.intext(x := int(m[2], 16)) and x not in self.tables:
                    out = []; q = x
                    while self.intext(q) and self.isref(q) and self.intext(self.d(q)) and (q == x or q not in self.tables):
                        out.append(self.d(q)); q += 4
                    if out: new[x] = out
            for k, (va, ln, t) in enumerate(ins):
                m = re.search(r'(?:mov|movzx)\s+\w+,BYTE PTR (?:ds:)?\[e..\+(0x[0-9a-f]+)\]', t)
                if m and self.intext(x := int(m[1], 16)) and x not in self.tables:
                    q = x; lim = next((int(c[1], 16) + 1 for j in range(k - 1, max(k - 12, 0), -1)
                                       if (c := re.match(r'cmp \w+,(0x[0-9a-f]+)$', ins[j][2]))), 256)
                    while q < self.t1 and q - x < lim and self.m[q - self.base] not in (0x90, 0xcc) and q not in self.tables: q += 1
                    new[x] = bytes(self.m[x - self.base:q - self.base])
            if not new:
                new = self.records(ins)
                if not new: break
            self.tables.update(new)
            for x, v in new.items():
                n = len(v) if isinstance(v, bytes) else 4 * len(v)
                text[x - self.t0:x - self.t0 + n] = b'\x90' * n
        self.ins = ins
        self.addr = [i[0] for i in ins]
        # relocations no instruction operand covers: a measure of how well the sweep is in step
        used = set()
        tab = [(x, x + 4 * len(v)) for x, v in self.tables.items() if not isinstance(v, bytes)]
        self.ops = []
        for va, ln, t in ins:
            r = [q for q in range(va + 1, va + ln - 3) if self.isref(q)] if ln > 4 else []
            if not self.reloc and r:  # overlapping guesses: keep those objdump prints
                r = [q for q in r if hex(self.d(q)) in t]
            used.update(r); self.ops.append(r)
        self.stray = [r for r in self.reloc if self.intext(r) and r not in used and not any(a <= r < b for a, b in tab + self.regions)]
        self.functions()

    def records(self, ins):
        """Data the code sweep ran into: relocations no operand covers, repeating at one stride."""
        used = {q for va, ln, t in ins for q in range(va + 1, va + ln - 3) if q in self.reloc}
        size = lambda v: len(v) if isinstance(v, bytes) else 4 * len(v)
        new = {}; taken = set()
        for a, v in self.tables.items(): taken.update(range(a, a + size(v)))
        done = lambda q: q in taken
        # pointer tables first: the code after one is out of step until it is blanked
        for r, ps in [(r, (4,)) for r in sorted(self.reloc)] + [(r, (8, 12, 16, 20, 24, 32)) for r in sorted(self.reloc)]:
            if ps[0] == 8 and new and not self.regions_only(new): break
            if not self.intext(r) or r in used or done(r): continue
            for p in ps:
                a = b = r
                while a - p in self.reloc and self.intext(a - p) and not done(a - p): a -= p
                while b + p in self.reloc and self.intext(b + p) and not done(b + p): b += p
                if (b - a) // p >= (2 if p == 4 else 3): break
            else: continue
            if p == 4:
                new[a] = [self.d(q) for q in range(a, b + 4, 4)]; taken.update(range(a, b + 4)); continue
            for c in [q for q in range(a, a + p) if q in self.reloc]:  # the other pointer columns
                while c + p in self.reloc and self.intext(c + p) and not done(c + p): c += p
                b = max(b, c)
            phase = {(q - a) % p for q in range(a, a + p) if q in self.reloc}
            while (c := next((q for q in range(b + 4, b + 2 * p) if q in self.reloc and (q - a) % p in phase), None)): b = c
            addr = [i[0] for i in ins]; i = bisect.bisect_right(addr, a) - 1
            while i > 0 and not re.match(r'ret|jmp|nop|int3', ins[i - 1][2]): i -= 1
            a = min(a, addr[i])
            self.regions.append((a, b + 4))
            new[a] = bytes(self.m[a - self.base:b + 4 - self.base]); taken.update(range(a, b + 4))
        return new

    def regions_only(self, new): return all(isinstance(v, bytes) for v in new.values())

    def incode(self, v): return self.intext(v) and not any(a <= v < b for a, b in self.regions)

    def sweep(self, text):
        with tempfile.NamedTemporaryFile(dir=os.environ.get('TMPDIR')) as f:
            f.write(text); f.flush()
            out = subprocess.run(['objdump', '-D', '-z', '-b', 'binary', '-m', 'i386', '-M', 'intel', '--no-show-raw-insn',
                                  f'--adjust-vma={self.t0:#x}', f.name], capture_output=True, text=True, check=True).stdout
        r = []
        for l in out.splitlines():
            m = re.match(r'\s*([0-9a-f]+):\t(.*)', l)
            if m: r.append([int(m[1], 16), 0, re.sub(r'\s+', ' ', m[2].split('#')[0]).strip()])
        for a, b in zip(r, r[1:] + [[self.t1]]): a[1] = b[0] - a[0]
        return [tuple(x) for x in r]

    def functions(self):
        at = {v: i for i, v in enumerate(self.addr)}
        st = {self.t0, self.entry} | {e for e in self.exports}
        targets = {x for v in self.tables.values() if not isinstance(v, bytes) for x in v}
        ends = re.compile(r'^(ret|jmp|int3|iret)')
        def after_end(v):
            i = at.get(v)
            if i is None: return False
            i -= 1
            while i > 0 and PAD.match(self.ins[i][2]): i -= 1
            return i <= 0 or bool(ends.match(self.ins[i][2]))
        for i, (va, ln, t) in enumerate(self.ins):
            m = re.match(r'call (0x[0-9a-f]+)$', t)
            if m and (x := int(m[1], 16)) in at: st.add(x)
            for q in self.ops[i]:
                x = self.d(q)
                if x in at and x not in targets and after_end(x) and x not in self.tables: st.add(x)
            if va % 16 == 0 and i and PAD.match(self.ins[i - 1][2]) and after_end(va) and not PAD.match(t): st.add(va)
        for name, (a, b, raw) in self.sec.items():
            if name in ('.text', '.reloc', '.rsrc', '.idata'): continue
            for q in range(a, a + raw - 3, 4 if not self.reloc else 1):
                if self.isref(q) and (x := self.d(q)) in at and x not in targets and after_end(x): st.add(x)
        for a, b in self.regions:
            st.update(x for q in range(a, b - 3) if q in self.reloc and self.incode(x := self.d(q)) and x in at)
        st = sorted(x for x in st if x in at)
        self.starts = st; self.f = {}
        for a, b in zip(st, st[1:] + [self.t1]):
            i, j = at[a], bisect.bisect_left(self.addr, b)
            f = Func(self, a, b, i, j)
            self.f[a] = f

    def func_of(self, va):
        i = bisect.bisect_right(self.starts, va) - 1
        return self.starts[i] if i >= 0 else None


class Func:
    def __init__(self, im, a, b, i, j):
        self.va = a; self.end = b
        rows = [(k, im.ins[k]) for k in range(i, j)]
        rows = [(k, x) for k, x in rows if not PAD.match(x[2])]
        idx = {x[0]: n for n, (k, x) in enumerate(rows)}
        self.tok, self.jmp, self.refs, self.text, self.vas = [], [], [], [], []
        for n, (k, (va, ln, t)) in enumerate(rows):
            tok = t; refs = []; jmp = None
            m = re.match(r'((?:j\w+|call|loop\w*)) (0x[0-9a-f]+)$', t)
            if m:
                x = int(m[2], 16)
                if a <= x < b and m[1] != 'call' or (x in idx and m[1] != 'call'):
                    tok = m[1] + ' ~'
                    jmp = idx[x] - n if x in idx else x - a
                else:
                    tok = m[1] + ' @'; refs = [x]
            for q in im.ops[k]:
                v = im.d(q)
                if v in im.imports: tok = tok.replace(hex(v), '<' + im.imports[v] + '>'); continue
                r = tok.replace(hex(v), '@', 1)
                if r == tok: r = HEX.sub('@', tok, 1)
                tok = r; refs.append(v)
            self.tok.append(tok); self.jmp.append(jmp); self.refs.append(refs); self.text.append(t); self.vas.append(va)
        self.tabs = []
        for v in (v for r in self.refs for v in r):
            if v in im.tables and v not in [r[0] for r in im.regions]:
                x = im.tables[v]
                self.tabs.append(x.hex() if isinstance(x, bytes) else [idx.get(y, 'ext') for y in x])
        self.h = hashlib.sha1(repr((self.tok, self.jmp, self.tabs)).encode()).hexdigest()
        self.n = len(self.tok)


def ratio(x, y, floor=0.0):
    s = difflib.SequenceMatcher(None, x.tok, y.tok, autojunk=False)
    if s.real_quick_ratio() < floor or s.quick_ratio() < floor: return 0.0
    return s.ratio()


def match(A, B):
    fa, fb = A.f, B.f; m = {}; how = {}
    def put(a, b, h):
        m[a] = b; rev[b] = a; how[a] = h
    rev = {}
    ga, gb = collections.defaultdict(list), collections.defaultdict(list)
    for v in A.starts: ga[fa[v].h].append(v)
    for v in B.starts: gb[fb[v].h].append(v)
    for h, l in ga.items():
        if len(l) == 1 == len(gb.get(h, [])): put(l[0], gb[h][0], 'exact')
    changed = True
    while changed:
        changed = False
        # references from matched pairs vote for unmatched functions
        votes = collections.defaultdict(collections.Counter)
        for a, b in list(m.items()):
            for ra, rb in pairs(fa[a], fb[b]):
                for x, y in zip(ra, rb):
                    if x in fa and y in fb and x not in m and y not in rev: votes[x][y] += 1
        for q, w in datavotes(A, B, m):
            if q in fa and w in fb and q not in m and w not in rev: votes[q][w] += 1
        for x, c in sorted(votes.items(), key=lambda kv: -max(kv[1].values())):
            y = c.most_common(1)[0][0]
            if x in m or y in rev or (len(c) > 1 and c.most_common(2)[1][1] == c[y]): continue
            put(x, y, 'exact' if fa[x].h == fb[y].h else 'ref'); changed = True
        if changed: continue
        # identical bodies, in order, between the same neighbours
        for h, l in ga.items():
            la = [v for v in l if v not in m]; lb = [v for v in gb.get(h, []) if v not in rev]
            if la and len(la) == len(lb):
                for x, y in zip(la, lb): put(x, y, 'exact')
                changed = True
        if changed: continue
        # best similarity inside the gap between matched neighbours, then anywhere
        ua = [v for v in A.starts if v not in m]; ub = [v for v in B.starts if v not in rev]
        ia, ib = {v: i for i, v in enumerate(A.starts)}, {v: i for i, v in enumerate(B.starts)}
        for gap, floor in ((True, .5), (False, .7)):
            cand = []
            for x in ua:
                if gap:
                    i = ia[x] - 1
                    while i >= 0 and A.starts[i] not in m: i -= 1
                    lo = ib[m[A.starts[i]]] if i >= 0 else -1
                    i = ia[x] + 1
                    while i < len(A.starts) and A.starts[i] not in m: i += 1
                    hi = ib[m[A.starts[i]]] if i < len(A.starts) else len(B.starts)
                    ys = [y for y in ub if lo < ib[y] < hi]
                else: ys = [y for y in ub if min(fa[x].n, fb[y].n) >= 8]
                for y in ys:
                    r = ratio(fa[x], fb[y], floor)
                    if r >= floor: cand.append((r, x, y))
            for r, x, y in sorted(cand, reverse=True):
                if x not in m and y not in rev: put(x, y, 'similar'); changed = True
            if changed: break
    return m, rev, how


def pairs(f, g):
    if f.tok == g.tok:
        yield from zip(f.refs, g.refs); return
    for tag, i1, i2, j1, j2 in difflib.SequenceMatcher(None, f.tok, g.tok, autojunk=False).get_opcodes():
        if tag == 'equal': yield from zip(f.refs[i1:i2], g.refs[j1:j2])


def datavotes(A, B, m):
    """pointer pairs inside data objects both sides reach through the same reference"""
    dm = datamap(A, B, m)[0]
    ka = sorted(dm); kb = sorted(set(dm.values()))
    for i, a in enumerate(ka):
        b = dm[a]
        j = bisect.bisect_right(kb, b)
        n = min((ka[i + 1] if i + 1 < len(ka) else a + 4096) - a, (kb[j] if j < len(kb) else b + 4096) - b, 65536)
        for o in range(0, n - 3, 4):
            if A.isref(a + o) and B.isref(b + o): yield A.d(a + o), B.d(b + o)
            elif A.isref(a + o) != B.isref(b + o): break


def datamap(A, B, m):
    votes = collections.defaultdict(collections.Counter); who = collections.defaultdict(list)
    for a, b in m.items():
        for ra, rb in pairs(A.f[a], B.f[b]):
            if len(ra) != len(rb): continue
            for x, y in zip(ra, rb):
                if A.incode(x) and B.incode(y): continue
                votes[x][y] += 1; who[x, y].append(a)
    return {x: c.most_common(1)[0][0] for x, c in votes.items()}, votes, who


def compare(A, B):
    m, rev, how = match(A, B)
    dm, votes, who = datamap(A, B, m)
    refdiff = collections.defaultdict(list)
    for x, c in votes.items():
        for y in c:
            if y == dm[x]: continue
            same = A.sec.get('.rdata', (0, 0))[0] <= x < A.sec.get('.rdata', (0, 0))[1] and \
                A.m[x - A.base:x - A.base + 8] == B.m[y - B.base:y - B.base + 8]
            if not same:
                for f in who[x, y]: refdiff[f].append(f'data {x:#x}: {y:#x}, usually {dm[x]:#x}')
    changed = []
    for a, b in sorted(m.items()):
        f, g = A.f[a], B.f[b]
        for ra, rb in pairs(f, g):
            for x, y in zip(ra, rb):
                if x in A.f and y in B.f and m.get(x) != y:
                    if not (m.get(x) and A.f[x].h == B.f[y].h and B.f[m[x]].h == B.f[y].h):
                        refdiff[a].append(f'code {x:#x}: {y:#x}, usually {m.get(x, 0):#x}')
                elif A.incode(x) != B.incode(y): refdiff[a].append(f'{x:#x} against {y:#x}')
        if f.h != g.h or a in refdiff:
            sm = difflib.SequenceMatcher(None, f.tok, g.tok, autojunk=False)
            ops = [o for o in sm.get_opcodes() if o[0] != 'equal']
            changed.append({'a': a, 'b': b, 'how': how[a], 'n': f.n, 'm': g.n, 'ratio': round(sm.ratio(), 3),
                            'del': sum(o[2] - o[1] for o in ops), 'ins': sum(o[4] - o[3] for o in ops),
                            'code': f.h != g.h, 'refs': sorted(set(refdiff.get(a, [])))})
    # data contents: each mapped object up to the next mapped one
    data = []
    ka = sorted(dm); kb = sorted(set(dm.values()))
    refs = collections.defaultdict(set)
    for a in m:
        for r in A.f[a].refs:
            for x in r: refs[x].add(a)
    for i, a in enumerate(ka):
        b = dm[a]
        if not A.base <= a < A.end or not B.base <= b < B.end: continue
        j = bisect.bisect_right(kb, b)
        na = (ka[i + 1] if i + 1 < len(ka) else A.end) - a; nb = (kb[j] if j < len(kb) else B.end) - b
        sa = next((s for s in A.sec.values() if s[0] <= a < s[1]), None); sb = next((s for s in B.sec.values() if s[0] <= b < s[1]), None)
        if not sa or not sb: continue
        na, nb = min(na, sa[1] - a), min(nb, sb[1] - b)
        ra = next((q for p, q in A.regions if p <= a < q), a + na); rb = next((q for p, q in B.regions if p <= b < q), b + nb)
        na, nb = min(na, ra - a), min(nb, rb - b)
        n = min(na, nb); o = 0; bad = []
        while o < n:
            if o + 4 <= n and A.isref(a + o) and B.isref(b + o):
                x, y = A.d(a + o), B.d(b + o)
                if x in A.f and y in B.f: ok = m.get(x) == y or A.f[x].h == B.f[y].h
                elif x in dm: ok = dm[x] == y or A.m[x - A.base:x - A.base + 16] == B.m[y - B.base:y - B.base + 16]
                elif A.incode(x) or B.incode(y): ok = A.incode(x) == B.incode(y)
                else: ok = A.m[x - A.base:A.m.index(0, x - A.base)] == B.m[y - B.base:B.m.index(0, y - B.base)]
                if not ok: bad.append(o)
                o += 4
            else:
                if A.m[a + o - A.base] != B.m[b + o - B.base]: bad.append(o)
                o += 1
        if bad: data.append({'a': a, 'b': b, 'size': [na, nb], 'at': bad[:12], 'nbad': len(bad), 'refs': sorted(refs[a]),
                             'old': A.m[a - A.base:a - A.base + 48].hex(), 'new': B.m[b - B.base:b - B.base + 48].hex()})
    removed = [v for v in A.starts if v not in m and A.f[v].n]
    added = [v for v in B.starts if v not in rev and B.f[v].n]
    return {'match': m, 'changed': changed, 'removed': removed, 'added': added, 'data': data, 'votes': dm}
