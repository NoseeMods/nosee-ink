"""Private scouting tool: collision files for four closed shops: no invisible box in the doorway, and a room
(floor, three walls, ceiling) behind it.
Reads the user's own game archive (read only) and writes loose copies for mods/stream."""
import os, struct, sys
import numpy as np
import rpf9

BASE = 'levels.rpf/levels/americas/map/environment/island_01/city/'
# archive, file, child, shape, middle of the box in the world (checked before anything is changed)
BOXES = [
    ('downtown_north/dn_merged', 'dn_21_4', 1, 1175, (-539.02, -115.20, 3.29)),
    ('suburbs_north/sn_merged', 'sn_44_0', 5, 11, (-1220.00, 683.65, 4.54)),
    ('downtown_south/ds_merged', 'ds_27_0', 1, 1376, (-1227.05, -1757.40, 4.34)),
    ('downtown_south/ds_merged', 'ds_27_1', 0, 0, (-1226.93, -1757.36, 4.34)),
    ('sb1/sb1_merged', 'sb_53_0', 2, 414, (1588.88, 527.02, 3.73)),
    ('sb2/sb2_merged', 'sb_40_11', 1, 1093, (1983.02, -150.62, 3.38)),
]

# Rooms go into the group that holds the real street floors (type flags 0x3E): the group of the doorway box (0x3C) is not
# seen by every ground check of the game. The new shapes copy the record of a real floor of that group.
# file -> list of (child, shape to copy, door point (floor height), direction into the shop)
ROOMS = {
    'dn_21_4': [(2, 2055, (-539.1, -115.2, 2.1), (-1.0, 0.0))],
    'sn_44_2': [(0, 1515, (-1220.1, 683.8, 3.3), (0.645, -0.764))],
    'ds_27_1': [(3, 3626, (-1226.9, -1757.4, 3.0), (-0.940, -0.342))],
    'sb_53_0': [(4, 8848, (1588.9, 527.0, 2.6), (-0.850, 0.527))],
    'sb_40_16': [(1, 69, (1981.055, -150.59, 1.83), (0.0, -1.0), None, (4.995, 8.6, 3.2))],  # the room of arac/oda_buyuk.py
}
# K3 only: the wide box closed the whole front, the window on both sides of the door stays solid.
WINDOWS = {'ds_27_0': (1, 1376, (-1226.9, -1757.4, 3.0), (-0.940, -0.342), [(-9, -1.1), (1.1, 9)])}
FOLDER = {'dn': 'downtown_north/dn_merged', 'sn': 'suburbs_north/sn_merged', 'ds': 'downtown_south/ds_merged', 'sb': 'sb1/sb1_merged', 'sb_40': 'sb2/sb2_merged'}
HALF, DEEP, HIGH = 2.45, 7.1, 2.95  # inside of the furnished model


def add_room(b, old, child, shape, door, inward, windows=None, size=(HALF, DEEP, HIGH)):
    """Adds boxes to one child. Arrays that grow are written again at the end of the file and pointed to;
    the search tree is binary and stored depth first (a node, its first child, its second child), so a new root gets
    the whole old tree as first child and the new shapes as second child. Every branch must have exactly two children:
    a third one is found by the body contacts but not by the ground check under the feet."""
    b = bytearray(b)
    u = lambda o, f='<Q', x=b: struct.unpack_from(f, x, o)[0]
    pt = lambda o: u(o) & 0xFFFFFFF
    c = pt(pt(0x70) + 8 * child)
    nv, npoly = u(c + 0xD0, '<I'), u(c + 0xD4, '<I')
    assert u(c + 0x84, '<I') == nv
    sc, ce = (np.array(struct.unpack_from('<3f', b, c + o)) for o in (0x90, 0xA0))
    lo, hi = np.array(struct.unpack_from('<3f', b, c + 0x30)), np.array(struct.unpack_from('<3f', b, c + 0x20))
    f = np.array([*inward, 0.0]) / np.hypot(*inward)
    side, up, o = np.array([f[1], -f[0], 0.0]), np.array([0, 0, 1.0]), np.array(door)
    T = 0.25
    HALF, DEEP, HIGH = size
    bottom = max(-0.3, lo[2] + 0.01 - door[2])
    assert windows or bottom < -0.08, 'no room for a floor'
    parts = [] if windows else [(-HALF - T, HALF + T, -0.05, DEEP + T, bottom, 0.0),          # floor
             (-HALF - T, -HALF, 0.15, DEEP + T, 0.0, HIGH), (HALF, HALF + T, 0.15, DEEP + T, 0.0, HIGH),
             (-HALF - T, HALF + T, DEEP, DEEP + T, 0.0, HIGH),              # back
             (-HALF - T, HALF + T, 0.15, DEEP + T, HIGH, HIGH + 0.2)]       # ceiling
    corners = lambda v: np.array(v) * sc + ce
    ref = corners([struct.unpack_from('<3h', old, pt(c + 0xB0) + 6 * i)
                   for i in struct.unpack_from('<4H', b, pt(c + 0x88) + 16 * shape + 4)])
    if windows:  # the wide box of the front is replaced by the two window pieces
        s, d = (ref - o) @ side, (ref - o) @ f
        z = ref[:, 2] - door[2]
        for a, e in windows:
            a, e = max(a, s.min()), min(e, s.max())
            if e - a > 0.1:
                parts.append((a, e, d.min(), d.max(), 0.0, z.max()))
    hand = lambda v: np.linalg.det(np.array([v[1] - v[0], v[2] - v[0], v[3] - v[0]]))
    verts, polys, boxes = [], [], []
    for s0, s1, d0, d1, z0, z1 in parts:
        at = lambda s, d, z: o + side * s + f * d + up * z
        v = np.array([at(s1, d1, z0), at(s0, d1, z1), at(s1, d0, z1), at(s0, d0, z0)])
        if hand(v) * hand(ref) < 0:
            v = v[[0, 2, 1, 3]]
        q = np.round((v - ce) / sc).astype(int)
        assert np.abs(q).max() <= 32767 and (v.min(0) > lo - 1e-3).all() and (v.max(0) < hi + 1e-3).all(), 'outside the file'
        k = nv + len(verts)
        rec = bytearray(b[pt(c + 0x88) + 16 * shape:][:16])
        struct.pack_into('<4H', rec, 4, k, k + 1, k + 2, k + 3)
        verts += [struct.pack('<3h', *x) for x in q]
        polys.append(bytes(rec))
        full = [at(s, d, z) for s in (s0, s1) for d in (d0, d1) for z in (z0, z1)]
        boxes.append((np.min(full, 0), np.max(full, 0)))

    def grow(at, size, extra):
        """Writes the array again at the end of the file with the new part behind it."""
        while len(b) % 16:
            b.append(0)
        new = len(b)
        s = pt(at)
        b.extend(b[s:s + size] + extra)
        struct.pack_into('<Q', b, at, 0x50000000 | new)

    kind = b[pt(c + 0x118) + shape]
    grow(c + 0x88, 16 * npoly, b''.join(polys))
    grow(c + 0xB0, 6 * nv, b''.join(verts))
    grow(c + 0x118, npoly, bytes([kind]) * len(polys))
    # which object of the map each shape belongs to: pairs of (object, how many)
    runs = u(c + 0x144, '<I')
    pairs = struct.unpack_from('<%dH' % runs, b, pt(c + 0x148))
    assert sum(pairs[1::2]) == npoly
    seen = 0
    for who, many in zip(pairs[::2], pairs[1::2]):
        seen += many
        if shape < seen:
            break
    grow(c + 0x148, 2 * runs, struct.pack('<2H', who, len(polys)))
    struct.pack_into('<I', b, c + 0x144, runs + 2)
    # search tree
    t = pt(c + 0x130)
    tc, inv = np.array(struct.unpack_from('<3f', b, t + 0x20)), np.array(struct.unpack_from('<3f', b, t + 0x30))
    n = u(t + 0x58, '<I')
    root = pt(t + 0x50)
    assert u(root + 12, '<h') == n and b[root + 14] == 0 and n < 30000
    def node(g, what, many):
        a = np.floor((np.min([x[0] for x in g], 0) - tc) * inv).astype(int) - 2
        e = np.ceil((np.max([x[1] for x in g], 0) - tc) * inv).astype(int) + 2
        return struct.pack('<6hHBB', *np.clip(a, -32768, 32767), *np.clip(e, -32768, 32767), what, many, 0)

    def branch(first, count):
        g = boxes[first:first + count]
        if count <= 4:
            return node(g, npoly + first, count)
        kids = branch(first, 4) + branch(first + 4, count - 4)
        return node(g, len(kids) // 16 + 1, 0) + kids

    new = branch(0, len(polys))
    total = 1 + n + len(new) // 16
    assert total < 32768
    top = bytearray(b[root:root + 16])
    struct.pack_into('<6h', top, 0, *[-32768] * 3, *[32767] * 3)
    struct.pack_into('<H', top, 12, total)
    while len(b) % 16:
        b.append(0)
    at = len(b)
    b.extend(bytes(top) + b[root:root + 16 * n] + new)
    struct.pack_into('<Q', b, t + 0x50, 0x50000000 | at)
    struct.pack_into('<2I', b, t + 0x58, total, total)
    for at in (0x84, 0xD0):
        struct.pack_into('<I', b, c + at, nv + len(verts))
    struct.pack_into('<I', b, c + 0xD4, npoly + len(polys))
    # The game loads a file as two pieces, split at the size rounded down to 64 KB, and no array may cross the split.
    # A size that is a whole number of 64 KB is one piece.
    b.extend(bytes(-len(b) % 0x10000))
    struct.pack_into('<I', b, pt(0x08) + 8, 1)
    return bytes(b)


def flatten(b, child, shape, middle):
    """Squashes one box to a 2 cm strip on the ground; it stays inside its old bounds, so the search tree still holds."""
    b = bytearray(b)
    u = lambda o, f='<Q': struct.unpack_from(f, b, o)[0]
    pt = lambda o: u(o) & 0xFFFFFFF
    c = pt(pt(0x70) + 8 * child)
    r = pt(c + 0x88) + 16 * shape
    assert b[c + 0x10] == 5 and b[r + 3] & 7 == 3, 'not a box'
    sc, ce = (np.array(struct.unpack_from('<3f', b, c + o)) for o in (0x90, 0xA0))
    at = [pt(c + 0xB0) + 6 * i for i in struct.unpack_from('<4H', b, r + 4)]
    v = np.array([struct.unpack_from('<3h', b, o) for o in at])
    assert np.abs((v * sc + ce).mean(0) - middle).max() < 0.05, 'the game file is different'
    low = v[:, 2].min()
    for o, z in zip(at, v[:, 2]):
        if z > low + 1000:
            struct.pack_into('<h', b, o + 4, int(low + round(0.02 / sc[2])))
    return bytes(b)


def main(out):
    os.makedirs(out, exist_ok=True)
    files = {name: arc for arc, name, *_ in BOXES}
    files.update({name: FOLDER.get(name[:5]) or FOLDER[name[:2]] for name in ROOMS})
    for name, arc in files.items():
        a = rpf9.open_path(BASE + arc + '.rpf')
        i = a.find(name, 6)
        w0, w1 = struct.unpack_from('<2I', a.val(i, rpf9.LOCRSC))
        b = old = a.data(i)
        assert len(old) == w0 & 0x7FFFFFF0
        for _, n, child, shape, middle in BOXES:
            if n == name:
                b = flatten(b, child, shape, middle)
        for room in ROOMS.get(name, []) + ([WINDOWS[name]] if name in WINDOWS else []):
            b = add_room(b, old, *room)
        w0 = len(b) | w0 & 15
        ver = 0x1F00 | (w0 & 15) << 4 | w1 & 15
        with open(os.path.join(out, name + '.zbn'), 'wb') as f:
            f.write(b'RSC8' + struct.pack('<3I', ver, w0, w1) + b)
        print(name, hex(len(old)), hex(len(b)))


if __name__ == '__main__':
    main(sys.argv[1])
