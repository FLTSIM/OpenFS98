"""Recursively unpack FS add-on media and collect PE images that export Linkage.

    python3 -I unpack.py SOURCE PRODUCT OUTDIR
Writes OUTDIR/bins/<sha>.bin and appends JSON lines to OUTDIR/found.jsonl and
OUTDIR/unopened.jsonl (containers no handler could open).
"""
import hashlib, json, os, shutil, struct, subprocess, sys, tempfile, zlib
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from blast import explode

SRC, PRODUCT, OUT = sys.argv[1], sys.argv[2], sys.argv[3]
os.makedirs(os.path.join(OUT, 'bins'), exist_ok=True)
seen = set()
found = open(os.path.join(OUT, 'found.jsonl'), 'a')
unopened = open(os.path.join(OUT, 'unopened.jsonl'), 'a')
MAXDEPTH = 8


def pe_exports(d):
    """Return (is_pe, export names) for a PE32 image; cheap, no imports."""
    if d[:2] != b'MZ' or len(d) < 0x40:
        return False, []
    o = struct.unpack_from('<I', d, 0x3c)[0]
    if o + 0x100 > len(d) or d[o:o + 4] != b'PE\0\0':
        return False, []
    if struct.unpack_from('<H', d, o + 24)[0] != 0x10b:
        return False, []
    ns = struct.unpack_from('<H', d, o + 6)[0]; osz = struct.unpack_from('<H', d, o + 20)[0]
    op = o + 24
    secs = [struct.unpack_from('<IIII', d, op + osz + 40 * i + 8) for i in range(ns)]
    def off(r):
        for vs, va, rs, rp in secs:
            if va <= r < va + max(vs, rs):
                return r - va + rp
    ed = struct.unpack_from('<I', d, op + 96)[0]
    names = []
    try:
        if ed:
            p = off(ed); n = struct.unpack_from('<I', d, p + 24)[0]; np_ = off(struct.unpack_from('<I', d, p + 32)[0])
            for i in range(min(n, 4096)):
                s = off(struct.unpack_from('<I', d, np_ + 4 * i)[0]); names.append(d[s:d.index(b'\0', s)].decode('latin1'))
    except Exception:
        pass
    return True, names


def pe_end(d):
    o = struct.unpack_from('<I', d, 0x3c)[0]; ns = struct.unpack_from('<H', d, o + 6)[0]; osz = struct.unpack_from('<H', d, o + 20)[0]
    end = 0
    for i in range(ns):
        rs, rp = struct.unpack_from('<II', d, o + 24 + osz + 40 * i + 16)
        end = max(end, rs + rp)
    return end


def szdd(d):
    n = struct.unpack_from('<I', d, 10)[0]; out = bytearray(); win = bytearray(b' ' * 4096); pos = 4096 - 16; p = 14
    while p < len(d) and len(out) < n:
        ctl = d[p]; p += 1
        for bit in range(8):
            if p >= len(d) or len(out) >= n: break
            if ctl & (1 << bit):
                c = d[p]; p += 1; out.append(c); win[pos] = c; pos = (pos + 1) & 4095
            else:
                if p + 1 >= len(d): break
                a, b = d[p], d[p + 1]; p += 2
                mp = a | ((b & 0xf0) << 4); ln = (b & 15) + 3
                for k in range(ln):
                    c = win[(mp + k) & 4095]; out.append(c); win[pos] = c; pos = (pos + 1) & 4095
    return bytes(out)


def dcl_scan(d, start=0):
    """Every PKWARE DCL stream in d from start (Setup Factory, InstallShield 3 .Z)."""
    q, out = start, []
    while q < len(d) - 2:
        if d[q] in (0, 1) and d[q + 1] in (4, 5, 6):
            try:
                data, used = explode(d, q)
                if len(data) >= 64:
                    out.append(data)
                    q = max(used, q + 1); continue
            except Exception:
                pass
        q += 1
    return out


def run(cmd):
    return subprocess.run(cmd, capture_output=True, timeout=1800).returncode == 0


def record(data, chain, name):
    h = hashlib.sha256(data).hexdigest()
    path = os.path.join(OUT, 'bins', h + '.bin')
    if not os.path.exists(path):
        open(path, 'wb').write(data)
    found.write(json.dumps({'sha': h, 'product': PRODUCT, 'name': name, 'chain': chain, 'size': len(data)}) + '\n')


def tree(root, chain, depth):
    for dp, dn, fn in os.walk(root):
        done_is = False
        for f in sorted(fn, key=lambda n: (not n.lower().endswith('.hdr'), n.lower())):
            p = os.path.join(dp, f)
            if not os.path.isfile(p) or os.path.islink(p):
                continue
            rel = chain + [os.path.relpath(p, root)]
            with open(p, 'rb') as fh:
                head = fh.read(4)
            if head == b'ISc(':
                # InstallShield 5+: unshield needs the .hdr and every volume beside it, so open it in place
                if not done_is:
                    done_is = True
                    def go(t, p=p):
                        x = os.path.join(t, 'x')
                        ok = run(['unshield', '-d', x, 'x', p]) and os.path.isdir(x) and any(os.scandir(x))
                        if ok:
                            tree(x, rel, depth + 1)
                        return ok
                    if not with_tmp(go):
                        unopened.write(json.dumps({'product': PRODUCT, 'chain': rel, 'kind': 'iscab'}) + '\n')
                continue
            blob(open(p, 'rb').read(), rel, f, depth)


def with_tmp(fn):
    t = tempfile.mkdtemp(dir=os.path.join(OUT, 'tmp'))
    try:
        return fn(t)
    finally:
        shutil.rmtree(t, ignore_errors=True)


def via_7z(data, chain, name, depth, suffix):
    def go(t):
        src = os.path.join(t, 'in' + suffix); open(src, 'wb').write(data)
        x = os.path.join(t, 'x')
        clean = run(['7z', 'x', '-y', '-p-', f'-o{x}', src])
        ok = os.path.isdir(x) and any(os.scandir(x))
        if ok:
            if not clean:  # a damaged or spanned archive: keep what came out, and say so
                unopened.write(json.dumps({'product': PRODUCT, 'chain': chain, 'kind': 'partial', 'size': len(data)}) + '\n')
            os.remove(src); tree(x, chain, depth + 1)
        return ok
    return with_tmp(go)


def via_unshield(data, chain, depth):
    def go(t):
        src = os.path.join(t, 'data1.cab'); open(src, 'wb').write(data)
        x = os.path.join(t, 'x')
        ok = run(['unshield', '-d', x, 'x', src]) and os.path.isdir(x) and any(os.scandir(x))
        if ok:
            tree(x, chain, depth + 1)
        return ok
    return with_tmp(go)


def blob(data, chain, name, depth):
    h = hashlib.sha1(data).digest()
    if h in seen or depth > MAXDEPTH or len(data) < 64:
        return
    seen.add(h)
    low = name.lower()
    is_pe, exps = pe_exports(data)
    if is_pe:
        if 'Linkage' in exps:
            record(data, chain, name); return
        end = pe_end(data)
        if len(data) - end > 4096:  # overlay: an installer or self-extractor
            if via_7z(data, chain, name, depth, '.exe'):
                return
            if bytes(range(0xe0, 0xe8)) in data[end:end + 64] or b'Setup Factory' in data[:end]:
                for i, x in enumerate(dcl_scan(data, end)):
                    blob(x, chain + [f'#dcl{i}'], f'#dcl{i}', depth + 1)
                return
            unopened.write(json.dumps({'product': PRODUCT, 'chain': chain, 'kind': 'pe-overlay', 'size': len(data)}) + '\n')
        return
    m4 = data[:4]
    if data[:8] == b'SZDD\x88\xf0\x27\x33':
        try:
            blob(szdd(data), chain + ['(szdd)'], name[:-1] + '?', depth + 1)
        except Exception:
            unopened.write(json.dumps({'product': PRODUCT, 'chain': chain, 'kind': 'szdd-bad'}) + '\n')
        return
    if m4 == b'ISc(':
        if not via_unshield(data, chain, depth):
            unopened.write(json.dumps({'product': PRODUCT, 'chain': chain, 'kind': 'iscab', 'size': len(data)}) + '\n')
        return
    if data[:4] == b'\x13\x5d\x65\x8c':  # InstallShield 3 .Z archive
        for i, x in enumerate(dcl_scan(data)):
            blob(x, chain + [f'#dcl{i}'], f'#dcl{i}', depth + 1)
        return
    archive = (m4 in (b'PK\x03\x04', b'MSCF', b'Rar!') or data[:6] == b"7z\xbc\xaf\x27\x1c" or data[:2] == b'\x1f\x8b'
               or data[0x8001:0x8006] == b'CD001' or low.endswith(('.iso', '.img', '.zip', '.7z', '.rar', '.cab')))
    if m4 == b'Rar!':
        def go(t):
            src = os.path.join(t, 'in.rar'); open(src, 'wb').write(data)
            x = os.path.join(t, 'x'); os.makedirs(x)
            clean = run(['unrar', 'x', '-y', '-p-', '-idq', src, x + '/'])
            ok = any(os.scandir(x))
            if ok and not clean:
                unopened.write(json.dumps({'product': PRODUCT, 'chain': chain, 'kind': 'partial', 'size': len(data)}) + '\n')
            if ok:
                os.remove(src); tree(x, chain, depth + 1)
            return ok
        if not with_tmp(go):
            unopened.write(json.dumps({'product': PRODUCT, 'chain': chain, 'kind': 'rar', 'size': len(data)}) + '\n')
        return
    if archive:
        if not via_7z(data, chain, name, depth, os.path.splitext(low)[1] or '.bin'):
            unopened.write(json.dumps({'product': PRODUCT, 'chain': chain, 'kind': 'archive', 'size': len(data)}) + '\n')


os.makedirs(os.path.join(OUT, 'tmp'), exist_ok=True)
src = SRC
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..'))
from pressing_catalogue import cue_to_iso, is_raw_image, raw_to_iso
from pathlib import Path
if src.lower().endswith('.cue'):
    t = tempfile.mkdtemp(dir=os.path.join(OUT, 'tmp'))
    src = str(cue_to_iso(Path(SRC), Path(t) / 'track.iso'))
elif os.path.isfile(src) and is_raw_image(Path(src)):
    t = tempfile.mkdtemp(dir=os.path.join(OUT, 'tmp'))
    src = str(raw_to_iso(Path(SRC), Path(t) / 'track.iso'))
if os.path.isdir(src):
    tree(src, [], 0)
else:
    # large images: let 7z read the file in place instead of loading it
    def go(t):
        x = os.path.join(t, 'x')
        if run(['7z', 'x', '-y', '-p-', f'-o{x}', src]) and os.path.isdir(x) and any(os.scandir(x)):
            tree(x, [], 1); return True
        return False
    if not with_tmp(go):
        unopened.write(json.dumps({'product': PRODUCT, 'chain': [], 'kind': 'top', 'size': os.path.getsize(src)}) + '\n')
