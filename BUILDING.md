# Building

**Not yet possible from this repository alone:** the AntiStatic release it is set to (v0.2.70) is too old for this
game. It will be moved to v0.2.71 when that is out.

You need gcc, make, Python 3.11 or later with capstone, glslang (glslangValidator), spirv-tools, and the
development files of SDL3, FFmpeg and zlib. DXVK's `d3d9.h` headers are read from `DXVK=` (a DXVK 3.x native
build); the program can also run on that build.

    git clone --recursive https://github.com/AntAir267/bloodlines-recompiled
    cd bloodlines-recompiled
    python3 tools/install.py "/path/to/Vampire The Masquerade - Bloodlines" --patch VTMBup120.15.exe --to game
    mkdir -p build/gen
    TK=third_party/antistatic
    python3 $TK/translator/recomp.py game builds/vtmb.py build/gen
    make TK=$TK SDL3=/path/to/sdl3 DXVK=/path/to/dxvk-native -j8 objs build/vtmb
    build/vtmb --window --game game

`game/` and `build/` hold the game's files and code made from them. They are git-ignored: never share them.

The download is made by AntTools' release packager from `tools/release/`.
