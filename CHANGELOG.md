# Changelog

## 0.3.10.4 (2027-01-01), hotfix

### Fixed

- **A giant white block instead of the studio, and no way in.** With some launchers VISE finds the studio files but cannot load them, for example VISE 1.2.1 with Tequila in its Native mode, or when `vise-vfs.asi` is missing. The mod took that for a working studio, and the game's own white blocks stood there. Now the studios stay closed, the screen says what to do, and you can get tattooed in front of the door. To open the studios, update VISE. If that does not help, switch the launcher from Native to its other mode.

## 0.3.10.3 (2026-12-30), hotfix

### Fixed

- **The skin kept showing the first tattoo, or tattoos flickered while you moved them**, with some launchers (reported with Victory Bogdy and Darner Native). Such a launcher most likely takes a new picture for an old one. Now no two pictures in a row have the same size. I could not test this with those two launchers: please tell me if it helped.
- **White blocks instead of the studios, without a word why, when the launcher is on drive G:.** GTA VI keeps that letter for itself. Now the mod says so on the screen, and tattoos work in front of the studio's door.

## 0.3.10.2 (2026-12-30), hotfix

### Fixed

- **The mouse with Windows' display scale above 100%.** While you move a tattoo or look around, the pointer could run off to the lower right by itself. The mod now measures the mouse in real pixels, whatever scale Windows uses.

## 0.3.10.1 (2026-12-29), hotfix

### Fixed

- **The tattoo menu did not appear with ViceHook when VISE was in the launcher's folder as well**, for example with Tequila. The camera went to the character and the keys worked, but there was no menu to see. Now the mod looks at which of the two runs it.
- **Short stutters while you play.** The mod took every change of the player's body for a loaded save and made all tattoos anew. Other mods can cause such a change, again and again. Now it only does that when a save was really loaded.

## 0.3.10 (2026-12-28)

### Fixed

- **"Nosee Ink cannot start: its plugin is not running" with Tequila.** Tequila adds a part of its own to the game in memory, and the mod took that for another version of the game. Now it accepts that too, as long as the game itself is 1.0.2.1. If anything is still missing with Tequila, please tell us.
- **"The design file could not be loaded".** Tattoos did not start when the path of your launcher had a letter outside of English in it, for example é, ü or я in your user name. Now such folders work. If the game still cannot open the file, the mod tries a copy in ProgramData, and the log says what was tried.

### New

- **Tattoo your partner.** Play as Jason or Lucia and tattoo the other one yourself when they stand next to you: Nosee Mod Menu, Nosee Ink, Tattoo Lucia (or Jason).
- **Tattoo machine and inks.** For your own work you need a machine and the right colors. Buy them on the new Supplies page. One bottle is good for 10 tattoos. Every save has its own supplies.
- **Studio prices.** The artist now asks for money, more for a large or detailed tattoo. Changing a tattoo you already have is free. You can switch the prices off in the Nosee Mod Menu: Nosee Ink, Studio prices.
- With ViceHook everything stays free, because it gives mods no way to use your money.

### Experimental: a first look at 0.4.0

- **Draw your own tattoo on the skin.** Open the User tab and choose "Draw it yourself (experimental)". You draw straight onto the body, yours or your partner's, and turn it around while you work. There is a brush (round, soft, spray), an eraser, a color picker, stencils made from any design, and fill, with size, spacing, opacity, 32 colors, undo and redo. It works with mouse, keyboard and controller. You need the tattoo machine and the inks. Saved drawings are under My tattoos, and you can open them again to go on.
- This is an early version to try out. The finished one comes with 0.4.0, and a lot can still change until then. Tell us what you would like to have in it.

## 0.3.9 (2026-12-26)

### New

- **Install without an .exe.** There is a zip with folders only: copy them into your launcher's mod folder, or let 6Mods Installer do it. The mod makes its studios from your own game files at the first start. The setup program is still there for those who like it.

### Fixed

- **Your tattoos stay on in the wardrobe, in clothing stores and at the hairdresser.** The game shows a second body there, made after Jason or Lucia, and that one had no tattoos. Now it wears them too. In the pause menu you see Jason and Lucia, each with their own tattoos.
- **ViceHook: the lights in the studios no longer flicker.** The lamps went out for a moment many times a second. The VISE version was not affected.
- **Removing the ViceHook version leaves the files of other mods alone.** It shared three files in `scripts/lib` (`ui_kit_draw.luau`, `ui_kit_font.luau`, `ui_kit_atlas.png`) with VISE and other mods, and the setup took them away with the mod. Nosee Ink now has its own copies under its own names. The setup no longer replaces or removes files in `scripts/lib` that other mods use, also when it removes an older version. If you miss these files, install VISE again: they come with it.
- **VISE 1.0:** VISE brings a `ViceHook.dll` for ViceHook mods. The VISE version of Nosee Ink no longer starts its ViceHook part because of it.

## 0.3.8 (2026-12-26)

### New

- **Every save has its own tattoos.** What you do in one save no longer changes the others: load a save and Jason and Lucia wear the tattoos they had in it. The same goes for in-game tattoos you took off. Nothing to set up, it also works with autosaves and copied saves.

### Changed

- **A new tattoo now belongs to your progress in the game.** It stays when the game saves, by itself or by you. Load an older save and you have the tattoos from back then.
- **Your tattoos from before are still there.** Saves made before this update show the tattoos you have now. The first time you add, change or remove one in such a save, that save gets its own list and the others stay as they are.

## 0.3.7 (2026-12-26)

### Fixed

- **Tattoos gone and studio doors closed after loading a save in the game.** The game drops everything a mod has put up when it loads a save. The mod now notices and brings your tattoos, the studios, their doors and the picture on the phone back by itself. You no longer have to start the game again.
- **Huge white blocks in place of a studio.** They appear when the mod loader does not load the studio files, for example because the folder is a link to another folder (symlink or junction). Now no blocks appear. The screen says why the studio is closed, and you can still get a tattoo in front of its door.
- **Lag when the design file could not be loaded.** The mod tried again on every single frame. Now it tries four times and then tells you.

### Changed

- **The setup warns you** if your launcher folder would keep the studios from loading: linked folders, the drives G: and T:, or a very long path.

## 0.3.6 (2026-12-26)

### New

- **One key anywhere in the studio.** Walk in: "Get tattooed" and its key now stand on the screen. Press E (controller: right on the D-pad) and it starts. This no longer needs the artist, the game's own list or what the game focuses, and the key is read in several ways at once. Focusing the artist as before still works too.
- **Stretch a tattoo to one side only.** On the rows Width and Length, press X (X on Xbox, Square on PlayStation) to choose which way it grows: both ways as before, only up or only down, only left or only right. The other end stays where it is. A small arrow on the row shows the way. Up is the top of the tattoo itself, also when it is turned. On all other rows X still mirrors the tattoo.

### Fixed

- **"Get tattooed" is grey, does not appear, or nothing happens when you press it.** See the new key above. If the game does not allow the start for a moment, the mod now keeps asking by itself instead of giving up, and if it really cannot start, the reason stands on the screen.
- **Two doors over each other in the studio, and only one of them opens.** The game can bring its own closed door back. The mod now clears it away all the time while you are near, in both studios.

## 0.3.5 (2026-12-25)

### Fixed

- **"Get tattooed" is grey or does not appear.** The mod adds that line to the game's own list, and for some players the game shows it grey or not at all. We could not make it happen here, so there is now a second way that does not need the line: look at the artist from nearby, hold the right mouse button and press Shift (LT + A, L2 + Cross). It only works while you look at the artist in the studio.
- **An invisible person attacks you in the studio.** People who came later than the mod waited for stayed there unseen. The mod only looked for them in a part of the bigger studio. Now it looks through both whole studios, sends them home, and ends fights of customers who are walking in or out.
- **The artist stood in the air behind the counter.** The furniture appears after the people and could lift them up. Now they are put back on the floor.

### Changed

- **Controllers.** The mod now reads Xbox and PlayStation controllers (DualSense, DualShock 4, by cable or Bluetooth) in several ways of its own, so it no longer depends on the launcher or the mod loader seeing the controller.
- **No fights in the studio.** Whoever starts a fight inside, or comes in fighting, stops and leaves.
- **The setup finds LarpMoreBetter and other launchers by itself**, also when they are only unpacked in a folder of yours. The one you played with last is number 1.

## 0.3.4 (2026-12-25)

### Fixed

- **No artist or customers in the studio.** The game may set a new person down more than a metre beside the place we asked for. The mod only looked within one metre, thought nobody had come, and asked again and again. Now it looks around the place too, puts the person where they belong, and sends extra people home.

### Changed

- The studios no longer wait at the edge of the minimap from far away. Like the game's own shops, they are only on the minimap when you are near. The pause map and our own list on its left stay as they were.

## 0.3.3 (2026-12-25)

Thank you for all the reports. This update fixes them, and here is what went wrong.

### Fixed

- **No Nosee Ink app on the phone.** When the game took long to load, VISE told our script that the phone was not ready yet. The script asked five times and then gave up for good. Now it keeps trying until the app is there.
- **Studios missing on the map.** The marks on the map gave up in the same way. They keep trying too.
- **"I am in the studio but I can't do anything."** You start by holding the right mouse button (LT / L2), and nothing said so. The game also often focused a customer instead of the artist behind the counter, and then "Get tattooed" did not appear. Now it appears whoever in the shop you focus, and the descriptions explain it step by step.
- **The door did not open.** If you stood close to the door while the furniture was still loading, the new door was taken for one that was already open, and never moved. Now each door half knows where it stands. The mod also checks by itself that the door really is open. If it is stuck, it tries again, then takes the door away, and if you still cannot get through it puts you on the other side.
- **No artist.** An artist who dies, runs away or does not come is replaced within seconds, also while you are watching. If the game does not deliver the artist, somebody else takes over.
- **The setup only looked for VODKA.** It now lists every launcher it finds, and you type a number. If yours is not in the list, type its folder or the path of the program that runs the game. LarpMoreBetter, LarpCity, VIctory and others work this way.
- **No in-game tattoos without VODKA.** The game's own 2,100 tattoos were only found through VODKA's settings. The setup now writes down where your game is.
- **The game could crash while closing** when ViceHook was installed. A part of the mod was still running when the game shut down.
- Furniture that the game takes away is put back.

### New

- **Both studios are in the list on the map**, under the Nosee Ink symbol. Choose one and it is marked. Needs VISE 0.9.8 or newer.
- **Nosee Mod Menu:** mark a studio on the map, or choose "Get tattooed right here" and start without a studio.
- The studios now have names: Nosee Ink Northside and Nosee Ink Beachside.

### Please update

Use the newest VISE or ViceHook. The list on the map does not work with VISE before 0.9.8.
