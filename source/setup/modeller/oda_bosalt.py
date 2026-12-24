"""Empties the furnished "fake" tattoo shop model: floor, walls, ceiling and the cornice stay, the furniture goes.

usage: python oda_bosalt.py <output folder>
The model is read from the player's own game. Nothing moves in the file: triangles that go are written with three
equal corners, so they have no area. The result holds game data and must never be published.
"""
import os, struct, sys
import numpy as np
import rpf9
from gta6imp import drawable as D
from gta6imp.rsc import Resource

NAME = 'prefab_am_fakeint_tattoo_5m'
ARCHIVE = 'levels/americas/props/building/am_fake_int'
SHELL = (1, 2, 3)     # near model: floor, walls, ceiling
CORNICE = 7           # near model: the piece that also holds the cornice (everything of it above 2.85 m along the walls)
WALLS = 2
# The shop front has no inside faces. Five squares of the walls piece nobody sees (ends, top and underside of the
# skirting) become its inside: x from, x to, height from, height to, measured on the front of K2.
FRONT = {(0, 1, 2, 3): (-2.482, -1.05, 0.001, 0.45), (25, 26, 27, 28): (1.07, 2.538, 0.001, 0.45),
         (45, 46, 47, 48): (-2.482, -2.23, 0.45, 2.75), (49, 50, 51, 52): (2.27, 2.535, 0.45, 2.75),
         (4, 5, 6, 7): (-2.482, 2.53, 2.75, 2.946)}
FRONT_Y = 0.012
FAR = 10              # far model: room and furniture in one piece


def parts(r):
    bufs = D.find_buffers(r)
    out = []
    for g in D.find_geometries(r, bufs):
        cut = lambda k: bytes(r.gfx[bufs[g[k]].gfx_off:bufs[g[k]].gfx_off + bufs[g[k]].bytes])
        vb, ib = cut('vb'), cut('ib')
        h = D.parse_blob_header(vb)
        P = D.slots_to_model(D.decode_positions(vb, h)[0], h['mode'])
        T, m = D.decode_meshlets(ib, h['nv'])
        out.append((bufs[g['ib']].gfx_off + 12 + 16 * m['n'], P, T))
    return out


def keep(k, P, T):
    """Which triangles of part k belong to the room itself."""
    v = P[T]
    if k in SHELL:
        return np.ones(len(T), bool)
    lo, hi = v.min(1), v.max(1)
    wall = (lo[:, 0] < -2.36) & (hi[:, 0] < -2.36) | (lo[:, 0] > 2.42) | (lo[:, 1] > 7.0) | (hi[:, 1] < 0.1)
    cornice = (lo[:, 2] > 2.85) & (wall | (hi[:, 0] - lo[:, 0] > 4.8) | (hi[:, 1] - lo[:, 1] > 6.8))
    if k == CORNICE:
        return cornice
    if k == FAR:
        flat = hi - lo < 0.025
        e = lambda axis, at: flat[:, axis] & (abs(lo[:, axis] - at) < 0.02)
        size = hi - lo
        shell = (e(2, 0) | e(2, 2.95)) & (size[:, :2].max(1) > 1) | (e(0, -2.48) | e(0, 2.53)) & (size[:, 1:].max(1) > 1) \
            | (e(1, 0) | e(1, 7.12)) & (size[:, [0, 2]].max(1) > 1)
        return shell | cornice
    return np.zeros(len(T), bool)


def close_front(r):
    """Moves the corners of the FRONT squares; colour, wall texture and shading come from the wall next to them."""
    bufs = D.find_buffers(r)
    b = bufs[D.find_geometries(r, bufs)[WALLS]['vb']]
    vb = bytearray(r.gfx[b.gfx_off:b.gfx_off + b.bytes])
    h = D.parse_blob_header(bytes(vb))
    at = {s[0]: s[1] for s in h['sections']}
    assert h['nv'] == 53 and h['mode'] == 2
    up = D.octa_encode(np.array([[0.0, 1.0, 0.0]]))[0]
    for corners, (x0, x1, z0, z1) in FRONT.items():
        for v, (x, z) in zip(corners, ((x0, z0), (x0, z1), (x1, z1), (x1, z0))):
            q = D.encode_positions(np.array([[x, FRONT_Y, z]]), h['base'], h['step'])[0]
            struct.pack_into('<Q', vb, 128 + 8 * v, int(q))
            struct.pack_into('<I', vb, at[2] + 4 * v, int(up))
            struct.pack_into('<2f', vb, at[3] + 8 * v, x, 1.974 - z)
            struct.pack_into('<2h', vb, at[4] + 4 * v, 5700, 6200)
            for s in (1, 12):
                vb[at[s] + 4 * v:at[s] + 4 * v + 4] = vb[at[s] + 4 * 33:at[s] + 4 * 33 + 4]
    r.gfx[b.gfx_off:b.gfx_off + b.bytes] = vb


def main(out):
    a = rpf9.open_path('levels.rpf/' + ARCHIVE + '.rpf')
    i = a.find(NAME, 2)
    r = Resource.from_decoded(a.data(i), a.ents[i][5], NAME)
    for k, (at, P, T) in enumerate(parts(r)):
        stay = keep(k, P, T)
        for t in np.nonzero(~stay)[0]:
            w, = struct.unpack_from('<I', r.gfx, at + 4 * int(t))
            struct.pack_into('<I', r.gfx, at + 4 * int(t), w >> 21 << 21)
        print(k, 'kalan', int(stay.sum()), '/', len(T))
    close_front(r)
    w0, w1 = struct.unpack_from('<2I', a.val(i, rpf9.LOCRSC))
    assert w0 & 0x7FFFFFF0 == len(r.sys) and w1 & 0x7FFFFFF0 == len(r.gfx)
    os.makedirs(out, exist_ok=True)
    with open(os.path.join(out, NAME + '.zdr'), 'wb') as f:
        f.write(b'RSC8' + struct.pack('<3I', 0x1F00 | (w0 & 15) << 4 | w1 & 15, w0, w1) + r.decoded())


if __name__ == '__main__':
    main(sys.argv[1])
