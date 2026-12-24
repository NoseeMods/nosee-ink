r"""Nosee Ink: the surface tattoos are put on, taken from the characters' own skin models -> govde.bin

The models are the ones worn in the game: upper body and legs read their own first UV set, the head set 0 (what the
baking of the skin draws into). The game's general tattoo projection model is not used, its sizes are up to 3 cm off.

Format: 'NINK', u32 version, then for Jason and for Lucia:
  u32 nv, u32 nt; nv x {f32 place[3], f32 normal[3], u32 category, u32 weld, f32 uv[6][2]}; nt x u32[3]
Category: 0 upper body, 1 legs, 2 head. Weld: the common number of the corners at one place.
Only reads the game's files; the result holds game data and must never be published.
"""
import struct

import numpy as np

import rpf9
from gta6imp import drawable as D
from gta6imp.rsc import Resource

AKIS = (3, 4, 14, 15, 16, 17)
BOS = -99.0


def bagli(n, a, b):
    """The islands of a graph: its n points and the edges a-b -> the number of its island for every point, in the order of their first point"""
    k = np.arange(n)
    while True:
        m = np.minimum(k[a], k[b]); y = k.copy()
        np.minimum.at(y, k[a], m); np.minimum.at(y, k[b], m)
        y = y[y]
        if (y == k).all():
            return np.unique(k, return_inverse=True)[1].ravel()
        k = y


def oku(ad, lod='+hi'):
    tur = next((p for p in ('player', 'hand') if ad.startswith(p)), ad[0])
    a = rpf9.open_path(f'packs.rpf/packs/base/models/metapeds_{tur}.rpf')
    i = a.find(ad + lod, 4)
    r = Resource.from_decoded(a.data(i), a.ents[i][5], ad + lod)
    bufs = D.find_buffers(r)
    P, T, U, n = [], [], [], 0
    for g in D.find_geometries(r, bufs):
        b = lambda k: bytes(r.gfx[bufs[g[k]].gfx_off:bufs[g[k]].gfx_off + bufs[g[k]].bytes])
        q = D.decode_geometry(b('vb'), b('ib'))
        nv = len(q['pos'])
        uv = np.full((nv, 6, 2), BOS)
        for k, s in enumerate(AKIS):
            b = q['raw'][s][1] if s in q['raw'] else b''
            if len(b) == nv * 4:
                uv[:, k] = np.frombuffer(b, '<i2').reshape(nv, 2) / 8192.0
            elif len(b) == nv * 8:
                uv[:, k] = np.frombuffer(b, '<f4').reshape(nv, 2)
        uv[(uv <= -4.5).any(2)] = BOS
        P.append(q['pos'].astype(float)); T.append(q['tris'].astype(int) + n); U.append(uv); n += nv
    return np.concatenate(P), np.concatenate(T), np.concatenate(U)


def kaynakla(P, tol=2e-4):
    return np.unique(np.round(P / tol).astype(np.int64), axis=0, return_inverse=True)[1].ravel()


def temizle(T, w):
    t = w[T]
    return T[(t[:, 0] != t[:, 1]) & (t[:, 1] != t[:, 2]) & (t[:, 0] != t[:, 2])]


def ayikla(P, T, u):
    """Üstüne dövme çizilemeyen adaları atar: tırnaklar resimde yer tutmaz; beldeki iki kenar şeridi öbür parçanın altında
    kalır ve resimde kolların yerini (gövde) ya da resmin dışını (bacak) gösterir."""
    k = np.unique(np.c_[kaynakla(P), np.round(u * 4096).astype(int)], axis=0, return_inverse=True)[1].ravel()[T]
    n = k.max() + 1
    e = np.concatenate([k[:, :2], k[:, 1:]])
    ada = bagli(n, e[:, 0], e[:, 1])[k[:, 0]]
    alan = np.linalg.norm(np.cross(P[T[:, 1]] - P[T[:, 0]], P[T[:, 2]] - P[T[:, 0]]), axis=1) / 2
    a, b = u[T[:, 1]] - u[T[:, 0]], u[T[:, 2]] - u[T[:, 0]]
    oran = np.sqrt(np.bincount(ada, alan) / np.maximum(np.bincount(ada, np.abs(a[:, 0] * b[:, 1] - a[:, 1] * b[:, 0]) / 2), 1e-12))  # metre / resim boyu
    iyi = (oran > .6) & (oran < 2) & (np.bincount(ada) > 200)
    return T[iyi[ada]]


def karakter(g, kafa):
    Ps, Ts, Us, Cs, n = [], [], [], [], 0
    for c, ad in enumerate((f'hand_{g}r1_000_nude_cull', f'feet_{g}r1_000_nude_cull', kafa)):
        P, T, U = oku(ad)
        T = temizle(T, kaynakla(P))
        if c < 2: T = ayikla(P, T, U[:, 1])
        Ps.append(P); Ts.append(T + n); Us.append(U); Cs.append(np.full(len(P), c)); n += len(P)
    P, T, U, C = map(np.concatenate, (Ps, Ts, Us, Cs))
    w = kaynakla(P) + 0
    _, w = np.unique(np.c_[w, C], axis=0, return_inverse=True)  # parçalar ayrı dokulara çizilir, aralarında kaynak yok
    w = w.ravel()
    fn = np.cross(P[T[:, 1]] - P[T[:, 0]], P[T[:, 2]] - P[T[:, 0]])
    for c in range(3):  # sarım yönü dışarı baksın
        m = C[T[:, 0]] == c
        o = P[T[m]].mean(1)
        if np.einsum('ij,ij->', o - o.mean(0), fn[m]) < 0:
            T[m] = T[m][:, [0, 2, 1]]; fn[m] *= -1
    _, yer = np.unique(np.round(P / 6e-4).astype(int), axis=0, return_inverse=True); yer = yer.ravel()
    N = np.zeros((yer.max() + 1, 3))
    for i in range(3):
        np.add.at(N, yer[T[:, i]], fn)
    N /= np.linalg.norm(N, axis=1, keepdims=True) + 1e-20
    uz = np.max([np.linalg.norm(P[T[:, i]] - P[T[:, i - 1]], axis=1) for i in range(3)], 0)
    kenar = max(np.linalg.norm(P[T[:, i]] - P[T[:, i - 1]], axis=1).max() for i in range(3))
    assert kenar < .08, f'gövde yırtık: {kenar:.2f} m kenar'
    v = np.zeros(len(P), dtype=[('p', '<f4', 3), ('n', '<f4', 3), ('c', '<u4'), ('w', '<u4'), ('u', '<f4', (6, 2))])
    v['p'], v['n'], v['c'], v['w'], v['u'] = P, N[yer], C, w, U
    return struct.pack('<2I', len(P), len(T)) + v.tobytes() + T.astype('<u4').tobytes()


def build(yol):
    veri = b'NINK' + struct.pack('<I', 1)
    veri += karakter('m', 'player_story000_01_head_mr1_cau_000_m') + karakter('f', 'player_story000_00_head_fr1_lat_000_m')
    with open(yol, 'wb') as f:
        f.write(veri)


if __name__ == '__main__':
    import sys
    rpf9.OYUN = sys.argv[1]
    build(sys.argv[2])
