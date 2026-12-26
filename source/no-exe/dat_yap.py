r"""One time, on the developer's machine: hazir\nosee_ink.dat, everything the mod brings in one file (eklenti\paket.h).
Nothing of the game goes in: the studios are only a list of differences (fark_yap.py)."""
import os, struct, subprocess, zlib
H = os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), 'hazir'); W = os.path.join(H, '..', 'eklenti', 'cikti')
listed = {l.split('|')[0] for l in open(H + '/tasarimlar.txt', encoding='utf-8')}
lines = []
for n in ('tasarimlar.txt', 'oyun_desenleri.txt', 'nosee_ink.ttpf', 'studyo.fark'):
    b = open(f'{H}/{n}', 'rb').read(); p = f'{W}/{n}.z'; open(p, 'wb').write(struct.pack('<I', len(b)) + zlib.compress(b, 9)); lines.append(f'1|{n}|{p}')
for n in sorted(os.listdir(H + '/maske')):
    if n.rsplit('.', 1)[0] in listed: lines.append(f'{2 if n.endswith(".gri") else 3}|{n}|{H}/maske/{n}')
open(W + '/dat.txt', 'w', encoding='utf-8', newline='\n').write('\n'.join(lines) + '\n')
raise SystemExit(subprocess.run([W + '/dat_yap.exe', W + '/dat.txt', H + '/nosee_ink.dat']).returncode)
