Nosee Ink @VERSION@

Your own tattoos, anywhere on Jason and Lucia, in two tattoo studios of their own.
For GTA VI 1.0.2.1 (Xbox build).

This zip works with VISE and with ViceHook. Install only ONE of them.
There is no .exe in it. You copy folders, or let 6Mods Installer do it.


INSTALL WITH 6MODS

1. Close the game.
2. Install this zip with 6Mods and choose the loader you use.
3. Read "You need" below, then start the game.


INSTALL BY HAND: VISE

You need the newest VISE (0.9.8 or newer): https://github.com/letilav0/VISE/releases/latest

1. Close the game.
2. Open the VISE folder of this zip. There are two folders in it: plugins and scripts.
3. Copy both into your VISE folder (the one with vise_core.dll in it).


INSTALL BY HAND: VICEHOOK

You need
- the newest ViceHook: https://github.com/0x000NULL/vicehook/releases/latest
- ViceLuau.asi, from the bin folder of the ViceHook zip, in your mods folder
- vicerpf_mods.dll 0.2.5 or newer in your mods folder:
  https://github.com/0x000NULL/vicerpf-modloader/releases
  It loads the studios. The one in the ViceHook 0.28.1 zip is older and does not work.

1. Close the game.
2. Open the ViceHook folder of this zip, then the mods folder in it.
3. Copy nosee_ink.asi and the scripts folder into your mods folder.


THE FIRST START

- The mod makes its studios from your own game files. This takes some seconds, only once.
- ViceHook: restart the game once after that. The screen tells you.
- The small pictures of the In-Game tattoos are made while you play. They are all there after
  a few minutes.
- It worked when the Nosee Ink app is on your phone and the two studios are on the map.

Did the mod not find your game? Make a text file named oyun.txt in the nosee_ink folder (it is
next to the scripts folder), write the path of your GTA VI folder in it, the one with packs.rpf,
and start the game again.


IN THE GAME

1. Open the map and follow one of the two Nosee Ink marks, or use the app on your phone.
2. Walk in and press E (controller: right on the D-pad).
With the free Nosee Mod Menu you can get a tattoo anywhere: menu, Nosee Ink, "Get tattooed right here".

Your own designs: put PNG, JPG or WEBP pictures into nosee_ink/User. They are under "User".


UPDATE

Copy the new files over the old ones, or install the new zip with 6Mods. Your tattoos stay.
Was Nosee Ink installed with NoseeInkSetup.exe? You can install this over it.


REMOVE

Close the game and delete:
- VISE: plugins/nosee_ink.asi, the three scripts/nosee_ink*.luau files, the folders
  scripts/nosee_ink and mods/stream/nosee_ink
- ViceHook, in your mods folder: nosee_ink.asi, the three scripts/nosee_ink*.luau files,
  the scripts/lib/nosee_ink* files, the folders scripts/nosee_ink and loose/nosee_ink
If you remove it with 6Mods, delete mods/stream/nosee_ink (VISE) or loose/nosee_ink (ViceHook)
yourself: the mod made that folder, 6Mods does not know it.
Your tattoos and your own pictures are in the folder nosee_ink. Delete it too if you do not want
to keep them.


SOURCE, HELP, LICENCE

https://github.com/NoseeMods/nosee-ink
Does something not work? Open an issue there and add vise.log or ViceHook.log.

GPL-3.0, see LICENSE. The studio parts use the mesh format work of gta6imp (GPL-3.0), the ViceHook
version the drawing kit of VISE (GPL-3.0). The archive format follows the notes of vicerpf (MIT).
Not made or supported by Rockstar Games. Single player only.
