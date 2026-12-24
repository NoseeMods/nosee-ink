"""Clears the front of closed shop K6 (the second studio): lettering, stickers, the CLOSED and the hanging sign, the
blinds of the door and the windows and the string of lights behind the glass.

usage: python vitrin.py <output folder>
The two building models are read from the player's own game. Nothing moves in the files: triangles that go are written
with three equal corners, so they have no area. The result holds game data and must never be published.
"""
import os, struct, sys
import numpy as np
import rpf9
from gta6imp.rsc import Resource
from oda_bosalt import parts

ARCHIVE = 'levels/americas/map/environment/island_01/city/sb2/sb2_merged'
DOOR = np.array((1981.1, -150.59, 1.83))    # middle of the front, on the floor; x to the west, y into the shop
# model -> its place in the map (it is not turned), {part: (triangles that must go, boxes: x, y, z from and to)}
FRONT = (-2.6, 2.7, -0.2, 0.4)
GOES = {
    'sb_40_stowerbase_hd_shell': ((1976.61, -188.173, 9.8605), {7: (40, [(1.5, 2.35, 0, 0.4, 2.3, 2.9)]), 79: (8, [FRONT + (0.7, 1.6)]), 81: (325, [FRONT + (0.9, 3.0)]),
                                         86: (32, [FRONT + (1.2, 3.2)]),
                                         87: (108, [FRONT + (1.2, 3.25)])}),
    'sb_40_stowerbase_hd_dtl': ((1975.97, -187.657, 10.6422), {1: (1970, [(-2.7, 2.7, 0, 0.4, 2.5, 3.2)]), 2: (22, [(-2.7, 2.7, 0, 0.4, 2.5, 3.2)]), 48: (752, [(-2.7, 2.7, 0, 0.4, 2.5, 3.2)]),
                                       49: (8, [FRONT + (2.8, 3.2)])}),
}


def main(out):
    a = rpf9.open_path('levels.rpf/' + ARCHIVE + '.rpf')
    os.makedirs(out, exist_ok=True)
    for name, (place, goes) in GOES.items():
        i = a.find(name, 2)
        r = Resource.from_decoded(a.data(i), a.ents[i][5], name)
        size = len(r.decoded())
        for k, (at, P, T) in enumerate(parts(r)):
            if k not in goes:
                continue
            must, boxes = goes[k]
            v = P.astype(float) + place - DOOR
            v[:, :2] *= -1
            v = v[T]
            lo, hi = v.min(1), v.max(1)
            go = np.zeros(len(T), bool)
            for x0, x1, y0, y1, z0, z1 in boxes:
                go |= (lo > (x0, y0, z0)).all(1) & (hi < (x1, y1, z1)).all(1)
            assert go.sum() == must, (name, k, int(go.sum()), must)
            for t in np.nonzero(go)[0]:
                w, = struct.unpack_from('<I', r.gfx, at + 4 * int(t))
                struct.pack_into('<I', r.gfx, at + 4 * int(t), w >> 21 << 21)
            print(name, k, 'giden', int(go.sum()), '/', len(T))
        w0, w1 = struct.unpack_from('<2I', a.val(i, rpf9.LOCRSC))
        assert w0 & 0x7FFFFFF0 == len(r.sys) and w1 & 0x7FFFFFF0 == len(r.gfx) and len(r.decoded()) == size
        with open(os.path.join(out, name + '.zdr'), 'wb') as f:
            f.write(b'RSC8' + struct.pack('<3I', 0x1F00 | (w0 & 15) << 4 | w1 & 15, w0, w1) + r.decoded())


if __name__ == '__main__':
    main(sys.argv[1])
