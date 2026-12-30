"""Nosee Ink setup: finds the game's launcher, builds what needs the player's own game files, puts everything in place.

NoseeInkSetup.exe                     asks what to do
  --install / --uninstall             without asking
  --game <folder> --to <folder>       the game (with data.rpf) and Vodka's folder, or ViceHook's mods folder
  --no-pause                          for scripts
The files of the mod lie in "files" beside this program. Nothing of the game is in them: the rooms, the body surface and
the small pictures of the game's tattoos are made here, from the player's own copy, and stay on this computer.
"""
import ctypes
import datetime
import hashlib
import io
import json
import multiprocessing
import os
import shutil
import subprocess
import sys
import tempfile
import time
import tomllib

HERE = os.path.dirname(os.path.abspath(sys.executable if getattr(sys, 'frozen', False) else __file__))
if not getattr(sys, 'frozen', False):
    sys.path.insert(0, os.path.join(HERE, 'modeller'))
import numpy as np  # noqa: E402
from PIL import Image  # noqa: E402

import rpf9  # noqa: E402

VERSION = '0.3.10.3'
BUSY = ('vodka.exe', 'game_scarlett_master.exe', 'larp.exe', 'larp-znver5.exe', 'tequila.exe', 'darner.exe', 'victory.exe', 'victory-amd.exe', 'revictory.exe', 'vesper.exe', 'dilih.exe')
LIST = 'installed.json'
WHERE = 'oyun.txt'       # tells the plugin where the game is; it reads the game's own tattoos from there
OLD_TRIAL = ('scripts/nosee_kesif.luau', 'scripts/nosee_kesif', 'mods/stream/nosee_kesif')   # the tool the studios were made with


# vicerpf_mods.dll 0.1.0 to 0.2.4: crash under VODKA as soon as a file of the game is replaced
OLD_LOADERS = {'0d09b392b65ce32c', '7914c16d3349c9a1', '6e7fdf778cfdf6bf', '342c9e718b0dc962', '2726fcc232bed546', '525e9577c5acf8c3', 'e4d6ed852ab97eef'}


class Stop(Exception):
    """A reason to stop that the player can do something about."""


def say(text=''):
    print(text, flush=True)


# Finding ------------------------------------------------------------------------------------------------------------

def launcher():
    try:
        with open(os.path.join(os.environ.get('APPDATA', ''), 'app.skuza.vodka', 'launcher-config.json'), encoding='utf-8') as f:
            return json.load(f).get('paths', {})
    except (OSError, ValueError):
        return {}


def ask_folder(text, good):
    while True:
        a = os.path.expandvars(input(text + '\n> ').strip().strip('"'))
        if not a:
            raise Stop('Nothing was changed.')
        if found := good(a):
            return os.path.abspath(a if found is True else found)
        say('That is not the right folder. Try again, or press Enter to stop.')


def is_game(p):
    return os.path.isfile(os.path.join(p, 'data.rpf')) and os.path.isfile(os.path.join(p, 'packs.rpf'))


def runner_root(target):
    """The folder of the launcher: LarpMoreBetter keeps VISE in "bin", its lmb.toml and the saves beside that."""
    up = os.path.dirname(os.path.abspath(target))
    return up if os.path.basename(os.path.abspath(target)).lower() in ('bin', 'mods') else os.path.abspath(target)


def lmb_game(target):
    """The game folder that LarpMoreBetter was given"""
    for root in (runner_root(target), os.path.dirname(runner_root(target))):
        try:
            with open(os.path.join(root, 'lmb.toml'), 'rb') as f:
                t = tomllib.load(f)
        except (OSError, ValueError):
            continue
        for d in [t, *(v for v in t.values() if isinstance(v, dict))]:
            if isinstance(d.get('game_dir'), str) and d['game_dir']:
                return d['game_dir']
    return None


def is_vodka(target):
    exe = launcher().get('larpExe')
    return bool(exe) and os.path.normcase(os.path.abspath(target)).startswith(os.path.normcase(os.path.dirname(os.path.abspath(exe))))


def find_game(given, asks, target):
    for p in ([given] if given else [lmb_game(target), launcher().get('gameDir')]):
        if p and is_game(p):
            return os.path.abspath(p)
    if given or not asks:
        raise Stop('The game was not found' + (f' in {given}.' if given else '. Give its folder with --game.'))
    return ask_folder('Which folder is GTA VI in? (the one with data.rpf and packs.rpf)', is_game)


def known_folders(host, paths):
    """(name, folder) of the launchers we know a place of, the player's own VODKA first"""
    local, vodka = os.environ.get('LOCALAPPDATA', ''), os.path.dirname(paths.get('larpExe') or '')
    names = [('VODKA', 'VODKA'), ('LarpCity', 'larp'), ('LarpCity', 'CNF-Larp-Community'), ('LarpMoreBetter', 'larp-more-better'), ('VIctory', 'victory'),
             ('ReVIctory', 'revictory'), ('darner', 'darner'), ('VODKA from AmericasLauncher', os.path.join('AmericasLauncher', 'sources', 'vodka', 'target', 'release'))]
    first = [('LARP_MODS_DIR', os.environ.get('LARP_MODS_DIR')), ('VODKA', paths.get('modsDir'))] if host == 'ViceHook' else []
    later = [(n, os.path.join(local, d)) for n, d in names] if local else []
    return first + ([('VODKA', vodka)] if host == 'VISE' else []) + later + [('VODKA', vodka)]


SKIP = {'windows', 'program files', 'program files (x86)', 'programdata', '$recycle.bin', 'system volume information', 'recovery', 'perflogs', 'node_modules'}


def drives():
    """The built-in disks of this computer"""
    k = ctypes.WinDLL('kernel32')
    return [d for d in (f'{c}:\\' for c in 'CDEFGHIJKLMNOPQRSTUVWXYZ') if k.GetDriveTypeW(d) == 3]


def search(good, seconds=8, depth=3):
    """Launchers that are only unpacked somewhere, such as LarpMoreBetter, tell nobody where they are: so the folders near
    the top of the disks are looked through, the upper ones first, and not for long. good() says what is looked for."""
    home, end = os.environ.get('USERPROFILE', ''), time.monotonic() + seconds
    todo = [(os.path.join(home, d), 1) for d in ('Desktop', 'Downloads', 'Documents')] if home else []
    todo += [(d, 0) for d in drives()]
    found = []
    while todo and time.monotonic() < end:
        folder, level = todo.pop(0)
        try:
            inside = [e.path for e in os.scandir(folder) if e.is_dir(follow_symlinks=False) and e.name.lower() not in SKIP and not e.name.startswith(('.', '$'))
                      and not any(w in e.name.lower() for w in ('backup', 'yedek'))]
        except OSError:
            continue
        for p in inside:
            if q := good(p):
                root = runner_root(q)
                found.append(('LarpMoreBetter' if os.path.isfile(os.path.join(root, 'lmb.toml')) else os.path.basename(root), q))
            elif level + 1 < depth:
                todo.append((p, level + 1))
    return found


def last_played(host, folder):
    """When this copy last ran, from its log"""
    try:
        return os.path.getmtime(os.path.join(folder, 'vise.log' if host == 'VISE' else 'ViceHook.log'))
    except OSError:
        return 0


def find_target(host, given, asks):
    def there(*names):
        """Looks in the folder itself and where launchers keep things around it; gives the folder that has them all.
        The program itself may be named too, and larp keeps "mods" beside its "bin"."""
        def look(p):
            p = os.path.dirname(p) if os.path.isfile(p) else p
            beside = [os.path.join(os.path.dirname(os.path.abspath(p)), 'mods')] if os.path.basename(os.path.abspath(p)).lower() == 'bin' else []
            return next((q for q in (p, os.path.join(p, 'bin'), os.path.join(p, 'mods'), *beside, os.path.join(p, 'bin', 'mods'))
                         if all(os.path.exists(os.path.join(q, n)) for n in names)
                         and not (host == 'ViceHook' and os.path.exists(os.path.join(q, 'vise_core.dll')))), None)      # VISE has a ViceHook.dll of its own
        return look
    good = there('vise_core.dll', 'plugins', 'scripts') if host == 'VISE' else there('ViceHook.dll')
    if given:
        if q := good(given):
            return os.path.abspath(q)
        raise Stop(f'{host} was not found in {given}.')
    found = []
    say('Looking for your launchers...')
    for name, p in known_folders(host, launcher()) + search(good):
        q = p and good(p)
        if q and os.path.normcase(os.path.abspath(q)) not in [os.path.normcase(f) for _, f in found]:
            found.append((name, os.path.abspath(q)))
    found.sort(key=lambda f: -last_played(host, f[1]))      # the one played last comes first
    if not asks:
        if found:
            return found[0][1]
        raise Stop(f'{host} was not found. Give its folder with --to.')
    ask = (f'Which launcher do you play with? Type its folder, or the path of the program (.exe) that runs the game.\n'
           f'{host} must be installed there: ' + ('vise_core.dll is beside that program.' if host == 'VISE' else 'ViceHook.dll is in its mods folder.'))
    if not found:
        say(f'{host} was not found by itself.')
        return ask_folder(ask, good)
    say(f'{host} was found here:')
    for i, (name, f) in enumerate(found, 1):
        say(f'  {i}. {name}: {f}')
    a = os.path.expandvars(input(f'Press Enter to use {"it" if len(found) == 1 else "number 1, or type another number"}. For a launcher that is not listed, type its folder.\n> ').strip().strip('"'))
    if not a:
        return found[0][1]
    if a.isdigit() and 0 < int(a) <= len(found):
        return found[int(a) - 1][1]
    if q := good(a):
        return os.path.abspath(q)
    say(f'{host} is not in that folder.')
    return ask_folder(ask, good)


def running_from(folder):
    """The programs that run from this folder: launchers name the game differently, and new ones keep coming."""
    k = ctypes.WinDLL('kernel32', use_last_error=True)
    k.OpenProcess.restype = ctypes.c_void_p
    k.OpenProcess.argtypes = (ctypes.c_uint32, ctypes.c_int, ctypes.c_uint32)
    k.CloseHandle.argtypes = (ctypes.c_void_p,)
    k.QueryFullProcessImageNameW.argtypes = (ctypes.c_void_p, ctypes.c_uint32, ctypes.c_wchar_p, ctypes.POINTER(ctypes.c_uint32))
    ids, got = (ctypes.c_uint32 * 8192)(), ctypes.c_uint32()
    ctypes.WinDLL('psapi').EnumProcesses(ids, ctypes.sizeof(ids), ctypes.byref(got))
    own, found = os.path.normcase(os.path.realpath(folder)), []
    for i in ids[:got.value // 4]:
        h = k.OpenProcess(0x1000, 0, i) if i and i != os.getpid() else None       # only asks for its name
        if h:
            name, n = ctypes.create_unicode_buffer(1024), ctypes.c_uint32(1024)
            if k.QueryFullProcessImageNameW(h, 0, name, ctypes.byref(n)) and os.path.normcase(os.path.dirname(name.value)) == own:
                found.append(os.path.basename(name.value))
            k.CloseHandle(h)
    return [n for n in found if 'launcher' not in n.lower() and not n.lower().startswith('noseeinksetup')]


def game_running(target=None):
    folders = {target, os.path.dirname(target), os.path.join(os.path.dirname(target), 'bin')} if target else ()
    if own := [n for d in folders if os.path.isdir(d) for n in running_from(d)]:
        return own
    out = subprocess.run([os.path.join(os.environ.get('SystemRoot', r'C:\Windows'), 'System32', 'tasklist.exe'), '/FO', 'CSV', '/NH'],
                         capture_output=True, creationflags=0x08000000).stdout.decode('mbcs', 'replace').lower()
    return [n for n in BUSY if f'"{n}"' in out]


# Putting in place ---------------------------------------------------------------------------------------------------

def layout(host):
    """Where things go, seen from the target folder."""
    if host == 'VISE':
        return dict(plugin='plugins', scripts='scripts', data='nosee_ink', stream='mods/stream/nosee_ink')
    return dict(plugin='.', scripts='scripts', data='nosee_ink', stream='loose/nosee_ink/stream')


def backup_saves(data, target):
    own = os.path.join(runner_root(target), 'data')         # LarpMoreBetter and others keep the saves beside the launcher
    src = launcher().get('dataDir') if is_vodka(target) or not os.path.isdir(own) else own
    if not src or not os.path.isdir(src):
        say('  Your saves were not found, so they are not backed up. This mod does not change them.')
        return None
    to = os.path.join(os.environ.get('USERPROFILE', HERE), 'Documents', 'Nosee Ink', 'Backups', datetime.datetime.now().strftime('%Y%m%d-%H%M%S'))
    try:
        shutil.copytree(src, os.path.join(to, 'saves'))
    except shutil.Error as e:           # the mark of a running session may be locked; it is no save. Anything else must be copied
        if lost := [f for f, _, _ in e.args[0] if not f.endswith('.owner')]:
            raise Stop('Your saves could not be backed up, so nothing was installed:\n' + '\n'.join(lost))
    if os.path.isdir(data):
        os.makedirs(os.path.join(to, 'nosee_ink'), exist_ok=True)
        for n in os.listdir(data):
            if n.endswith('.txt'):
                shutil.copy2(os.path.join(data, n), os.path.join(to, 'nosee_ink', n))
    say(f'  Backup: {to}')
    return to


def unpack_designs(src, out):
    """The masks travel as lossless pictures; the plugin wants the bare points."""
    names = sorted(os.listdir(src))
    for i, n in enumerate(names):
        base, kind = n[:-5].rsplit('.', 1)
        with Image.open(os.path.join(src, n)) as im:
            a = np.asarray(im.convert('RGBA'))
        with open(os.path.join(out, f'{base}.{kind}'), 'wb') as f:
            f.write((a[..., 0] if kind == 'gri' else a).tobytes())
    return len(names)


def part(name):
    """A part of "files". The zip with both versions keeps what they have in common once, in "shared" beside their folders."""
    own = os.path.join(HERE, 'files', name)
    both = os.path.join(os.path.dirname(HERE), 'shared', name)
    if not os.path.exists(own) and not os.path.exists(both):
        raise Stop(f'"{name}" is missing. Unpack the whole zip first, then start the setup from there.')
    return own if os.path.exists(own) else both


def make(host, game, work):
    """Everything that has to be installed, in a folder laid out like the target."""
    where = layout(host)
    for n in ('designs', 'data', 'pictures', 'nosee_ink.asi', 'scripts'):
        part(n)
    rpf9.OYUN = game
    p = lambda key, *more: os.path.join(work, *where[key].split('/'), *more)
    for key in where:
        os.makedirs(p(key), exist_ok=True)
    os.makedirs(p('scripts', 'nosee_ink'), exist_ok=True)
    say('Unpacking the designs ...')
    os.makedirs(p('data', 'maske'), exist_ok=True)
    unpack_designs(part('designs'), p('data', 'maske'))
    for n in os.listdir(part('data')):
        shutil.copyfile(os.path.join(part('data'), n), p('data', n))
    for n in os.listdir(part('pictures')):
        shutil.copyfile(os.path.join(part('pictures'), n), p('scripts', 'nosee_ink', n))
    shutil.copyfile(part('nosee_ink.asi'), p('plugin', 'nosee_ink.asi'))
    shutil.copytree(part('scripts'), p('scripts'), dirs_exist_ok=True)
    say('Building the studios from your game ...')
    import studyolar
    quiet, sys.stdout = sys.stdout, io.StringIO()
    try:
        studyolar.build(p('stream'))
    finally:
        sys.stdout = quiet
    say('Measuring Jason and Lucia ...')
    import govde
    govde.build(p('data', 'govde.bin'))
    say('Drawing the list of the in-game tattoos (this is the long part) ...')
    import onizleme
    onizleme.build(os.path.join(part('data'), 'oyun_desenleri.txt'), p('scripts', 'nosee_ink'), lambda n, of: print(f'  {n} of {of}', end='\r', flush=True))
    say(' ' * 40)


def files_in(folder):
    return sorted(os.path.relpath(os.path.join(d, f), folder).replace('\\', '/') for d, _, fs in os.walk(folder) for f in fs)


def remove(target, names):
    """Takes the files off, then the folders that are empty because of it."""
    folders = set()
    for n in names:
        if '/lib/' in n and 'nosee_ink' not in n:      # shared with other mods: up to 0.3.8 the ViceHook version put the drawing kit of VISE there
            continue
        path = os.path.abspath(os.path.join(target, *n.split('/')))
        if not path.startswith(os.path.abspath(target) + os.sep):
            continue
        if os.path.isfile(path):
            os.remove(path)
        d = os.path.dirname(path)
        while len(d) > len(os.path.abspath(target)):
            folders.add(d)
            d = os.path.dirname(d)
    for d in sorted(folders, key=len, reverse=True):
        if 'nosee_ink' in d[len(os.path.abspath(target)):] and os.path.isdir(d) and not os.listdir(d):
            os.rmdir(d)


def earlier(target, host):
    """What an earlier setup put there"""
    try:
        with open(os.path.join(target, layout(host)['data'], LIST), encoding='utf-8') as f:
            return json.load(f)['files']
    except (OSError, ValueError, KeyError):
        return []


def trouble(target, names):
    """What would keep the launcher from loading the studios, although every file is in its place."""
    out = []
    drive = os.path.splitdrive(target)[0].upper()
    if drive in ('G:', 'T:'):
        out.append(f'The launcher is on drive {drive}. The game uses the letters G: and T: itself, so it cannot see your real drive {drive}\n'
                   '  Move the launcher to another drive, or give this drive another letter, then run this setup again.')
    folder, linked = os.path.abspath(os.path.join(target, 'mods', 'stream', 'nosee_ink')), []
    while os.path.dirname(folder) != folder:
        try:
            if os.path.islink(folder) or getattr(os.lstat(folder), 'st_reparse_tag', 0) == 0xA0000003:      # a symlink, a junction
                linked.append(folder)
        except OSError:
            pass
        folder = os.path.dirname(folder)
    if linked:
        out.append(f'{linked[0]} is a link to another folder (symlink or junction). Mods in linked folders can be skipped, then white blocks stand in place of the studios.\n'
                   '  If you see them: put the launcher into a real folder, for example C:\\Games, and run this setup again there.')
    if max((len(os.path.join(os.path.abspath(target), *n.split('/'))) for n in names if '/stream/' in n), default=0) > 240:
        out.append('The path of the launcher folder is very long, the game cannot open files with such long paths.\n'
                   '  Move the launcher to a shorter path, for example C:\\Games, and run this setup again there.')
    return out


def install(host, game, target):
    where = layout(host)
    data = os.path.join(target, where['data'])
    drive = os.path.splitdrive(target)[0] + '\\'
    if shutil.disk_usage(drive).free < 2.5e9:
        raise Stop(f'There is not enough room on {drive}: the setup needs 2.5 GB while it works, the mod keeps 0.8 GB.')
    old = os.path.join(target, 'plugins', 'nosee_dovme.asi')
    if os.path.exists(old):
        raise Stop('The old tattoo mod nosee_dovme.asi is installed. Remove it first, both do not work together.')
    if host == 'ViceHook':
        for n, what in (('ViceLuau.asi', 'It is in the bin folder of the ViceHook zip. Copy it next to ViceHook.dll.'),
                        ('vicerpf_mods.dll', 'It loads the studios. Get vicerpf-modloader 0.2.5 or newer (github.com/0x000NULL/vicerpf-modloader) and put it next to ViceHook.dll.')):
            if not os.path.exists(os.path.join(target, n)):
                raise Stop(f'{n} is missing in {target}.\n{what}')
        with open(os.path.join(target, 'vicerpf_mods.dll'), 'rb') as f:
            if hashlib.sha256(f.read()).hexdigest()[:16] in OLD_LOADERS:        # the ViceHook 0.28.1 zip has 0.2.2
                raise Stop(f'vicerpf_mods.dll in {target} is older than 0.2.5: the game crashes at the start with it.\n{what}')
    say('Backing up your saves ...')
    backup_saves(data, target)
    os.makedirs(data, exist_ok=True)
    work = tempfile.mkdtemp(prefix='.nosee_ink_setup_', dir=target)      # on the same drive: moving is quick and nothing stays half done
    try:
        make(host, game, work)
        new = files_in(work)
        if running := game_running(target):       # started while the files were being made
            raise Stop('The game was started meanwhile (' + ', '.join(running) + '). Nothing was changed. Close it, then start the setup again.')
        say('Putting the files in place ...')
        for n in new:
            to = os.path.join(target, *n.split('/'))
            os.makedirs(os.path.dirname(to), exist_ok=True)
            os.replace(os.path.join(work, *n.split('/')), to)
        keep = set(new)
        stale = [n for n in earlier(target, host) if n not in keep]
        for folder, ends in ((os.path.join(where['scripts'], 'nosee_ink'), ('.png',)), (os.path.join(where['data'], 'maske'), ('.gri', '.renk'))):   # versions before the list was kept
            full = os.path.join(target, folder)
            own = folder.replace('\\', '/') + '/'
            stale += [own + n for n in os.listdir(full) if n.endswith(ends) and own + n not in keep and not n.startswith('kullanici')]
        stale += [n for n in (where['scripts'].replace('\\', '/') + '/nosee_ink/nosee_ink.dat', where['data'].replace('\\', '/') + '/hazir.txt') if os.path.isfile(os.path.join(target, *n.split('/')))]      # installed by copying the folders before
        remove(target, stale)
        with open(os.path.join(data, WHERE), 'w', encoding='utf-8', newline='\n') as f:
            f.write(os.path.abspath(game) + '\n')
        with open(os.path.join(data, LIST), 'w', encoding='utf-8') as f:
            json.dump(dict(version=VERSION, host=host, files=new), f, indent=0)
    finally:
        shutil.rmtree(work, ignore_errors=True)
    if host == 'VISE' and os.path.isfile(os.path.join(target, OLD_TRIAL[0])):
        say('Note: Nosee Kesif is still installed. Remove it, or the studios are there twice.')
    say(f'\nNosee Ink {VERSION} is installed in {target}')
    say('In the game: open the phone and choose Nosee Ink, or walk into one of the two studios on the map.')
    for t in trouble(target, new):
        say('\nIMPORTANT: ' + t)


def uninstall(host, target):
    names = earlier(target, host)
    if not names:
        raise Stop(f'No Nosee Ink from this setup in {target}.')
    remove(target, names + [layout(host)['data'] + '/' + n for n in (LIST, WHERE)])
    say('Nosee Ink was removed.')
    left = os.path.join(target, layout(host)['data'])
    if os.path.isdir(left):
        say(f'Your tattoo list and your own pictures are still there: {left}')


def main(a):
    def value(name):
        return a[a.index(name) + 1] if name in a and a.index(name) + 1 < len(a) else None
    host = 'ViceHook' if os.path.exists(os.path.join(HERE, 'files', 'scripts', 'lib', 'nosee_ink_host.luau')) else 'VISE'
    say(f'Nosee Ink {VERSION} for {host}, GTA VI 1.0.2.1\n')
    asks = '--install' not in a and '--uninstall' not in a
    what = 'u' if '--uninstall' in a else 'i'
    if asks:
        what = input('Press Enter to install, or type U and Enter to remove the mod.\n> ').strip().lower()[:1] or 'i'
        if what not in 'iu':
            raise Stop('Nothing was changed.')
    if running := game_running():
        raise Stop('The game is running (' + ', '.join(running) + '). Close it, then start the setup again.')
    target = find_target(host, value('--to'), asks)
    if running := game_running(target):
        raise Stop('The game is running (' + ', '.join(running) + '). Close it, then start the setup again.')
    if what == 'u':
        return uninstall(host, target)
    t = time.time()
    install(host, find_game(value('--game'), asks, target), target)
    say(f'({time.time() - t:.0f} seconds)')


if __name__ == '__main__':
    multiprocessing.freeze_support()
    code = 0
    try:
        ctypes.windll.kernel32.SetConsoleTitleW('Nosee Ink setup')
        main(sys.argv[1:])
    except Stop as e:
        say(f'\n{e}')
        code = 1
    except KeyboardInterrupt:
        code = 1
    except Exception as e:  # noqa: BLE001 - the window must not close before it can be read
        import traceback
        traceback.print_exc()
        say(f'\nThe setup stopped: {e}\nIf your game is not version 1.0.2.1, this mod does not fit it yet.')
        code = 1
    if '--no-pause' not in sys.argv:
        try:
            input('\nPress Enter to close.')
        except EOFError:
            pass
    sys.exit(code)
