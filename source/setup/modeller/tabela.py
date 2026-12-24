"""Nosee Ink's sign and window lettering: the logo as real 3D shape inside three models of the game nothing in the map uses.

usage: python tabela.py <output folder>
The models are read from the player's own game and keep their material, so the result holds game data and must never be
published; a release has to make them on the player's machine.
  LETTERS  glowing letters, faces and edges (the material of a lit screen)
  BOARD    the dark board behind them
  LED      the purple line round the board
  SIDE_BOARD, SIDE_LED   the same for the side wall
  CASE, CASE_LOGO        a dark case over the old projecting sign, glowing logo on both sides
  WALL     raised glowing letters straight on the wall of the second studio, no board
  PILLAR   the upright design in the same way, for the pillar in front of it
  WINDOW   flat lettering for a window, seen from both sides
Right is +x and the street is at -y, as for everything in DECOR.
"""
import os, struct, sys
import numpy as np
import rpf9
from gta6imp import drawable as D, writer as W

HERE = os.path.dirname(os.path.abspath(__file__))
MESH = np.load(os.path.join(HERE, 'logo.npz'))
P = 'levels/americas/props/'
LETTERS = ('le_screen_b_weazelnews_bg_center_screen', P + 'lighting/am_lights_emitters')
BOARD = ('dummy_lightrig_01', P + 'lighting/am_lights_misc')
LED = ('le_z_sb01_led_strip_01a', P + 'lighting/am_lights_emitters')   # a real LED strip: its light texture is plain white
WALL = ('le_screen_b_megamundo_screen_02', LETTERS[1])
WALL_WIDE, WALL_THICK = 2.8, 0.10
PILLAR = ('le_screen_b_megamundo_screen_03', LETTERS[1])
PILLAR_WIDE, PILLAR_THICK = 1.0, 0.04      # the flat face of the pillar is 1.10 wide
WINDOW = ('mint_gun_branding_06a', P + 'commercial/am_shop_gun')
WIDE, THICK = 3.7, 0.05             # letters: metres
BOARD_SIZE = (7.6, 0.10, 1.40)      # width, depth, height; its middle is 4 m above the origin
LED_THICK = 0.045
LED_REACH = 1.89                      # half the length of the strip piece: two of them make the line round the front board
SIDE_BOARD = ('prop_am_code_block_5x5', P + 'code/am_code')
CASE = ('prop_am_code_block_1x1', P + 'code/am_code')
CASE_LOGO = ('le_screen_b_megamundo_screen_01', LETTERS[1])
SIDE_SIZE = (4.05, 0.10, 1.40)      # the board on the side wall; the letters on it are LETTERS again
CASE_SIZE = (0.38, 1.64, 1.02)      # goes over the old sign that sticks out into the street
WINDOW_WIDE, WINDOW_MIDDLE = 0.94, -0.3
DIFFUSE, DETAIL, SURFACE, NORMAL = 0xc8e8c282, 0x2c8d7182, 0xc6f46e79, 0x1e77bf4c
WHITE = 0xa143d5bd1e222873
PLAIN, FLAT = 0xaa3eeff23a15dc75, 0x984614f3ca6c6fd5    # its ordinary surface and flat normal map
# Seen in the game: another texture written into a material is not shown, it comes out light grey. So the colours come from
# what the donors have themselves: the boards from the black field of the palette e017892000799099, the LED line from the
# two colour values of its material, the same ones the game's own neon signs carry their colour in.
BLACK_FIELD = (0.9, 0.3)
LIGHT = {0x7ab0fd74: (0.55, 0.22, 1.0), 0xb1b16aaf: (0.55, 0.22, 1.0), 0x5fcb8723: (1.5, 1.5, 1.5)}
# White with a touch of the purple. The game's own materials of this kind go from 1.0 to 4.0 (its exit signs).
GLOW = {0x7ab0fd74: (0.92, 0.84, 1.0), 0xb1b16aaf: (0.92, 0.84, 1.0), 0x5fcb8723: (3.5, 3.5, 3.5)}


def front(t, y):
    """Faces towards the street."""
    return np.stack([t[..., 0], np.full(t.shape[:2], y), t[..., 1]], -1)


def box(x0, x1, y0, y1, z0, z1):
    c = lambda x, y, z: (x, y, z)
    q = [(c(x0, y0, z0), c(x1, y0, z0), c(x1, y0, z1), c(x0, y0, z1)), (c(x1, y1, z0), c(x0, y1, z0), c(x0, y1, z1), c(x1, y1, z1)),
         (c(x0, y1, z0), c(x0, y0, z0), c(x0, y0, z1), c(x0, y1, z1)), (c(x1, y0, z0), c(x1, y1, z0), c(x1, y1, z1), c(x1, y0, z1)),
         (c(x0, y0, z1), c(x1, y0, z1), c(x1, y1, z1), c(x0, y1, z1)), (c(x0, y1, z0), c(x1, y1, z0), c(x1, y0, z0), c(x0, y0, z0))]
    return np.array([t for a, b, d, e in q for t in ((a, b, d), (a, d, e))], float)


def letters_mesh():
    return MESH['letters']


def wall_mesh():
    return MESH['wall']


def pillar_mesh():
    return MESH['pillar']


def board_mesh(size=BOARD_SIZE, middle=4):
    w, d, h = size
    x, z0, z1, f = w / 2, middle - h / 2, middle + h / 2, 0.05
    return np.concatenate([box(-x, x, 0, d, z0, z1),                 # the board, and a raised frame round it
                           box(-x, x, -.03, 0, z0, z0 + f), box(-x, x, -.03, 0, z1 - f, z1),
                           box(-x, -x + f, -.03, 0, z0 + f, z1 - f), box(x - f, x, -.03, 0, z0 + f, z1 - f)])


def led_mesh():
    """Half of the line round a board, a U lying on its side and open to the right; a second one turned by 180 degrees closes it.
    The two overlap on a shorter board, so one model does for both."""
    a, t, h = LED_REACH, LED_THICK, BOARD_SIZE[2] - .04
    y = (-t / 2, t / 2)
    return np.concatenate([box(-a, a + .01, *y, 0, t), box(-a, a + .01, *y, h - t, h), box(-a, -a + t, *y, t, h - t)])


def case_mesh():
    w, d, h = CASE_SIZE
    return box(-w / 2, w / 2, -d / 2, d / 2, -h / 2, h / 2)


def case_logo_mesh():
    return MESH['case_logo']


def window_mesh():
    return MESH['window']


def materials(s):
    ptr = lambda o: struct.unpack_from('<Q', s, o)[0] & 0xFFFFFFF
    i = s.find(b'atem')
    while i >= 0:
        sh = i - 4
        pt, tx = ptr(sh + 32), ptr(sh + 16)
        yield {struct.unpack_from('<I', s, pt + 8 + 8 * k)[0]: tx + 8 * (struct.unpack_from('<I', s, pt + 12 + 8 * k)[0] >> 2) for k in range(s[pt + 1])}
        i = s.find(b'atem', i + 4)


def constants(s):
    """The values of each material: name of the value -> its place."""
    word = lambda o: struct.unpack_from('<I', s, o)[0]
    ptr = lambda o: struct.unpack_from('<Q', s, o)[0] & 0xFFFFFFF
    i = s.find(b'atem')
    while i >= 0:
        sh = i - 4
        pt = ptr(sh + 32)
        yield {'sabit': ptr(ptr(sh + 8)), 'par': {word(pt + 8 + 8 * k): word(pt + 12 + 8 * k) for k in range(s[pt + 1], s[pt + 4])}}
        i = s.find(b'atem', i + 4)


def read(name, archive):
    a = rpf9.open_path('levels.rpf/' + archive + '.rpf')
    i = a.find(name, 2)
    return a.data(i), a.ents[i][5], struct.unpack_from('<2I', a.val(i, rpf9.LOCRSC))


def build(which, tri, textures, out, uv=(0.5, 0.5), values={}, source=None):
    """source: the model the material comes from, when it is not the one whose name the result carries."""
    name, archive = which
    own = read(name, archive)[0]
    data, size, words = read(*(source or which))
    d = W.Drawable(data, size, name)
    low = struct.unpack_from('<f', own, 0x38)[0]
    up = max(0, low - tri[..., 2].min())       # the lowest point of the model has to stay: a taller shape is moved up
    tri = tri + (0, 0, up)
    assert len(d.geos) == 1
    g = d.geos[0]
    vb, ib, old = d.buf_bytes(g['vb']), d.buf_bytes(g['ib']), d.geometry(0)
    n = np.cross(tri[:, 1] - tri[:, 0], tri[:, 2] - tri[:, 0])
    size_ = np.linalg.norm(n, axis=1)
    tri, n = tri[size_ > 1e-10], (n / np.maximum(size_, 1e-12)[:, None])[size_ > 1e-10]
    cell = np.floor(tri.mean(1) / 0.12).astype(int)                  # neighbours together: small meshlets
    order = np.lexsort((cell[:, 2], cell[:, 0], n[:, 1].round(1)))
    tri, n = tri[order], n[order]
    key = np.concatenate([tri.reshape(-1, 3).round(6), np.repeat(n, 3, 0).round(4)], 1)
    u, back = np.unique(key, axis=0, return_inverse=True)
    pos, nor, T = u[:, :3], u[:, 3:], back.reshape(-1, 3)
    nv = len(u)
    assert nv < 65536 and len(T) < 65536
    h = old['header']
    slots = D.model_to_slots(pos, h['mode'])
    base, step = D.fit_quantiser(slots)
    rows = {}
    spot = {0x28: struct.pack('<2h', *(round(8192 * v) for v in uv)), 0x42: struct.pack('<2f', *uv)}
    for slot, (fmt, raw) in old['raw'].items():
        per = D.FMT_SIZE[fmt]
        rows[slot] = {2: lambda: D.octa_encode(nor).tobytes(), 1: lambda: b'\xff' * 4 * nv, 12: lambda: b'\xff' * 4 * nv,
                      3: lambda: spot[fmt] * nv, 4: lambda: spot[fmt] * nv}[slot]()
        assert len(rows[slot]) == per * nv
    blob = W.encode_blob(vb, nv, rows, D.encode_positions(slots, base, step), base, step)
    nib, info = W.build_ib(ib, T, pos)
    nib = bytearray(nib)
    for k in range(info['n']):          # the two words of a meshlet that is never hidden for its direction (from the game's own sphere)
        struct.pack_into('<2I', nib, 0x0C + 16 * k + 8, 0x007ff7ff, 0x000007ff)
    pad = lambda b: bytes(b) + bytes(-len(b) % 256)                  # one donor has a third buffer that must stay on a multiple of 256
    d.set_geometry(0, pad(blob), pad(nib), info, nv, pos)
    full, vs, gs = d.write()
    s = bytearray(full[:vs])
    ptr = lambda o: struct.unpack_from('<Q', s, o)[0] & 0xFFFFFFF
    for m in list(materials(bytes(s))):
        for slot, key_ in textures.items():
            at = m[slot]
            if key_ is None:
                struct.pack_into('<Q', s, at, 0)
            else:
                k = ptr(ptr(at) + 0x30)
                assert struct.unpack_from('<I', s, k - 16)[0] == 6
                struct.pack_into('<Q', s, k + 8, key_)
    for m in constants(bytes(s)) if values else ():
        for name_, v in values.items():
            at = m['par'][name_]
            assert at >> 22 == 3
            struct.pack_into('<3f', s, m['sabit'] + (at >> 8 & 0x3fff), *v)
    lo, hi = pos.min(0), pos.max(0)
    # the box of the whole model (all three donors keep it at 0x20) grows to hold the new shape; its lowest point stays
    f = np.array(struct.unpack_from('<12f', own, 0x20))
    a, b = np.minimum(f[4:7], lo), np.maximum(f[8:11], hi)
    assert abs(a[2] - low) < 1e-6, 'lowest point moved'
    struct.pack_into('<12f', s, 0x20, *((a + b) / 2), max(f[3], np.linalg.norm(b - a) / 2), *a, 0, *b, 0)
    w0, w1 = vs | words[0] & 15, gs | words[1] & 15
    os.makedirs(out, exist_ok=True)
    with open(os.path.join(out, name + '.zdr'), 'wb') as o:
        o.write(b'RSC8' + struct.pack('<3I', 0x1F00 | (w0 & 15) << 4 | w1 & 15, w0, w1) + bytes(s) + full[vs:])
    print(name, 'ucgen', len(T), 'kose', nv, 'obek', info['n'], 'kutu', lo.round(3), hi.round(3), 'boy', len(s), gs, 'en alt %.4f yukari %.4f' % (low, up))


def main(out):
    build(LETTERS, letters_mesh(), {DIFFUSE: WHITE}, out)
    build(BOARD, board_mesh(BOARD_SIZE, 0), {}, out, BLACK_FIELD)
    build(LED, led_mesh(), {}, out, values=LIGHT)
    build(SIDE_BOARD, board_mesh(SIDE_SIZE, 0), {}, out, BLACK_FIELD)
    build(CASE, case_mesh(), {}, out, BLACK_FIELD)
    build(CASE_LOGO, case_logo_mesh(), {DIFFUSE: WHITE}, out)
    build(WALL, wall_mesh(), {}, out, values=GLOW, source=LED)          # a material that gives light, not the one of a screen
    build(PILLAR, pillar_mesh(), {}, out, values=GLOW, source=LED)
    build(WINDOW, window_mesh(), {DIFFUSE: WHITE, SURFACE: PLAIN, NORMAL: FLAT}, out)


if __name__ == '__main__':
    main(sys.argv[1])
