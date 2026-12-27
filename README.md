# OpenClaw-Vita

*[Leggi in italiano](README.it.md)*

Captain Claw (Monolith, 1997) for PS Vita, Windows, Linux and macOS. This is a fork of [theheroGAC/OpenClaw-Vita](https://github.com/theheroGAC/OpenClaw-Vita), itself based on [pjasicek/OpenClaw](https://github.com/pjasicek/OpenClaw), a C++ reimplementation of the game.

<img src="docs/screenshots/1.png" width="32%" alt="">
<img src="docs/screenshots/2.png" width="32%" alt="">
<img src="docs/screenshots/3.png" width="32%" alt="">
<img src="docs/screenshots/4.png" width="32%" alt="">
<img src="docs/screenshots/5.png" width="32%" alt="">
<img src="docs/screenshots/6.png" width="32%" alt="">
<img src="docs/screenshots/7.png" width="32%" alt="">
<img src="docs/screenshots/8.png" width="32%" alt="">
<img src="docs/screenshots/9.png" width="32%" alt="">

**The game data is not included.** You need `CLAW.REZ` (plus `CLAW4.SF2` for the music and `CLAW.FEC` for the movies) from your own copy of Captain Claw.

> **Status: beta.** All 14 levels are in, but the port is not yet a 1:1 match of the original: see [What is still different](#what-is-still-different). Since version 0.3.2 the game **runs on a real PS Vita** in all 14 levels: an automatic player has crossed each of them from one end to the other at 60 frames per second. Nobody has yet played them all by hand on the console. **Release 0.3.1 and earlier do not start on a real console**: they stop at "Loading assets".

## Downloads

All files are in the [releases](../../releases).

| System | File | Tested on |
|---|---|---|
| PS Vita | `openclaw.vpk` and `data.zip` | a real PS Vita (automatic player in all 14 levels) and the Vita3K emulator |
| Windows 7, 10, 11 (64-bit) | `OpenClaw-0.3.2-windows-x64.zip` | Wine; version 0.3 also on Windows 7 and 10 in virtual machines; not on 11 |
| Linux (64-bit PC) | `OpenClaw-0.3.2-linux-x64.tar.gz` | Debian 12, Ubuntu 22.04 and 24.04, Arch |
| macOS (Apple Silicon) | `OpenClaw-macos-arm64.dmg` | built by GitHub, not tried on a real Mac by us |

The Windows and Linux packages carry the libraries they need. There is no version for Android or ARM Linux.

### Windows and Linux

1. Extract the package into a folder of your own.
2. Copy `CLAW.REZ`, `CLAW4.SF2` and `CLAW.FEC` from your game disc into that folder (see the table below).
3. Windows: open `openclaw.exe`. Linux: run `./openclaw` from that folder.

On macOS follow [MACOS.md](MACOS.md).

### Full screen

Press **F11** or **Alt+Enter**, or double-click on the window, on Windows, Linux and macOS, or use the Options menu. The choice is saved. The picture is enlarged without distortion, with black bars at the sides. On PS Vita the game is always full screen.

## Install on PS Vita

1. Download `openclaw.vpk` and `data.zip` from the [releases](../../releases) and install the VPK with VitaShell.
2. Extract `data.zip` into `ux0:data/`. You get the folder `ux0:data/openclaw/`.
3. Copy these files from your game disc into `ux0:data/openclaw/`:

| File on the disc | Copy as | Purpose |
|---|---|---|
| `DATA/CLAW.REZ` | `CLAW.REZ` | graphics, sounds, levels (required) |
| `MOVIES/claw.fec` | `CLAW.FEC` | movies (optional) |
| `MUSIC/CLAW4.SF2` | `CLAW4.SF2` | music instruments: without this file there is no music |

If you are updating from an older version, always install the VPK **and** the new `ASSETS.ZIP` from `data.zip`: with an old `ASSETS.ZIP` the game closes while loading. From version 0.3.1 or older replace `config.xml` too; keep your `SAVES.XML`, which holds your progress.

### Controls

| Button | Action |
|---|---|
| D-pad | move, climb, crouch |
| Cross | jump; confirm in menus |
| Circle or R | sword |
| Square | fire the selected weapon |
| Triangle | lift / throw |
| L | change weapon |
| Start | pause; confirm in menus |
| Select | pause; opens the chat during a race |

### Options

In the menus, on every platform:

- **Options, Language**: English, Italian, French or Spanish. The first time the game takes the language of the system. Voices, speech and movies stay in English.
- **Options, Display, Screen**: 16:9 fills the screen and shows more of the level at the sides, 4:3 is the original 640x480 view. PS Vita starts in 16:9, computers in 4:3. It can also be changed from the pause menu.

In `config.xml` (`ux0:data/openclaw/config.xml` on PS Vita):

- `ShowFps`: shows the frame rate.

## What this fork adds

**Levels and bosses**
- Levels 11, 12, 13 and 14 completed, up to the ending.
- Boss fights with Aquatis, Red Tail and Omar.
- Le Rauxe, Katherine, Wolvington, Gabriel and Marrow follow the original rules: same choices, distances, damage and dodges. Marrow's parrot carries him across the pit, and the floor opens and closes.
- Chameleons, tiger guards, lasers, earthquake, stalactites, lava and geysers.
- Points that make enemies jump from one platform to another. They follow the original's data and were tested in levels 5 and 14.

**Enemies**
- The 13 common enemy types behave as in the original game: when they see Claw, when they attack, block, dodge, roll, jump back or give up.
- Rats, cannon rats, chameleons and fish follow the original too. Killed enemies fly off in an arc.
- Original attack areas, damage, body sizes and speeds of most of their projectiles.
- The bear sailor's hug: it drains health, and pressing keys quickly breaks free.

**Claw's attacks**
- As in the original, once a blow or a shot has left, pressing a direction or jump moves Claw at once, and the pistol can be fired again during its recoil. This was measured frame by frame for sword, pistol, magic and dynamite, standing, crouching and jumping.
- Crouching dynamite works again, and Claw no longer slides while charging a throw.
- The sword does not set off powder kegs: only bullets, dynamite and explosions do.

**Objects**
- Crates, statues and kegs stand exactly where the original puts them. Crate stacks fall as in the original and hold all their treasures.
- Bombs, dynamite and kegs do damage a moment after the blast, as in the original.
- Elevators that start when Claw steps on them move at the original speed and leave at the same moment. Where Claw stands on them was measured in the original.
- Springs, spikes, blades, dynamite and the rats' bombs were compared with the original side by side.
- Treasures fly out of crates with the original speeds, and the hit star appears where the original draws it.

**Picture and movies**
- The original 640x480 view, enlarged without distortion, with the status display placed as in the original.
- Playback of the original movies from `CLAW.FEC`: logo, intro and the scenes between levels. The opening movies and the 8 between levels were checked on PC.

**Menus**
- Everything in the original's menus: Edit Players, Replay Movies, Help, custom levels (files in the `CUSTOM` folder of the game disc), all display and audio options, Edit Macros, and the credits with their text and music. Hold Down in the credits to go faster.

**Level Racing over the internet**
- The original's multiplayer needed a service that closed many years ago. Here the players meet in an IRC room: no bot and no server of ours is needed. One player creates the race, the others see it in the list and join.
- Marathons over several levels, custom levels, curses, chat with ready-made phrases and the final table are there. Rivals appear a few seconds late, because IRC servers accept only a few messages at a time.
- The first screen shows the server (`irc.quakenet.org`) and the room (`#openclaw-vita`); both can be changed. The connection is not encrypted, and the server may show your IP address to other people in the room.
- Tested on PCs with a local IRC server, not yet over a public one.

**Vita**
- Button mapping fixed.
- Memory: with the default amount, 10 levels out of 14 closed while loading. The game now asks for more and frees it at every level change.
- Music played with the game's original instruments (FluidSynth).
- Lighter image conversion, lower memory use and fewer physics steps.
- Real console: the index of `CLAW.REZ` is read in one go (before, the game never got past "Loading assets"), the picture is sent to the graphics chip in one batch (from 10-17 to 60 frames per second), and levels load in 6 to 14 seconds.
- Claw no longer sinks into the floor and falls forever after a very slow frame.
- To measure the speed, create an empty file `ux0:data/openclaw/misura.txt`: the game writes its timings to `tempi.txt` in the same folder.

**Merged from other forks**
- [10ne1](https://github.com/10ne1/OpenClaw): jump, fall and movement physics measured against the original.
- [skowronmateusz](https://github.com/skowronmateusz/OpenClaw): lifting and throwing, original damage values, movies, options and key rebinding, macOS and Polish release support (see [MACOS.md](MACOS.md)).
- [Synaps33](https://github.com/Synaps33/FroggyClaw): lower memory peak and safer save files.

## Cheat codes

Type them during the game, on a keyboard, as in the original:

| Code | Effect |
|---|---|
| `MPKFA` | god mode |
| `MPAPPLE` | full health |
| `MPLOADED`, `MPGANDOLF`, `MPBLASTER` | 99 bullets, magic, dynamite |
| `MPBUNZ`, `MPWIMPY` | very strong or harmless sword |
| `MPJORDAN` | super jump |
| `MPPLAYALLDAY` | infinite lives |
| `MPFREAK`, `MPCASPER`, `MPVADER` | catnip, invisibility, invulnerability |
| `MPPENGUIN`, `MPHOTSTUFF`, `MPFRANKLIN` | ice, fire, lightning sword |
| `MPSKINNER` | go to the boss |
| `MPSCULLY`, `MPMOULDER` | finish the level, previous level |
| `MPCHEESESAUCE`, `MPEXACTLY`, `MPRACEROHBOY`, `MPBUDDYWHAT`, `MPMUGGER`, `MPGOOFCYCLE`, `MPROTARYPOWER`, `MPSHIBSHANK`, `MPWHYZEDF`, `MPSUPERHAWK`, `MPJOBNUMBER`, `MPLISTENANDLEARN`, `MPYEAHRIGHT`, `MPCLAWTEAMRULEZ` | levels 1 to 14 |
| `MPFPS`, `MPPOS`, `MPOBJECTS`, `MPSTOPWATCH` | frame rate, position, object count, elapsed time |
| `MPTOPLESS`, `MPMIDLESS`, `MPBOTLESS`, `MPNOINFO` | hide the front, middle or back plane, or the status display |
| `MPCULTIST` | stronger enemies |
| `MPSUPERTHROW`, `MPMOONGOODIES` | longer throws, treasures that fly higher |
| `MPSPOOKY`, `MPSHADOW`, `MPHAUNTED`, `MPDEVHEADS` | visual jokes |

## What is still different

- **Cheat codes**: only the ones that change the video mode are missing (`MPJAZZY`, `MPINCVID`, `MPDECVID`, `MPDEFVID`); they have no use here. With `MPJORDAN` the jump speed is the original one, but the height has not been compared.
- All 14 levels have been compared with the original by playing the same moves in both games, side by side, at 14 places per level from one end to the other. Scores and damage taken are close, not identical: enemies make random choices, so no two runs are the same. Nobody has yet played every level by hand from start to finish.
- Boss fights have been compared separately, one by one.
- A few chameleons have no patrol limits in the level data. Here they stay on their own stretch of floor.
- Level 3 has at least two pits with nothing deadly at the bottom. In the original Claw gets stuck there and the level has to be restarted; here he loses a life and goes back to the last checkpoint.

## Building

Zip the contents of `Build_Release/ASSETS` into `Build_Release/ASSETS.ZIP` if you change them.

**PS Vita**: install [VitaSDK](https://vitasdk.org) with SDL2, SDL2_image, SDL2_mixer, SDL2_ttf, SDL2_gfx, vitaGL and SceShaccCgExt, then:

```bash
mkdir -p build/vita && cd build/vita
cmake ../.. -DCMAKE_TOOLCHAIN_FILE=$VITASDK/share/vita.toolchain.cmake
make
```

The result is `openclaw.vpk`.

**Windows**: it builds with MinGW-w64 (posix threads) and the MinGW packages of SDL2, SDL2_image, SDL2_mixer and SDL2_ttf, plus SDL2_gfx.

**Linux** (Debian / Ubuntu):

```bash
sudo apt install cmake g++ libsdl2-dev libsdl2-image-dev libsdl2-mixer-dev libsdl2-ttf-dev libsdl2-gfx-dev
mkdir -p build/pc && cd build/pc
cmake ../.. && make
```

The program needs `CLAW.REZ`, `ASSETS.ZIP`, `MENU.xml`, `clacon.ttf`, `console02.tga`, `config.xml` and `SAVES.XML` in its folder.

## Credits

[OpenClaw](https://github.com/pjasicek/OpenClaw), the project this one comes from: Petr Jasicek, Pavel Löbl, RicoRodriges, Denis Papec, BakasuraRCE, valpackett, krzema12. First Vita port: theheroGAC. Further improvements: Adrian Ratiu, Mateusz Skowron, Synaps33. The small font of the credits page comes from the System font of [Wine](https://www.winehq.org) (LGPL). Captain Claw is by Monolith Productions; this project is not affiliated with them.

Licensed under the GPL-3.0, see [LICENSE.txt](LICENSE.txt).
