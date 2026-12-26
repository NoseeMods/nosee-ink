r"""One time, on the developer's machine: the studios as a list of differences -> hazir\studyo.fark

usage: python fark_yap.py [folder with models that setup.py made]
The setup program builds the studios with Python. The plugin cannot do that, so it gets a recipe instead: which files of the
game each model is put together from, which pieces are copied from them, and the bytes that are ours. Without the player's
own game the recipe is worth nothing. The entries the body surface is read from (govde.py) stand in it as well.

Format, all little endian:
  'NFRK', u32 version, u32 sources, u32 models, u32 bytes of our own
  source: char archive[24]; u64 name of the archive inside it; u64 name of the entry; u32 kind, u32 size, u32 crc32
  model:  char name[64]; u32 size, u32 crc32, u32 pieces, then for each piece u32 source (all ones: ours), u32 from, u32 length
  our own bytes, in the order they are used
"""
import os, struct, sys, tempfile, zlib
KOK = os.path.dirname(os.path.dirname(os.path.abspath(__file__))); sys.path.insert(0, os.path.join(KOK, 'kurucu', 'modeller'))
import rpf9
GAME = open(r'D:\LMB\bin\nosee_ink\oyun.txt', encoding='utf-8').read().strip()
OWN, GRAM = 0xFFFFFFFF, 16
used = []


def watch():
    """Notes every entry the build reads."""
    opened, data = rpf9.open_path, rpf9.Rpf.data
    def open_path(p):
        a = opened(p); a.came = p.replace('\\', '/').split('.rpf/'); return a
    def read(self, i):
        d = data(self, i); e = self.ents[i]; k = (self.came[0] + '.rpf', rpf9.name64(self.came[1].removesuffix('.rpf')), e[0], e[4])
        if k not in [u[0] for u in used]: used.append((k, d))
        return d
    rpf9.open_path, rpf9.Rpf.data = open_path, read


def pieces(new, sources):
    """Greedy: the longest run at a place that is known; the same place as before is tried first."""
    seen = {}
    for s, d in sources:
        for i in range(0, len(d) - GRAM + 1, 4): seen.setdefault(d[i:i + GRAM], (s, i))
    by = dict(sources); out, own, i, start, near = [], bytearray(), 0, 0, None
    def length(s, j, i):
        d, n = by[s], 0; most = min(len(d) - j, len(new) - i); step = 4096
        while n < most:
            k = min(step, most - n)
            if d[j + n:j + n + k] == new[i + n:i + n + k]: n += k; step *= 2
            elif k == 1: break
            else: step = max(1, k // 2)
        return n
    def flush(to):
        if to > start: out.append((OWN, len(own), to - start)); own.extend(new[start:to])
    while i < len(new):
        best = (0, None, 0)
        for c in (near and (near[0], i + near[1]), seen.get(new[i:i + GRAM])):
            if c and 0 <= c[1] < len(by[c[0]]):
                n = length(*c, i)
                if n > best[0]: best = (n, *c)
        if best[0] >= GRAM:
            n, s, j = best
            flush(i); out.append((s, j, n)); near = (s, j - i); i += n; start = i
        else: i += 1
    flush(len(new))
    return out, bytes(own)


def main():
    rpf9.OYUN = GAME; watch()
    import studyolar
    made = tempfile.mkdtemp()
    quiet, sys.stdout = sys.stdout, open(os.devnull, 'w')
    try: studyolar.build(made)
    finally: sys.stdout = quiet
    rooms = len(used); models, own, total = b'', b'', 0
    for n in sorted(os.listdir(made)):
        new = open(os.path.join(made, n), 'rb').read()
        if len(sys.argv) > 1: assert open(os.path.join(sys.argv[1], n), 'rb').read() == new, n
        p, o = pieces(new, [(i, d) for i, (_, d) in enumerate(used[:rooms])])
        back = b''.join((o if s == OWN else used[s][1])[a:a + k] for s, a, k in p); assert back == new, n
        models += struct.pack('<64s3I', n.encode(), len(new), zlib.crc32(new), len(p)) + b''.join(struct.pack('<3I', s, a + (len(own) if s == OWN else 0), k) for s, a, k in p)
        own += o; total += 1; print(f'{n:52}{len(new):9} bytes, {len(p):5} pieces, ours {len(o)}')
    body = []
    for g, head in (('m', 'player_story000_01_head_mr1_cau_000_m'), ('f', 'player_story000_00_head_fr1_lat_000_m')):
        for name in (f'hand_{g}r1_000_nude_cull', f'feet_{g}r1_000_nude_cull', head):
            tur = next((q for q in ('player', 'hand') if name.startswith(q)), name[0])
            a = rpf9.open_path(f'packs.rpf/packs/base/models/metapeds_{tur}.rpf'); i = a.find(name + '+hi', 4); d = a.data(i)
            body.append(((('packs.rpf'), rpf9.name64(f'packs/base/models/metapeds_{tur}'), a.ents[i][0], 4), d))
    sources = b''.join(struct.pack('<24s2Q3I', k[0].encode(), k[1], k[2], k[3], len(d), zlib.crc32(d)) for k, d in body + used[:rooms])
    # the body's six come first, so the numbers of the others move up
    fixed, at = bytearray(models), 0
    while at < len(fixed):
        n = struct.unpack_from('<I', fixed, at + 72)[0]; at += 76
        for _ in range(n):
            s = struct.unpack_from('<I', fixed, at)[0]
            if s != OWN: struct.pack_into('<I', fixed, at, s + 6)
            at += 12
    out = b'NFRK' + struct.pack('<4I', 1, rooms + 6, total, len(own)) + sources + bytes(fixed) + own
    open(os.path.join(KOK, 'hazir', 'studyo.fark'), 'wb').write(out)
    print(rooms, 'entries of the game,', total, 'models,', len(out), 'bytes, packed', len(zlib.compress(out, 9)))


if __name__ == '__main__':
    main()
