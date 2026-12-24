<p align="center"><img src="assets/cover.jpg" alt="Nosee Ink" width="100%"></p>

<h1 align="center">Nosee Ink</h1>

<p align="center"><b>Two tattoo studios for GTA VI. 2,393 tattoos, anywhere on Jason and Lucia.</b></p>

<p align="center">
<img alt="Version 0.3.2" src="https://img.shields.io/badge/version-0.3.2-e286d2?style=for-the-badge">
<img alt="GTA VI 1.0.2.1" src="https://img.shields.io/badge/GTA_VI-1.0.2.1-9058c0?style=for-the-badge">
<img alt="VISE" src="https://img.shields.io/badge/VISE-0.6.2-6a3d9a?style=for-the-badge">
<img alt="ViceHook" src="https://img.shields.io/badge/ViceHook-0.28.1-6a3d9a?style=for-the-badge">
<img alt="Single player" src="https://img.shields.io/badge/single_player-only-32194c?style=for-the-badge">
</p>

<p align="center"><a href="../../releases/latest"><b>Download</b></a></p>

---

**Available for both VISE and ViceHook.** Each has its own zip in [Releases](../../releases/latest).

![2,393 tattoos](assets/2393-tattoos.jpg)

293 new designs, and 2,100 tattoos from the game itself, also the ones no shop sells.

![Anywhere, any size](assets/anywhere-any-size.jpg)

Slide a tattoo over the skin, turn it, resize it, stretch it, mirror it, fade it or wrap it round an arm or a leg.

![Any color](assets/any-color.jpg)
![Whole body](assets/whole-body.jpg)
![Even the face](assets/even-the-face.jpg)
![Your own designs](assets/your-own-designs.jpg)

Put a PNG or JPG in the `User` folder and it is in the list. White is no ink, black is black ink, colors stay colors.

![Two studios](assets/two-studios.jpg)
![Inside the studio](assets/inside-the-studio.jpg)

The studios are in shops the game keeps closed, with an artist, customers, furniture and lights.

![Phone app](assets/phone-app.jpg)
![Pads and loaders](assets/pads-and-loaders.jpg)

You can also remove the tattoos you bought in the game, and bring them back.

## Requirements

| | |
|---|---|
| GTA VI | **1.0.2.1** (Xbox build) |
| For the `-VISE` zip | [VISE](https://github.com/letilav0/VISE) **0.6.2** or newer, with VODKA |
| For the `-ViceHook` zip | [ViceHook](https://github.com/0x000NULL/vicehook) **0.28.1** or newer with `ViceLuau.asi` from its `bin` folder, and `vicerpf_mods.dll` from [vicerpf-modloader](https://github.com/0x000NULL/vicerpf-modloader/releases) **0.2.5** or newer, all in the mods folder. The `vicerpf_mods.dll` in the ViceHook 0.28.1 zip is older and crashes the game at the start |

[Nosee Mod Menu](https://github.com/NoseeMods/nosee-mod-menu) is optional: with it you can start a tattoo anywhere, not only in a studio.

## Installation

1. Close the game.
2. Take the zip for your loader from [Releases](../../releases/latest) and unpack the **whole** zip.
3. Start `NoseeInkSetup.exe` and press Enter. It takes one to three minutes.

The setup copies your saves to `Documents\Nosee Ink\Backups` first. It builds the rooms and the small pictures from your own game files, so the zip holds nothing of the game. Windows may warn about it because it is not signed; its source is in [`source/setup`](source/setup) and in the zip.

**Uninstall:** start the setup again and type `U`. Your tattoo list and your own pictures stay.

## In the game

- Both studios are on the map and in the Nosee Ink app on your phone. Walk in, look at the artist and choose **Get tattooed**.
- The keys are shown at the bottom right of the screen. Keyboard, Xbox and PlayStation controllers work.
- Your own pictures go in `nosee_ink\User`, inside the VODKA folder (VISE) or the mods folder (ViceHook).
- On ViceHook the studios use the game's own tattoo sign on the map, and the app on the phone has a picture but no name. It does not appear next to a VISE mod that adds an app of its own to the phone.

## Licence

GPL-3.0, see [LICENSE](LICENSE). Thanks to VISE, ViceHook and vicerpf.

<p align="center"><sub>A fan-made mod. Not affiliated with or endorsed by Rockstar Games or Take-Two Interactive. You need your own copy of the game.<br>No game files are included.</sub></p>
