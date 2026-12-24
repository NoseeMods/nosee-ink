"""The room of the second studio (K6): the emptied room of the first one, made 10 x 8.6 m and 3.2 m high, same floor and walls.

usage: python oda_buyuk.py <output folder>
The furnished shop model of K6 stands in 20 other shops as well, so it is not touched: the script hides that one and puts
this room there, under the name of a model the map does not use. The result holds game data and must never be published.
Metres, measured from the middle of the front on the floor: x to the right, y into the shop.
"""
import os, struct, sys
import numpy as np
import oda_bosalt as O
import rpf9
from gta6imp import drawable as D, writer as W
from gta6imp.rsc import Resource

# Its box in the game's own list holds the whole room; with a smaller one the walls would vanish at some angles.
NAME = 'prop_am_veh_flatdeck_batch_slod'
BOX = (-7.5652, -29.9872, -4.6462), (7.5721, 29.988, 4.6462)
LEFT, RIGHT, DEEP, HIGH = -4.95, 5.04, 8.60, 3.197
# Inside of the front: beside the door, beside the window, under it, over both, the post between them. (x from, to, height from, to)
FRONT = dict(zip(O.FRONT, [(LEFT, -2.51, 0.001, HIGH), (2.56, RIGHT, 0.001, HIGH), (-1.33, 2.56, 0.001, 0.72), (-2.51, 2.56, 3.13, HIGH), (-1.39, -1.29, 0.001, 3.13)]))
FRONT_Y = 0.07


def ramp(v, a, b, da, db):
    """Beyond a and b everything moves as one piece (skirting, cornice), between them it is drawn out."""
    return v + np.interp(v, (a, b), (da, db))


def stretch(p):
    return np.stack([ramp(p[:, 0], -2.3, 2.3, LEFT + 2.482, RIGHT - 2.534), ramp(p[:, 1], 0.3, 6.8, 0.0, DEEP - 7.115), ramp(p[:, 2], 0.3, 2.7, 0.0, HIGH - 2.947)], 1)


def carry(p, new, uv, T):
    """The picture keeps its size on the bigger wall: each corner goes on as far in the picture as on the wall."""
    add, many = np.zeros_like(uv), np.zeros(len(p))
    for t in T:
        e = p[t[1:]] - p[t[0]]
        g = np.linalg.pinv(e) @ (uv[t[1:]] - uv[t[0]])
        size = np.linalg.norm(np.cross(*e)) + 1e-9
        for v in t:
            add[v] += size * ((new[v] - p[v]) @ g)
            many[v] += size
    return uv + add / np.maximum(many, 1e-12)[:, None]


def emptied():
    a = rpf9.open_path('levels.rpf/' + O.ARCHIVE + '.rpf')
    i = a.find(O.NAME, 2)
    r = Resource.from_decoded(a.data(i), a.ents[i][5], O.NAME)
    keep = {}
    for k, (at, P, T) in enumerate(O.parts(r)):
        stay = O.keep(k, P, T)
        keep[k] = stay
        for t in np.nonzero(~stay)[0]:
            w, = struct.unpack_from('<I', r.gfx, at + 4 * int(t))
            struct.pack_into('<I', r.gfx, at + 4 * int(t), w >> 21 << 21)
    O.close_front(r)
    return r, keep, struct.unpack_from('<2I', a.val(i, rpf9.LOCRSC))


def build():
    r, keep, words = emptied()
    d = W.Drawable(r.decoded(), len(r.sys), NAME)
    for k, stay in keep.items():
        g = d.geometry(k)
        P, T, raw = g['pos'].astype(float), g['tris'], g['raw']
        if not stay.any():
            continue
        T = T[stay]
        used, back = np.unique(T, return_inverse=True)
        T = back.reshape(-1, 3)
        old = P[used]
        new = stretch(old)
        rows = {}
        for slot, (fmt, b) in raw.items():
            if slot:
                per = D.FMT_SIZE[fmt]
                rows[slot] = np.frombuffer(b, 'u1').reshape(len(P), per)[used].copy()
        if raw[3][0] == 0x42:
            uv = rows[3].copy().view('<f4').reshape(-1, 2).astype(float)
            uv = carry(old, new, uv, T)
            if k == O.WALLS:
                where = {int(v): n for n, v in enumerate(used)}
                for corners, (x0, x1, z0, z1) in FRONT.items():
                    for v, (x, z) in zip(corners, ((x0, z0), (x0, z1), (x1, z1), (x1, z0))):
                        new[where[v]] = x, FRONT_Y, z
                        uv[where[v]] = x, 1.974 - z
            rows[3] = uv.astype('<f4')
        vb, ib = d.buf_bytes(d.geos[k]['vb']), d.buf_bytes(d.geos[k]['ib'])
        slots = D.model_to_slots(new, g['header']['mode'])
        base, step = D.fit_quantiser(slots)
        blob = W.encode_blob(vb, len(new), {s: v.tobytes() for s, v in rows.items()}, D.encode_positions(slots, base, step), base, step)
        nib, info = W.build_ib(ib, T, new)
        nib = bytearray(nib)
        for m in range(info['n']):       # a meshlet that is never hidden for its direction
            struct.pack_into('<2I', nib, 0x0C + 16 * m + 8, 0x007ff7ff, 0x000007ff)
        pad = lambda b: bytes(b) + bytes(-len(b) % 256)
        d.set_geometry(k, pad(blob), pad(nib), info, len(new), new)
    full, vs, gs = d.write()
    s = bytearray(full[:vs])
    lo, hi = np.array(BOX)
    struct.pack_into('<12f', s, 0x20, *((lo + hi) / 2), np.linalg.norm(hi - lo) / 2, *lo, 0, *hi, 0)
    return bytes(s) + full[vs:], vs, gs, words


def main(out):
    full, vs, gs, words = build()
    w0, w1 = vs | words[0] & 15, gs | words[1] & 15
    os.makedirs(out, exist_ok=True)
    with open(os.path.join(out, NAME + '.zdr'), 'wb') as f:
        f.write(b'RSC8' + struct.pack('<3I', 0x1F00 | (w0 & 15) << 4 | w1 & 15, w0, w1) + full)
    g = W.Drawable(full, vs, NAME)
    for k in range(len(g.geos)):
        q = g.geometry(k)
        print(k, len(q['tris']), q['pos'].min(0).round(2), q['pos'].max(0).round(2))
    print(NAME, vs, gs)


if __name__ == '__main__':
    main(sys.argv[1])
