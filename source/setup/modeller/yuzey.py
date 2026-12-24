"""Floors, walls and ceilings for the studios, to be chosen in the running game.

usage: python yuzey.py <output folder>     also prints the table SKINS for nosee_kesif.luau
Each surface is plain new geometry with the material of a floor or wall of the game's own interiors, written under the name
of a model nothing in the map uses. The textures come with the material. The result holds game data and must never be published.
Metres, measured from the middle of the front on the floor: x to the right, y into the shop.
One slab serves both studios as floor or ceiling: the big room takes two side by side, so its picture repeats exactly over the
step between them; what is too long for the small room lies behind its back wall. Walls are made for each room.
"""
import os, struct, sys
import numpy as np
import rpf9
from gta6imp import drawable as D, writer as W
import oda_buyuk as B

I = 'levels/americas/interiors/'
LIGHTS = 'levels/americas/props/lighting/am_lights_emitters'
SLOD = 'levels/americas/props/batchslod/am_batchslod'
AHEAD = 0.006               # this far in front of the old surface
STEP, SLAB_X, SLAB_Y = 4.975, 5.02, 8.6
# label, piece of an interior, its archive, repeats of the picture per metre; the last word turns the picture by 90 degrees
FLOORS = [
    ('Ceviz parke', 'int_trl_3_gfa_bed_floor_2', I + 'instanced/int_trl_interiors', 0.333),
    ('Meşe parke', 'sb44_rfa_1b_details_ceiling_1', I + 'unique/sb1_interiors', 0.63),
    ('Gri parke', 'int_hse_5_gfa_liv_1_floor_1', I + 'instanced/int_hse_interiors', 0.667),
    ('Beyaz mermer', 'int_grg_6_marble_floor', I + 'instanced/int_grg_interiors', 0.333),
    ('Siyah mermer', 'bk04_aptf1boffice_marble_wall', I + 'unique/bk_interiors', 0.263),
    ('Siyah taş', 'int_grg_4_floor_high_end_01', I + 'instanced/int_grg_interiors', 0.667),
    ('Beton', 'int_off_2_room_floor', I + 'instanced/int_off_interiors', 0.333),
    ('Desenli karo', 'ds22_floor_pattern', I + 'instanced/int_del_interiors', 0.445),
]
CEILINGS = [
    ('Beyaz sıva', 'int_trl_5_gfa_ceiling_1', I + 'instanced/int_trl_interiors', 0.667),
    ('Beton', 'dn20_off1b_concrete_columns', I + 'unique/dn_interiors', 0.659),
    ('Siyah', 'int_grg8b_floor', I + 'instanced/int_grg_interiors', 0.667),
    ('Koyu ahşap', 'int_man_7_tv_panel_03_wood_tint', I + 'instanced/int_man_interiors', 0.667),
    ('Panel', 'int_abd_1_rt_office_suspceiling', I + 'instanced/int_abd_interiors', 0.667),
]
WALLS = [
    ('Beyaz sıva', 'int_hse_10_gfa_bed_2_wall_1', I + 'instanced/int_hse_interiors', 0.667),
    ('Beton', 'dn20_off1b_concrete_columns', I + 'unique/dn_interiors', 0.659),
    ('Gri sıva', 'fh_shl06_str_2_gfa_floor_set_1', None, 0.667),
    ('Siyah mermer', 'bk04_aptf1boffice_marble_wall', I + 'unique/bk_interiors', 0.263),
    ('Koyu ahşap', 'int_man_7_tv_panel_03_wood_tint', I + 'instanced/int_man_interiors', 0.667),
    ('Koyu çizgili', 'dn20_off1b_concrete_strips', I + 'unique/dn_interiors', 0.333),
    ('Beyaz tahta', 'nb_tpk05_ffd_1_wall_1', None, 0.6),
]
SLAB_NAMES = [('le_z_sb01_overhead_' + n, LIGHTS) for n in ('04a', '04b', '4a_dimez_01', '4a_dimez_02', '4b_dimez_01', '4b_dimez_02',
              '4a_bw_fb_01', '4a_bw_fb_02', '4b_bw_fb_01', '4b_bw_fb_02', '4a_bw_scroll_01', '4b_bw_scroll_01')] + [('prop_am_veh_cretacean_batch_slod', SLOD)]
SMALL_NAMES = [('prop_am_veh_%s_batch_slod' % n, SLOD) for n in ('torlan', 'dump', 'dibnah', 'yakuruna', 'fortune', 'calder')] + [('prefab_am_disrepboat_tarp_batch_slod', SLOD)]
BIG_NAMES = [(n, SLOD) for n in ('prop_am_crane_port_02c_batch_slod', 'prop_am_veh_216cstreamer_batch_slod', 'prop_am_veh_pontoon_batch_slod',
             'prop_am_veh_shamal_batch_slod', 'prop_am_billboard_pontoon_01a_batchslod', 'prop_trafficlight_duble_slod', 'prop_am_crane_port_02b_batch_slod')]
# left, right, depth, height, how deep the inside of the front stands, its pieces (x from, to, height from, to)
SMALL = (-2.482, 2.530, 7.107, 2.947, 0.012, [(-2.482, -1.05, 0, .45), (1.07, 2.53, 0, .45), (-2.482, -2.23, .45, 2.75), (2.27, 2.53, .45, 2.75), (-2.482, 2.53, 2.75, 2.947)])
BIG = (B.LEFT, 5.036, 8.592, B.HIGH, B.FRONT_Y, [(max(a, B.LEFT), min(b, 5.036), max(c, 0) if c > .01 else 0, d) for a, b, c, d in B.FRONT.values()])
ARCHIVES = {'fh_shl06_str_2_gfa_floor_set_1': 'levels/americas/interiors/unique/fh_shl_interiors', 'nb_tpk05_ffd_1_wall_1': 'levels/americas/interiors/unique/nb_tpk_interiors'}


def sheet(corner, a, b, normal, uv):
    """A flat piece from corner along a and b in squares of about a metre; uv(points) gives the place in the picture."""
    corner, a, b = (np.array(v, float) for v in (corner, a, b))
    n, m = (max(1, int(np.ceil(np.linalg.norm(v)))) for v in (a, b))
    p = np.array([corner + a * i / n + b * j / m for j in range(m + 1) for i in range(n + 1)])
    q = [(j * (n + 1) + i, j * (n + 1) + i + 1, (j + 1) * (n + 1) + i + 1, (j + 1) * (n + 1) + i) for j in range(m) for i in range(n)]
    t = np.array([x for w in q for x in ((w[0], w[1], w[2]), (w[0], w[2], w[3]))])
    if np.dot(np.cross(a, b), normal) < 0:
        t = t[:, ::-1]
    return p, np.repeat(np.array([normal], float), len(p), 0), uv(p), t


def join(parts):
    out, at = [[], [], [], []], 0
    for p, n, u, t in parts:
        for o, v in zip(out, (p, n, u, t + at)):
            o.append(v)
        at += len(p)
    return [np.concatenate(v) for v in out]


def slab(scale, up):
    s = max(1, round(scale * STEP)) / STEP          # a whole number of pictures from one slab to the next
    return join([sheet((-SLAB_X / 2, -SLAB_Y / 2, 0), (SLAB_X, 0, 0), (0, SLAB_Y, 0), (0, 0, up), lambda p: np.stack([p[:, 1] * s, p[:, 0] * s], 1))])


def walls(room, scale):
    left, right, deep, high, front, pieces = room
    k, mid = AHEAD, (left + right) / 2
    u = lambda axis, sign, c: lambda p: np.stack([(p[:, axis] - c) * sign * scale, (high / 2 - p[:, 2]) * scale], 1)
    out = [sheet((left + k, 0, 0), (0, deep, 0), (0, 0, high), (1, 0, 0), u(1, 1, deep / 2)), sheet((right - k, 0, 0), (0, deep, 0), (0, 0, high), (-1, 0, 0), u(1, -1, deep / 2)),
           sheet((left, deep - k, 0), (right - left, 0, 0), (0, 0, high), (0, -1, 0), u(0, 1, mid))]
    out += [sheet((a, front + k, c), (b - a, 0, 0), (0, 0, d - c), (0, 1, 0), u(0, -1, mid)) for a, b, c, d in pieces]
    return join(out)


def usual(raw, per):
    v, n = np.unique(np.frombuffer(raw, 'u1').reshape(-1, per), axis=0, return_counts=True)
    return v[n.argmax()].tobytes()


def read(name, archive):
    a = rpf9.open_path('levels.rpf/' + archive + '.rpf')
    i = a.find(name, 2)
    return a.data(i), a.ents[i][5], struct.unpack_from('<2I', a.val(i, rpf9.LOCRSC))


def build(material, archive, target, mesh, out):
    """Writes the mesh with that material under the target's name; returns where its middle lies from the origin, and its lowest point."""
    host = read(*target)[0]
    box = np.array(struct.unpack_from('<12f', host, 0x20))
    lo, hi = box[4:7], box[8:11]
    pos, nor, uv, T = mesh
    middle = (pos.min(0) + pos.max(0)) / 2
    pos = pos - middle + (lo + hi) / 2
    assert (pos.min(0) > lo - .01).all() and (pos.max(0) < hi + .01).all() or np.ptp(pos[:, 2]) < .001, (target[0], pos.min(0), pos.max(0), lo, hi)
    assert (pos.min(0)[:2] > lo[:2] - .01).all() and (pos.max(0)[:2] < hi[:2] + .01).all(), target[0]
    data, size, words = read(material, archive)
    d = W.Drawable(data, size, material)
    assert len(d.geos) == 1, material
    g, old = d.geos[0], d.geometry(0)
    vb, ib, h, nv = d.buf_bytes(g['vb']), d.buf_bytes(g['ib']), old['header'], len(pos)
    slots = D.model_to_slots(pos, h['mode'])
    base, step = D.fit_quantiser(slots)

    def picture(fmt, v):
        if fmt == 0x42:
            return v.astype('<f4').tobytes()
        assert fmt == 0x28 and np.abs(v).max() < 3.99, (material, np.abs(v).max())
        return np.round(v * 8192).astype('<i2').tobytes()
    rows = {}
    for slot, (fmt, raw) in old['raw'].items():
        if slot == 2:
            rows[slot] = D.octa_encode(nor).tobytes()
        elif slot == 3:
            rows[slot] = picture(fmt, uv)
        elif slot == 4 and 'uv0' in old:
            # the second place in the picture follows the first one where it does in the donor, otherwise it stays at one spot
            n = len(old['pos'])
            v = np.frombuffer(raw, '<f4' if fmt == 0x42 else '<i2').reshape(n, 2) / (1 if fmt == 0x42 else 8192)
            A = np.c_[old['uv0'], np.ones(n)]
            fit, *_ = np.linalg.lstsq(A, v, rcond=None)
            follows = np.abs(A @ fit - v).max() < .02 and np.abs(fit[:2]).max() > .01
            new = uv @ fit[:2] if follows else np.repeat(np.median(v, 0)[None], nv, 0)
            if fmt == 0x28 and np.abs(new).max() >= 3.99:
                new = np.repeat(np.median(v, 0)[None], nv, 0)
            rows[slot] = picture(fmt, new)
        else:
            rows[slot] = usual(raw, D.FMT_SIZE[fmt]) * nv
        assert len(rows[slot]) == D.FMT_SIZE[fmt] * nv
    blob = W.encode_blob(vb, nv, rows, D.encode_positions(slots, base, step), base, step)
    nib, info = W.build_ib(ib, T, pos)
    nib = bytearray(nib)
    for m in range(info['n']):           # a meshlet that is never hidden for its direction
        struct.pack_into('<2I', nib, 0x0C + 16 * m + 8, 0x007ff7ff, 0x000007ff)
    pad = lambda b: bytes(b) + bytes(-len(b) % 256)
    d.set_geometry(0, pad(blob), pad(nib), info, nv, pos)
    full, vs, gs = d.write()
    s = bytearray(full[:vs])
    struct.pack_into('<12f', s, 0x20, *box)
    w0, w1 = vs | words[0] & 15, gs | words[1] & 15
    os.makedirs(out, exist_ok=True)
    with open(os.path.join(out, target[0] + '.zdr'), 'wb') as f:
        f.write(b'RSC8' + struct.pack('<3I', 0x1F00 | (w0 & 15) << 4 | w1 & 15, w0, w1) + bytes(s) + full[vs:])
    return middle - (lo + hi) / 2, lo[2]


def main(out):
    names = iter(SLAB_NAMES)
    row = lambda label, *at: '        { "%s"%s },' % (label, ''.join(', { "%s", %.4f, %.4f, %.4f, %.4f }' % (n, *o, low) for n, o, low in at))
    text = ['local SKINS = {', '    zemin = {']
    for title, kind, up in (('zemin', FLOORS, 1), ('tavan', CEILINGS, -1)):
        if title == 'tavan':
            text += ['    },', '    tavan = {']
        for label, piece, arc, scale in kind:
            t = next(names)
            o, low = build(piece, arc, t, slab(scale, up), out)
            text.append(row(label, (t[0], o, low)))
    text += ['    },', '    duvar = {']
    for (label, piece, arc, scale), small, big in zip(WALLS, SMALL_NAMES, BIG_NAMES):
        at = [(t[0], *build(piece, arc or ARCHIVES[piece], t, walls(room, scale), out)) for t, room in ((small, SMALL), (big, BIG))]
        text.append(row(label, *at))
    print('\n'.join(text + ['    },', '}']))


if __name__ == '__main__':
    main(sys.argv[1])
