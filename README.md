# Bumper Stickers

![Bumper Stickers: single stickers on a red Banshee](docs/title.jpg)

A [ViceHook](https://github.com/0x000NULL/vicehook) plugin for GTA VI story mode: put single bumper stickers on your
car and choose what goes where. Everything it uses is already in the game; the mod adds no pictures.

![The sticker menu on a Banshee with eight different bumper stickers](docs/screenshot.jpg)

- 776 of the game's own designs: the 90 it puts on bumpers itself, and everything in the mod shop's 19 sticker packs, on any car.
- 84 cars have bumper sticker spots, from 1 to 8 at a time, and most have two layouts to choose from.
- Every spot can be filled, emptied, moved and resized, and you see it on the car right away.
- Your car keeps its stickers: they are saved, and go back on when you come near it, also after a restart.

**Version 0.2.0, still an early version.** Made for GTA VI 1.0.2.1 (Xbox Series build) on PC. On any other version it
stays off. Not affiliated with Rockstar Games or Take-Two.

## Use

Press **`\`** (the key next to `]`; on keyboards without a `\` key of its own, the key in its place, like `#` on a German one) in your car, or next to the last one you drove, with the car standing still.

| Key | Does |
| --- | --- |
| Up / Down | choose a row: the group of stickers, the layout or a spot |
| Left / Right | change it |
| Tab | the next group of stickers |
| R | a random sticker |
| Del | empty the spot |
| W A S D | move the sticker |
| + / - | bigger, smaller |
| Home | put it back where it was |
| Q / E | turn the view |
| Enter | keep |
| Backspace | cancel |

The *Stickers* row at the top says which stickers the spots go through: the standard ones (all, singles, pairs or clusters) or one of the
sticker packs. If your car wears a pack from the mod shop, that one comes first. Spots can have stickers out of different groups.

**No keyboard?** In Kerosene go to Addons > Bumper Stickers, in ViceMenu to Plugins > Bumper Stickers. Choose *Open the Sticker
Menu*, then close that menu: the sticker menu opens. On a controller the d-pad moves and changes, A keeps, B cancels and the
shoulder buttons turn the view.

Another key: change `key=` in `BumperStickers.ini`, which the mod makes next to itself, and restart the game. It takes one
character, F1 to F24, or a key code like `0xDC`.

## Install

You need [ViceHook](https://github.com/0x000NULL/vicehook/releases/latest) 0.12 or newer (or VISE). Kerosene and ViceMenu installs already
have ViceHook. Close the game first.

**Easiest:** download [`bumper-stickers-0.2.0.zip`](https://github.com/DarthPotato/bumper-stickers/releases/latest) and drop it, still zipped, onto
`install.bat` in the ViceHook folder you unzipped (ViceHook 0.30 or newer).

**By hand, one file:** open the zip and copy `asi\BumperStickers.asi` into

- your launcher's `mods` folder, next to `ViceHook.dll`, or
- if you use VISE: its `plugins` folder, next to `vise_core.dll`.

**Remove:** delete `BumperStickers.asi`, or run `install.bat -RemoveMod bumper-stickers`.

Your stickers are kept in `BumperStickers.txt` next to the plugin. The mod doesn't
edit your save file; on a car you own, the game may save the sticker part itself, like any other part.

## Good to know

- A car you own is known by the game's own ID for it, so paint, wheels and upgrades don't matter. Any other car is known by
  its model and parts, and the mod keeps up with changes while you're near it.
- If a paint job or a shop takes the stickers off, the mod puts them back. To get rid of them, empty the spots in the menu.
- The mod is ready a short while after the game loads (about 10 to 20 seconds in our tests), and says so. The game sometimes moves its
  sticker data while you play. The mod then looks for it again and opens the menu by itself when it has it.
- Stickers other cars wear are left as they are. A stranger's car that is nearly the same as one of your saved cars could get
  its stickers. What you saved for your own car stays as it is.
- Switched off in Kerosene's Addon Settings, the mod leaves every car as it is. Your choices are kept, and stickers go back on once it's on again.
- Install it in one place only. If a second copy is running, it stays off and says so.
- Seen working in the game on the Sultan, Banshee, Buffalo, Reclaimer, APOC and Dominator, on Anachronic, VODKA and larp-more-better. The other cars use
  the same tables but haven't been tried. The controller buttons were only tried with a simulated controller.
- On a special edition or a car with another bumper the stickers may be saved but not show. Seen on a special Caracara 4x4.
- A very short press right when a sticker goes on can get lost. The menu stays open: press again.

## Changes

- **0.2.0:** on a car with a sticker pack from the mod shop, every choice showed the same sticker of that pack. Now it shows what you choose. New: the
  stickers of all 19 packs can be chosen too, on any car (686 more designs).
- **0.1.4:** opening the menu right after a car got its stickers back no longer leaves some of them off or wrong. If the game moves its
  sticker data at that moment, your car keeps what it had. A damaged `BumperStickers.txt` no longer costs you the good lines, and the old file is kept as
  `BumperStickers.txt.damaged`. A car the game has no ID for can no longer change what you saved for one you own, and two cars of yours that look alike each keep their own. Pressing the key while the mod is getting ready
  opens the menu as soon as it is. Kerosene's Off switch really stops the mod. Much less searching when something can't be found.
- **0.1.3:** a page in Kerosene (Addons) and ViceMenu (Plugins) with a button for the sticker menu, so a controller can open it too.
  Holding Enter, Backspace, A or B no longer counts as pressing it again and again.
- **0.1.2:** fixes the menu closing by itself, or doing nothing until you restarted the game. The game moves its sticker data while you
  play, and the mod gave up on it. Now it notices, looks again as often as needed, tells you to wait and opens the menu by itself.
  Damage to one design no longer blocks the others.
  Reloading mods while it's still getting ready no longer leaves it off, and with the menu open the view no longer gets stuck.
- **0.1.1:** no more short stutters while it looks for your cars nearby. Two identical cars you own no longer share stickers. The menu key works on German, French and other keyboards. No crash when
  mods are reloaded while it's getting ready. Your saved stickers are never written over when their file couldn't be read. Works in folders
  with any letters in their name, and says so when a car can't be changed.

## How it works

The car's sticker part names a layout and a list of designs. The mod finds those tables in memory, writes your choice into
them for a few seconds while it puts the part on, and then puts the game's own values back. Details:
[gta6-mod-research](https://github.com/DarthPotato/gta6-mod-research) (Car stickers, Owned cars).

## Build

Working on the code? Read [DEVELOPMENT.md](DEVELOPMENT.md) first.

`build.bat` (MSVC 2022 Build Tools, x64) builds `build\BumperStickers.asi`. `build-test.bat` runs the offline tests: all
165 layouts on made-up tables, the car ID lookup on made-up memory, and the whole plugin in a made-up game. `src\data.h` was made by `tools\gen.py` from unpacked game files: hashes, shapes and names we
wrote ourselves.

## Credits

By DarthPotato and Claude.

## License

MIT (LICENSE). `sdk\kerosene\kerosene_addon.h` is from [Kerosene](https://github.com/ACDevkit/Kerosene) (MIT, `sdk/kerosene/LICENSE`). The ViceHook SDK in `sdk\` is MIT (`sdk/LICENSE-ViceHook`); its `natives.h` is adapted from the GTA VI
NativeDB (CC BY 4.0), see `sdk/NOTICE-ViceHook.md`.
