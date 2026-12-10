"""Summarise collected Linkage binaries: imports, header version, features.

    python3 -I analyze.py OUT.json RUNDIR... 
Each RUNDIR holds bins/<sha>.bin and found.jsonl from unpack.py.
"""
import collections, glob, json, os, struct, sys

def pe(d):
    o = struct.unpack_from('<I', d, 0x3c)[0]
    ns = struct.unpack_from('<H', d, o + 6)[0]; osz = struct.unpack_from('<H', d, o + 20)[0]; op = o + 24
    base = struct.unpack_from('<I', d, op + 28)[0]
    secs = [struct.unpack_from('<IIII', d, op + osz + 40 * i + 8) for i in range(ns)]
    def off(r):
        for vs, va, rs, rp in secs:
            if va <= r < va + max(vs, rs):
                return r - va + rp
    def cstr(r):
        p = off(r); return d[p:d.index(b'\0', p)].decode('latin1')
    dirs = [struct.unpack_from('<II', d, op + 96 + 8 * i) for i in range(16)]
    imps = {}
    p = off(dirs[1][0]) if dirs[1][0] else None
    while p is not None:
        ilt, _, _, nm, iat = struct.unpack_from('<IIIII', d, p)
        if not nm:
            break
        fns = []; q = off(ilt or iat)
        while q is not None:
            v = struct.unpack_from('<I', d, q)[0]
            if not v:
                break
            fns.append(f'#{v & 0xffff}' if v & 0x80000000 else cstr(v + 2)); q += 4
        imps.setdefault(cstr(nm).upper(), []).extend(fns); p += 20
    exps = {}
    if dirs[0][0]:
        p = off(dirs[0][0]); n = struct.unpack_from('<I', d, p + 24)[0]
        fa, na, oa = (off(struct.unpack_from('<I', d, p + k)[0]) for k in (28, 32, 36))
        for i in range(n):
            exps[cstr(struct.unpack_from('<I', d, na + 4 * i)[0])] = struct.unpack_from('<I', d, fa + 4 * struct.unpack_from('<H', d, oa + 2 * i)[0])[0]
    lk = off(exps['Linkage'])
    link = struct.unpack_from('<7I', d, lk)
    imt = off(exps['ImportTable']) if 'ImportTable' in exps else None
    it = struct.unpack_from('<4I', d, imt) if imt is not None else None
    return dict(base=base, imps=imps, exps=sorted(exps), link=link, it=it,
                has_rsrc=bool(dirs[2][0]), has_reloc=bool(dirs[5][0]), size=len(d))

out, rows = sys.argv[1], []
info = {}
for run in sys.argv[2:]:
    for line in open(os.path.join(run, 'found.jsonl')):
        r = json.loads(line); rows.append(r)
        if r['sha'] not in info:
            try:
                info[r['sha']] = pe(open(os.path.join(run, 'bins', r['sha'] + '.bin'), 'rb').read())
            except Exception as e:
                info[r['sha']] = {'error': repr(e)}
names = collections.defaultdict(set); prods = collections.defaultdict(set); chains = collections.defaultdict(list)
for r in rows:
    names[r['sha']].add(r['name']); prods[r['sha']].add(r['product']); chains[r['sha']].append(r['chain'])
res = {}
for sha, v in info.items():
    exts = {n.rsplit('.', 1)[-1].lower() for n in names[sha] if '.' in n}
    kind = 'mdl' if 'mdl' in exts else 'gau' if 'gau' in exts else 'other'
    if 'link' in v and v['link'][0] != 0x13 and kind == 'other':
        kind = f'module{v["link"][0]}'
    res[sha] = dict(v, kind=kind, names=sorted(names[sha]), products=sorted(prods[sha]), chain=chains[sha][0])
json.dump(res, open(out, 'w'), indent=0)
print(len(res), 'unique binaries;', collections.Counter(x['kind'] for x in res.values()))
