# Bloodlines Recompiled 0.1.0-alpha

The first test version: Vampire: The Masquerade - Bloodlines as a native Linux game, with Vulkan graphics, the Unofficial Patch 12.0 and controller support. Nothing of the game is in this download. You need your own unpatched copy from Steam and the Unofficial Patch 12.0 installer (VTMBup120.15.exe, free on ModDB).

## Setting it up
Run the AppImage and show it the game's folder and the patch. It checks both and builds the game on your computer. That takes 10 to 20 minutes, once, and about 10 GB of free space. You need a graphics driver with Vulkan 1.3.

Setting up again, for a new version, makes a new copy of the game's files. If you added or changed anything in the older one (a mod, a setting), it is kept beside it as game.kept-1. Saved games are elsewhere and stay.

## What it has been tested on
Mostly scripted tests, and a little playing by hand, on AMD Radeon (RDNA 3.5) and NVIDIA GeForce RTX 40 and 50 series graphics. Intel graphics are untested. Setting up works on Ubuntu 20.04; the game itself has been run on Ubuntu 24.04 and 26.04.

## What to test
- Playing on from the start: nobody has finished the game on this yet.
- Your copy: an unpatched one from Steam. Folders with the patch already in them and old CD copies are refused; the GOG copy is not supported yet.
- All three editions: the original game, and the patch's Basic and Plus. "Edition" in the main menu switches, and each has its own saves. Please say which one you played.
- Mouse and controller, including plugging one in while playing.
- Flickering, missing objects, wrong shadows, missing or crackling sound.

## Known gaps
- Shops, computers, lockpicking and the map screen are untested with a controller. A name can be picked from a short list with one, not typed.
- A new area can stutter the first time.

## Source
The source of exactly this version is the tag v0.1.0-alpha of https://github.com/AntAir267/bloodlines-recompiled, under the GNU GPL, version 3.

Reports go to the issues page, with last-run.log from ~/.local/share/vtmb-native. Please never attach game files.
