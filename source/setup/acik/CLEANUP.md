# Cleanup

## Update

You do not have to remove anything first. Close the game and run the setup of the new version. It replaces the files and removes the old ones that are no longer needed.

## Remove the mod

1. Close the game.
2. Start the setup and type `U`, then Enter.
3. Choose the launcher.

This removes every file in `nosee_ink\installed.json`. Your tattoo list, your settings and your own pictures stay in the `nosee_ink` folder. Delete that folder too if you do not want them any more.

## Remove it by hand

Close the game first. Delete only what is in this list. Other mods use the folders `plugins`, `scripts`, `mods` and `loose` too.

**VISE**, in the folder of `vise_core.dll`:

- `plugins\nosee_ink.asi`
- `scripts\nosee_ink.luau`, `scripts\nosee_ink_studio.luau`, `scripts\nosee_ink_phone.luau`
- `scripts\nosee_ink`
- `mods\stream\nosee_ink`
- `nosee_ink` (your tattoo list and your own pictures are in here)

**ViceHook**, in the folder of `ViceHook.dll`:

- `nosee_ink.asi`
- `scripts\nosee_ink.luau`, `scripts\nosee_ink_studio.luau`, `scripts\nosee_ink_phone.luau`
- `scripts\nosee_ink`
- `scripts\lib\nosee_ink_host.luau` and the three `scripts\lib\nosee_ink_kit_...` files
- `loose\nosee_ink`
- `nosee_ink` (your tattoo list and your own pictures are in here)

Leave the files `scripts\lib\ui_kit_...`: other mods use them. The setup never removes them.

## Changed from VISE to ViceHook, or to another launcher?

The setup removes the mod only from the launcher you choose. Run it once for each place where you installed the mod. With both loaders in use, remove one version: the two do not work together.

## What else the setup made

- `Documents\Nosee Ink\Backups`: copies of your saves, one folder for each time you ran the setup. Keep at least the newest one.
- `.venv` beside `Setup.cmd`: Python packages for the setup only. You can delete it at any time.
- `.nosee_ink_setup_...` in the folder of the loader: only there if the setup was interrupted. You can delete it.
