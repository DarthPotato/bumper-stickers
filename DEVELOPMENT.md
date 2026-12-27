# Developing Bumper Stickers

A ViceHook plugin that lets the player choose each rear bumper sticker on a car, live, and puts them back on later.
It adds no files to the game: it changes the game's own sticker tables in memory for about 2.6 seconds.

What players see (keys, install, limits) is in [README.md](README.md). This file is for whoever changes the code.
State described: 0.2.0, for game 1.0.2.1 (`getGameVersion()` 1794606036). "Unverified" marks what nobody has checked.

## Source files

| File | What it does |
| --- | --- |
| `src/bumperstickers.cpp` | The plugin: script loop, menu, camera, keys, settings, save file, finding saved cars nearby |
| `src/stickers.h` | `Tables`: finds the game's tables and checks them. `Applier`: writes the choice, adds the part, puts everything back |
| `src/carid.h` | Reads the game's own ID of a car the player owns. Read only |
| `src/page.h` | Its page in Kerosene and ViceMenu, with the button for the sticker menu. Also the mod's version (`PAGE_VERSION`) |
| `src/kerosene_off.h` | Kerosene's Off switch. Kerosene only tells the addon to stop, and says nothing at all at a start while it's off; ViceHook runs our script on. So the script asks this file, which looks in Kerosene's own `settings.ini` at the start (`addons_enabled`, `addon_disabled`). The same file in all three mods (Street Names, Fair Profile, Bumper Stickers) |
| `src/files.h` | The plugin's files next to the `.asi`, with wide paths |
| `src/data.h` | Generated: 90 designs, 2 design lists, 610 spots, 165 layouts on 84 car models |
| `src/packs.h` | Generated: the mod shop's 19 sticker packs and their 686 designs, which come after the 90 in `DESIGNS` |
| `tools/gen.py`, `tools/names.txt` | Make `data.h`. The design names are ours |
| `tools/gen_packs.py`, `tools/pack-names.txt` | Make `packs.h`. Pack and design names are ours. Left out: 8 designs that have no picture in the game |
| `tools/test_core.cpp`, `tools/test_carid.cpp`, `tools/test_page.cpp`, `tools/test_run.cpp` | Offline tests |
| `sdk/` | ViceHook SDK (header, natives, import library) and Kerosene's addon header, with their licences |

## How it works

### The game's data

A bumper sticker set is an ordinary vehicle part in slot 0xE9E16D84 (`stickers_bumper_rear`). The part names a *placement*,
which names a *layout* (the spots), a *kind* of place and a *list* of designs. All of it stays in memory as plain tables of u32:

- **Placement, 48 bytes:** `[0]` name, `[1]` 0, `[2]` layout preset, `[5]` kind of place (0xB0D7B343 for every bumper), `[6]` list. The low half of `[7]` is a half float: the chance
  that a spot stays empty (0.25 in most).
- **Spot, 40 bytes:** `[0]` name, `[1]` tag, `[2]` bytes `3, width class, height class, flag`, `[3]` size and `[4]` position, two
  half floats each. A bigger size number is a smaller sticker.
- **Design, 88 bytes:** `[0]` name, `[2..3]` the texture's 64-bit name. Bytes 59 and 60 are its width and height class.
- **List:** an array of design names, 70 or 61 long.

A spot only shows a design with the same two shape classes.

**Sticker packs** (mod shop) are a part of their own, slot 0xD1588A4A. A pack names a kind of place and a list of its own, and the game takes that list for every
placement of that kind on the car, not the placement's. No design of a pack is in the two bumper lists. Up to 0.1.4 our changed list was therefore never
read on such a car: each choice showed the one design of the pack whose shape classes fit. So `put` also gives the placement a kind that no pack names
(`NO_PACK`), and puts the old one back with the rest. The rest of the car keeps its pack.

**Picture lists.** For every part the game has a list of the pictures it loads when that part goes on: the 64-bit texture names of the part's designs and one more
that all parts share (0xFFAD4FA9E155C431). A bumper part has 71 or 62 of them. A design whose picture is in no list of a part on the car stays invisible, without any error. The standard
designs and those of the car's own pack show without help; for all others `Applier::load` puts the chosen names in the place of standard ones nobody chose, for the same few seconds.
The record that points to it, in u32: `[-2]` 0x100, `[0]` the part, `[6]` and `[7]` the number of names, `[8..9]` the address. `[-1]` and `[1]` are 0 for most parts and something else for 16 of them.
When a list isn't found or isn't what `goodPics` expects, it's left alone and only those stickers are missing.

### Finding the tables (`Tables::find`)

There are no fixed addresses for these. A thread of its own reads all committed, writable, non-image memory in 4 MB pieces with
`ReadProcessMemory` (a page that disappears meanwhile is a failed read, not a crash). It looks for the known names from
`data.h`, then compares the fields around each hit. All 1273 found is the full score: 165 placements, 165 spot runs, 165 picture lists, 776 designs, 2 lists.
The log says how many were found and how long it took (5 to 15 seconds; when something is missing up to 45, because then it reads everything).

- **The game moves these tables while it runs.** Seen on VODKA: an address found at the start is dead later in the same session.
  Up to 0.1.1 that closed the menu, and after three searches the mod did nothing until a restart.
- So before every change `Tables::sound` compares the layout, its spots and its list with `data.h`, and `soundDesign` each chosen
  design. On a mismatch nothing is written and the tables are searched again.
- There is no limit on searches, only a growing wait: at once, then 1, 2, 4, 8 and 10 minutes. When the player asks for the menu it
  searches right away. A save that worked, or a look in which everything was right, resets the wait.
- While idle it checks four layouts and 24 designs every half second, so it usually notices before the player does.
- If the menu was wanted, it opens by itself after the search (`wanted`).
- **The search reads this plugin's memory too.** A copy of a table left on our stack or heap looks just like the table, and the stickers would be written there: nothing
  shows. Offline that happened with 0.1.3 once a few thousand checks had left copies on the heap; never seen in game. So every copy is in a `static`, which is part of the DLL, and image memory is left out of the search.

### Putting stickers on (`Applier`)

1. `put` gives every chosen design its own pair of shape classes and gives its spot the same pair. That is how any design fits any
   spot. Empty spots get class (4,0), which no design has.
2. It writes size and position, fills the list with only the chosen designs, and sets the chance to 0.
3. It takes the old sticker part off. `tick` adds the new part 250 ms later. Removed and added in one go, the game changes nothing.
4. The tables stay changed for 2.6 seconds, because the game reads them a moment after the part goes on. After 0.4 s the usual
   stickers often came back; 2.2 s was enough in our tests.
5. `release` puts the old values back, newest first. A place that no longer holds what we wrote is left alone, and so is one whose neighbours
   aren't the table's own any more (`ours`): the game may have given that memory to something else.
6. The 2.6 seconds are counted from when the part went on (`since`, `over`). Up to 0.1.3 opening the menu in that time started them again for a part that was already on.
7. A chosen design that wasn't found: refused at first (`strict`), so the tables are searched again, and left out after two failed rounds. The rest still goes on.

Only one car can be done at a time, since the tables are shared. Another car that gets its stickers in those seconds would read
the changed tables too. That follows from the method; we haven't seen it.

### Knowing a car

- **Owned cars:** the game's scripts keep a record with the car's 16-byte entity handle. The ID is 76 bytes before the handle and
  the model 72 bytes after it. The records are in a 16 MB block. `carid.h` takes its address from the instruction at game base +
  0x4BEAAB5 (`sub rax, [rip+x]`, checked before use). The block is garbage collected and has holes, so records are looked up again
  and holes are skipped. The handle changes when the car is streamed out and back. The ID doesn't.
- `carid::Finder` spreads that search: 128 KB a frame, up to four cars in one pass. `carId()` does it all at once and is only used
  when the menu opens and saves.
- **Other cars:** same model, and at least 90 % of the other parts the same. Two random cars of a model shared 60 to 75 %. Two owned
  cars never match by looks.

### The script loop (`run`)

It waits for the player and a faded-in screen, checks the game build, and takes a mutex named after the process, so a second
copy stays off. Then come settings, save file and search. After that, each frame:

- `Finder::tick`, `Applier::tick`, and the menu if it is open.
- `dressOne`: looks at cars within 70 m and puts saved stickers back on one car. The player's own car goes first. Cars
  beyond 90 m are forgotten and looked at again on the way back. A car that didn't match is tried again after 5, 15, then 40 s.
- `learn`, every 4 s: keeps the saved looks up to date, and notices when a shop took the stickers off.

`Share` limits the looking around to 0.15 ms a frame, by time and not by count, and then waits for the next frame. After a look the
plugin rests at least 0.7 s, or twice as long as the look took, at most 3 s.

### The page in Kerosene and ViceMenu (`page.h`)

One button. Neither menu closes when it is pressed, an addon can't close Kerosene's, and both read the same keys as the sticker menu. So the
button only sets `asked`, and `page::opened` runs once that menu is closed: Kerosene's tick looks at `KEROSENE_STATE_MENU_OPEN`, ViceMenu raises
the event `menu_closed`. The key that closed it may still be down, so held Enter, Backspace, Esc, A and B are ignored (`ends`).
ViceMenu doesn't wrap an info line, so its help is two short ones.
`page::leave` takes the tick back before the plugin goes: Kerosene only notices a second later, and counts a fault for each call.
The three `kerosene_addon_*` exports are what the Kerosene Workshop asks for. The manifest is optional.

### Threads

Everything runs on ViceHook's script thread except `Tables::find`. That thread holds a reference to the plugin's module
(`GetModuleHandleEx`, then `FreeLibraryAndExitThread`), so a plugin reload can't unload the code under it. `stop` ends it early.
`unloading` then waits for it: while it holds the module, Windows gives a reload the old copy back, and `DllMain` doesn't run again
(seen in game on VISE 0.9.9: no stickers until the next reload). Never wait for it in `DllMain`.
VISE refuses natives in `unloading`, so with the menu open the camera stayed where it was (seen in game). The old copy now leaves the camera's
number in an environment variable of the game's process, and `viewBack` in the new copy puts the view back.
Whether natives work there is tried, not guessed from the thread: ViceHook's scripts can change threads.
`unloading` runs before a reload: it closes the camera and gives the tables back while the plugin's script still exists.

## Build

`build.bat` needs MSVC 2022 Build Tools (x64). The path to `vcvars64.bat` is written in both `.bat` files; change it if yours is
elsewhere. Output: `build\BumperStickers.asi`, with the C runtime linked in. `build\` is ignored by git.

`data.h` only changes with a new game version. `tools/gen.py <vicerpf.exe> <work folder>` (Python 3, run from the repo folder) reads unpacked
game XML plus `menu.json` (designs, lists) and `spots.json` (layouts, cars). **The scripts that made those two JSON files are not
in this repo**, so a new game version means writing that step again. Read `gen.py` for the fields it needs.

## Tests

`build-test.bat` builds and runs all four. No game needed.

- **test_core:** all 165 layouts on made-up tables, with standard stickers, pack stickers and both. Each spot gets its own design, the picture of every chosen design is loaded, memory is the same afterwards, values changed by
  someone else are left alone, and unexpected tables are never written to. It uses `assert`, so never build it with `NDEBUG`.
- **test_carid:** a made-up 16 MB block with holes. Records at every piece edge, lookalikes, several cars at once, and times.
- **test_page:** the button against a made-up Kerosene and `ViceHook.dll`: opens once, only after that menu closed, not after the addon was switched
  off or the plugin left, and the manifest says the same as `kerosene_addon_info`.
- **test_run:** the whole plugin in a made-up game with cars, a clock, keys and the tables, which reads them a second after a part goes on, as the real one does.
  It checks what each car SHOWS: the menu opened while another car is dressed, tables that move, entries that are never found, lookalikes (owned and not), IDs that come late, a damaged
  save file, Kerosene's Off (also in the middle of a look around), and leaving with the menu open.

In the game, on a copy of a save, before a release:

1. `ViceHook.log` says 1273 of 1273 tables, and the "ready" message names the right key.
2. Open the menu in the car, and standing next to it. Change every spot, move, resize, random, empty, other layout, both ends of the view.
3. Cancel: the car has what it had before. Keep: "Stickers saved."
4. Restart the game: the stickers go back on, and the log line says `known by its id` for an owned car.
5. Drive or teleport over a kilometre away and come back. Then respray the car. The stickers return both times.
6. Remove all stickers, restart: they stay off.
7. Reload the plugins (Insert), once with the menu open. No crash, and the camera is back to normal.
8. Other cars nearby still have the game's usual stickers.
9. Frame time: `getPluginTime`, shown on ViceMenu's Mods page. Look at the highest frame too, over several game starts.

ViceHook's own pipe (`[pipe] on=1` in its settings) can send keys and pad buttons, reload the plugins and save a picture, all without the
keyboard or the focus. That is how 0.1.3 was tested.

## Files it writes

All next to the `.asi`, named after it. Wide paths, because a folder name outside the PC's code page broke the first version.

- **`BumperStickers.ini`:** section `[BumperStickers]`, `key=`. Read once at the start, made if missing. One character, F1 to F24, or
  a code like `0xDC`. Without a `\` key of its own, the keyboard's key with scan code 0x2B is used.
- **`BumperStickers.txt`:** one car a line, all numbers hex except the spot, size and moves:
  `car MODEL PART s SPOT DESIGN SIZE DX DY ... id ID p PART p PART ...`. `id` only for owned cars. `p` are the car's other parts.
- The file is written to `BumperStickers.txt.new` first, then swapped in. If the old one exists but couldn't be read, it is never
  written over. Keep both rules.
- Lines that make no sense are left out and the rest is used. Before the first save after that, the file as it was is copied to `BumperStickers.txt.damaged`
  (`.damaged2` and so on when there is one already, the ninth is written over). No copy, no save.
- Log lines go to `ViceHook.log` and start with `BumperStickers:`. The first one has the plugin's version.

The plugin never edits a save. The sticker part itself may be saved by the game with an owned car, like any part.

## Launchers and script hosts

- **ViceHook 0.12 or newer** is what we declare. All the exports it imports are linked directly, not looked up.
- **VISE** loads it through its ViceHook bridge. There `worldGetAll` returned -1 (0.9.7), and takes 20 to 120 ms a call since 1.0.0, so cars are listed with an itemset and
  `_GET_ENTITIES_NEAR_POINT`.
- **Installed twice** (a `mods` folder and VISE's `plugins`): the mutex keeps the second one off.
- **Keys:** launchers and Kerosene use every F key, so the menu is on `\`. F7 was first person in larp and VODKA.
- **Controller:** pad buttons reach the key handler as `VK_GAMEPAD_*`. On VISE, `blockGameInput(VH_BLOCK_PAD_NAV)` takes A, B and
  the d-pad from the pad itself, so don't read the pad directly while the menu is open.
- The sticker menu is drawn with ViceHook's `drawRect` and `drawText`. Its page in ViceMenu or Kerosene only has the button.

## Speed

Measured in game: 0.03 ms a frame once the cars nearby are known. 0.45 ms in one slow start with the menu open.

The price of a native changes with every start of the game: under ViceHook 0.31 about 1 to 28 microseconds each. So never loop over
all cars in one frame. Before 0.1.1 the ID search took 8 to 12 ms in one frame, a visible stutter.

## Known limits and what was never tested

- Seen working on the Sultan, Banshee, Buffalo, Reclaimer, APOC (`zion2`) and Dominator (`dominator7`). The other 78 models: unverified.
- **Special Caracara 4x4 (`caracara4x4`, one the player owned): stickers go on and are saved, but nothing shows.** Its layouts put them on surfaces 19, 21 and 22 of
  the rear bumper. Probably that truck has another bumper without them; not checked. A standard Caracara 4x4 wasn't tried.
- The menu with a real controller: unverified. With ViceHook's made-up one (`pad` in its console) opening, choosing, keeping and cancelling work.
- 0.1.2: the game moved its tables in two game runs (VODKA and larp-more-better) and the mod found them again within the search time.
- The last change before the 0.1.1 release (the longer rest after a look, commit f7ee232) had only offline tests. Later game runs of
  the released build aren't written down in detail.
- 0.1.2 was tested on VODKA with VISE 0.9.9: menu, two spots, saving, four reloads, one of them during the search. On larp-more-better with
  VISE 0.9.9: starts, finds everything, recovers from a move, the menu opens and a reload with it open puts the camera back. Placing and
  saving stickers there was last tried with 0.1.0.
- Again on 2026-12-25, VODKA 0.9.2, Kerosene 0.15.0: VISE 1.0.0 and ViceHook 0.34.0 without VISE. Menu, a sticker on the bumper, saving, a reload with
  the menu open. It found the moved tables again. ViceHook counted 0.06 to 0.6 ms a frame (half of the time under 0.21), most 5.9 ms in one frame, in
  a start with 19 to 22 us a native.
- 0.1.3 on 2026-12-26, VODKA with ViceHook 0.34.0 and Kerosene 0.15.0, then again with Kerosene 0.13.5 (ViceHook 0.15.0): the button in Kerosene, in the
  first run also in ViceMenu, a sticker chosen, saved and back on after a reload, installing, updating from 0.1.2 and removing while playing, five
  reloads (one with the menu open), ViceMenu's "Install from a zip" and Remove, the save after an autosave without the mod. No faults.
  All with a made-up pad.
- 0.1.3 on larp-more-better 0.8.1 with VISE 0.9.9 and Kerosene 0.13.1, the same day, tried by the maintainer: the button, two stickers on an APOC, saving. No
  faults in the log. Not tried with 0.1.3: a real controller, and the same car again after a restart (its line was read).
- 0.1.4 on 2026-12-26, VODKA, copy of a save, made-up pad. Kerosene 0.15.0 with ViceHook 0.34.0: update from 0.1.3 while playing, a stranger's Sultan didn't get the saved Sultan's
  stickers, two stickers chosen and saved on it (the saved car's line unchanged), still on after a reload, off and on in Kerosene, off in the middle of the search, still off after
  a reload and after a restart. 0.05 to 0.08 ms a frame, 7.8 ms once when stickers go on. Kerosene 0.13.5 with ViceHook 0.15.0: start, off, reload, on, the search.
  Offline only: two of the player's cars that look alike, the damaged save file, moved tables, Cancel on a car that was
  dressed by its looks before its record was there.
- The final 0.1.4 the same day, copies of a save, a Sultan, with three plugin reloads each (one with the menu open): sticker chosen, saved, back on after the reloads, off and on in
  Kerosene. VODKA with ViceHook 0.35.0 and Kerosene 0.15.0; larp-more-better 0.8.1 with VISE 1.0.1 and Kerosene 0.15.0; VODKA with VISE 0.9.9 and Kerosene 0.13.1. No faults.
- 0.2.0 on 2026-12-27, copies of a save, VISE 1.1.0. Anachronic: Dominator with a pack and Banshee without one, standard stickers, the car's own pack, other packs, three packs on one car, twelve
  changes in a row, saving. larp-more-better 0.9.1: the same pack stickers on a Dominator from the menu, and back on a saved Dominator after a restart. 1273 of 1273 tables in 5 to 7 seconds on both. No faults, no growing memory. Not tried in the game with
  0.2.0: ViceHook without VISE, VODKA, a controller, Kerosene's Off, a plugin reload with the final build.
- **A very short press just as a sticker goes on can get lost.** The game stops for a moment then, and ViceHook looks at the pad once a frame. 5 of 45
  presses of 80 ms never reached the plugin, all of them in that moment; the menu stays open and the next press counts. 0.1.2 has the same limit.
- On the Buffalo's second layout the spots stayed blank even with chance 0. Reason unknown.
- When the ID record appears after a load, and whether a car that isn't registered ever has one: unknown.
- A stranger's car that is 90 % like a saved one without an ID can be taken for it.

## Traps: these crashed or failed

- **Made-up shape classes crash the game** when the part goes on (250 and 100 did). Stay within 0-4 for width and 0-3 for height.
- **`GET_CLOSEST_VEHICLE` crashed the game.** Use the itemset search.
- **`GET_MODEL_DIMENSIONS`** needs the 64-bit model key and two 16-byte aligned vectors. With the 32-bit hash it writes nothing.
  Unaligned buffers would crash, because it uses aligned moves.
- **A car can have about 150 parts.** With room for 128 the old sticker part was missed, never came off, and nothing changed.
- **`addVehiclePart` can say TRUE for a refused part** (seen in another sticker slot). Read the parts back when in doubt.
- Don't write to the tables without `sound`, and don't skip `release` on any way out.

## Release steps

1. Change the version: `PAGE_VERSION` in `src/page.h`, and in `README.md` the version line, the zip's name in the install text, and Changes.
2. Run `build-test.bat`, `build.bat`, then the game checklist.
3. Package. The maintainer's packaging script writes `bumper-stickers-<version>.zip` and a `.sha256`, and refuses a plugin that has a
   private path in it. The zip holds only `vicemod.json` and `asi/BumperStickers.asi`. ViceHook's installer accepts nothing
   besides `vicemod.json`, `asi/`, `scripts/<id>/` and `data/`.
4. `vicemod.json`: `id` bumper-stickers, `name`, `version`, `author`, `game_build` 1.0.2.1, `needs.vicehook` 0.12.0.
5. Check that the `.asi` in the zip is the one you tested. Tag `v<version>` and attach the zip and the `.sha256` to the release.
6. Never commit game files, saves, logs, `BumperStickers.txt` or private paths. The maintainer decides when to push and release.

This repo is the source. Older working copies elsewhere, with a copy script that strips test code, are behind it: don't copy from them.

## Dropped ideas

- **Single designs as parts:** the game refused all 40 tried. They only work through a layout.
- **The small rear-window stickers** (slot 0x12E67559): 14 of 14 parts refused.
- **Naming the pack's list in the placement** instead of touching the picture list: tried in the game, the stickers stay invisible. The picture list belongs to the part, not to the design list.
- **Full wraps and themed packs:** they work as parts, but the goal is small stickers one by one.
- **Favourites, and copying stickers from another car:** planned at first, never built.

The game's data in more detail: [gta6-mod-research](https://github.com/DarthPotato/gta6-mod-research), "Car stickers", "Owned cars" and
"What a native call costs a plugin".
