# What the setup does

Everything here is in `setup.py`. The names of the functions are in brackets.

1. **Checks that the game is closed** (`game_running`). It asks Windows for the names and folders of the running programs.
2. **Looks for your launcher** (`find_target`, `search`). It looks in the usual folders and, for up to 8 seconds, at the names of the folders near the top of your disks. It only looks for VISE or ViceHook. If you have VODKA, it reads the folders from its `launcher-config.json`.
3. **Looks for GTA VI** (`find_game`): the folder with `data.rpf` and `packs.rpf`. If it does not find it, it asks you.
4. **Backs up your saves** (`backup_saves`) to `Documents\Nosee Ink\Backups`. Your tattoo list is copied too. If the saves are not found, it tells you and goes on.
5. **Builds the files** (`make`) in a temporary folder in the place where the mod goes. The two studios, the body surface and the small pictures of the in-game tattoos come from your own game files. The game files are only read.
6. **Puts the files in place** (`install`) and removes files of an older Nosee Ink that are no longer needed.
7. **Writes a list** of everything it put there: `nosee_ink\installed.json`. The removal goes by this list.

It does not change the game files, needs no administrator rights, writes nothing to the registry and does not go online. Only `Setup.cmd` goes online, once, to get numpy and Pillow from pypi.org.

## Without questions

```
Setup.cmd --install --to "C:\path\to\your\launcher" --game "C:\path\to\GTA VI"
Setup.cmd --uninstall --to "C:\path\to\your\launcher"
```

Add `--no-pause` and the window closes by itself at the end.
