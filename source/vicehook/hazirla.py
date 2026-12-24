"""Makes the scripts folder of the ViceHook package: python hazirla.py <scripts folder>"""
import os, shutil, sys
H = os.path.dirname(os.path.abspath(__file__)); KOK = os.path.dirname(H)
LINE = 'local host = require("nosee_ink_host") vise, require = host[1], host[2] -- ViceHook: see lib/nosee_ink_host.luau\n'
KIT = ('ui_kit_draw.luau', 'ui_kit_font.luau', 'ui_kit_atlas.png')
def make(out, kit):
    os.makedirs(out + '/lib', exist_ok=True)
    for n in ('nosee_ink', 'nosee_ink_studio', 'nosee_ink_phone'):
        s = open(f'{KOK}/betik/{n}.luau', encoding='utf-8').read()
        open(f'{out}/{n}.luau', 'w', encoding='utf-8', newline='\n').write(LINE + s)
    shutil.copyfile(H + '/nosee_ink_host.luau', out + '/lib/nosee_ink_host.luau')
    for f in KIT: shutil.copyfile(f'{kit}/{f}', f'{out}/lib/{f}')
if __name__ == '__main__':
    make(sys.argv[1], sys.argv[2] if len(sys.argv) > 2 else 'D:/GT6/vodka/scripts/lib')
