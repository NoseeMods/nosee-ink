"""GTA VI RPF9 arşiv okuyucu (yalnızca okur, hiçbir oyun dosyasını değiştirmez).

Biçim bilgisi: vicerpf docs/FORMAT.md (MIT, github.com/0x000NULL/vicerpf). Anahtarlar kullanıcının kendi
game_scarlett_master.exe dosyasından çalışma anında okunur, hiçbir yere yazılmaz.

Kullanım:
  python rpf9.py liste  <arşiv.rpf[/iç/yol.rpf]> [süzgeç]
  python rpf9.py cikar  <arşiv.rpf[/iç/yol.rpf]> <ad> <klasör>
"""
import os, struct, sys, zlib
import numpy as np

OYUN = ''                                          # the game's folder, set by the setup program
M = (1 << 64) - 1
NAME, JOAAT = 0x73BCB72DCE74F11F, 0xB7076B6245D35FB5
LOC24, LOCRSC, LOC16 = 0x33F70DFAF2C50989, 0xBA180AFB232D1B4B, 0x4EAA16DD829995BC
CIPHER, CHUNKS = 0x286030A358A789FB, 0xE0C12D7A5D4884C5
MAGIC_DEC, MAGIC_ENC = 0x4E3B9B8E, 0x2718CE5D
EXT = 'rpf zmf zdr zft zdd ztd zbn zbd zpd zbs zsd zmt zsc zcs zdatb zbdr zbdd zbft zvert'.split()


def name64(s):
    key = s.lower().encode()
    C1, C2 = 0x87c37b91114253d5, 0x4cf5ad432745937f
    rotl = lambda x, r: ((x << r) | (x >> (64 - r))) & M
    w = lambda b: int.from_bytes(b, 'little')

    def fmix(k):
        k ^= k >> 33; k = k * 0xff51afd7ed558ccd & M; k ^= k >> 33; k = k * 0xc4ceb9fe1a85ec53 & M
        return k ^ (k >> 33)
    h1 = h2 = 0
    n = len(key) // 16
    for i in range(n):
        b = key[i * 16:i * 16 + 16]
        h1 ^= rotl(w(b[:8]) * C1 & M, 31) * C2 & M
        h1 = (rotl(h1, 27) + h2) & M; h1 = (h1 * 5 + 0x52dce729) & M
        h2 ^= rotl(w(b[8:]) * C2 & M, 33) * C1 & M
        h2 = (rotl(h2, 31) + h1) & M; h2 = (h2 * 5 + 0x38495ab5) & M
    t = key[n * 16:]
    if len(t) > 8: h2 ^= rotl(w(t[8:]) * C2 & M, 33) * C1 & M
    if t: h1 ^= rotl(w(t[:8]) * C1 & M, 31) * C2 & M
    h1 ^= len(key); h2 ^= len(key)
    h1 = (h1 + h2) & M; h2 = (h2 + h1) & M
    h1 = fmix(h1); h2 = fmix(h2)
    return (h1 + h2) & M


class Exe:
    def __init__(self, path):
        with open(path, 'rb') as f:
            head = f.read(0x1000)
            pe = struct.unpack_from('<I', head, 0x3C)[0]
            ns, opt = struct.unpack_from('<H', head, pe + 6)[0], struct.unpack_from('<H', head, pe + 20)[0]
            base = struct.unpack_from('<Q', head, pe + 48)[0]
            for i in range(ns):
                s = pe + 24 + opt + i * 40
                if head[s:s + 6] == b'.rdata':
                    _, va, rsize, raw = struct.unpack_from('<4I', head, s + 8)
                    f.seek(raw); self.rd = f.read(rsize); self.va = base + va
        rd = self.rd
        q = np.frombuffer(rd[:len(rd) // 8 * 8], '<u8')
        self.keys = {}
        for i in np.nonzero((q[:-2] & np.uint64(0xFFFFFFFF) == np.uint64(2 << 24)) & (q[2:] == np.uint64(4340)))[0]:
            o = int(q[i + 1]) - self.va
            if 0 <= o < len(rd) - 4340:
                magic = struct.unpack_from('<I', rd, o)[0]
                if magic in (MAGIC_DEC, MAGIC_ENC):
                    self.keys[int(q[i]) >> 32] = (magic, np.frombuffer(rd, '<u4', 60, o + 4),
                                                  np.frombuffer(rd, 'u1', 4096, o + 244).reshape(16, 256))
        # 16 ardışık 256 baytlık permütasyon: şifre tablolarının başı
        b = np.frombuffer(rd[:len(rd) // 16 * 16], 'u1').reshape(-1, 16)
        srt = np.sort(b, 1)
        good = (srt[:, 1:] != srt[:, :-1]).all(1)   # permütasyonun her 16 baytı tekrarsızdır
        run = np.convolve(good.astype(np.int32), np.ones(256, np.int32), 'valid') == 256
        self.sets, last = [], -1 << 30
        for i in np.nonzero(run)[0]:
            o = int(i) * 16
            if o - last < 0x1000:
                continue
            t = np.frombuffer(rd, 'u1', 4096, o).reshape(16, 256)
            if (np.sort(t, 1) == np.arange(256)).all():
                self.sets.append(o); last = o
        self.dec = self.enc = None
        self.ivs = {}

    def tset(self, o):
        return (np.frombuffer(self.rd, 'u1', 4096, o).reshape(16, 256),
                np.frombuffer(self.rd, '<u4', 4096, o + 0x1000).reshape(16, 256))


def rounds(x, key, ts, dec):
    """x: (n,16) u8 -> (n,16) u8; AES-256, oyunun tablo düzeniyle."""
    _, rk, fin = key
    inb, t = ts
    s = [((inb[4 * w][x[:, 4 * w]].astype(np.uint32) << 24) | (inb[4 * w + 1][x[:, 4 * w + 1]].astype(np.uint32) << 16)
          | (inb[4 * w + 2][x[:, 4 * w + 2]].astype(np.uint32) << 8) | inb[4 * w + 3][x[:, 4 * w + 3]]) ^ rk[w] for w in range(4)]
    mul, sign = (13, 3) if dec else (5, 1)
    k = 4
    for _ in range(13):
        n = []
        for c in range(4):
            a = np.full(len(x), rk[k + c], np.uint32)
            for r in range(4):
                a ^= t[(4 * c + mul * r) % 16][(s[(c + sign * r) % 4] >> np.uint32(24 - 8 * r)) & 0xFF]
            n.append(a)
        s = n; k += 4
    out = np.empty_like(x)
    for i in range(16):
        c, r = i // 4, i % 4
        out[:, i] = fin[i][(s[(c + sign * r) % 4] >> np.uint32(24 - 8 * r)) & 0xFF]
    return out


def cbc(data, key, ts, iv):
    n = len(data) // 16 * 16
    c = np.frombuffer(data[:n], 'u1').reshape(-1, 16)
    p = rounds(c, key, ts, True)
    prev = np.vstack([np.frombuffer(iv, 'u1')[None], c[:-1]]) if len(c) else c
    return (p ^ prev).tobytes() + data[n:]


def ctr(data, key, ts, iv, head, enc, skip, tail):
    L = len(data); head = min(head, L); end = max(L - tail, head)
    spans = [(0, head)] if head else []
    pos = head
    while enc and pos < end:
        spans.append((pos, min(pos + enc, end))); pos += enc + skip
    if end < L: spans.append((end, L))
    out = np.frombuffer(data, 'u1').copy()
    base = int.from_bytes(iv, 'big')
    for a, b in spans:
        i0, i1 = a // 16, (b + 15) // 16
        ctrs = np.frombuffer(b''.join(((base + i) & ((1 << 128) - 1)).to_bytes(16, 'big') for i in range(i0, i1)), 'u1').reshape(-1, 16)
        ks = rounds(ctrs, key, ts, False).reshape(-1)
        out[a:b] ^= ks[a - i0 * 16:b - i0 * 16]
    return out.tobytes()


_exe = None
def exe():
    global _exe
    if _exe is None:
        _exe = Exe(os.path.join(OYUN, 'game_scarlett_master.exe'))
    return _exe


class Rpf:
    def __init__(self, path, base=0):
        self.path, self.base = path, base
        self.f = open(path, 'rb')
        x = exe()
        h = self.read(0, 0x40)
        assert h[:4] == b'9FPR', 'RPF9 değil'
        u = lambda o, fmt='<I': struct.unpack_from(fmt, h, o)[0]
        total, tocend = u(4), u(8)
        na, bsize, ncol, ntr, self.n, w = u(0x1A, '<H'), u(0x1C), u(0x20, '<H'), u(0x22, '<H'), u(0x24), h[0x2C]
        ciph, rest = h[0x2E], u(0x30)
        toc = bytearray(self.read(0, total))
        aend = (0x40 + na * 8 + 15) & ~15
        if ciph:
            ty = ciph >> 1
            key = x.keys[0x10000001 if ty == 4 else 1]
            stop = aend + bsize - rest
            enc0 = bytes(toc[0x40:stop])
            if ty not in x.ivs:
                self._settle(x, ty, key, enc0)
            toc[0x40:stop] = cbc(enc0, key, x.dec, x.ivs[ty])
        chunks = {}
        for i in range(na):
            cid, _, off = struct.unpack_from('<HHI', toc, 0x40 + i * 8)
            chunks[cid] = aend + off
        if 1 in chunks:
            kid, alg = struct.unpack_from('<IH', toc, chunks[1])
            iv = bytes(toc[chunks[1] + 6:chunks[1] + 22])
            s = aend + bsize - rest
            toc[s:tocend] = cbc(bytes(toc[s:tocend]), x.keys[kid], x.dec, iv)
            toc[tocend:total] = cbc(bytes(toc[tocend:total]), x.keys[kid], x.dec, iv)
        self.toc = bytes(toc)
        c = (aend + bsize + 15) & ~15
        cols = [struct.unpack_from('<QIIHHI', toc, c + i * 24) for i in range(ncol)]
        d = (c + ncol * 24 + w - 1) & ~(w - 1)
        nm = ncol - ntr
        dt = {1: 'u1', 2: '<u2', 4: '<u4'}[w]
        idx = np.frombuffer(self.toc, dt, self.n * nm, d).reshape(self.n, nm)
        e = (d + self.n * nm * w + 7) & ~7
        idt = np.frombuffer(self.toc, dt, self.n * ntr, tocend).reshape(self.n, ntr)
        et = (tocend + self.n * ntr * w + 7) & ~7
        self.cols = {}
        for i, (hh, _, off, stride, _, _) in enumerate(cols):
            self.cols[hh] = (idx[:, i], e + off, stride) if i < nm else (idt[:, i - nm], et + off, stride)
        self.none = (1 << (8 * w)) - 1
        self.by = {}
        self.ents = []
        for i in range(self.n):
            nmh = struct.unpack('<Q', self.val(i, NAME))[0]
            self.ents.append((nmh, *self.loc(i)))
            self.by.setdefault((nmh, self.ents[-1][4]), i)

    def _settle(self, x, ty, key, enc0):
        rd = np.frombuffer(x.rd[:len(x.rd) // 16 * 16], 'u1').reshape(-1, 16)
        for o in x.sets:
            ts = x.tset(o)
            d = np.frombuffer(cbc(enc0[:16], key, ts, bytes(16)), 'u1')
            p = rd ^ d
            ok = (p[:, 2:8] == 0).all(1) & (p[:, 10:12] == 0).all(1) & (p[:, 0] > 0) & (p[:, 0] <= 32) & (p[:, 1] == 0) \
                & (p[:, 8] > 0) & (p[:, 8] <= 32) & (p[:, 9] == 0) & (p[:, 14:] == 0).all(1) & (p[:, 13] < 16) & (p[:, 12] % 8 == 0)
            hit = np.nonzero(ok)[0]
            if len(hit):
                x.dec = ts if x.dec is None else x.dec
                x.ivs[ty] = rd[hit[0]].tobytes()
                return
        raise ValueError('TOC çözülemedi')

    def read(self, off, n):
        self.f.seek(self.base + off)
        return self.f.read(n)

    def valo(self, i, col):
        c = self.cols.get(col)
        if c is None or int(c[0][i]) == self.none: return None
        return c[1] + c[2] * int(c[0][i])

    def val(self, i, col):
        o = self.valo(i, col)
        return None if o is None else self.toc[o:o + self.cols[col][2]]

    def loc(self, i):
        """(offset, stored, size, tür, sanal boyut, deflate)"""
        v = self.val(i, LOC24)
        if v:
            a, b, c = struct.unpack('<3Q', v)
            return (a & (1 << 40) - 1) << 4, (b & (1 << 40) - 1) << 4, c & (1 << 44) - 1, v[5], None, v[6]
        v = self.val(i, LOCRSC)
        if v:
            a, b, c, d = struct.unpack_from('<4I', v)
            vs = a & 0x7FFFFFF0
            return d << 4, c << 4, (b & ~0xF) + vs, v[0x10], vs, v[0x11]
        v = self.val(i, LOC16)
        a, b, c = struct.unpack('<IIQ', v)
        return b << 4, a << 4, c & (1 << 48) - 1, v[0xE], None, v[0xF]

    def data(self, i):
        _, off, stored, size, ty, vs, defl = self.ents[i]
        raw = self.read(off, stored)
        if vs is not None: raw = raw[16:]
        cv, ch = self.val(i, CIPHER), self.valo(i, CHUNKS)
        x = exe()
        if cv:
            kid = struct.unpack_from('<I', cv)[0]
            args = struct.unpack_from('<4Q', cv, 0x18)
            iv = cv[6:22]
            key = x.keys[kid]
            for ts in ([x.enc] if x.enc else [x.tset(o) for o in x.sets]):
                try:
                    out = self._inflate(ctr(raw, key, ts, iv, *args), ch, size, defl)
                    x.enc = ts
                    return out
                except zlib.error:
                    continue
            raise ValueError('giriş çözülemedi')
        return self._inflate(raw, ch, size, defl)

    def _inflate(self, raw, ch, size, defl):
        if ch is None:
            return zlib.decompress(raw, -15) if defl else raw[:size]
        rel, cnt, _, fmt = struct.unpack_from('<IHBB', self.toc, ch)
        pos, out = 0, []
        for d in struct.unpack_from(f'<{cnt}Q', self.toc, ch + rel):
            if fmt == 2:
                pad, tot, sz, cod = d >> 58 & 15, d >> 28 & 0xFFFFFF0, (d & 0xFFFFFF) << 4, d >> 62; st = tot - pad
            elif fmt == 3:
                st = 0x10000 - (d >> 16 & 0xFFFF); pad = d >> 16 & 15; sz = 0x10000 - (d & 0xFFFF); cod = d >> 60 & 3
            else:
                pad, tot, sz, cod = d >> 52 & 15, d >> 24 & 0xFFFFFF0, d & 0xFFFFFFF, d >> 56 & 3; st = tot - pad
            p = raw[pos:pos + st]
            out.append(zlib.decompress(p) if cod == 3 else p[:sz]); pos += st + pad
        return b''.join(out)

    def find(self, name, ty=None):
        h = name64(name)
        for (n, t), i in self.by.items():
            if n == h and (ty is None or t == ty): return i

    def sub(self, name):
        i = self.find(name, 0)
        if i is None: raise KeyError(name)
        return Rpf(self.path, self.base + self.ents[i][1])


def open_path(p):
    """'packs.rpf/packs/base/models/metapeds_t.rpf' gibi bir yolu açar."""
    parts = [x for x in p.replace('\\', '/').split('.rpf') if x]
    a = Rpf(os.path.join(OYUN, parts[0] + '.rpf'))
    for s in parts[1:]: a = a.sub(s.strip('/'))
    return a


def names(path=os.path.join(os.path.dirname(os.path.abspath(__file__)), 'names.txt')):
    d = {}
    if os.path.exists(path):
        with open(path, encoding='utf-8') as f:
            for l in f:
                l = l.strip(); d[name64(l)] = l
    return d


if __name__ == '__main__':
    sys.stdout.reconfigure(encoding='utf-8')
    a = open_path(sys.argv[2])
    if sys.argv[1] == 'liste':
        nm = names(); flt = sys.argv[3].lower() if len(sys.argv) > 3 else ''
        for h, off, st, sz, ty, vs, _ in a.ents:
            s = nm.get(h, '%016x' % h) + ('.' + EXT[ty] if ty < len(EXT) else '' if ty == 255 else '.t%d' % ty)
            if flt in s: print(sz, s)
    else:
        b, _, ext = sys.argv[3].rpartition('.')
        i = a.find(b, EXT.index(ext)) if ext in EXT else a.find(sys.argv[3])
        if i is None: sys.exit('bulunamadı')
        os.makedirs(sys.argv[4], exist_ok=True)
        o = os.path.join(sys.argv[4], os.path.basename(sys.argv[3]))
        open(o, 'wb').write(a.data(i)); print(o, 'sanal boyut', a.ents[i][5])
