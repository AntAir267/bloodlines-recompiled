#!/bin/bash
# tools/release/build.sh TARGET STAGE: the hook for the AntTools packager (its release/README.md). Builds the
# runtime (AntiStatic's plus port/) and the launcher with the release kit's Zig, into STAGE/bundle and
# STAGE/launcher. It translates the maintainer's copy of the game once (ANT_REL_GAME_FILES), for the declarations
# the runtime is compiled against (gen/funcs.h); the player's own translation must give the same (FUNCS_SHA256,
# which the launcher checks). No translated code goes into the bundle.
set -euo pipefail
export LC_ALL=C
[ "$1" = linux ] || { echo "build.sh: only linux so far"; exit 2; }
STAGE=$2; K=$ANT_RELKIT; Z=$ANT_REL_ZIG; FF=$ANT_REL_FFMPEG; PREFIX=$ANT_REL_PREFIX_MAP; GAME=$ANT_REL_GAME_FILES
T=x86_64-linux-gnu.$ANT_REL_GLIBC
TK=${VTMB_TK:-third_party/antistatic}
SDL=$K/sdl3-rel
[ -f "$FF/lib/libavcodec.a" ] || { echo "no FFmpeg from the packager (release.toml ffmpeg)"; exit 1; }
TOOLS=$PWD/build/rel-tools; mkdir -p "$TOOLS"
printf '#!/bin/sh\nexec %s cc -target %s "$@"\n' "$Z" "$T" > "$TOOLS/zcc"; chmod +x "$TOOLS/zcc"
export PYTHONPATH=$K/capstone-whl PYTHONDONTWRITEBYTECODE=1
PY="$K/python/bin/python3.14 -B"

echo "== the translation, for its declarations"
mkdir -p build/gen build/game
cp -rs "$(readlink -f "$GAME")"/. build/game/; $PY tools/startexe.py build/game
$PY "$TK/translator/recomp.py" build/game builds/vtmb.py build/gen > build/translate.log || { tail -20 build/translate.log; exit 1; }
echo "== the runtime"
make -j"$ANT_REL_JOBS" handwritten TK="$TK" SDL3="$SDL" DXVK="$PWD/third_party/dxvk-native" PY="$PY" CC="$TOOLS/zcc -fPIE" \
    EXTRA_CFLAGS="$PREFIX -g0 -I$FF/include -DVTMB_RENDERER_DEFAULT='\"vulkan\"' -idirafter /usr/include -idirafter /usr/include/x86_64-linux-gnu"

B=$STAGE/bundle; mkdir -p "$B/lib" "$B/include" "$B/builds" "$B/tools"
"$Z" ar rcs "$B/lib/libruntime.a" $(find build/obj -name '*.o' ! -path 'build/obj/gen/*' | sort)
cp "$SDL/lib/libSDL3.a" "$FF"/lib/lib{avformat,avcodec,swresample,avutil}.a "$B/lib/"
cp $TK/runtime/cpu/*.h $TK/runtime/win32/runtime.h port/port.h "$B/include/"
cp builds/vtmb.py builds/store.py builds/patch_plus_only.txt "$B/builds/"
cp $TK/translator/*.py tools/install.py tools/startexe.py "$B/tools/"
sha256sum build/gen/funcs.h | cut -c1-64 > "$B/FUNCS_SHA256"
echo "== the launcher"
"$TOOLS/zcc" -O2 $PREFIX -fPIE -pie -I"$SDL/include" -idirafter /usr/include -idirafter /usr/include/x86_64-linux-gnu \
    -o "$STAGE/launcher" launcher/launcher.c "$SDL/lib/libSDL3.a" -lm -ldl -pthread
