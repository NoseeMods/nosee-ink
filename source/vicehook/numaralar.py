"""Writes the table of native numbers in nosee_ink_host.luau: every native our scripts call by name. python numaralar.py"""
import json, os, re
H = os.path.dirname(os.path.abspath(__file__)); V = {}
def walk(o):
    if isinstance(o, dict):
        if 'name' in o and 'hash' in o: V.setdefault(o['name'], set()).add(o['hash'])
        for v in o.values(): walk(v)
    elif isinstance(o, list):
        for v in o: walk(v)
walk(json.load(open('D:/GT6/vodka/profiles/natives.1.0.2.1.json', encoding='utf-8')))
ids = {int(x, 16) for x in re.findall(r'0x[0-9A-F]{16}', open('D:/Noseemods/Nosee Mod Menu/vicehook/src/sdk/abi/natives.txt').read())}
names = set()
for f in ('nosee_ink', 'nosee_ink_phone', 'nosee_ink_studio'):
    names |= set(re.findall(r'"([A-Z]+::[A-Z_0-9]+)"', open(f'{H}/../betik/{f}.luau', encoding='utf-8').read()))
p = H + '/nosee_ink_host.luau'; s = open(p, encoding='utf-8').read()
own = set(re.findall(r'\["(\w+::\w+)"\] =', s[s.index('local INSTEAD'):]))
rows = []
for n in sorted(names - own):
    if n.endswith('_PED_'): continue                       # the hands: made from two parts, answered by the host itself
    assert len(V.get(n, ())) == 1, n; h = next(iter(V[n])); assert int(h, 16) in ids, n
    rows.append(f'    ["{n}"] = "{h}",')
i = s.index('local NATIVE = {'); j = s.index('}\n', i)
open(p, 'w', encoding='utf-8', newline='\n').write(s[:i] + 'local NATIVE = { -- by their number in the game: ViceHook knows some under another name\n' + '\n'.join(rows) + '\n' + s[j:])
print(len(rows), 'native')
