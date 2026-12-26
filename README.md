# Bloodlines Recompiled

An unofficial native Linux version of *Vampire: The Masquerade - Bloodlines* (Troika Games, 2004), with
Vulkan graphics, the Unofficial Patch 12.0, controller support and widescreen. It translates the game's own
program code into C on your computer and builds it there, on the
[AntiStatic Recomp Toolkit](https://github.com/AntAir267/AntiStatic-Recomp-Toolkit).

**None of the game is in this repository or its downloads.** You need your own unpatched Steam
copy of the game and Wesp5's free Unofficial Patch 12.0. This project is not affiliated with the game's
makers or publishers, or with the patch's author.

## State: alpha, looking for testers

The menus, making a character, the first levels, conversations, saves and the controller work in scripted
tests. **Nobody has played it through yet**, so expect bugs. It works only with an unpatched Steam copy for now.

Known gaps:
- Shops, computers, lockpicking and the map screen have not been tried with a controller. A name can be picked from
  a short list with one, not typed.
- A new area can stutter the first time, while its graphics are prepared.
- Linux only for now.

**The download isn't out yet.** It needs the next release of the AntiStatic toolkit (v0.2.71), and so does building
from source. Watch this repository's releases to hear when it is.

## Playing

You need a 64-bit PC with a graphics driver for Vulkan 1.3 and about 10 GB free. Setting up works on Ubuntu
20.04; the game itself has been run on Ubuntu 24.04 and 26.04, on AMD and NVIDIA graphics.

1. Install the game from Steam, without the patch: a folder that is already patched is refused, and so are
   old CD copies. The GOG copy is not supported yet.
2. Get the Unofficial Patch 12.0 installer (VTMBup120.15.exe) from its page on
   [ModDB](https://www.moddb.com/mods/vtmb-unofficial-patch). Don't run it: it is only unpacked.
3. Download the AppImage from Releases, make it executable and start it.
4. Show it the game's folder and the patch, and pick what to start with: the patch's Basic edition (mostly
   fixes), its Plus edition (tweaks and much restored content) or the original game. It checks both, then builds the
   game. This takes 10 to 20 minutes, once for each new version. After that it starts the game directly.

All three are set up. **Edition** in the game's main menu switches between them, and each keeps its own saved
games and settings.

**Enhancements** there has ambient occlusion (soft contact shadows, off by default) and brightness, and **Patch
Options** has the Plus edition's own settings. Settings, saves and logs are in ~/.local/share/vtmb-native.

## Reporting a bug

Open an issue with what you did, what happened, your graphics card, your Linux version and the edition you
played. Please attach `last-run.log` (or `setup.log` if the setup failed) from ~/.local/share/vtmb-native.
**Never attach game files, or anything from its `game`, `build` or `bin` folders.**

## Building from source

See BUILDING.md.

## Licence and credits

This repository is under the GNU General Public License, version 3 (LICENSE). It began from Alyx-ML's
[Bloodlines-MacOS-Metal](https://github.com/Alyx-ML/Bloodlines-MacOS-Metal), the first native version of the game.
NOTICE.md says whose work this builds on and what isn't ours.
