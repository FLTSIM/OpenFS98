#!/usr/bin/env python3
"""Checks tools/delta_446.tsv, the reviewed table of what the 446 patch changed (Story 3.1b), against both binaries.

  python3 -IB tools/check_delta_446.py P31 P32 [--answer | --mutate | --docs]

P31 holds the matcher (tools/fsdelta.py, pat/, delta-*.md), P32 the second check (tools/, log/datadiff.txt); neither is in the
tree. The 418 binaries are this checkout's orig/. Nothing else is read.
answer() works out from those tools which rows there must be: kind, both addresses, `right` and size. The table must have exactly
these, once each. Where a person decided otherwise, REVIEWED says so. What a row says in words is not checked.
An artefact row gives the pair a tool reported in a418/a446 and the right 446 address in `right` (the same one if only the
reported difference is false, none if there is none).
--docs writes the table's rows into docs/modules/*.md, between the two marks; --answer prints the rows there must be; --mutate
changes the kind, each address and the size of every row in turn, drops it and doubles it, and prints what is not noticed.
"""
import ast, bisect, collections, csv, os, re, sys
sys.dont_write_bytecode = True
P31, P32 = sys.argv[1:3]
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
O, P = ROOT + '/orig/', P31 + '/pat/'
sys.path[:0] = path = [P32 + '/tools', P31 + '/tools']
from fsdelta import Image, compare                                # first: addrmap and shifts put a fixed path in front of ours
from addrmap import Map, PINS
from shifts import F
sys.path[:0] = path
from check_layout import EXC, PE, evidence
TSV = ROOT + '/tools/delta_446.tsv'
SPEC = ROOT + '/docs/implementation/spec-3-1b-446-install-and-delta-inventory.md'
KINDS = ('code', 'reference', 'data', 'added', 'removed', 'artefact')
SAID = {'same code', 'seen by the second check', 'read', 'not read'}
GAUGES = {'BEN_001': 'BKADFSLV', 'BEN_002': 'BKRADAP', 'BEN_003': 'BKRADDME', 'CES_001': 'CRGCNTRL'}
REVIEWED = {('CONTROLS', 0x20678169): 'unrelated',               # throttle_set; the matcher pairs it with the new magneto setter
            ('MULTIP', 0x20852cf0): 'data'}                       # a G3D program between two functions
hx = lambda s: int(s, 16) if s else None


def spans(A, B, match, starts, shift, gone):
    """Initialised bytes that differ once every address is moved; shift(a) is the distance a moved, match follows code pointers.
    Returns those spans, 446 bytes without a source, and the code pointers whose target has no pair in match."""
    out = []; new = []; lost = []; end = lambda s: s[0] + s[2]
    for n in ('.data', '.rdata'):
        if n not in A.sec: continue
        bad = []; a = A.sec[n][0]; seen = set()
        while a < end(A.sec[n]):
            if any(x <= a < y for x, y in gone): a += 1; continue
            b = a + shift(a); ref = A.isref(a) and B.isref(b)
            if ref:
                x, y = A.d(a), B.d(b)
                if not A.intext(x) and A.sec['.text'][1] <= x and y != x + shift(x): bad.append(a)
                elif A.intext(x) and x not in match: lost.append((a, b))
                elif A.intext(x) and match[x] != y: bad.append(a)
                w = 4
            else:
                w = 1
                if not B.sec[n][0] <= b < B.sec[n][1] or A.m[a - A.base] != B.m[b - B.base]: bad.append(a)
            seen.update(range(b, b + w)); a += w
        for a in bad:                                             # a new object ends a span
            if out and 0 < a - out[-1][1] <= 8 and not any(out[-1][1] < s <= a for s in starts): out[-1][1] = a
            else: out.append([a, a])
        for b in range(B.sec[n][0], end(B.sec[n])):
            if b in seen or not B.m[b - B.base]: continue
            if new and 0 < b - new[-1][1] <= 8: new[-1][1] = b
            else: new.append([b, b])
    return out, new, lost


def answer(name):
    """The rows there must be for one module: {(kind, 418, 446, right): size or None}."""
    g = name in GAUGES; fa, fb = (f'Gauges/{GAUGES[name]}.GAU', f'{name}.GAU') if g else F[name]
    A, B = Image(O + fa), Image(P + fb); L, N = PE(O + fa), PE(P + fb); operands, calls, near = evidence(L, N); r = compare(A, B); out = {}
    match = {int(k): v for k, v in r['match'].items()}; exc = [(e['is'][0], *map(hx, e['is'][1:]), e['why']) for e in EXC.get(name, [])]
    false = {x[1:3] for x in exc}; pins = {hx(k): hx(v['to']) for k, v in PINS.get(name, {}).items()}; M = None if g else Map(name, A, B)
    imports = lambda I, a: [t for t in I.f[a].tok if '<' in t] if a in I.f else []
    joined = {a: b for a, b in near if (a, b) not in false and imports(A, a) == imports(B, b)}; source = {b: a for a, b in joined.items()}
    leads = collections.defaultdict(set)                          # 418 code address -> where the same operand leads in 446
    for s, t, v, w in operands + calls:
        if (s, t) not in false and A.intext(v) and imports(A, v) == imports(B, w): leads[v].add(w)
    table = lambda I, a: I.isref(a) or any(p <= a < q for p, q in I.regions)      # no instruction starts with a relocated word
    def pair(a):
        l = leads.get(a, ()); return pins.get(a) or joined.get(a) or (min(l) if len(l) == 1 else match.get(a))
    def home(s, v, w):
        """418 has v at the operand site s: the 446 site of the same operand, now w, if its function still has as many."""
        at = lambda I, X, f, x: sorted(k for k, z in [*X.op.items(), *X.call.items()] if z == x and I.func_of(k) == f)
        f = A.func_of(s); old, new = at(A, L, f, v), at(B, N, match.get(f), w)
        return new[old.index(s)] if s in old and len(new) >= len(old) else None
    def same(x, y):
        z = pair(x) if A.intext(x) else x if g else M.at(x)[0] if A.base <= x < A.end else None
        return z in (None, y) or x in A.f and y in B.f and A.f[x].h == B.f[y].h

    # functions
    for t, x, y, *z, why in exc:
        if t == 'operand' and A.intext(z[0]) and not why.startswith('not an') and not home(x, z[0], z[2]): leads[z[0]].add(z[1])
    replaced = [x for x, l in leads.items() if x in A.addr and x in joined and any(B.func_of(joined[x]) != B.func_of(w) for w in l)]      # still there, but 446 uses other code somewhere
    seen = set()
    for a, f in A.f.items():
        b = pair(a); how = REVIEWED.get((name, a)); seen.add(b)
        if not f.n: continue
        if how == 'data': out['data', a, b, None] = None; continue
        if how == 'unrelated': out['artefact', a, b, None] = None; seen.discard(b); b = None
        elif b and match.get(a, b) != b: out['artefact', a, match[a], b] = None
        if table(A, a): continue
        if not b: out['removed', a, None, None] = None
        elif b in B.f and f.h != B.f[b].h:
            out[('artefact', a, b, b) if joined.get(a) == b and any(a < x < f.end for x in replaced) else ('code', a, b, None)] = None
        elif b in B.f and not all(same(x, y) for p, q in zip(f.refs, B.f[b].refs) for x, y in zip(p, q)): out['reference', a, b, None] = None
    for x in replaced:
        if not any(k[1] == x for k in out): out['reference', x, joined[x], None] = None
    for b, f in B.f.items():
        if f.n and b not in seen and not table(B, b) and (b not in source or REVIEWED.get((name, source[b])) == 'unrelated'): out['added', None, b, None] = None

    # what the tools report and is no change of its own
    row = lambda a: any(k[1] == a for k in out)
    for d in r['data']:
        if A.intext(d['a']): out['data', d['a'], d['b'], None] = None
    for c in r['changed']:
        if not row(c['a']): out['artefact', c['a'], c['b'], c['b']] = None
    for t, x, y, *z, why in exc:
        if t == 'code' and not row(x): out['artefact', x, y, z[0]] = None
        if t == 'operand':
            to = y if why.startswith('not an operand') else home(x, z[0], z[2]); out['artefact' if to else 'reference', x, y, to] = None
    for l in open(SPEC).read().split('## What must be reconciled')[1].split('## Code Map')[0].split('\n'):
        c = l.split('|')
        if len(c) > 4 and (c[1].strip() == name or g and GAUGES[name] in l):
            for x in map(hx, re.findall(r'0x[0-9a-f]{6,8}\b', c[2])):
                if A.intext(x) and not any(x in k for k in out): out['artefact', x, joined.get(x), joined.get(x)] = None

    # data
    starts = []; gone = []; last = prev = None; ranges = [] if g else M.ranges; ks = [x[0] for x in ranges]
    shift = lambda a: 0 if g else ranges[max(bisect.bisect_right(ks, a) - 1, 0)][2]
    for p, q, d in ranges:
        if last is not None and M.sec(A, p) == M.sec(A, prev):
            if d != last: starts.append(p); out['data', p, p + d, None] = None      # moves by another distance than what is in front
            if prev <= p - (last - d) < p:                         # the bytes in front have no place in 446
                k = last - d; gone.append((p - k, p))
                if any(A.m[p - k - A.base:p - A.base]): out['data', p - k, None, None] = k
        last, prev = d, p
    diff, new, lost = spans(A, B, match, set(starts), shift, gone)
    for p, q in diff:
        if p not in starts: out['data', p, p + shift(p), None] = q - p + 1
    for p, q in new: out['data', None, p, None] = q - p + 1
    for p, q in lost: out['artefact', p, q, q] = None
    for l in open(P32 + '/log/datadiff.txt'):                      # its spans, and the pointers it could not settle
        m = re.match(name + r' (\.\w+): .* places (\[.*?\]); .* source \d+ (\[.*\])$', l)
        for p, q in [(hx(x), hx(y)) for x, y in ast.literal_eval(m[2])] + [(x[0], x[0]) for x in ast.literal_eval(m[3])] if m else []:
            p += A.sec[m[1]][0]; q += A.sec[m[1]][0]; to = M.at(p)[0]
            if not any(k[1] and not A.intext(k[1]) and k[1] <= q and p < k[1] + max(v or 1, 4) for k, v in out.items()): out['artefact' if to else 'data', p, to, to] = None
    for a, b in pins.items():
        if not row(a): out['artefact', a, b, b] = None
    return out


def check(rows, want):
    """rows and want are of one module."""
    bad = []; got = collections.Counter()
    for r in rows:
        k = (r['kind'], hx(r['a418']), hx(r['a446']), hx(r['right'])); got[k] += 1; at = ' '.join([r['module'], show(k)])
        if got[k] > 1: bad.append(f'{at}: twice')
        if k not in want: bad.append(f'{at}: no tool gives this row')
        elif hx(r['size']) != want[k]: bad.append(f"{at}: size {r['size'] or '-'}, not {want[k] or 0:#x}")
        if r['evidence'] not in SAID: bad.append(f'{at}: unknown evidence')
        if r['evidence'] != 'not read' and not (r['name'] and r['story']): bad.append(f'{at}: empty name or story')
        if r['kind'] == 'removed' and not r['callers'] or r['kind'] == 'data' and not r['owner']: bad.append(f'{at}: no callers or owner')
    return bad + [f'{show(k)}: no row' for k in want if k not in got]


def show(k): return ' '.join([k[0], *(hex(x) if x else '-' for x in k[1:])])


def docs():
    """One table for each module, without the artefacts, the export-table rows and the new CONTROLS commands (counted instead)."""
    rows = list(csv.DictReader(open(TSV), delimiter='\t', quoting=csv.QUOTE_NONE)); name = lambda m: 'gauges' if m in GAUGES else m.lower()
    for d in sorted({name(r['module']) for r in rows}):
        p = os.path.join(os.path.dirname(TSV), '..', 'docs', 'modules', d + '.md'); t = open(p).read(); a, b = '<!-- delta-446 begin: tools/check_delta_446.py --docs -->\n', '<!-- delta-446 end -->'
        out = ['| Kind | 418 | 446 | Name | What 446 does | Readme |', '| --- | --- | --- | --- | --- | --- |']; left = collections.Counter()
        for r in (r for r in rows if name(r['module']) == d):
            what = 'artefacts of the matching tools' if r['kind'] == 'artefact' else 'new commands' if r['name'].endswith(')') and r['kind'] == 'added' and d == 'controls' else 'rows of the export and import tables' if r['story'] == 'none' else ''
            if what: left[what] += 1; continue
            size = f" ({r['size']} bytes)" if r['size'] else ''
            out.append('| ' + ' | '.join([r['kind'], *(f'`{x}`' if x else '-' for x in (r['a418'], r['a446'])), (f"{GAUGES[r['module']]}: " if r['module'] in GAUGES else '') + r['name'] + size, r['change'], r['readme']]).replace('<', '&lt;') + ' |')
        out += ['', 'Only in `tools/delta_446.tsv`: ' + ', '.join(f'{n} {w}' for w, n in left.items()) + '.'] if left else []
        i, j = t.index(a) + len(a), t.index(b); open(p, 'w').write(t[:i] + '\n'.join(out) + '\n' + t[j:])


def main():
    if '--docs' in sys.argv: return docs()
    want = {m: answer(m) for m in [*F, *GAUGES]}
    if '--answer' in sys.argv:
        for m in want: print(*(f'{m} {show(k)} {v or ""}' for k, v in want[m].items()), sep='\n')
        return 0
    rows = collections.defaultdict(list, {m: [] for m in want}); bad = []
    for r in csv.DictReader(open(TSV), delimiter='\t', quoting=csv.QUOTE_NONE): rows[r['module']].append(r)
    for m in rows: bad += check(rows[m], want.get(m, {}))
    print(*bad, f"{sum(map(len, rows.values()))} rows, {sum(map(len, want.values()))} wanted, {len(bad)} errors; {dict(collections.Counter(r['kind'] for l in rows.values() for r in l))}", sep='\n')
    if '--mutate' in sys.argv and not bad:
        tried = collections.Counter()
        for m, l in rows.items():
            I = Image(O + (f'Gauges/{GAUGES[m]}.GAU' if m in GAUGES else F[m][0])), Image(P + (f'{m}.GAU' if m in GAUGES else F[m][1]))
            for i, r in enumerate(l):
                new = [('kind', {'kind': k}) for k in KINDS if k != r['kind']] + [('size', {'size': '0x1' if r['size'] != '0x1' else ''})]
                for c, J in (('a418', I[0]), ('a446', I[1]), ('right', I[1])):
                    s = J.starts if not r[c] or J.intext(hx(r[c])) else range(J.sec['.data'][0], J.sec['.data'][1], 4); x = bisect.bisect_right(s, hx(r[c]) or 0)
                    new += [(c + ' of a neighbour', {c: hex(s[x % len(s)])}), (c + ' out of range', {c: hex(J.end + 0x1000)})] + [(c + ' removed', {c: ''})] * bool(r[c])
                    if not r[c] and r['a418'] and c != 'a418': new.append((c + ' as if unmoved', {c: hex(hx(r['a418']) - I[0].base + I[1].base)}))
                for what, d in new + [('dropped', None), ('doubled', {})]:
                    n = l[:i] + ([] if d is None else [r | d]) + l[i + 1:] + ([r] if d == {} else []); tried[what] += 1
                    if not check(n, want[m]): bad.append(what); print('NOT NOTICED:', what, m, r['kind'], r['a418'], r['a446'], d)
        print(f'{sum(tried.values())} mutations, {len(bad)} not noticed;', dict(tried))
    return bool(bad)


if __name__ == '__main__': sys.exit(main())
