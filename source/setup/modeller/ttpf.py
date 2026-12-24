"""GTA VI doku deposu (.ttpf) okuyucu: yalnızca okur. Biçim: vicerpf FORMAT.md 'Texture stores'.
BC1/BC3/BC4/BC5/BC7 -> PIL ile PNG; BCPack sıkıştırmalı parçalar (codec 1-7) desteklenmez."""
import glob, os, struct, zlib
import numpy as np
import rpf9

DXGI = {70: 'BC1', 71: 'BC1', 72: 'BC1', 76: 'BC3', 77: 'BC3', 78: 'BC3', 79: 'BC4', 80: 'BC4', 82: 'BC5', 83: 'BC5', 97: 'BC7', 98: 'BC7', 99: 'BC7'}


class Depo:
    def __init__(self, path):
        self.f = open(path, 'rb'); self.path = path
        h = self.f.read(16); assert h[:4] == b'RDS5'
        n = struct.unpack_from('<I', h, 4)[0]
        self.w = np.frombuffer(self.f.read(n * 8), '<u8')
        self.f.seek((int(self.w[0]) & 0xFFFFFFFF) << 8)
        e = self.f.read(16); assert e[:4] == b'ETPF'
        t = struct.unpack_from('<I', e, 8)[0]
        self.d = np.frombuffer(self.f.read(t * 16), '<u4').reshape(t, 4)
        self.h = np.frombuffer(self.f.read(t * 8), '<u8')
        self.vs = (self.w[1:] >> np.uint64(30)) & np.uint64(0x3FFFFF)
        self.ix = {int(x): i for i, x in enumerate(self.h)}

    def bilgi(self, h):
        d0, d1, d2, d3 = map(int, self.d[self.ix[h]])
        return dict(w=(d0 & 0x3FFF) + 1, h=(d0 >> 14 & 0x3FFF) + 1, fmt=d1 >> 3 & 127, dizi=(d1 >> 10 & 2047) + 1, mod=d1 >> 24 & 15,
                    page=d2 & 0x1FFFFF, lev=(d0 >> 28) + (d1 & 7))

    def parca(self, i):
        """i: parça sırası (1..n-2) -> (codec, açılmış bayt)"""
        w, x = int(self.w[i]), int(self.w[i + 1])
        a, b = (w & 0xFFFFFF) << 8, (x & 0xFFFFFF) << 8
        cod, pad = w >> 26 & 15, w >> 52
        self.f.seek(a); r = self.f.read(b - a - pad)
        return cod, zlib.decompress(r) if cod == 8 else r

    def seviye0(self, h):
        """En büyük seviyenin blokları (satır düzeninde) + bilgi."""
        k = self.bilgi(h); bs = 8 if DXGI.get(k['fmt']) in ('BC1', 'BC4') else 16
        bw, bh = (k['w'] + 3) // 4, (k['h'] + 3) // 4
        tile = 65536 if k['mod'] == 0 else 4096
        pat = {(0, 8): 'xyxxyyxyxyxyx', (0, 16): 'xyxyyxyxyxyx', (1, 8): 'xyyxxyxyx', (1, 16): 'yyxxyxyx'}[(0 if tile == 65536 else 1, bs)]
        nx, ny = pat.count('x'), pat.count('y'); tw, th = 1 << nx, 1 << ny
        px, py = (bw + tw - 1) // tw, (bh + th - 1) // th
        need = px * py * tile
        # dokunun son parçası seviye 0'ı tutar: sonraki dokunun başına kadar oku
        st = np.unique(self.d[:, 2] & 0x1FFFFF); nxt = st[st > k['page']]
        end = int(nxt[0]) if len(nxt) else int(self.vs[-1])
        i0, i1 = np.searchsorted(self.vs, k['page']), np.searchsorted(self.vs, end)
        buf, cods = b'', []
        for i in range(i0 + 1, i1 + 1):
            c, r = self.parca(i); cods.append(c)
            if c not in (0, 8): raise NotImplementedError(f'BCPack codec {c}')
            buf += r
        L = np.frombuffer(buf[(end - k['page']) * 4096 - need:][:need], 'u1').reshape(py * px, tile // bs, bs)
        x = y = 0; X, Y = np.zeros(tile // bs, int), np.zeros(tile // bs, int); ids = np.arange(tile // bs)
        for b, c in enumerate(pat):
            # desen en düşük bittten yukarı okunur
            if c == 'x': X |= ((ids >> b) & 1) << x; x += 1
            else: Y |= ((ids >> b) & 1) << y; y += 1
        img = np.zeros((py * th, px * tw, bs), 'u1')
        for t in range(px * py):
            img[(t // px) * th + Y, (t % px) * tw + X] = L[t]
        return img[:bh, :bw].tobytes(), k

    def png(self, h, out):
        from PIL import Image
        import io
        blk, k = self.seviye0(h); f = DXGI[k['fmt']]
        w, hh = (k['w'] + 3) & ~3, (k['h'] + 3) & ~3
        hd = struct.pack('<4s7I44x', b'DDS ', 124, 0x81007, hh, w, len(blk), 0, 1) + struct.pack('<2I4s5I', 32, 4, b'DX10', 0, 0, 0, 0, 0) + struct.pack('<5I', 0x1000, 0, 0, 0, 0)
        hd += struct.pack('<5I', k['fmt'] if f != 'BC1' else 71, 3, 0, 1, 0)
        im = Image.open(io.BytesIO(hd + blk)); im.load(); im.crop((0, 0, k['w'], k['h'])).save(out); return k


def depolar(alt='peds'):
    return [Depo(p) for p in sorted(glob.glob(os.path.join(rpf9.OYUN, 'data/ttdb', alt, '*.ttpf')))]
