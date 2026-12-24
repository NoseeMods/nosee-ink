"""The small pictures of the game's own tattoos for the panel, made from the player's own game.

oyun_desenleri.txt says which texture is a tattoo; build() reads each from the game's files and draws the sheets
oyun1.png, oyun2.png ... The sheets hold the game's art and must never be published. arac\\oyun_dovmeleri.py, which
makes the list, uses coz() too, so both always agree.
"""
import colorsys
import io
import os
import struct
from concurrent.futures import ProcessPoolExecutor

import numpy as np
from PIL import Image

import ttpf

SAYFA, HUCRE, MUREKKEP = 12, 168, 14               # as in tasarim_hazirla.py


def renk(t):
    return np.array(colorsys.hsv_to_rgb((t & 255) / 255, (t >> 8 & 255) / 255, (t >> 16 & 255) / 255), np.float32)


def siyah_mi(t):
    """Modun kendi siyah mürekkebiyle aynı aileden koyu ton mu?"""
    h, s, v = (t & 255) / 255, (t >> 8 & 255) / 255, (t >> 16 & 255) / 255
    return v < .45 and (s < .35 or v < .2 or .42 < h < .66)


SIYAH = 0xFF0E0000                                 # modun siyahı, oyunun renk yazımıyla


def tek_renk(ink):
    """Bu mürekkeplerin hepsi tek renk mi? Koyu ve renksiz tonlar siyah sayılır."""
    ton = [(x & 255) / 255 for x in ink if not siyah_mi(x) and (x >> 8 & 255) / 255 * (x >> 16 & 255) / 255 > .1]
    if not ton:
        return True
    return len(ton) == len([x for x in ink if not (x >> 8 & 255) / 255 * (x >> 16 & 255) / 255 <= .1]) and all(abs((t - ton[0] + .5) % 1 - .5) < .07 for t in ton)


def ton_ve_doygun(c):
    """-> HSV tonu (0..1) ve renklilik (en büyük - en küçük)"""
    b, k = c.max(-1), c.min(-1); f = np.maximum(b - k, 1e-6)
    r, y, m = c[..., 0], c[..., 1], c[..., 2]
    return np.where(b == r, (y - m) / f % 6, np.where(b == y, (m - r) / f + 2, (r - y) / f + 4)) / 6, b - k


def tek_renk_resim(c, al):
    t, d = ton_ve_doygun(c)
    w = al * (d > .1)
    if w.sum() < .05 * al.sum():
        return True
    z = (np.exp(2j * np.pi * t) * w * d).sum()
    return bool((w * (np.abs((t - np.angle(z) / (2 * np.pi) + .5) % 1 - .5) > .07)).sum() < .05 * al.sum())


def maviyi_siyahla(c):
    """Koyu mavimsi çizgiler oyunun eskimiş siyahıdır: rengi alınır. oyun_deseni.h'deki ile aynı."""
    t, _ = ton_ve_doygun(c)
    v = c.max(-1)
    k = np.clip((.5 - v) / .15, 0, 1) * np.clip((t - .40) / .03, 0, 1) * np.clip((.68 - t) / .03, 0, 1)
    gri = (c @ np.array([.3, .59, .11], np.float32)) * .5
    return c + (gri - c.transpose(2, 0, 1)).transpose(1, 2, 0) * k[..., None]


_depo = {}


def ac(t, yol):
    """-> dokunun resmi ve bilgisi"""
    d = _depo.get(yol) or _depo.setdefault(yol, ttpf.Depo(yol))
    blk, k = d.seviye0(t)
    f = ttpf.DXGI[k['fmt']]
    w, h = (k['w'] + 3) & ~3, (k['h'] + 3) & ~3
    bic = 98 if f == 'BC7' else 77 if f == 'BC3' else 71
    hd = struct.pack('<4s7I44x', b'DDS ', 124, 0x81007, h, w, len(blk), 0, 1) + struct.pack('<2I4s5I', 32, 4, b'DX10', 0, 0, 0, 0, 0)
    hd += struct.pack('<5I', 0x1000, 0, 0, 0, 0) + struct.pack('<5I', bic, 3, 0, 1, 0)
    im = Image.open(io.BytesIO(hd + blk)); im.load()
    return im.convert('RGBA'), k


def coz(is_):
    """(doku, depo, mürekkepler) -> satır bilgisi ve küçük resim"""
    t, yol, ink = is_
    try:
        im, k = ac(t, yol)
    except NotImplementedError as e:
        return t, None, str(e)
    a = np.asarray(im, np.float32)[:k['h'], :k['w']]
    al = a[..., 3] / 255
    dolu = al > .12
    for q in (dolu[:8], dolu[-8:], dolu[:, :8], dolu[:, -8:]):   # doku kenarında kalmış ince çizgiler desenden değildir
        q[:] = False
    satir, sutun = np.nonzero(dolu.sum(1) > 3)[0], np.nonzero(dolu.sum(0) > 3)[0]
    if len(satir) < 8 or len(sutun) < 8 or al.sum() < 300:
        return t, None, 'bos'
    y0, y1, x0, x1 = satir[0], satir[-1] + 1, sutun[0], sutun[-1] + 1
    murekkep, c = ink[0] >> 24 != 0, a[..., :3] / 255
    if murekkep:
        bos = (a[..., :3] > 200).all(-1)
        r, y, m = np.where(bos, 0, a[..., 0] / 255), np.where(bos, 1, a[..., 1] / 128), np.where(bos, 0, a[..., 2] / 255)
        s = np.maximum(r + m, 1)
        pay = [((1 - (r + m) / s) * al).sum() / al.sum(), (r / s * al).sum() / al.sum(), (m / s * al).sum() / al.sum()]
        renkler = [x if x >> 24 else ink[0] for x in ink]
        tek = tek_renk([x for x, p in zip(renkler, pay) if p >= .02])
        if not tek:                                # çok renklide eski dövme mavisi de bizim siyahımız olur
            ink = tuple(SIYAH if siyah_mi(x) else x for x in renkler)
            renkler = ink
        c1, c2, c3 = (renk(x) for x in renkler)
        c = c1 * (1 - (r + m) / s)[..., None] + c2 * (r / s)[..., None] + c3 * (m / s)[..., None]
        c = np.clip(np.where(y[..., None] <= 1, c * y[..., None], c + (1 - c) * (y[..., None] - 1)), 0, 1)
    else:
        tek = tek_renk_resim(c, al)
        if not tek:
            c = maviyi_siyahla(c)
    # Tek renkli olanlar modun siyah mürekkebiyle yapılır; açık yerlerinde mürekkep azalır. 1: düz siyah, 2: gölgeli
    siyah, taban, ortu = 0, 0., al
    if tek:
        Y = c @ np.array([.3, .59, .11], np.float32)
        sirali = np.argsort(Y[al > .12]); yuk = np.cumsum(al[al > .12][sirali])
        taban = round(float(min(Y[al > .12][sirali][np.searchsorted(yuk, .2 * yuk[-1])], .9)), 3)
        ortu = al * np.clip(1 - .95 * (Y - taban) / (1 - taban), 0, 1)
        siyah = 1 if ortu.sum() > .97 * al.sum() else 2
        c, al = np.full_like(c, MUREKKEP / 255), al if siyah == 1 else ortu
    q = np.dstack([c * al[..., None], al])[y0:y1, x0:x1]
    oran = (x1 - x0) / (y1 - y0)
    n = (HUCRE, max(1, round(HUCRE / oran))) if oran >= 1 else (max(1, round(HUCRE * oran)), HUCRE)
    q = np.dstack([np.asarray(Image.fromarray(q[..., i], 'F').resize(n, Image.Resampling.BOX)) for i in range(4)])
    if q[..., 3].mean() > .97 and q[..., :3].std((0, 1)).max() < .03:
        return t, None, 'duz boya'
    return t, hucre(q, n), (oran, (x0 / k['w'], y0 / k['h'], x1 / k['w'], y1 / k['h']), siyah, taban, ink)


def hucre(q, n):
    """Küçültülmüş resmi hücrenin ortasına koyar"""
    o = np.zeros((HUCRE, HUCRE, 4), np.uint8)
    px = np.dstack([q[..., :3] / np.maximum(q[..., 3:], 1e-3), q[..., 3:]])
    o[(HUCRE - n[1]) // 2:(HUCRE - n[1]) // 2 + n[1], (HUCRE - n[0]) // 2:(HUCRE - n[0]) // 2 + n[0]] = np.rint(px.clip(0, 1) * 255)
    return o


def ciz(is_):
    """coz() ile aynı küçük resim, listede yazanla: (doku, depo, mürekkepler, kutu, siyah, taban) -> resim. Yalnız dolu yer, şerit
    şerit işlenir; büyük dokularda belleği doldurmaz ve kat kat hızlıdır."""
    t, yol, ink, kutu, siyah, taban = is_
    im, k = ac(t, yol)
    x0, x1 = (round(v * k['w']) for v in kutu[::2]); y0, y1 = (round(v * k['h']) for v in kutu[1::2])
    u8 = np.asarray(im)[y0:y1, x0:x1]
    q = np.empty(u8.shape, np.float32)
    for y in range(0, len(u8), 32):
        a = u8[y:y + 32].astype(np.float32); al = a[..., 3] / 255; c = a[..., :3] / 255
        if ink[0] >> 24:
            bos = (a[..., :3] > 200).all(-1)
            r, g, m = np.where(bos, 0, a[..., 0] / 255), np.where(bos, 1, a[..., 1] / 128), np.where(bos, 0, a[..., 2] / 255)
            s = np.maximum(r + m, 1)
            c1, c2, c3 = (renk(x if x >> 24 else ink[0]) for x in ink)
            c = c1 * (1 - (r + m) / s)[..., None] + c2 * (r / s)[..., None] + c3 * (m / s)[..., None]
            c = np.clip(np.where(g[..., None] <= 1, c * g[..., None], c + (1 - c) * (g[..., None] - 1)), 0, 1)
        elif not siyah:
            c = maviyi_siyahla(c)
        if siyah == 2:
            al = al * np.clip(1 - .95 * (c @ np.array([.3, .59, .11], np.float32) - taban) / (1 - taban), 0, 1)
        if siyah:
            c = np.full_like(c, MUREKKEP / 255)
        q[y:y + 32] = np.dstack([c * al[..., None], al])
    oran = (x1 - x0) / (y1 - y0)
    n = (HUCRE, max(1, round(HUCRE / oran))) if oran >= 1 else (max(1, round(HUCRE * oran)), HUCRE)
    return hucre(np.dstack([np.asarray(Image.fromarray(q[..., i], 'F').resize(n, Image.Resampling.BOX)) for i in range(4)]), n)


def sayfalar(resim, klasor):
    """Twelve by twelve pictures on every sheet -> the names of the sheets"""
    n, adlar = SAYFA * SAYFA, []
    for s in range(0, len(resim), n):
        im = np.zeros((SAYFA * HUCRE, SAYFA * HUCRE, 4), np.uint8)
        for i, q in enumerate(resim[s:s + n]):
            y, x = i // SAYFA * HUCRE, i % SAYFA * HUCRE
            im[y:y + HUCRE, x:x + HUCRE] = q
        adlar.append(f'oyun{s // n + 1}.png')
        Image.fromarray(im).save(os.path.join(klasor, adlar[-1]), compress_level=3)
    return adlar


def build(liste, klasor, say=lambda n, of: None):
    depo = {}
    for d in ttpf.depolar():
        for h in d.h:
            depo.setdefault(int(h), d.path)
    isler = []
    for l in open(liste, encoding='utf-8'):
        q = l.rstrip('\n').split('|')
        t = int(q[0][2:], 16)
        isler.append((t, depo[t], tuple(int(x, 16) for x in q[4].split()), [float(x) for x in q[5].split()], int(q[6][0]), float((q[6] + ' 0').split()[1])))
    resim = []
    os.environ['OPENBLAS_NUM_THREADS'] = '1'       # every process one thread, or they only get in each other's way
    with ProcessPoolExecutor(max(1, min(12, (os.cpu_count() or 2) - 1))) as havuz:
        for i, kucuk in enumerate(havuz.map(ciz, isler, chunksize=16)):
            resim.append(kucuk)
            if i % 100 == 99:
                say(i + 1, len(isler))
    return sayfalar(resim, klasor)
