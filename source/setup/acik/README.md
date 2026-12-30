# Nosee Ink 0.3.10.2, open Python setup

The same mod and the same setup as in the other zips, but without an `.exe`: you can read every line before you run it. GTA VI 1.0.2.1, single player only.

This zip is only on GitHub: https://github.com/NoseeMods/nosee-ink/releases

## You need

- Windows 10 or 11, 64-bit
- **Python 3.12** (64-bit) from https://www.python.org/downloads/. It was tested with 3.12. 3.13 and 3.14 are accepted too.
- An internet connection the first time, for two packages: numpy and Pillow
- **VISE 0.9.8 or newer**, or the newest **ViceHook** with `ViceLuau.asi` and `vicerpf_mods.dll` 0.2.5 or newer
- 2.5 GB of free space while the setup works. The mod keeps 0.8 GB.

## Install

1. Close the game.
2. Unpack the **whole** zip.
3. Open the folder of the loader you use, `VISE` or `ViceHook`. Install only one of them.
4. Start `Setup.cmd`. The first time it downloads the two packages from pypi.org into a folder `.venv` beside it. Your own Python is not changed.
5. Press Enter to install, choose your launcher and wait. It takes a few minutes.
6. Start the game with that launcher.

You would rather type it yourself? In the `VISE` or `ViceHook` folder:

```
python -m pip install -r requirements.txt
python setup.py
```

## What is in here

| File | What it is |
|---|---|
| `Setup.cmd` | Finds Python, gets the two packages, starts `setup.py` |
| `setup.py` | The setup |
| `modeller/*.py` | Builds the studios, the body surface and the tattoo pictures from your own game files |
| `files/scripts` | The scripts of the mod |
| `../shared` | The designs, pictures and `nosee_ink.asi`, the plugin. Its C++ source is on GitHub in `source/plugin` |

What the setup does, step by step: [WHAT-THE-SETUP-DOES.md](WHAT-THE-SETUP-DOES.md)
How to remove the mod and old files: [CLEANUP.md](CLEANUP.md)

## Be careful

Follow only the instructions in this zip and on https://github.com/NoseeMods. Do not run commands that somebody posts in a comment.

GPL-3.0, see `LICENSE`. Not made or supported by Rockstar Games.
