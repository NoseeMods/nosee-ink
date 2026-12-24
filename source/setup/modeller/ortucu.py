"""K6: the game leaves out what lies behind a rough copy of the ground; one corner of that copy stands inside the shop.

usage: python ortucu.py <output folder>
Things in the back right corner of the shop came and went with the camera. The corner point is put below the floor, so the
game only leaves out a little less there; nothing else in the file changes. The result is game data and must never be published.
"""
import os, struct, sys
import rpf9

ARCHIVE, NAME, KIND = 'levels/americas/map/terrain/occlusion/generatedoccluders', 's01_e04_terrain_occluders', 73
AT, POINT, LOW = 23188, (1976.0, -160.0, 4.94), -0.72     # -0.72: the height of the next point of it towards the street


def main(out):
    a = rpf9.open_path('levels.rpf/' + ARCHIVE + '.rpf')
    i = a.find(NAME, KIND)
    b = bytearray(a.data(i))
    w0, w1 = struct.unpack_from('<2I', a.val(i, rpf9.LOCRSC))
    assert len(b) == (w0 & 0x7FFFFFF0) + (w1 & 0x7FFFFFF0)
    assert all(abs(p - q) < .01 for p, q in zip(struct.unpack_from('<3f', b, AT), POINT)), 'the game file is different'
    assert bytes(b).count(bytes(b[AT:AT + 12])) == 1
    struct.pack_into('<f', b, AT + 8, LOW)
    os.makedirs(out, exist_ok=True)
    with open(os.path.join(out, NAME + '.zmap'), 'wb') as f:
        f.write(b'RSC8' + struct.pack('<3I', 0x1F00 | (w0 & 15) << 4 | w1 & 15, w0, w1) + b)
    print(NAME, len(b), hex(w0), hex(w1))


if __name__ == '__main__':
    main(sys.argv[1])
