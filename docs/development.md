# Development notes

How each part works, where it is, and how it is tested. For playing, see the
[README](../README.md).

## Layout

- `src/game`: the rules, in integer arithmetic with no platform code, so they can go back to the NES later
- `src/platform`, `src/main.c`: window, controllers, sound and timing
- `tests`: compares the rules, every link between rooms, and the enemies with the original
- `tools/re`: tools for reading the original
- `reference`: the original recompiled for Windows, for comparison only
- `tools/art`: draws the new pictures and writes them as C
- `assets`: the app's icon in every size, made by `tools/art/icon.py`, and the name for the readme, made by `tools/art/wordmark.py`
- `tools/sound`: makes the samples of the new music

## Tests

The programs named `*_check`, and `reach` and `world`, are built with the game and take
the ROM's path. For example:

    build/play_check "rom/Deadly Towers (USA).nes"

`MurderousMinarets --selftest` starts the game in a hidden window and plays it through a
virtual controller, without sound.

**A test must never be heard.** Somebody may be working at the PC. Whenever you start the game to test
or look at something, also from a script, pass `--mute`, before the ROM's path:

    build/MurderousMinarets --mute "rom/Deadly Towers (USA).nes"

- `--mute` silences music and effects from the start. All else goes on as with sound, so it changes no result.
- `--selftest` and `tests/compare_update.py` do it by themselves. The programs named `*_check` never play a sound.
- A build from before there was `--mute` does not know it and is heard. It needs `SDL_AUDIO_DRIVER=dummy` in the environment instead.
- The original as a program knows neither: start it with `--headless` and `SDL_AUDIODRIVER=dummy`, as the scripts do.
- In the emulator, give `--mute` to `adb` as `android/README.md` shows.

The Python scripts in `tests` compare the new game with the original,
step by step. They need the original as a program, or a recording made with it, and
[`reference/README.md`](../reference/README.md) says how to build that. Each script lists its
arguments at the top. The tools in `tools/art` need Python too, and some need numpy or Pillow.

## Rules for the repository

- Nothing of the original's goes in: no ROM, and no picture, music or story text taken from one.
- Pictures made by a tool in `tools/art` are changed there, not in the C file it writes.
- Each change from the original gets a switch in `src/game/changes.def`.
- Anything new that he can find, carry or change for good goes in the save as well.

## Releases and RecompLauncher

### The version

Nobody writes the version down. It is `0.X`, and `cmake/version.cmake` counts X in git: one more for
each commit on `main` since 0.1.1 that changes `src`, `android`, `packaging` or `assets`. Merges, and
commits that only touch notes, tests or tools, don't count. So give each feature one commit. CMake prints
the version, and works it out again after each commit. A copy without the history has no version: the
title shows none, it looks for no updates, and it can't be packed. Clone all of it, not with `--depth`.

### Putting out a release

Build all three from the same commit on `main`, with nothing changed since:

- The zip. The option builds SDL3 from source, so that it needs no other library:

      cmake -S . -B build-release -G Ninja -DCMAKE_DISABLE_FIND_PACKAGE_SDL3=ON
      cmake --build build-release --target package

- The AppImage, with `packaging/linux/appimage.sh`.
- The Android app, always with the same key (`android/README.md`).

The tag is `v` and the version CMake printed, such as `v0.5`. It may skip numbers. Games that are already
out there update from this release, so:

- The files' names must end in `-Windows-x64.zip`, `-Linux-x64.AppImage` and `-Android.apk`.
- The zip must hold plain files with no folders, `MurderousMinarets.exe` and `recomplauncher.json` among them.
- Attach all three to a draft, then publish it. It must be the latest release and not a prerelease.
- Don't replace a file later. Put out a new version instead.

### RecompLauncher

[RecompLauncher](https://github.com/elripalda/RecompLauncher/blob/main/docs/DEVELOPERS.md) reads
`recomplauncher.json` from the top of that zip: which ROM to ask for, how to start the game, and
which settings to show. Keep it in step with the options in `src/main.c`.

- It starts the game with `--game` and the ROM. If that ROM is wrong, the game ends with code 20 and the launcher explains.
- It names a folder in `RECOMPLAUNCHER_DATA`. All the game writes must go there, so ask `data_folder()` in `src/platform/folder.c` for the place. New save files belong in `saves` in `recomplauncher.json`.
- `RECOMPLAUNCHER_MODE` is `bigpicture` in its view for televisions, and the game then starts in full screen.

## Linux

`packaging/linux/appimage.sh` builds the game with its own SDL3 and packs both as
`MurderousMinarets-Linux-x64.AppImage`, with `recomplauncher.json` at its top. The name has no version,
so `recomplauncher.json` always finds it and an update can keep it. Run it on the
oldest system the game should work on, because it needs that system's C library or a newer one: so
far Ubuntu 22.04, which WSL has as well.

- The file begins with the AppImage project's starter program. The script checks its SHA-256, and stops when the project has a newer one: try that, then put its sum in the script.
- In WSL, always pass `-DCMAKE_DISABLE_FIND_PACKAGE_SDL3=ON` as the script does, else CMake finds the SDL3 of MSYS2 on the Windows side. A build folder inside WSL is much faster than one under `/mnt/c`.
- The name `MurderousMinarets` in `SDL_SetAppMetadata` ties the window to the `.desktop` file, for its icon.
- Never give a function a name the C library has, such as `bind`: other libraries then call ours, and the game crashes on Linux only. `nm -D --defined-only` on the program should list nothing.
- An AppImage can't write beside itself, so the game keeps everything in `data_folder()`.

## Android

`android/` wraps the same CMake project in SDL's Android activity, and its README has the commands.

- `src/platform/touch.c` has the buttons on the glass: where they are, what fingers do on them, and how they look. `build/touch_check` tries them on screens of many shapes. On a PC, `--touch` shows them, with the mouse as the finger. The buttons hide when a controller connects. A touch only brings them back until that controller has been played with, since some phones report one that isn't there.
- A phone can lose power at any moment, so write files with `replace_file` in `src/platform/folder.c`.
- `src/platform/suspend.c` keeps the game in `suspended.sav` when the app leaves the screen, in the save's own format. A fresh start shows the title, where Continue goes on from it. Saving, Quit to Title and the end of the credits delete it, so it is always newer than every save. At a moment when he can't save, and on the title, the file stays as it was.
- Quit on the title ends `main`; SDL then calls `finish()`, and `GameActivity` takes the app off the recent apps and ends its process.
- SDL stops the program while the app is out of sight, so `app_event` in `src/main.c` has to do its work at once and not in the main loop.
- `screen.within` is the part of the window that is left for the picture.

### The second screen

`src/game/secondmap.c` draws the map for it: the pause screen's local map without the words about buttons,
with the Orange Crystal's arrow, which is otherwise only on the minimap. `src/platform/second.c` sends
the picture to `SecondScreen.java` when it changes, which shows it in a `Presentation`. While it is
there, `src/main.c` leaves the minimap out.

- Only a display that Android marks for presentations can take it. The first screen usually isn't one, so when the game runs on the second screen, the minimap stays.
- Until the player chooses, the map is on for a screen of the device itself and off for all others, where a television may be showing the game. The AYN Odin 2 lists a second built-in screen that doesn't exist, with the name and size of the first; such a twin also starts off.
- The window can't take the focus, or a finger on it would take the controller away from the game.
- To try it on one screen, in the emulator or on a phone: `adb shell settings put global overlay_display_devices 1240x1080/320` adds a second one in a corner, and `null` instead of the size removes it. Turn Second Screen on in the options, since Android doesn't call it built-in.

## Finding the ROM

`src/platform/romfile.c` looks in this order: the path on the command line, the file the
player chose before, then every `.nes` and then every `.zip` file in a folder named `rom` in `data_folder()`, where
the game is started, beside the program and one folder up. If it finds none,
`src/platform/askrom.c` asks, with the system's file selector or a file dropped on the window.
A path on the command line is never remembered, and if it is bad, the game ends instead of asking.

The path of the chosen file is kept in `rom.txt` in `data_folder()`. Android hands out
addresses that don't last, so there the game keeps a copy of the file itself, in
`rom/game.nes`. `--rom-home FOLDER` looks and remembers in that folder only, for tests.
A zip file is known by its first bytes, not its name. The game tries each file in it that has the
right size, so names and folders inside don't matter. `src/platform/zip.c` unpacks it and is our own,
without a library. It reads stored and deflated files, not those with a password or in the zip64 form. `tests/compare_zip.py` packs
made-up files in many ways, damages them too, and checks it with `build/zip_check`.

`build/romfile_check` with the ROM's path and an empty folder checks finding, refusing and
remembering.

## The Japanese release

The game also takes the ROM of *Mashou*, as the original is called in Japan. `rom_load` tells
the two apart, `Rom.release` says which it is, and the game follows it:

| | USA | Japan |
|---|---|---|
| Strength of the Short and the Normal Sword | 6 and 9 | 4 and 8 |
| Coins of 5 from ordinary enemies, with the switch `coins` off | 2 in 16 | 1 in 16 |
| A bell from a boss that came back | Counts for nothing | Counts like any other, up to seven in all |
| Agate Necklace | | Is called Orange Necklace |
| Title | Deadly Towers | Mashou's own logo and company lines |
| Story and credits | | Rise faster, with a few other words; the text is English in both |

Rooms, enemies, shops, music and all other rules are the same. Bosses only come back with the switch
`bosses` off, so only then can a bell be taken twice; `Game.bells_again` counts those.

All addresses in the code are the USA release's. Much of the Japanese one's bank 0 lies a
little lower, and `rom_byte` makes up for that. What each has in its own place has a table by
release, in `title.c` and `ending_art.c`. Every test takes either ROM; `reference/README.md`
says how to build the original of the Japanese one to compare with.

## Title

The picture slides in, and Start or A begins. Up and Down
choose between New Game and Quit, and Continue and Load when there is a saved game. A finger
chooses what it is on. If nobody presses a button, the story scrolls by
and the picture comes back; any button cuts it short. A new game begins with the same story
(`TITLE_OPENING`), which only Start or the confirm button skips; a finger counts as Start. After the credits the title returns.

The story rises over the title's picture without its words, dimmed (`paint_story`). Its text is our own, `new_prologue`
in `src/game/ending_art.c`, after the one in the Japanese manual, since the original's English is a rough translation. A line has room for 30 letters.
When its number of lines changes, so must `rise_new` in `title.c`. The switches are `opening` and `storytext`; without the second
the text is the ROM's. The ending's story and the lines in the throne room (`new_story`, `new_caption`) go with it and have the same switch.
In `new_story` the last picture must stay 1024 lines down, as in the original, or `STORY_LENGTH` no longer fits.

`src/game/title.c` runs and draws it. The logo and the letters come from your
ROM; the towers, the moon and the lake are our own, made by `tools/art/title.py`. With the
switch `title` off, or the original's graphics, it looks as the original does and is silent
as well: the music here is the original's password screen's. `build/title_check` with the
ROM's path tries the buttons, and `tests/compare_title.py` compares every picture of the
title and story with the original.

## Debug console

The console opens over the game, which waits meanwhile. It lists a switch for each change
from the original game. Up and down move, right is the new game's way, left the
original's, and A or Enter flips. The first two rows set everything at once.
The third, `mute`, is no change from the original, and those two leave it alone. B, Start,
Escape or the key that opened it closes it. The switches last until you quit, also
through a new game. A change shows at once or when he next enters a room.

You can also type a command and press Enter; Tab brings back the last one.

| Command | |
|---|---|
| `new`, `original` | Sets every switch |
| `minimap`, `minimap original`, `minimap new` | Flips or sets one switch, by its name in the list |
| `where` | The room he is in, and where |
| `room 1C`, `tower 3`, `boss 3`, `dungeon 5`, `dungeon 5 7F` | Goes there (7F is a cell) |
| `give shield` | Gives an item; part of the name will do |
| `ludder 500`, `health 80 150`, `bells 5 2` | Sets his Ludder, his health and the most he can have, or the bells taken and burned |
| `mute`, `mute on`, `mute off` | Turns all sound off or back on; `--mute` starts the game without it |
| `safe` | Nothing hurts him, until you say it again |
| `slay` | Slays the enemies in the room |
| `load` | Goes on with the saved game |
| `help`, `close` | |

One thing has no switch, since the original's are not in this game: its own item and
shop screens. With `keep` and `halfludder` off, dying does what typing the password
back in does in the original, without the password screen. `keep` is the one switch that is off at the start; `new` turns it on as well.

To add a switch, put one line in `src/game/changes.def` and ask `change_on(game,
CHANGE_...)` where the two games differ. The list, the commands and `build/console_check`,
which flips every switch and plays on, pick it up from there. The comparisons with the
original turn every switch but the graphics off, through `original` in `src/game/game.h`;
nothing else should read that. The console is in `src/debug`, and `src/platform/overlay.c`
draws it.

## Buttons

`src/platform/input.c` turns keys and controllers into the game's buttons. The face buttons go by
their place, the same on every controller, and `input_use` says which of two jobs they have:

| | In play | On a screen, in a shop or in the ending |
|---|---|---|
| Lower | `BTN_B`, the shield | `BTN_A`, confirms |
| Right | | `BTN_B`, drops, leaves |
| Left | `BTN_A`, attacks | |

`on_screen` in `src/main.c` chooses, so a new screen must be added there. A button held while
that changes does nothing until it is let go.

These are only the usual ones. `Controls` in `src/game/controls.h` says which code does each action,
on the controller and on the keyboard, and `src/platform/bindings.c` knows what the codes are, how they are drawn and
which keys can't be chosen. `controls_set` keeps every action on a button of its own, so nobody can lose the way
to confirm or go back. A controller that lacks a chosen button has the usual ones instead. `src/game/bindmenu.c` is the
screen behind Set Buttons; `follow_bind` in `src/main.c` waits for the button. For a new action, add it to `Action`
and to the tables that have a place for each, and a row to that screen.

Pressing the right stick in sets `Input.looks`, unless he chose it for an action, and `next_look` in `src/main.c` steps the Graphics
option and keeps it. F9 steps only the drawings, and keeps nothing.

Controller on the Options page (`PadChoice`) overrules what SDL makes of the controller. Android passes on the letter of a
button, not its place, and SDL takes a controller it doesn't know for Xbox's. So a Retroid whose system is
set to Retro has A on the right and X at the top, while the game thinks of them as the lower and the left one. With
Switch/SNES chosen, `goes_by_letter` in `src/platform/input.c` puts them right.

`src/game/buttons.c` draws the buttons as on the controller he used last, or as keys. In a text for
`menu_draw_words` or `worldmap_text`, write `SIGN_OK` or `SIGN_BACK` for what they do on a screen,
`SIGN_ATTACK` or `SIGN_SHIELD` for play, never a letter: `SIGN_OK " Use"`. A sign takes the
place of one letter and is a little larger, so leave a space around it. SDL knows the kind
of controller, also behind Steam; one it doesn't know counts as Xbox's. On a phone's glass
the signs are the A and B of its buttons. The original shows no buttons, so there is no switch.

`build/pad_check` tries virtual controllers of each kind, that choice, and buttons and keys mixed at random.

## Picture

The picture goes through a simulated CRT television, wired with an RCA (composite)
cable. `src/platform/signal.c` makes the signal and takes it apart again, for each cable in its
own way: RF adds snow, a faint second picture and lines that waver; S-Video carries the brightness
apart from the colors; RGB loses nothing. `--no-crt` starts with plain pixels instead.

### The wide picture

On a wide screen the picture shows more of the rooms that scroll sideways. The rules still work with
the original's view, 256 dots wide from `game_screen_under`; `extra` in `Game` says how many more dots he sees, and
`sight_left` and `sight_right` in `src/game/camera.c` where the picture begins and ends, counted from that view's left
edge. Ask those two, not 0 and 255, whenever something depends on being in sight. With `extra` at 0 all is as in the original.

- `screen_wide` in `src/platform/screen.c` picks the width: with the CRT it fills the window, about 372 dots at 16:9, and with plain pixels as many square dots as fit at a whole size. It is never below 256 or above 896, which `WIDE_MOST` sets: enough for 32:9, and less than the shortest of the wide rooms. Upright phones keep 256.
- `render_wide` in `src/game/render.c` draws the room in strips of 256 dots. Towers, single rooms, the title and the menus are drawn as before and stand in the middle.
- More is awake at once, so a wide picture is somewhat harder. `build/wide_check` with the ROM's path measures how often blind play is hit at each width and checks the rest; with a folder as well, it puts pictures there.
- The switch is `wide`, and Picture on the Options page sets it. Like the CRT filter, it isn't part of the Graphics option.

## The pause screen and its options

`src/game/pause.c` has the four pages and the row of buttons on the top 24 lines (`TABS_H`), which
every page leaves free. `src/main.c` does what it asks for: saving, and what an option changes in the
window. A page that a switch turns off has no button. Its pictures are made by `tools/art/menus.py`.

`src/game/options.c` is the Options page. Each of the three Modern options sets a group of switches, by
the group each has in `src/game/changes.def`: LOOK without the CRT, the wide picture and `quit`, MUSIC, and all the others. `save`,
`worldmap`, `areamap` and `dungeonmap` are left out, so that the Map and Save pages stay. A new switch joins by itself.
The page shows ten rows at once and scrolls when a machine has more. Quit to Title asks first (`Pause.sure`), then `quit_to_title` in `src/main.c` starts
afresh, so that nothing of the old game shows on the title.
`src/platform/settings.c` keeps the choices in `options.txt` in `data_folder()`; `--options FILE` keeps
them elsewhere, for tests. Other command line options count for that start only and are not kept.

`build/pause_check` with the ROM's path and an empty folder plays all this with buttons, and
puts pictures of every page and cable there.

## Updates

`src/platform/update.c` looks for a newer release on a thread of its own, so the title screen never waits
for it, and `src/game/updatebox.c` is the box that asks. `src/platform/fetch.c` downloads with what the
system has: WinHTTP on Windows, Java's classes on Android, curl or wget on Linux. `release.c` reads
GitHub's answer, and takes only a file from this repository's releases that has a SHA-256 sum.

A download is used only if its size and sum are right. After that:

- **Windows:** the zip is unpacked into `MurderousMinarets-update` beside the program. The new program is started once with `--is-version` and must confirm its version. Then the files change places by renaming. If one can't, all go back.
- **Linux:** the new AppImage is written beside the old one, tried the same way, and renamed over it.
- **Android:** the app goes to Android's installer, which asks the player and refuses any other key. An app signed with the debug key doesn't look for updates.

So `--is-version` must stay in `src/main.c`, or older games refuse to update. The sum comes from GitHub
too: on Windows and Linux, whoever can change the releases can change the game.

The button beside the version on the title (`SIGN_CHECK`; `controls_check` chooses another when the upper one or Y confirms
or goes back) looks when he asks, whether Find Updates is on or not, and always says what came of it. A copy
that can't replace itself, such as one in a build folder, tells him to get the new version from GitHub.

By itself it doesn't look if Find Updates is off, if RecompLauncher started the game (its rules leave updates to the
launcher), if this copy has no version, or if it lies in a build folder on Windows or is no AppImage on Linux. For RecompLauncher or without a version there is no button either. The number on the title has the switch `version`.

`build/update_check` tries versions, sums, damaged answers and the box; given an empty folder, it puts
pictures there. `tests/compare_update.py` updates real packages from a stand-in for GitHub on the same PC,
with everything that can go wrong. Its packages are built with `-DGAME_VERSION` and `-DUPDATE_SOURCE`,
which a release must never have.

## Graphics

New graphics are being drawn to the standard of the NES's last years. F9 goes from the
original's to them, on to the same in [16-bit colors](#16-bit-colors), and back, at any time, and `--old-art` starts with the original's. So far
they cover the prince, the enemies and bosses, the merchants, the swords, coins, hearts
and items lying about, the smoke of slain enemies, the Magic Mace, the towers' bells and
all flames, and every room, all in torchlight; what is left looks as it did. The switch is `CHANGE_GRAPHICS`,
for an options menu to use as well, and `src/game/art.c` draws. The prince and the enemies
are repainted while the game runs, from the pictures in your ROM, so nothing of the
original's is stored here. His walk has a picture between each two steps, made the same
way; the original's graphics keep their walk of two pictures. How each enemy is painted
is in `src/game/enemy_paint.c`, and each item in `src/game/item_art.c`. The icons of the
swords, Double Shot and Parallel Shot are drawings of our own, from `tools/art/menus.py`.
The rest is made by `tools/art/sprites.py`. The rooms keep the shapes they have in your ROM, and
`src/game/scenery.c` lays new stonework, firelight and furniture over them, drawn by
`tools/art/scenery.py`; `build/scenery_check` checks that they keep to the NES's colors.
The statue behind the Holy Flame is modeled and lit by `tools/art/guardian.py`, with its head and
hair drawn there by hand. It makes two pictures, one in the NES's shades and one for the 16-bit
graphics, and `scenery.py` writes both.
`build/art_check` with the ROM's path plays the same game both
ways to check that only the picture differs.

An enemy whose colors are close to the floor of its room wears other colors there (switch `swap`):
orange scorpions are blue and cream on orange floors, green snakes blue on green ones. `src/game/enemy_swap.c`
decides this by itself in every room, from the floor as it is drawn and a table of how much each enemy
has of each color. `SWAP_BELOW` in `enemy_swap.h` says how close is too close. Bosses, shots and the Holy
Flame are never swapped, and only floors count, not walls. `build/swap_check` with the ROM's
path visits every room and dungeon cell and fails if an enemy still blends in or has other colors than the table says; add `list`
to see each swap. After repainting an enemy, `shares` prints a new table.

### 16-bit colors

The Graphics option's third value paints the new art once more with the 32768 colors of a 16-bit console. The switch is
`16bit` (`Game.sixteen`), which needs the new graphics; `art_rich` in `src/game/art.h` asks for both. It is off by default.

- A picture's dots are a `Color` (`src/game/colors.h`): a number below 64 is one of the NES's, and with `COLOR_RICH` set it is
  5 bits each of red, green and blue. So both kinds can be in one picture, and the other two looks stay dot for dot as they were.
- `src/game/colors.c` has the ramps, from dark to light, one for each material (`ramps.h`).
- `src/game/rich_room.c` paints the rooms from what `scenery.c` knows about each dot: which stone, which shade, how much shadow, what it is made of
  (`matter_of`). A new piece of furniture needs its line there, or it gets the colors of its palette.
- `src/game/rich_art.c` paints the figures, items and windows, with 15 colors each at most, and keeps the pictures.
- The rooms may use more colors at once than the real console could show.
- `src/game/rich_page.c` repaints whole pages after they are drawn in NES colors: black areas become panels with shaded blue, or what
  lies behind the windows, and frames, letters and buttons get a shine and a shadow. A new page calls `rich_page` when it is done.
- `src/game/rich_scene.c` paints the large pictures anew: the title with its lake, also at the sides of a wide screen, the merchant's
  wall and counter, and the world map. They follow the shapes of `tools/art/title.py`, `menus.py` and `worldmap.py`, so a change there may need one here.
- The king and the prince of the ending, its falling fires and the story's items go through `rich_thing`.
- Whatever still has an NES color at the very end gets a similar one (`rich_rest`, by the table in `color_enriched`).
- Painting a large room takes about 45 ms on a PC, once when he comes in, and the title about 60 ms, once. After that only what moves is painted.
- `build/art_check` also plays with these colors, and `build/scenery_check` and `build/pause_check` look for dots without one.

## Map

The window in the upper right shows one square for each screen around you. White
lines are walls and the gaps in them are doors. Orange is where you are. Only screens
you have stood in appear, so a gap with nothing behind it is a door you have not been
through. A black dot is a dungeon entrance you have fallen into. Red squares are the
hidden doubles of a room. In a dungeon each square is one cell. The squares are in `src/game/map.c`, for the full-screen map to use as well.

The areas, the ways between rooms and the ten dungeons are in `src/game/world.h`, and
every place name is in `src/game/names.c`. `build/world` with the ROM's path checks
them against the original's data and lists them. The dungeons are not stored: each is
worked out from a starting number, as in the original. So are the enemies in each
of its rooms. What the shops sell is in `src/game/items.h`. In the dungeons every
shop has two more things to the right of the original's three (switch `moregoods`, `shop_extra` in `src/game/items.c`). Each thing has one price
in every shop, whatever the bells (`item_price`, switch `oneprice`). With the switch off they are twice the original's, which differ
from shop to shop and by the bells (`prices`). Helmets, shields and armor are of the first tier until he wears one of each, and then of the
second (`armor_on_sale`, switch `armortier`), while the bells still decide which shop has which. Only the merchants in
Dungeons 5 to 10 sell the second tier (`shop_sells_second`, switch `lategear`), and there swords and gloves are always of it. Elsewhere an Orange Drink stands in the Normal Sword's place, as he has the Short Sword from the start.
At the castle's two merchants, treasures he left in a tower come after their own three things once the tower is shut (`treasures_missed`, switch `missed`),
but not those of no use to him or that some shop sells anyway. More than five things don't fit, so the counter moves along with the highlight (`Menu.first`). He can hold 999 Ludder where the original stops at 250.

Select opens the map of where he is: `src/game/areamap.c` draws the castle with its courtyard, or the
tower, from the same squares as the minimap (switch `areamap`), and `src/game/dungeonmap.c` the dungeon.
`SIGN_OK`, or a finger on the words beside the map, switches to the world map and back.

The world map shows the whole palace, with the castle in cutaway. Up and down scroll it. The white ladders are the real ways up
from floor to floor, the upright walls are the ones that cut a floor in two, and the
white passage in the courtyard's wall shows where the castle comes out. Each dungeon is
joined by an orange line to the place that drops you in. The passage between the first and fifth towers runs
behind the others; the towers' small side rooms and the hidden doubles are not drawn. The flashing helmet is where you
are, and the name at the top says the same. In the final tower, it is in the middle of the moon.
A white check beside a dungeon's number means that you have been in the room with its exit and have its heart (switch `donemarks`,
`dungeon_done` in `src/game/enemies.c`). The save had both already, so it shows for older saves too. A heart taken at its old place,
before it moved, counts. With `movedhearts` off no heart lies there, and the exit alone counts.
Dungeons are drawn once you have fallen into them. In the original the entrances of Dungeons 3 and 8 lead only
to a shop until all seven bells are burned. Here they always lead to the dungeon (switch `alldungeons`). With
that off they are drawn as the shop's house with a red roof until then, here and on the minimap (switch `shopicons`);
`SHOW_ALL_DUNGEONS` in `src/game/worldmap.c` draws all ten from the start. The picture is
made by `tools/art/worldmap.py` from the same tables as the minimap, within the NES's
limits: 256 tiles and four palettes. Run it again when the rooms or their ways change.

## Saving

There are three slots, on the pause screen's Save page (`src/game/savemenu.c`). It starts on the
slot this game was last saved in or loaded from (`Game.own_slot`), else on an empty one, and asks
before it replaces another game. Continue on the title goes on from the latest save, and Load
shows the same list. Saving can't be done in the middle of a scene or on the way out
of a room, nor between beating a boss and taking its bell. A loaded game begins where the
prince came into the room he saved in, with that room's enemies back. All he has found,
carries and wears is kept, his health and running spells too. The debug switches are not
part of it. The switch is `save`.

On Windows the saves are `game.sav`, `game2.sav` and `game3.sav` in `%APPDATA%\Murderous Minarets`;
`--save FILE` keeps them in FILE, FILE2 and FILE3. Each is 866 bytes, small enough for a cartridge's battery RAM: `src/game/save.c`
lists them, with a version and a checksum in front, so a damaged save is never loaded. When
the list changes, raise `SAVE_VERSION` and let `fields` skip what older saves lack; those of
version 1, from when there was one save, and versions 2 and 3 are still read. `src/platform/savefile.c` keeps the file.
`build/save_check` with the ROM's path saves and loads in every room and compares.

## Dungeon Map and Compass

Each dungeon has a Map and a Compass, which the original does not have. They work for that
dungeon only and are kept until a new game. Its enemies drop them: the first one slain
there has a chance of 1 in 200 to leave the Map, and the same again for the Compass. Each
enemy slain in that dungeon takes one off the 200, so a drop is certain with the 200th at the latest.
Only one of the two can fall in a room until he leaves it, and what he slays there after it doesn't count. When one falls, that dungeon's count is halved, so that
the next takes longer; that goes for one he misses, too. Every dungeon counts for itself, and keeps its count when
you leave. What was dropped lies there for 15 seconds, longer than a coin, blinks for the last two, and goes when
you leave the room. If you miss it, any enemy in another room can drop it again, at the same rising odds. The odds are at the top
of `src/game/finds.h`.

The Map adds every cell you can walk to, in grey until you visit it. The Compass marks
shops (red houses), items, chests and the exit (a green arrow), visited or not. Both work on
the minimap and on the dungeon's full-screen map. Without the Map, the Compass's marks stand
alone on the black.

Without the Compass, a shop or a treasure is marked once he has been in its room, and stays. A chest
he has broken has a check in its place, with the Compass or without (switch `seenmarks`, `map_mark` in
`src/game/map.c`). The save had the rooms he has been in and the broken chests already, so older saves show
them too. On the minimap his own square changes between him and the mark of the room he is in. In
sprites of 8x16, the minimap's window takes 12, 6 on a line, and his marker one. Treasures and checks are in the
window's own white and cost none; each shop in view costs one more. The most in any dungeon is 16, and 10 on a line,
which `build/finds_check` counts; the Map's grey and the green of the exit and its arrow come on top.

Fire Magic, used in a dungeon, puts its exit on both maps, with or without the Map and the
Compass. A golden ring glows around it until he leaves the dungeon, and the exit stays on
that dungeon's maps after. In the original, fires burn in the rooms in line with the exit
instead (`firemagic`).

The Orange Crystal, used in a dungeon, puts a green arrow on the minimap until he leaves: it
points from the prince's cell to the doorway that is on the shortest way to the exit. In the
original, floors near the exit turn grey instead (`orangecrystal`).

`build/finds_check` with the ROM's path slays enemies in every dungeon, checks the odds,
takes both and checks what the maps show. It also follows the arrow from every cell.

## Camera

The camera keeps the prince a third of the way in from the edge behind him, so two thirds
of the picture lie ahead. When he turns around it waits a moment, so that taps don't sway
it, and then glides over in a little over a second. It does the same up and down in the
towers, where it waits longer. It stops at the ends of a room. The numbers are at the top
of `src/game/camera.h`. It moves at most 4 pixels a frame. The original loads at most one
column of 30 tiles in a frame, which would allow 8.

As in the original, enemies wake when they come into the picture, so those ahead wake
sooner and those behind are left sooner. Swords vanish at the edge of the
picture or after 171 dots, two thirds of the width of the NES's; once he wears or carries
Gloves after 192, three quarters, and with Normal Gloves or Gauntlets after 256, all of it (`throw`, `sword_life` in `src/game/game.c`). That is the same
at any speed, in any direction and with any width of the picture. With `throw` off they fly to the edge,
but in a wide picture 256 dots at most, and so does what enemies throw (`move_shot` in `src/game/enemies.c`). With the switch `lookahead` off, he pushes the camera along as in the
original. `build/camera_check` with the ROM's path checks all this, and
`build/status_check` that every exit still leads the same way with either camera.

## Status bar

The bottom 32 lines show health, the sword in use, Ludder (the coins) and seven bells,
one for each tower in order: an outline while it is still in the tower, solid once it is
carried, a flame once it is burned. The picture is made by `tools/art/status.py` within
the NES's limits: 93 tiles and three palettes. To make way for it, the camera moves
sooner on the way down a tower than in the original, also with `lookahead` off. `build/status_check` with the ROM's
path plays both versions side by side to check that every exit still leads the same way.
Under a wide picture it stands in the middle, just as in the original's shape, with black beside it (`render_status_wide`).
With its switch off, his health stands at the top as in the original, dot for dot.

## Depth

Everything stands on a line of the floor (switch `depth`, `src/game/depth.c`). He is hit, and his sword hits, only where
footprints meet, and whoever stands lower on the screen is drawn in front. A footprint is the lowest sprite
of a creature, and touches another within the same 8 dots as in the original, where his own has always been his lower half. So small
enemies reach as far as they did, while the upper half of a tall one no longer hits him behind it.

The original has no heights, so each kind is sorted by how it moves (`depth_height`):

| What | Where it counts as being |
|---|---|
| Bouncing ball (kind 00) | On the spot it bounces on, up to 44 dots below its picture, with a shadow there |
| Ball chain (1C) | At its foot. The ball that swings around it is 32 dots up, with a shadow that goes around the foot |
| Head on a neck (28) | At its body's foot |
| Two halves (0C, 24, 26, 27, 47 to 4A, 51), four parts (0D, 2B, 4E, 4F) | At the lowest row |
| Gate posts (29, 2A) | At both halves, as there is no way around behind them |
| Bosses in one piece (31, 33, 35, 37, 38, 43, 44, 54) | At the two lowest rows, drawn by the lowest |
| Snakes, and what circles a boss | Each part at its own picture |
| Fliers (01 to 04, 08 to 0A, 0E, 10, 12, 14, 15, 1F, 20, 22, 23, 2F, 42, 4C, 52), climbers on walls (0F, 2E), shots | Where they are drawn: they really cross the screen, and nothing tells a height |
| All others walk | Where they are drawn |

- What is more than 24 dots up (`DEPTH_HEAD`) passes over his head, and more than 16 (`DEPTH_SWORD`) over his sword. So the swinging ball of the chain never hits him, and its foot does.
- The Magic Mace circles 8 dots above the floor he stands on.
- In some dungeon rooms a ball lies one step inside the northern door. It starts at the top of its bounce, so he can walk in under it.
- What a ball leaves that was struck in the air falls to the floor.

`build/depth_check` with the ROM's path tests all this, and walks him from the north into every room with a ball in the middle:
without `depth` it hits him in most, with it in none.

**For the NES:** the touch test is the original's with one addition and two comparisons more for each enemy. The heights and the rows
beneath each part fit in a small table by kind. For the drawing, sort the creatures by their foot, 20 at the
most (few change places from one picture to the next, so an insertion sort that keeps the last order is cheap), and write
them to the sprite list from the front to the back, since the console draws earlier ones on top. The limits:

- A line shows 8 sprites of 8x16, the first in the list. Dots that are hidden behind others count too: he is two wide, a tall enemy two, a boss six. So behind a boss with two shots on the same line he loses a part of himself, as the last in the list.
- The usual cure, another order in each picture, puts the wrong one in front for a moment. Do it only for lines that have more than 8.
- Each shadow takes two sprites more, on the crowded lines at the feet. They come last in the list, and can blink.

## Coming into a dungeon room

The original has 16 layouts for the enemies of all ten dungeons. Each is a list of fixed spots, the cell's numbers pick
one, and neither the dungeon nor the door he comes in by changes it. So some stand right at a door. Two things keep him from being hit
as he comes in, by a door, a fall, a shop's way back or a scroll, every time he comes in:

- `cleardoors` (`clear_arrival` in `src/game/enemies.c`): an enemy that would start near him moves straight to the side, to the first free
  floor that is far enough off. From a side door he walks toward them, so that is 80 dots into the room, and otherwise 48 to the side it was on.
  The others, and those high up on the walls, keep their spots.
- `asleep`: for half a second they keep still and can't hurt him, though he can strike them. They throw nothing for a full second.

The ball chain stays in the middle, as it has its own rule below. `build/arrival_check` with the ROM's path brings him into every room through every door, standing still and walking on,
with and without each switch. With both nothing hits him in the first three quarters of a second; without them
something does in 15 of 100 arrivals. A number of steps after the path tries a longer time.

**For the NES:** one pass over at most eight enemies as the room is built, with the floor test that walking enemies use, and one counter.

## The ball chain

The chain of balls that rises from a dungeon's floor lies right by the doorways, and in the
original throws the prince back out as he comes in. Here it stays down, and can't hurt
him, until he is clear of the doorway or strikes it. `build/chain_check` with the ROM's
path walks him in at every door of every reachable room that has one.

## The shops in the castle

The two merchants who in the original stand behind the entrances of Dungeons 3 and 8 have doors of their own, a
screen to the left of those entrances (switch `shopdoors`, `src/game/shopdoors.c`). The doorway is the castle's own,
built into the room's tiles as he comes in, over a window in one of them. The board, the curtain and the mat are drawn over
it and are sized as sprites: five of 8x16 and three more. Once he has been to a shop, a house marks its door on the maps.
`build/shopdoor_check` with the ROM's path walks him in and out.

## The health of dungeon enemies

An enemy in a dungeon has the original's health, but at most this much (switch `weaker`, `maze_health`
in `src/game/enemies.c`). The hits are with the USA release's Short Sword, Normal Sword and Dragon Slayer.

| Dungeons | Small | Hits | Tall | Hits |
|---|---|---|---|---|
| 1, 2 | 8 | 2, 1, 1 | 26 | 5, 3, 2 |
| 3 | 12 | 3, 2, 1 | 41 | 7, 5, 3 |
| 4 | 15 | 3, 2, 1 | 53 | 9, 6, 4 |
| 5, 6 | 23 | 4, 3, 2 | 59 | 10, 7, 4 |
| 7 to 10 | 29 | 5, 4, 2 | 71 | 12, 8, 5 |

Tall ones are two sprites high; the ball chain counts as one. In Dungeons 1 and 2 the numbers come from
the hits, so with the Japanese release they are 7 and 19. The enemies' damage is the original's, and their hearts go by their full health
there, but their coins by this one. `build/weaker_check` with the ROM's path tests it and prints how many blows each kind takes.

## The swords in the towers

In the seven towers and the Final Tower the Short Sword does half its damage and the Normal Sword two
thirds (switch `hardtowers`, `blow` in `src/game/enemies.c`), so that they are for a prince who has found better gear in the
dungeons. That is a strength of 3 and 6 with either release. A boss takes a quarter of a blow, without the fraction: 1 and 2 of
its health, so here 1/2 and 4/3. The Dragon Slayer and Splendor are as strong as ever, and the enemies' health is the original's.
`build/towers_check` with the ROM's path strikes every enemy and boss there with each sword.

## The harm in the towers

In the original his defense is taken off each hit, so that the best set, with 62, leaves 1 to 4 of nearly all of them.
In the seven towers and the Final Tower each hit costs `harm * 62 / (62 + defense)` instead, rounded up: a half
with the best set, 72 in 100 with the second (24) and 83 with the first (13) (switch `towerharm`, `through_armor` in
`src/game/enemies.c`). It is made for 400 health and the best set, with the shield down: a boss's touch kills in 5 to 8 hits, and the other
enemies in some 15 to 20, by their size (`harm_here`):

| Enemies | Harm | With the best set | Hits for 400 |
|---|---|---|---|
| small and fast, or soft | 20 to 32 | 10 to 16 | 25 to 40 |
| of middling size | 40 to 52 | 20 to 26 | 16 to 20 |
| tall and large | 60 to 76 | 30 to 38 | 11 to 14 |

The bosses' touch, the guard of Tower 7, the large ghosts of the Final Tower and the common shot (32) have the original's harm.
The bosses' own shots grow by 28 with three and with five bells, not 24. `build/towerharm_check` with the ROM's path lets everything there hit
him in each set of armor; with `--list` it prints what it costs.

Dungeons 8, 9 and 10 have the same rule with 64, 72 and 80 parts in 100 of that harm, the common shot too (switch `dungeonharm`,
`late_harm`). `build/dungeonharm_check` with the ROM's path does the same for every room of the dungeons and prints what an
enemy costs on average in each, before and after.

## Coins and hearts

Every enemy he slays leaves one coin or one drop of hearts, however it dies; in the original half leave
nothing. A large creature counts once. How often it is hearts goes by
how much of his most health he has left, with either release: 25 in 100 from three quarters up, 30 from a half, 40 from a
quarter and 55 below (switch `lowhearts`, `heart_need` in `src/game/coins.c`). Each kill is rolled on its own. Without the
switch it follows the original's table: 1 in 4 with the USA release, 2 in 7 with the Japanese one. What falls where he can't walk to is moved to the nearest place where he can.
The Map and the Compass come on top, and bosses have their shower instead.

What it is goes by the enemy's full health, in percent. In the dungeons hearts go by the original's
health and coins by the lower one it has here (`coin_health` in `src/game/enemies.c`):

| Health | 1 | 5 | 10 | 25 | 50 | One heart | Two | Three |
|---|---|---|---|---|---|---|---|---|
| Below 20 | 80 | 15 | 4 | 1 | | 94 | 5 | 1 |
| 20 to 39 | 50 | 38 | 9 | 2 | 1 | 85 | 12 | 3 |
| 40 to 59 | | 75 | 19 | 5 | 1 | 70 | 23 | 7 |
| 60 to 99 | | | 75 | 20 | 5 | 55 | 30 | 15 |
| 100 to 149 | | | 50 | 35 | 15 | 35 | 40 | 25 |
| 150 and up | | | | 70 | 30 | 20 | 40 | 40 |

A drop stays for 10 seconds and blinks for the last two; the original's goes after 3.7. One heart heals 10, two heal 20 and three 30.
The switches are `drops`, `coins`, `hearts`, `lowhearts` and `linger`.
The original has only the 1 and the 5, a penny and bronze here; ours are silver, gold and platinum.

A beaten boss leaves a shower of
them. A chest stands in every dead end of the dungeons without a ring; a sword
breaks it for good, and 5 to 15 coins of one value fly out, or one chest in three (`CHEST_ITEM_ODDS`)
leaves an item (switch `chestitems`, `src/game/chests.c`). It is anything that a shop ever sells,
each as likely. Gear goes by `gear_tier`: the first tier only in Dungeons 1 to 4, the
second only in 5 to 10, as in the shops (`SECOND_TIER_DUNGEON`), and there too the first helmet, shield and armor until he has one of each (`armor_complete`); the third, which no shop sells, never. What he has no use for is left out. The item
takes a treasure's place among the enemies and lies there until he leaves the room. The coins
of a shower can only be taken once they have come down, 48 steps later (`coins_touch`). All these odds stand
at the top of `src/game/coins.c`, and `build/coins_check` with the ROM's path
tests them. The chest stands against the wall across from the room's only door (switch `chestwall`; without it, in the middle).
`chest_place` has the four places, and the picture is 20 by 20 dots in three by three of the NES's tiles. No enemies are in these rooms, also once the chest is broken (`chestpeace`); with `chests` off the
original's are back.

Every coin he picks up is heard (switch `coinsound`): the rules count them in `coins_heard`, and the
sound has a place of its own beside the other effects, so a sword thrown at the same moment doesn't cut it off.
Coins picked up together are heard one after the other, about eight a second.

## Items

What an item does is in `src/game/inventory.c`, from the original's code: buying, wearing,
using and dropping. The status screen shows what he carries and wears, and it and the
merchants' screen explain the highlighted item (`item_help` in `src/game/names.c`).
`build/items_check` with the ROM's path tests the rules, and `tests/compare_items.py`
uses every item in the original and here and compares what follows. Six things differ
on purpose: the Blue Crystal strikes up to four enemies in sight as he goes back to the room, and
can't be used up with none there (the original has a routine for it but never calls it),
the sword still flies while the Green Crystal holds the enemies, the Green Necklace no
longer turns a weak hit into a deadly one, the Evil Bell cannot be used up, and
he throws his swords while the Magic Mace circles him, which lasts 20 seconds instead of 16 (`mace`). The mace
has a place of its own, `Game.mace`; with the switch off it is the first sword, as in the original. A spell's
count is a byte, also in the save, so the mace leaves out every fifth turn to last longer. The Red
Necklace, which does nothing in the original, saves him from death once while he carries
it: it breaks, and he has half his health back, safe for 3 seconds. If he fell off an edge, he is back on safe
ground, as below. While he carries one it shows at the end of a shorter health bar (`deathsave`), and to its left the Agate Necklace once he has used it (`agateicon`). Spells that wear off take the bells' place
in the status bar with the seconds they have left, three at most (`timers`).

The cursed Shield, which a merchant sells and chests can hold, is never worn (`curse`). It acts as he takes it: for 99 seconds
his own shield adds no defense (`defense_now`) and can't be raised, and the status bar shows half a shield with a red arrow down beside it and, in red, the
time left. The time is `Inventory.curse`, and is saved. Dying ends it. With the switch off he wears it in place of his own, as in the original.

The Blue Scroll takes him to a random unbroken chest of the dungeon, just before it, and once all are broken to where
the way out leads (`chestscroll`). The original's takes him to any room, as ours does with `chests` off. It works in a
dungeon's shop too, and can't be used up at the last chest. Every dungeon has chests.

A helmet, shield, armor, sword or pair of gloves only goes on if it is better than what he wears
(`bettergear`); in the original the last one put on counts. `gear_compare` ranks them by kind, not by the
defense they add up to: that is a table of combinations, and in a few without armor the lesser piece
gives more. With the switch `curse` off the cursed shield ranks below every other. Of the Double and the Parallel Shot neither is
better. He keeps both (`bothshots`): the one he isn't using is `spare_shot`, drawn like a shadow behind the other,
and `shot_switch` changes them over in their place on the status screen. In the original the new one replaces the old. Gear that is no better stays in his hands until he drops it, merchants don't sell it to him, and both screens
say why.

Thirteen items lie about in the towers' side rooms, on the ledges and in the last tower,
where the original has them, and each can be taken once. He holds up what he takes while the same tune plays as for a hidden heart,
under a sign, "ACQUIRED" and its name, and
with nine things in his hands he has to leave it. `src/game/treasures.c` says where they
are, and can put one in any room or in a dungeon, though no dungeon has any yet.
`tests/compare_treasures.py` takes each of them in the original and here.

Splendor stands in a pedestal (`pedestal`) some way right of where the original's lies, with sparkles around it; `PEDESTAL_RIGHT`
and `PEDESTAL_UP` say how far. The pedestal stays when he has taken the sword, and like a chest it doesn't
stop him. `tools/art/pedestal.py` draws it, and `art_pedestal` in `src/game/art.c` times the sparkles.

What the buttons do on the two screens is in `src/game/menu.c`, and how they look is
apart, in a `MenuLook` that `src/main.c` picks: `src/game/menu_ledger.c` is the one in use. Its
pictures are made by `tools/art/menus.py` and need the MMC5 for a palette on each 8x8
tile. The merchant keeps the original's shape, which is read from the ROM, in new colors
from `tools/art/merchant.py`. `build/menu_check` with the ROM's path plays both screens. It also walks
through the merchants' rooms, whose rules are in `src/game/merchant.c`: no goods lie on
the floor, and the hint and the A button work within about a tile of the merchant.

## Being hit

In the original a hit throws him back for 32 steps, some 30 pixels and half a second. Nothing
can hurt him while he flies, but the next hit may come as soon as he stands. Here he flies half as
far, in half the time (`knockback`), and is safe for a second and a half counted from the hit
(`safetime`). A hit throws him no farther than the edge of a dungeon entrance (`holestop`), so only walking in takes him
there; `build/hole_check` tries hits all around each. From when he stands until that time is over he blinks, can walk and throw, and
can pick things up. The time runs on through a door, and stands still while the game waits, such as for a
fanfare. `enemies_touch` in `src/game/enemies.c` counts both, and `build/hit_check` with the ROM's
path tests them.

## Falling

The broken edges of the castle's floors kill him in the original. Here a fall costs 15 health, whatever he
wears, and he is back a few pixels in from where he fell, with the same safe time as after a hit (`fall`).
In the few tight corners where that spot is out of straight reach he is back where he last stood clear of an edge. With 15 health or less he dies,
unless a Red Necklace saves him. `regain_footing` in `src/game/game.c` puts him back, `FALL_HARM` and
`FALL_CLEAR` in `src/game/game.h` are the numbers, and `build/fall_check` with the ROM's path walks him off every
edge he can reach. Falling off a tower's ledge is no such fall: it takes him to the ledge below, as in the original.

## The raised shield

The original has nothing like it. While B is held and he wears a shield, he holds it up,
walks at three quarters of his pace and can't throw. It stops every shot from the front
(some 70 degrees to each side of where he faces). Any other hit from there still throws
him back, but costs 20% less with the Shield, 40% with the Lion Shield and 60% with the
Shield of the King, on top of what his armor takes off. While he is cursed he
can't raise any; with the switch `curse` off the cursed shield goes up too, and stops nothing. He can't raise one at a merchant's or while the Magic Mace circles him. The rules are in
`src/game/shield.c`, the shields' pictures in `tools/art/sprites.py`, and `build/shield_check` with
the ROM's path tests them. The switch is `raisedshield`. The shield is
drawn into his own sprite, which is swapped, so on an NES he takes four sprites on a line,
as without it. That is two with the original's graphics, and four while the shield is up.

## Rooms

The castle, its towers and the ledges outside are connected as in the original.
The ten dungeons are mazes of 32, 32, 64, 64, 128, 128, 128, 256, 256 and 256 cells (switch `newdungeons`; 256 each
in the original). They are cut out of the original's mazes and keep its cell numbers, with a few doorways added so that every
cell can be reached: `PLANS` in `src/game/world.c`, which `world` checks. They are reached through spots in the floor that
nothing marks in the original. Here a black hole marks each from the start (switch `allholes`; without it only once
he has fallen through, and with `holes` off never). The maps mark an entrance only once he has. `build/hole_check` with
the ROM's path checks the holes, that he can go everywhere without falling into one, and how close to one he arrives in
a room; with a folder as well, it puts pictures there.
Glowing rings on a dungeon's floor lead to a shop or back to the castle. The original has others that lead
nowhere, which are left out (switch `nodecoys`); a dead end that had one still has no chest.
The broken edges of some castle floors are deadly, as in the original.
The right-hand door
in room 1C leads out to the ledge; in the original a bug sends you back into the
same room.

## Enemies

The castle, the towers, the ledges and the dungeons have their enemies: small ones,
some in two halves or four parts, and some that throw things. Hearts that
raise your most health lie about too: one beside the exit ring of each dungeon, and three in the castle, on its second, fifth and
eighth floors. In the original four are in the castle and nine in the towers (switch `movedhearts`; `enemies_place_heart` in
`src/game/enemies.c`). A heart keeps the bit of its old room in the save, so one taken there is not in its new place again.
`build/hearts_check` with the ROM's path walks to all of them. When he takes one, everything waits while the tune of a new game
plays under a sign, "HP MAX INCREASED"; then the room's music starts again (`src/game/finds.c`, switch `fanfare`). As you take the bells, worse creatures move
into the castle and the towers, at the third bell and again at the fifth. After dying
you are back in the first room with 100 health, as in the original. You keep what you wear, your bells and
your most health, but lose the items in your hands. Treasures and chests are there again, but a heart
that raised your most health never comes back (switch `heartsonce`). In the original those come back too, and to keep you from
taking them forever, the castle's are missing once your most health is 200, and those of the towers' lower halves at 256.
The dungeons' hearts are bigger and worth 20, and the others 10: these three and seven from the bosses. So 100 becomes the most there is, 400, where the original ends at 299
(switch `bighearts`). A save from before gets the other 10 for each dungeon's heart when it is loaded (`hearts_make_up`). Of your
Ludder half is left, but no more than 200 (`start_over` in `src/game/game.c`); with the switch `halfludder` at `original`
you lose all of it, and with no bell yet you get 50. The switch `keep`, off by default (`change_defaults`), leaves you your items. The Red Necklace saves you before any of that.

## Bosses and bells

At the top of each of the seven towers a boss guards a bell. Beat it, take the bell,
and step into the Holy Flame in the courtyard to burn it, which also heals you. A tower
closes once you have its bell and the heart its boss left (switch `bosshearts`; `leave_heart` in `src/game/bells.c`). That heart raises your
most health, and lies there until you take it, however often you leave or die. After the seventh burns, a gate opens in the first room,
and behind it wait the last three bosses and the ending, with our story (the original's with `storytext` off) and
credits from the ROM. Hold A to hurry those along; at the end A starts a new game.
A beaten boss stays away; in the original it comes back, and its bell counts again only in the Japanese release.

`build/play_check` with the ROM's path plays from the first boss to the ending, and
`tests/compare_enemies.py` with `--beat` or `--burn` compares the fights and the flame
with the original.

## Sound

All the original's music and effects, read from your ROM and played through an imitation
of the NES sound chip. `src/game/sound.c` reads the notes, `src/platform/apu.c` makes the
sound, and the rules only say which piece to start (`music`, `jingle` and `effect` in
`src/game/game.h`). The shops and the status screen are silent but for effects, as in the
original. The music waits on every page of the pause screen and goes on from there (`Sound.waits`); in a
shop it goes on unheard, and so does the original's on the status screen.

`tests/compare_sound.py` plays every piece in the original and here, and compares each
note; `tests/compare_enemies.py` also compares when each sound starts. `build/sound_check`
with the ROM's path tests how the music follows the prince from room to room. All of these look at the notes and
not at the loudspeakers, so they work the same with `mute`, which only turns the finished sound down to nothing in `src/platform/audio.c`.

Each dungeon has one piece for all its rooms (switch `dungeonmusic`): the table in `game_music` in
`src/game/game.c` says which of the original's eight, numbered from 1. In the original the piece goes by
the cell, a new one every 32, the same in every dungeon.

The new music (switch `newmusic`) is arranged when a piece starts. The tunes are read from
your ROM by `sound_read`; `src/game/arrangements.c` holds what is ours, the plan for each piece:
its chords, which channel plays which part in each section, and the drums. `src/game/arranger.h`
explains the words of a plan, and `src/game/arrange.c` carries it out, including a second melody or
harmony worked out to fit under the tune. The result, a `Score`, says what each channel does at
each step for up to 4096 steps, then it repeats. A cartridge would hold that instead.

It uses the console's five channels and the two extra square waves of the MMC5, which only add
echoes, harps and chords: without them a piece still has its tune, second voice, bass and drums.
The samples in `src/game/samples.c` are our own, made by `tools/sound/samples.py`. An effect
borrows its channels from the music until its last note has died away. The jingle of a bell taken, the
music while it burns and the fire at the start of the ending have no arrangement yet and play as in
the original.
