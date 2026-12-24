"""Makes every model, collision and map file of the two studios from the player's own game.

build(folder) writes them and returns the names. The results hold game data and must never be published.
"""
import os, struct
import numpy as np
import kapi_ac, oda_bosalt, oda_buyuk, ortucu, tabela, vitrin, yuzey
from gta6imp import writer as W

SLOD = yuzey.SLOD
# The small room under a name of its own: the game's furnished model also stands in other shops.
ROOM = 'prop_am_veh_dump_batch_slod'
FLOOR, CEILING = 'prop_am_veh_torlan_batch_slod', 'prop_am_veh_fortune_batch_slod'
WALL_SMALL, WALL_BIG = 'prop_am_veh_dibnah_batch_slod', 'prop_am_veh_pontoon_batch_slod'


def small_room(out):
    """The emptied room as it is, moved so that it lies in the middle of the box the game knows for that name."""
    box = np.array(struct.unpack_from('<12f', yuzey.read(ROOM, SLOD)[0], 0x20))
    r, keep, words = oda_buyuk.emptied()
    d = W.Drawable(r.decoded(), len(r.sys), ROOM)
    used = np.concatenate([d.geometry(k)['pos'][np.unique(d.geometry(k)['tris'][s])] for k, s in keep.items() if s.any()])
    shift = ((used.min(0) + used.max(0)) / 2 - (box[4:7] + box[8:11]) / 2).round(4)
    old = oda_buyuk.stretch, oda_buyuk.carry, oda_buyuk.FRONT, oda_buyuk.NAME, oda_buyuk.BOX
    try:
        oda_buyuk.stretch, oda_buyuk.carry, oda_buyuk.FRONT = lambda p: p - shift, lambda p, new, uv, T: uv, {}
        oda_buyuk.NAME, oda_buyuk.BOX = ROOM, (box[4:7], box[8:11])
        oda_buyuk.main(out)
    finally:
        oda_buyuk.stretch, oda_buyuk.carry, oda_buyuk.FRONT, oda_buyuk.NAME, oda_buyuk.BOX = old
    assert (used.min(0) - shift > box[4:7] - .01).all() and (used.max(0) - shift < box[8:11] + .01).all(), 'the room is bigger than its box'
    return shift, box[6]


def build(out):
    os.makedirs(out, exist_ok=True)
    before = set(os.listdir(out))
    places = {'room': (ROOM, *small_room(out))}
    oda_buyuk.main(out)
    pick = lambda table, label: next(t for t in table if t[0] == label)
    for key, table, label, name, up in (('floor', yuzey.FLOORS, 'Siyah mermer', FLOOR, 1), ('ceiling', yuzey.CEILINGS, 'Siyah', CEILING, -1)):
        _, piece, archive, scale = pick(table, label)
        places[key] = name, *yuzey.build(piece, archive, (name, SLOD), yuzey.slab(scale, up), out)
    _, piece, archive, scale = pick(yuzey.WALLS, 'Gri sıva')
    for key, name, room in (('wall_small', WALL_SMALL, yuzey.SMALL), ('wall_big', WALL_BIG, yuzey.BIG)):
        places[key] = name, *yuzey.build(piece, archive or yuzey.ARCHIVES[piece], (name, SLOD), yuzey.walls(room, scale), out)
    vitrin.main(out)
    ortucu.main(out)
    tabela.main(out)
    ours = ('sn_44_0', 'sn_44_2', 'sb_40_11', 'sb_40_16')              # only the two studios, not the other shops that were looked at
    kapi_ac.BOXES = [b for b in kapi_ac.BOXES if b[1] in ours]
    kapi_ac.ROOMS = {n: v for n, v in kapi_ac.ROOMS.items() if n in ours}
    kapi_ac.main(out)
    return places, sorted(set(os.listdir(out)) - before)


if __name__ == '__main__':
    import sys
    import rpf9
    rpf9.OYUN = sys.argv[1]
    places, names = build(sys.argv[2])
    for k, v in places.items():
        print(k, v[0], np.round(v[1], 4), round(float(v[2]), 4))
    print(len(names), 'files')
