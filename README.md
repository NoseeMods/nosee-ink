<p align="center"><img src="assets/cover.jpg" alt="Nosee Ink" width="100%"></p>

<h1 align="center">Nosee Ink</h1>

<p align="center"><b>Two tattoo studios for GTA VI. 2,393 tattoos, anywhere on Jason and Lucia.</b></p>

<p align="center">
<img alt="Version 0.3.10.1" src="https://img.shields.io/badge/version-0.3.10.1-e286d2?style=for-the-badge">
<img alt="GTA VI 1.0.2.1" src="https://img.shields.io/badge/GTA_VI-1.0.2.1-9058c0?style=for-the-badge">
<img alt="VISE" src="https://img.shields.io/badge/VISE-0.9.8%2B-6a3d9a?style=for-the-badge">
<img alt="ViceHook" src="https://img.shields.io/badge/ViceHook-0.28.1%2B-6a3d9a?style=for-the-badge">
<img alt="Single player" src="https://img.shields.io/badge/single_player-only-32194c?style=for-the-badge">
</p>

<p align="center"><a href="../../releases/latest"><b>Download</b></a> &nbsp;·&nbsp; <a href="CHANGELOG.md"><b>What is new</b></a> &nbsp;·&nbsp; <a href="../../issues/new/choose"><b>Report a problem</b></a></p>

---

**Available for both VISE and ViceHook.** Each has its own zip in [Releases](../../releases/latest). Install only one of them.

Nosee Ink opens two tattoo studios in GTA VI. Put any tattoo on Jason and Lucia: where you want, as big as you want, in the colors you want.

## What you get

- **2,393 tattoos.** 293 new designs, and 2,100 tattoos from the game itself, also the ones no shop sells.
- **Tattoo your partner.** Buy a tattoo machine and inks on the Supplies page and tattoo Lucia as Jason, or Jason as Lucia.
- **Draw your own tattoo on the skin (experimental).** A first look at what comes with 0.4.0: brush, eraser, stencils and 32 colors, straight on the body.
- **Studio prices, if you want them.** The artist asks for money. Switch the prices off in the Nosee Mod Menu and every tattoo is free. With ViceHook everything is free.
- **Any place, any size, any color.** Move, turn, stretch (both ways or to one side only), mirror and fade a tattoo, or wrap it round an arm or a leg. The face works too.
- **Your own designs.** Put your pictures in a folder and use them as tattoos.
- **Remove old tattoos.** Take off the tattoos you got in the game before, and bring them back if you change your mind.
- **Two studios** with an artist, customers, furniture and lights: Nosee Ink Northside and Nosee Ink Beachside.
- **Keyboard and mouse, Xbox and PlayStation controllers.**

![2,393 tattoos](assets/2393-tattoos.jpg)
![Anywhere, any size](assets/anywhere-any-size.jpg)
![Any color](assets/any-color.jpg)
![Whole body](assets/whole-body.jpg)
![Even the face](assets/even-the-face.jpg)
![Two studios](assets/two-studios.jpg)
![Inside the studio](assets/inside-the-studio.jpg)

## How to get a tattoo

1. Open the map. On the left, choose the Nosee Ink symbol and pick one of the two studios. It is marked on the map. (VISE. With ViceHook, look for the two tattoo signs on the map or use the Nosee Ink app on your phone.)
2. Walk into the studio. **Get tattooed** and its key appear at the bottom of the screen.
3. **Press E (controller: right on the D-pad).**
4. Choose a design, put it where you want it and confirm. All keys are shown at the bottom right of the screen.

![On the map](assets/on-the-map.jpg)
![Phone app](assets/phone-app.jpg)

## You do not have to go to the studio: Nosee Mod Menu

**With the free Nosee Mod Menu you can use Nosee Ink anywhere, without going to a studio.** It is a separate mod: https://github.com/NoseeMods/nosee-mod-menu/releases/latest

Press **Delete** (controller: press the right stick + D-pad left), open **Nosee Ink** and choose **Get tattooed right here**. The same page marks the studios on the map, opens your picture folder and removes tattoos.

## How to draw your own tattoo (experimental)

1. Buy the tattoo machine and some inks on the **Supplies** page.
2. Open the **User** tab and choose **Draw it yourself (experimental)**.
3. Draw on the skin, turn the body around, then choose **Save and exit**. All keys are at the bottom of the screen.

This is an early version. The finished one comes with 0.4.0.

![Nosee Mod Menu](assets/mod-menu.jpg)

## How to add your own designs

Put PNG, JPG or WEBP pictures in the folder `nosee_ink/User`. With VISE it is next to `vise_core.dll`, with ViceHook it is in the mods folder. White is no ink, black is black ink, colors stay colors. The pictures appear under **User**. A folder inside it becomes a pack of its own.

![Your own designs](assets/your-own-designs.jpg)

## What you need

- GTA VI **1.0.2.1** (Xbox build). Any launcher that VISE or ViceHook runs on is fine: VODKA, LarpMoreBetter, LarpCity and more.
- **VISE version: VISE 0.9.8 or newer. Please use the newest one:** https://github.com/letilav0/VISE/releases/latest . With older ones the studios are missing from the list on the map and the phone app may not appear.
- **ViceHook version: the newest ViceHook** (0.28.1 at least): https://github.com/0x000NULL/vicehook/releases/latest . Copy `ViceLuau.asi` from its `bin` folder into the mods folder. You also need `vicerpf_mods.dll` 0.2.5 or newer in the mods folder (the one in the ViceHook 0.28.1 zip is older and crashes the game): https://github.com/0x000NULL/vicerpf-modloader/releases

![Pads and loaders](assets/pads-and-loaders.jpg)

## Install

### With the setup program

1. Close the game.
2. Unpack the whole zip.
3. Start `NoseeInkSetup.exe`. Press Enter to install.
4. It shows for which launcher it installs. Press Enter, or choose another one (see below). It takes one to three minutes.
5. Start the game with that launcher and load your story.

**It worked when** the Nosee Ink app is on your phone and the two studios are on the map.

### The setup as open Python files

`Nosee-Ink-0.3.10.1-Python.zip` in [Releases](../../releases/latest) has the same setup as open Python files. You can read every line before you run it. It has both versions, VISE and ViceHook.

1. Install [Python 3.12](https://www.python.org/downloads/) (64-bit).
2. Close the game and unpack the whole zip.
3. Open the folder `VISE` or `ViceHook` and start `Setup.cmd`. The first time it downloads two packages, numpy and Pillow, into a folder beside it.

[What the setup does, step by step](source/setup/acik/WHAT-THE-SETUP-DOES.md) · [Cleanup: how to remove the mod and old files](source/setup/acik/CLEANUP.md)

### Which launcher do you play with?

If it does not work with your launcher, tell me on GitHub. The mod goes to the place where VISE or ViceHook is, so install that for your launcher first.

| Launcher | What to do in the setup |
|---|---|
| VODKA | Found by itself. Press Enter. |
| LarpMoreBetter (LMB) | The setup finds it by itself. If it does not, type the folder with `larp-launcher.exe` in it. |
| LarpCity (larp) | Type the path of `larp.exe` in the folder where you unpacked it, for example `C:/Larp/bin/larp.exe`. |
| VIctory, ReVIctory, darner | With ViceHook they are found by themselves. With VISE, type the path of the program that runs the game. |
| Any other | Type the path of the program (`.exe`) that runs the game. |

- **More than one launcher on your PC?** The setup lists them with numbers. Type the number of the one you play with. Do you use two? Run the setup once for each.
- **The setup asks for GTA VI?** Type the folder with `data.rpf` and `packs.rpf` in it.
- **How to get a path:** hold Shift, right-click the file or folder, choose *Copy as path*, then right-click in the setup window to paste.

The setup copies your saves first and builds the studios from your own game files. Windows may warn because it is not signed; the source is on GitHub. To remove the mod, start the setup again and type U.

### No .exe, also for 6Mods Installer

`Nosee-Ink-0.3.10.1-No-EXE.zip` in [Releases](../../releases/latest) has folders to copy, for VISE and for ViceHook.

**With 6Mods Installer:**

Close the game, install the zip with 6Mods and choose VISE or ViceHook. Read "What you need" above, then start the game.

**By hand:**

1. Close the game.
2. **VISE:** open the `VISE` folder of the zip and copy `plugins` and `scripts` into your VISE folder, the one with `vise_core.dll` in it.
3. **ViceHook:** open `ViceHook/mods` in the zip and copy `nosee_ink.asi` and `scripts` into your mods folder.
4. Start the game and load your story.

**The first start** takes some seconds longer: the mod makes its studios from your own game files. **ViceHook: restart the game once after that**, the screen tells you. The small pictures of the in-game tattoos are ready after a few minutes.

**It worked when** the Nosee Ink app is on your phone and the two studios are on the map.

- **Your launcher:** the mod goes to the place where VISE or ViceHook is, so install that for your launcher first. LarpMoreBetter: that is the folder `bin`.
- **Update:** install the new zip over the old one. Your tattoos, pictures and settings stay. It also goes over a version that came with the setup program.
- **"Your game folder was not found" stands on the screen:** write the path of your GTA VI folder (the one with `packs.rpf`) into a text file `oyun.txt` in the folder `nosee_ink`, then start the game again.
- **Remove:** `README.txt` in the zip lists the files. If you remove the mod with 6Mods, also delete the folder `mods/stream/nosee_ink` (VISE) or `loose/nosee_ink` (ViceHook), the mod made it.

## Works with other mods

- Trainers and other mods with a menu work beside it. While you place a tattoo, the keys belong to Nosee Ink only.
- Every save has its own tattoos. A new tattoo stays when the game saves, by itself or by you.
- Your tattoos from the game's own shops stay as they are until you take them off yourself.
- **Leonida Outfitters: works together with Nosee Ink without problems** (tested with 2.2.0). Your Nosee Ink tattoos stay. They are only hidden while its own Tattoo Parlor page is open.

## Something does not work?

- **No phone app, no studios on the map:** update VISE or ViceHook first. Then check that you installed into the folder your launcher starts the game from.
- **"The studio is closed" stands on the screen, or white blocks stand in place of the studio:** the mod loader did not load the studio files. Install the mod again (the setup says in its last lines what is wrong). Put your launcher into a normal folder, for example `C:/Games`, not into a linked one (symlink) and not on a drive with the letter G: or T:. Until then you can get a tattoo in front of the door.
- **You are in the studio and nothing happens:** walk in and press E (controller: right on the D-pad). If the mod cannot start, the reason stands on the screen. Send it to me with your log.
- **Still a problem?** Tell me here: https://github.com/NoseeMods/nosee-ink/issues . Write what happens and which launcher you use, and drop your log file into the box: `vise.log` beside `vise_core.dll`, or `ViceHook.log` in the mods folder. It can hold your Windows user name, so have a look at it first.

**Thank you to everyone who reports problems to us. You make this mod better.**

## Licence

GPL-3.0, see [LICENSE](LICENSE). Thanks to VISE, ViceHook and vicerpf.

<p align="center"><sub>A fan-made mod. Not affiliated with or endorsed by Rockstar Games or Take-Two Interactive. You need your own copy of the game.<br>No game files are included.</sub></p>
