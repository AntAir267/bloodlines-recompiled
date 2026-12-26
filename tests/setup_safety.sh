#!/usr/bin/env bash
# The setup never deletes the player's own files. Usage: tests/setup_safety.sh [launcher.c]
# (made-up folders only; needs SDL3: SDL=<folder with include/ and lib/>)
set -u
cd "$(dirname "$0")/.."; SRC=${1:-launcher/launcher.c}; SDL=${SDL:-/usr}
mkdir -p build; T=$(mktemp -d "$PWD/build/setup-safety.XXXXXX"); trap 'rm -rf "$T"' EXIT
gcc -std=gnu11 -O1 -I"$SDL/include" -o "$T/launcher" "$SRC" -L"$SDL/lib" -lSDL3 -Wl,-rpath,"$(readlink -f "$SDL/lib")" -lm -ldl -pthread || exit 2
B=$T/bundle; mkdir -p "$B/python/bin" "$B/tools"; echo test > "$B/VERSION"; echo x > "$B/FUNCS_SHA256"
ln -s "$(command -v python3)" "$B/python/bin/python3.14"
# the real install.py, told that the made-up files are the store's; the translator stops the setup after it
mkdir -p "$B/builds"; cp tools/install.py tools/startexe.py "$B/tools/"; : > "$B/builds/patch_plus_only.txt"
hash() { printf '%s\n' "$1" | sha256sum | cut -d' ' -f1; }
echo "VAMPIRE_EXE = {'$(hash 'store exe')': 'Steam'}" > "$B/builds/store.py"
echo "MODULES = [dict(file='Vampire/dlls/vampire.dll', sha256='$(hash 'store dll')')]" > "$B/builds/vtmb.py"
P=$T/patch; mkdir -p "$P/Unofficial_Patch/cfg" "$P/Vampire/dlls"; echo g > "$P/Unofficial_Patch/gameinfo.txt"
echo setplus > "$P/Unofficial_Patch/cfg/user.cfg"; echo 'store dll' > "$P/Vampire/dlls/vampire.dll"    # (as the real patch: a clean one)
echo 'import sys; sys.exit(9)' > "$B/tools/recomp.py"
make() { mkdir -p "$1/Bin" "$1/Vampire/save" "$1/Vampire/dlls"; echo a > "$1/Bin/engine.dll"; echo b > "$1/Vampire/pack000.vpk"
  echo 'store exe' > "$1/vampire.exe"; echo 'store dll' > "$1/Vampire/dlls/vampire.dll"; echo mine > "$1/Vampire/save/mine.sav"; }
sum() { (cd "$1" 2>/dev/null && find . -type f | sort | xargs -r cat | sha256sum); }
fails=0
check() { if [ "$2" = "$3" ]; then echo "ok   $1"; else echo "FAIL $1"; fails=$((fails + 1)); fi; }
setup() { VTMB_BUNDLE=$B VTMB_USER=$T/$1/user timeout 60 "$T/launcher" --setup-from "$2" --patch "$P" --no-launch > "$T/$1/out" 2>&1; }
new() { mkdir -p "$T/$1/user"; make "$T/$1/real"; WANT=$(sum "$T/$1/real"); }

new plain; setup plain "$T/plain/real"
check 'plain: original whole' "$(sum "$T/plain/real")" "$WANT"
check 'plain: copied' "$(test -f "$T/plain/user/game/vtmb-start.exe" && echo y)" y
fresh() { check "$1: the new copy is in place" "$(test -f "$T/$1/user/game/vtmb-start.exe" && ! test -e "$T/$1/user/game/vampire.exe" && ! test -e "$T/$1/user/game/mine" && echo y)" y; }
nothing_kept() { check "$1: nothing left over" "$(ls "$T/$1/user" | grep -c '^game[.]')" 0; }
setup plain "$T/plain/real"; fresh plain; nothing_kept plain

# links go as links
new link; ln -s "$T/link/real" "$T/link/user/game"; setup link "$T/link/real"
check 'game/ is a link to the original: original whole' "$(sum "$T/link/real")" "$WANT"; fresh link; nothing_kept link
new through; ln -s "$T/through/real" "$T/through/user/game"; setup through "$T/through/user/game"
check 'source given through that link: original whole' "$(sum "$T/through/real")" "$WANT"; fresh through
new oldlink; setup oldlink "$T/oldlink/real"; ln -s "$T/oldlink/real" "$T/oldlink/user/game.old"; setup oldlink "$T/oldlink/real"
check 'game.old is a link to the original: original whole' "$(sum "$T/oldlink/real")" "$WANT"; fresh oldlink; nothing_kept oldlink

# anything of the player's in an older copy: all of it is kept, and they are told
for k in added changed same-date replaced linked new-folder deep; do
  new $k; setup $k "$T/$k/real"; G=$T/$k/user/game; F=$G/Vampire/pack000.vpk
  case $k in
    added) echo mod > "$G/mine";;
    changed) echo setting >> "$F";;
    same-date) touch -r "$F" "$T/date"; echo X > "$F"; touch -r "$T/date" "$F";;
    replaced) cp -p "$F" "$F.1"; mv "$F.1" "$F";;
    linked) ln -s "$T/$k/real" "$G/mine";;
    new-folder) mkdir "$G/mine";;
    deep) mkdir -p "$G/Vampire/materials/x"; echo skin > "$G/Vampire/materials/x/skin.vtf";;
  esac
  W=$(sum "$G"; ls -R "$G"); setup $k "$T/$k/real"
  check "$k: original whole" "$(sum "$T/$k/real")" "$WANT"; fresh $k
  check "$k: older copy kept, whole" "$(sum "$G.kept-1"; ls -R "$G.kept-1" | sed 's#game[.]kept-1#game#')" "$W"
  check "$k: said so" "$(grep -c 'kept, with files' "$T/$k/out")" 1
done
echo two > "$T/added/user/game/mine"; setup added "$T/added/real"
check 'a second time: both are kept' "$(cat "$T/added/user/game.kept-1/mine" "$T/added/user/game.kept-2/mine" | tr '\n' ' ')" 'mod two '

new alien; make "$T/alien/user/game"; W=$(sum "$T/alien/user/game"); setup alien "$T/alien/real"
check "a game/ setup did not make: kept" "$(sum "$T/alien/user/game.kept-1")" "$W"; fresh alien
for d in next old; do
  new alien-$d; setup alien-$d "$T/alien-$d/real"; make "$T/alien-$d/user/game.$d"; W=$(sum "$T/alien-$d/user/game.$d"); setup alien-$d "$T/alien-$d/real"
  check "a game.$d setup did not make: kept" "$(sum "$T/alien-$d/user/game.kept-1")" "$W"; fresh alien-$d
done
new self; setup self "$T/self/real"; echo mod > "$T/self/user/game/mine"; W=$(sum "$T/self/user/game")
for d in game game/Vampire/..; do setup self "$T/self/user/$d"; check "source is the port's own copy ($d): left alone" "$(sum "$T/self/user/game")" "$W"; done

# copies that aren't an unpatched store copy: refused before anything changes
for k in wrong-dll wrong-exe no-exe patched patched-exe-kept; do
  new $k; setup $k "$T/$k/real"; W=$(sum "$T/$k/user/game"); R=$T/$k/real
  case $k in
    wrong-dll) echo other > "$R/Vampire/dlls/vampire.dll";;
    wrong-exe) echo other > "$R/vampire.exe";;
    no-exe) rm "$R/vampire.exe";;
    patched) cp -r "$P/." "$R/"; rm "$R/vampire.exe"; echo loader > "$R/Vampire.exe";;
    patched-exe-kept) cp -r "$P/." "$R/";;
  esac
  WANT=$(sum "$R"); setup $k "$R"
  check "$k: refused, with the reason" "$(grep -q 'sets up from an unpatched Steam copy' "$T/$k/out" && echo y)" y
  check "$k: original whole" "$(sum "$R")" "$WANT"
  check "$k: older copy stays" "$(sum "$T/$k/user/game")" "$W"; nothing_kept $k
done
new badlink; echo other > "$T/badlink/real/vampire.exe"; WANT=$(sum "$T/badlink/real"); ln -s "$T/badlink/real" "$T/badlink/user/game"
setup badlink "$T/badlink/real"; check 'refused copy that game/ links to: original whole' "$(sum "$T/badlink/real")" "$WANT"

# the older copy goes only once the new one is whole
new broken; setup broken "$T/broken/real"; W=$(sum "$T/broken/user/game")
mv "$P/Unofficial_Patch/gameinfo.txt" "$T/aside"; setup broken "$T/broken/real"; mv "$T/aside" "$P/Unofficial_Patch/gameinfo.txt"
check 'copying fails: older copy stays' "$(sum "$T/broken/user/game")" "$W"; nothing_kept broken
new halfway; setup halfway "$T/halfway/real"; W=$(sum "$T/halfway/user/game"); mv "$T/halfway/user/game" "$T/halfway/user/game.old"
echo other > "$T/halfway/real/vampire.exe"; setup halfway "$T/halfway/real"
check 'stopped between the renames: older copy back' "$(sum "$T/halfway/user/game")" "$W"; nothing_kept halfway
new ready; setup ready "$T/ready/real"; mv "$T/ready/user/game" "$T/ready/user/game.next"; setup ready "$T/ready/real"
fresh ready; nothing_kept ready
[ $fails = 0 ] && echo 'setup safety: all passed' || { echo "setup safety: $fails FAILED"; exit 1; }
