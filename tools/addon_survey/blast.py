"""PKWARE DCL explode (port of zlib contrib/blast.c)."""
LITLEN = [11, 124, 8, 7, 28, 7, 188, 13, 76, 4, 10, 8, 12, 10, 12, 10, 8, 23, 8, 9, 7, 6, 7, 8, 7, 6, 55, 8, 23, 24, 12, 11, 7, 9, 11, 12, 6, 7, 22, 5, 7, 24, 6, 11, 9, 6, 7, 22, 7, 11, 38, 7, 9, 8, 25, 11, 8, 11, 9, 12, 8, 12, 5, 38, 5, 38, 5, 11, 7, 5, 6, 21, 6, 10, 53, 8, 7, 24, 10, 27, 44, 253, 253, 253, 252, 252, 252, 13, 12, 45, 12, 45, 12, 61, 12, 45, 44, 173]
LENLEN = [2, 35, 36, 53, 38, 23]
DISTLEN = [2, 20, 53, 230, 247, 151, 248]
BASE = [3, 2, 4, 5, 6, 7, 8, 9, 10, 12, 16, 24, 40, 72, 136, 264]
EXTRA = [0, 0, 0, 0, 0, 0, 0, 0, 1, 2, 3, 4, 5, 6, 7, 8]


def construct(rep):
    length = []
    for r in rep:
        length += [r & 15] * ((r >> 4) + 1)
    cnt = [0] * 14
    for l in length:
        cnt[l] += 1
    offs = [0] * 14
    for l in range(1, 13):
        offs[l + 1] = offs[l] + cnt[l]
    sym = [0] * len(length)
    for s, l in enumerate(length):
        if l:
            sym[offs[l]] = s; offs[l] += 1
    return cnt, sym


LIT, LEN, DIST = construct(LITLEN), construct(LENLEN), construct(DISTLEN)


def explode(d, p=0, limit=1 << 28):
    """Return (data, offset after the stream)."""
    buf = cnt = 0
    n = len(d)

    def bits(k):
        nonlocal buf, cnt, p
        while cnt < k:
            if p >= n:
                raise EOFError
            buf |= d[p] << cnt; p += 1; cnt += 8
        v = buf & ((1 << k) - 1); buf >>= k; cnt -= k
        return v

    def decode(h):
        c, sym = h
        code = first = index = 0
        for l in range(1, 14):
            code |= bits(1) ^ 1
            k = c[l]
            if code < first + k:
                return sym[index + code - first]
            index += k; first += k; first <<= 1; code <<= 1
        raise ValueError('bad code')

    lit, dictb = bits(8), bits(8)
    if lit > 1 or not 4 <= dictb <= 6:
        raise ValueError('bad header')
    out = bytearray()
    while True:
        if bits(1):
            s = decode(LEN); ln = BASE[s] + bits(EXTRA[s])
            if ln == 519:
                return bytes(out), p
            sh = 2 if ln == 2 else dictb
            dist = (decode(DIST) << sh) + bits(sh) + 1
            if dist > len(out):
                raise ValueError('distance too far')
            for _ in range(ln):
                out.append(out[-dist])
        else:
            out.append(decode(LIT) if lit else bits(8))
        if len(out) > limit:
            raise ValueError('too long')
