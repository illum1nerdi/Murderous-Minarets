<h1 align="center"><img src="assets/wordmark.png" alt="Murderous Minarets" width="552"></h1>

A rebuild of the NES game *Deadly Towers*, with new graphics, maps, saving and a long
list of fixes. It is written from scratch in C on [SDL3](https://www.libsdl.org/) and plays
with a controller or the keyboard.

**You need your own copy of the game.** Murderous Minarets reads the rooms, sprites, music
and text from your ROM file of the USA or Japanese release each time it starts. No ROM and none of the
original's graphics, music or story are included here.

The game can be played from the title screen to the ending. [Download it](https://github.com/illum1nerdi/Murderous-Minarets/releases/latest)
for Windows, [Linux](#linux) or [Android](#android), or build it yourself.

## What's new

Beyond the original's rooms, enemies, bosses, items and music:

**Looks**
- The prince, enemies, bosses, items and rooms are repainted in the style of the NES's last years.
- Or play all of that, from the title to the ending, in the colors of a 16-bit console: smooth shading, softer light and stones that differ. The Graphics option has the three looks, and pressing the right stick in (R3), or F9, goes from one to the next at any time.
- Enemies that would blend into the floor of a room wear other colors there.
- On a wide screen you see more of wide rooms to the left and right. Towers, dungeon rooms and menus are no wider than before and stand in the middle. The Picture option brings back the original's shape.
- A status bar shows health, sword, money, spells and the seven bells.
- The screens show the buttons of your controller: Xbox, PlayStation or Switch.
- The picture can look like a CRT television's, through an RF, RCA, S-Video (SVHS) or RGB cable, or be plain pixels.

**Sounds**
- 25 of the pieces of music have new arrangements around the original's tunes, with sampled bass and drums. They keep to what an NES cartridge with an MMC5 chip could play.
- Each dungeon plays one piece of music in all its rooms, simple in the first and richer in the later ones. In the original it changes from room to room.
- Every coin you pick up rings, also when you throw a sword at the same moment.

**Finding your way**
- A minimap fills in as you explore, and full-screen maps show the area you are in and the whole palace. There a checkmark beside a dungeon's number means you have reached its exit and taken its heart.
- On a handheld with two screens, such as the AYN Thor, the second one shows the map of where you are, and the minimap goes away.
- Every dungeon entrance is a black hole you can see from the start, so you only go in if you want to. In the original they are hidden and you fall in. The maps mark an entrance once you have been in.
- Each dungeon's enemies can drop its Map and its Compass. The Map shows the rooms you haven't been to; the Compass marks shops, chests, items and the exit. Without the Compass, shops and chests are marked once you have been in their room. A chest you have opened gets a checkmark.

**Playing**
- The story before and after the game is told in better English than the original's. A new game begins with it, over the title's picture. Start, or the button that confirms, skips it. The original only tells it if you leave the title screen alone.
- You save from the pause screen, in one of three slots, instead of writing down a password. After dying you are back in the first room without the items in your hands, and with half your Ludder, the game's money, but never more than 200. You keep what you wear, your bells and your most health.
- 20 hearts raise your most health for good, once each. The boss of each of the seven towers leaves one, which waits, with the tower open, until you take it. A bigger one, worth twice as much, lies by the exit of each of the ten dungeons, and three are in the castle. All of them take you from 100 to 400. The original ends at 299 and has 13, hidden in the castle and the towers, and they return when you die.
- A heart that raises your most health, or an item found in a tower or on a ledge, stops the action for a fanfare and a sign.
- Better gear is for good. You can't put on a helmet, shield, armor, sword or gloves weaker than what you wear, and merchants won't sell you any.
- The Double Shot and the Parallel Shot are both yours to keep. The inventory shows the one you aren't using behind the other: highlight them and press the confirm button to switch.
- Your sword flies two thirds as far as the original's picture is wide. Gloves take it to three quarters, and Normal Gloves or Gauntlets to the whole width.
- You can raise your shield to stop shots from the front.
- One Shield is cursed. Taking it leaves your own shield useless for 99 seconds, and the status bar counts them down.
- You can throw your sword while the Magic Mace circles you, and it stays for 20 seconds instead of 16.
- You can walk behind a tall enemy, which hides you and can't hit you from there. Your sword hits only what stands where it flies. A bouncing ball has a shadow on the spot where it lands, and passes over your head when it is high up.
- A hit throws you back only half as far, and nothing can hurt you for a second and a half after it. You blink meanwhile. A hit never knocks you into a dungeon entrance.
- Falling off a broken edge in the castle costs 15 health instead of your life, unless that is all you have left. You are back a little way in from the edge.
- The camera shows more of what lies ahead of you.
- Dungeon enemies with the most health have less of it, so no fight drags on, and they get tougher from dungeon to dungeon. In Dungeons 1 and 2 small ones die from two hits of the Short Sword and tall ones from five, or from one and three of the Normal Sword. After that you will want a better sword.
- Every enemy you kill drops a coin or hearts, where you can reach it. The more health it had, the better the drop: coins of 1 to 50, and one, two or three hearts that heal 10, 20 or 30. Hearts come more often the less health you have left. A drop stays for 10 seconds and blinks before it goes.
- You can carry 999 instead of 250, and shops charge more for most things. An item costs the same in every shop, and stays at that price however many bells you have. Beaten bosses burst into coins, and dungeon dead ends hold chests, with no enemies around them. Most chests hold coins, and one in three something that merchants sell. Dungeons 1 to 4 have the simpler gear and Dungeons 5 to 10 the better, but better armor only once you have a helmet, a shield and armor, and the best is never in a chest.
- The Blue Scroll takes you to a dungeon chest you haven't opened yet, or out of the dungeon if none is left.
- Monsters in a dungeon room keep clear of the door you come in by, and take half a second to wake.
- All ten dungeons are open from the start. In the original two of their entrances lead only to a shop until you have burned all seven bells. Those two merchants now have their own doors in the castle, under a SHOP board.
- The first seven dungeons are smaller, and every room of all ten can be reached. The original has 256 rooms in each, some of them walled off.
- Every glowing ring in a dungeon leads to a shop or out. The original has many that lead nowhere.
- The towers are hard without good gear: there the Short Sword does half its damage and the Normal Sword two thirds. Enemies there hurt even in the best armor, large ones much more than small ones, and bosses most of all. So raise your shield.
- Dungeons 8 to 10 hurt in the best armor too, more in each, but less than the towers.
- Merchants in the dungeons sell five things instead of three. Only those in Dungeons 5 to 10 sell the better gear, no matter how many bells you have. Their better helmet, shield and armor are for sale once you wear a simple one of each.
- Treasures you left behind in a tower are not lost once it is shut: the two merchants in the castle sell them, for 600 Ludder or more.
- Fire Magic, the Blue Crystal, the Orange Crystal and the Red Necklace have new or repaired uses, and shops and the status screen explain every item. The Agate Necklace shows beside your health once you have used it.

**Updates**
- The title screen shows the game's version and tells you when a newer one is out. If you say yes, the game [updates itself](#updates).

**Fixes**
- Many of the original's bugs are gone, such as a door that led back into its own room.

Do you prefer the original's way? The Options page of the pause screen turns the modern
graphics, music and gameplay off, each on its own. Nearly every single change also has a switch in the
[debug console](#debug-console).

## Getting started

### 1. Download it

Take the file for your system from the [latest release](https://github.com/illum1nerdi/Murderous-Minarets/releases/latest):

- **Windows:** unpack `...-Windows-x64.zip` into a folder of its own and start `MurderousMinarets.exe`. The program isn't signed, so Windows may warn you the first time.
- **Linux:** make `...-Linux-x64.AppImage` executable and start it. It is for 64-bit PCs with a system from 2022 or later.
- **Android:** open `...-Android.apk` on a phone or handheld with Android 7 or later. Android asks you to allow installing apps from the browser or file manager you open it with.

Version 0.1.1 and older can't update themselves, so get the next one this way too.

To build any of them yourself, see [Building](#building).

### 2. Add your ROM

The first time you start the game, it asks for your `.nes` file. Choose it, or drop it on the
window. It must be an unmodified USA release of *Deadly Towers*, or the Japanese one, *Mashou*, with the usual 16-byte header:
131,088 bytes in all. A `.zip` file with it inside works as well. The game checks this and says so if the file is another. It remembers where
the file is, and only asks again if it is gone.

You can also make a folder named `rom` beside the program, or beside this file if you built the game, and put the `.nes` or `.zip` file in it, under any
name. The game finds it there without asking.

Git ignores that folder and every `.nes` and `.zip` file, so your ROM stays out of commits.

### 3. Play

You can also give the program the ROM's path, or drop the file on the program. It plays with that ROM
this once.

| Option | |
|---|---|
| `--no-crt` | Starts with plain pixels |
| `--old-art` | Starts with the original's graphics |
| `--fullscreen`, `--windowed` | Starts in full screen, or in a window |
| `--options FILE` | Keeps the options in another file |
| `--mute` | Starts without any sound; `mute` in the debug console brings it back |
| `--game FILE` | Plays with this ROM |
| `--save FILE` | Keeps the saved games in other files: FILE, FILE2 and FILE3 |

### Updates

When the title screen opens, the game looks on GitHub for a newer release. If there is one, a box asks
whether you want it. Choose Not now to go on playing; it asks again the next time you start.

To look yourself at any time, press the button shown beside the version in the corner of the title
screen, or tap it on a phone. The game then tells you what it found, also with Find Updates off.

- **Windows and Linux:** the game downloads the new version, checks it, puts it in place and starts again.
- **Android:** the game downloads it and Android asks you to confirm. The first time, you also have to allow the game to install apps. Open the game again afterwards.

Your saved games, options and ROM stay as they are. If anything goes wrong, you keep the version you
have. Without internet the game starts as always. To stop it from looking, turn Find Updates off on the
Options page. All it asks GitHub for is the latest release; it sends nothing about you or your game.

### RecompLauncher

The game works with [RecompLauncher](https://github.com/elripalda/RecompLauncher), which asks for
your ROM, starts the game and backs up your save. It isn't in the launcher's catalog yet, so add
it as a build: in its Settings, open Developers, turn on Developer tools and use "Add a build".
Pick the folder you unpacked the release's zip into. The launcher takes care of updates then, so the game doesn't look for them.

### Linux

The AppImage is the whole game: start it from the file manager or a terminal, or add it to Steam
as a non-Steam game. It takes the same options as above. The first time, it asks for your `.nes`
file. If no file selector opens, it names the folder to put the file in.

To build it: on Ubuntu 22.04 or later, or another system based on it, this installs what the build needs:

```sh
sudo apt install git gcc cmake ninja-build pkg-config squashfs-tools curl libasound2-dev libpulse-dev \
  libx11-dev libxext-dev libxrandr-dev libxcursor-dev libxfixes-dev libxi-dev libxss-dev \
  libwayland-dev libxkbcommon-dev libdecor-0-dev libegl-dev libgles-dev libdrm-dev libgbm-dev \
  libdbus-1-dev libudev-dev
```

Then `packaging/linux/appimage.sh` makes `build-linux/MurderousMinarets-Linux-x64.AppImage`.

To build only the program, use the two `cmake` commands above and add `-DSDL_X11_XTEST=OFF` to the first.

### Android

[android/README.md](android/README.md) tells how to build the app. The first
time, it asks for your `.nes` file with the phone's file selector and keeps a copy for itself.

- The buttons on the glass are named as in the game: **A** throws the sword, trades and wears; **B** raises the shield, drops and leaves. Tap the picture to start or go on.
- It plays sideways and upright. The stick for moving appears where your left thumb lands. The buttons go away while a controller is connected.
- The phone's Back closes what is open, or opens the status screen.
- A handheld's second screen shows the map while you play. With another screen, such as a television, turn Second Screen on in the options if you want the map there. If the game itself runs on the second screen, the minimap stays.
- When you leave the app, the game pauses. If the app is ended meanwhile, by Android or by you, the next start shows the title screen, and Continue goes on from where you came into that room. Your own save is not touched, so do save on the pause screen as well.
- DEBUG in the corner opens the debug console, and a tap on that the keyboard.
- Uninstalling the app deletes your save.

## Controls

The game tells Xbox, PlayStation and Switch controllers apart and shows their own button symbols on
its screens. If it can't tell, it shows Xbox's. The buttons are in the same places on all of them.
If it is wrong about yours, choose the right one under Controller in the [options](#options). A Retroid in its Retro
style needs Switch/SNES. Set Buttons, below it, changes any button or key; these are the usual ones:
When you play with the keyboard, the screens show keys.

| Action | Xbox | PlayStation | Switch | Keyboard |
|---|---|---|---|---|
| Move | D-pad or left stick | D-pad or left stick | D-pad or left stick | Arrows or WASD |
| Throw your sword | X | Square | Y | Z or Space |
| Raise your shield, while held | A | Cross | B | X |
| Open or close the map | View (Back) | Create or Share (Select) | − | M or Backspace |
| Pause screen, on the inventory | Menu (Start) | Options (Start) | + | Enter |
| Trade, close to a merchant | A | Cross | B | Z |

The pause screen has four pages, Inv, Map, Opts and Save, with buttons across the top. Up from the top
of a page goes to them, Left and Right switch, and Down goes back in. On a phone you can tap them.

| On a screen | Xbox | PlayStation | Switch | Keyboard |
|---|---|---|---|---|
| Pause screen: next page or the one before | RB, LB | R1, L1 | R, L | E, Q |
| Map: next page or the one before | Left and right | Left and right | Left and right | Left and right |
| Options: choose | Up and down | Up and down | Up and down | Up and down |
| Options: change | Left and right | Left and right | Left and right | Left and right |
| Title screen: check for updates | Y | Triangle | X | Y |
| Status: wear or use an item | A | Cross | B | Z |
| Status: drop it for good (press twice) | B | Circle | A | X |
| Shop: buy, leave | A, B | Cross, Circle | B, A | Z, X |
| Save: choose a slot | Up and down | Up and down | Up and down | Up and down |
| Save: **save the game** there | A | Cross | B | Z |
| World map: scroll | Up and down | Up and down | Up and down | Up and down |
| Map: switch between the local map and the world map | A | Cross | B | Z |

| At any time | Controller | Keyboard |
|---|---|---|
| The next graphics, as in the options: Original, 8-bit Enh, 16-Bit | Press the right stick in (R3) | |
| The next graphics, but the title and status bar stay, and only until you quit | | F9 |
| CRT picture on or off | | F10 |
| Full screen | | F11 or Alt+Enter |
| Debug console | Both shoulder buttons | ` (left of 1) |
| Quit, **without saving** | | Escape |

If a controller is unplugged, the game pauses until you press Start or Enter.

## How to play

Seven towers rise around the courtyard. At the top of each, a boss guards a bell. Beat the boss, take
the bell and carry it into the Holy Flame in the courtyard, which burns it and heals you. When
all seven have burned, a gate opens in the first room, and the last three bosses wait behind it.

- **Save on the pause screen.** Its Save page has three slots, and starts on the one this game is in. Before it replaces another game, it asks. On the title screen, Continue goes on from the latest save and Load lets you pick one. Quit closes the game, on Android too. You start again where you came into the room you saved in.
- **Watch the floor.** Ten dungeons lie under hidden spots in the floor, and each is a maze: 32 rooms in the first two, 256 in the last three. The glowing rings on a dungeon's floor lead to a shop or back to the castle. The broken edges of some castle floors are deadly.
- **Break the chests.** A sword opens them. Some hold an item or better gear, and the coins in the others pay for it. An item is gone once you leave the room, so make space for it if your hands are full.
- **Expect it to get harder.** Worse creatures move in after the third bell and again after the fifth.

Your saved games are `game.sav`, `game2.sav` and `game3.sav`, in `%APPDATA%\Murderous Minarets` on Windows and
`~/.local/share/Murderous Minarets` on Linux. Copy those files to back them up.

## Options

Press Start and go to Opts. What you choose there is kept for the next start.

| Option | |
|---|---|
| CRT Filter | The look of an old television. F10 does the same |
| Signal | The cable to that television, from worst to best: RF, RCA, SVHS (S-Video), RGB |
| Picture | Wide fills the screen and shows more of wide rooms. Original is the shape of the NES's picture, about 1.22 to 1, with black at the sides |
| Display | Fullscreen or Window. F11 does the same. Not on Android |
| Window Size | From 585x480, or 853x480 if the picture is wide, up to what fits your screen |
| Second Screen | The map on the second screen instead of the minimap. Only on Android, while there is a second screen |
| Graphics | Original: as on the NES. 8-bit Enh: the new art, title and status bar, in the NES's colors. 16-Bit: the same in the colors of a 16-bit console. Pressing the right stick in (R3) does the same at any time, unless you chose it for something else |
| Modern Music | The new arrangements, or the original's music |
| Modern Gameplay | The new rules, minimap and fixes, or the original's. The map and saving stay either way |
| Find Updates | Whether the game looks for a [newer version](#updates) when it starts |
| Controller | Which controller you have: Auto lets the game find out; Xbox, PlayStation or Switch/SNES overrules it. It decides the symbols and, on Android, which button is which |
| Set Buttons | Opens a screen where you choose the button and the key for each action. If another action had it, that one gets a free one. Escape stops choosing, and Reset All brings the usual ones back |
| Quit to Title | Leaves the game for the title screen, after asking. What you did since you last saved is lost |

If you change single switches in the debug console, an option can say Partly.

## Debug console

The console pauses the game and lists a switch for each change from the original. Up and
down move, right picks the new way, left the original's. The first two rows set everything at once,
and the third, `mute`, turns all sound off.
The switches last until you quit.

You can also type commands there, such as `original`, `new`, `minimap`, `tower 3` or
`give shield`; `help` lists them. The [development notes](docs/development.md#debug-console) explain each one.

## Planned

- A place in RecompLauncher's catalog
- Later, bringing the changes back to the original NES hardware

## Building

You need Git, CMake 3.20 or later, Ninja and a C compiler. It is built and tested on Windows with
GCC from [MSYS2](https://www.msys2.org/). In MSYS2's MINGW64 shell, this installs everything:

```sh
pacman -S git mingw-w64-x86_64-gcc mingw-w64-x86_64-cmake mingw-w64-x86_64-ninja mingw-w64-x86_64-sdl3
```

Then, in the folder with this file:

```sh
cmake -S . -B build -G Ninja
cmake --build build
```

If SDL3 3.4 or later isn't installed, CMake downloads and builds it, which takes longer.

The game is then `build/MurderousMinarets.exe`. [Linux](#linux) and [Android](#android) have their own steps.

## Development

[docs/development.md](docs/development.md) explains how each part works, where to find it and
how to test it. In short:

- `src/game` has the rules, in plain C without platform code.
- `src/platform` and `src/main.c` handle the window, sound, controllers and files.
- `src/debug` is the debug console.
- `tests` has checks, many of which compare the game with the original step by step.
- `reference` explains how to build the original as a Windows program for those comparisons. No code is shared with it.

## Legal

This is an unofficial fan project. It is not connected with or endorsed by the makers or
owners of *Deadly Towers*, whose names and trademarks belong to them.
