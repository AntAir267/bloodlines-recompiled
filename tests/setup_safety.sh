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
echo old > "$T/plain/user/game/old"; setup plain "$T/plain/real"
check 'again: older copy replaced' "$(test -f "$T/plain/user/game/vtmb-start.exe" && ! test -e "$T/plain/user/game/old" && echo y)" y

new link; ln -s "$T/link/real" "$T/link/user/game"; setup link "$T/link/real"
check 'game/ is a link to the original: original whole' "$(sum "$T/link/real")" "$WANT"
new through; ln -s "$T/through/real" "$T/through/user/game"; setup through "$T/through/user/game"
check 'source given through that link: original whole' "$(sum "$T/through/real")" "$WANT"
check 'source given through that link: copied' "$(test -f "$T/through/user/game/vtmb-start.exe" && echo y)" y

new inner; make "$T/inner/user/game"; touch "$T/inner/user/game/vtmb-start.exe"; ln -s "$T/inner/real" "$T/inner/user/game/deeper"
setup inner "$T/inner/real"
check 'link inside an older copy: original whole' "$(sum "$T/inner/real")" "$WANT"

new self; make "$T/self/user/game"; touch "$T/self/user/game/vtmb-start.exe"; W=$(sum "$T/self/user/game"); setup self "$T/self/user/game"
check "source is the port's own copy: left alone" "$(sum "$T/self/user/game")" "$W"
new alien; make "$T/alien/user/game"; W=$(sum "$T/alien/user/game"); setup alien "$T/alien/real"
check "game/ that this setup did not make: left alone" "$(sum "$T/alien/user/game")" "$W"
# copies that aren't an unpatched store copy: refused before anything changes, an older working copy kept
refused() {
  new "$1"; make "$T/$1/user/game"; touch "$T/$1/user/game/vtmb-start.exe"; W=$(sum "$T/$1/user/game")
  case $1 in
    wrong-dll) echo other > "$T/$1/real/Vampire/dlls/vampire.dll";;
    wrong-exe) echo other > "$T/$1/real/vampire.exe";;
    no-exe) rm "$T/$1/real/vampire.exe";;
    patched) cp -r "$P/." "$T/$1/real/"; rm "$T/$1/real/vampire.exe"; echo loader > "$T/$1/real/Vampire.exe";;
    patched-exe-kept) cp -r "$P/." "$T/$1/real/";;
  esac
  WANT=$(sum "$T/$1/real"); setup "$1" "$T/$1/real"
  check "$1: refused, with the reason" "$(grep -q 'sets up from an unpatched Steam copy' "$T/$1/out" && echo y)" y
  check "$1: original whole" "$(sum "$T/$1/real")" "$WANT"
  check "$1: older copy kept" "$(sum "$T/$1/user/game")" "$W"
}
for k in wrong-dll wrong-exe no-exe patched patched-exe-kept; do refused $k; done
new badlink; echo other > "$T/badlink/real/vampire.exe"; WANT=$(sum "$T/badlink/real"); ln -s "$T/badlink/real" "$T/badlink/user/game"
setup badlink "$T/badlink/real"; check 'refused copy that game/ links to: original whole' "$(sum "$T/badlink/real")" "$WANT"
# the older copy goes only once the new one is whole
nogame() { check "$1: nothing left over" "$(ls "$T/$1/user" | grep -c '^game[.]')" 0; }
new broken; make "$T/broken/user/game"; touch "$T/broken/user/game/vtmb-start.exe"; W=$(sum "$T/broken/user/game")
mv "$P/Unofficial_Patch/gameinfo.txt" "$T/aside"; setup broken "$T/broken/real"; mv "$T/aside" "$P/Unofficial_Patch/gameinfo.txt"
check 'copying fails: older copy kept' "$(sum "$T/broken/user/game")" "$W"; nogame broken
new swapped; make "$T/swapped/user/game"; touch "$T/swapped/user/game/vtmb-start.exe"; echo old > "$T/swapped/user/game/old"
mkdir "$T/swapped/user/game.next"; touch "$T/swapped/user/game.next/vtmb-start.exe" "$T/swapped/user/game.next/stale"; setup swapped "$T/swapped/real"
check 'new copy in place of the older one' "$(cd "$T/swapped/user/game" && test -f vtmb-start.exe && ! test -e old && ! test -e stale && echo y)" y; nogame swapped
new halfway; make "$T/halfway/user/game.old"; touch "$T/halfway/user/game.old/vtmb-start.exe"; W=$(sum "$T/halfway/user/game.old")
echo other > "$T/halfway/real/vampire.exe"; setup halfway "$T/halfway/real"
check 'stopped between the renames: older copy back' "$(sum "$T/halfway/user/game")" "$W"; nogame halfway
new oldlink; ln -s "$T/oldlink/real" "$T/oldlink/user/game.old"; mkdir "$T/oldlink/user/game"; touch "$T/oldlink/user/game/vtmb-start.exe"; setup oldlink "$T/oldlink/real"
check 'game.old is a link to the original: original whole' "$(sum "$T/oldlink/real")" "$WANT"
new nextalien; make "$T/nextalien/user/game.next"; W=$(sum "$T/nextalien/user/game.next"); setup nextalien "$T/nextalien/real"
check 'game.next that this setup did not make: left alone' "$(sum "$T/nextalien/user/game.next")" "$W"
[ $fails = 0 ] && echo 'setup safety: all passed' || { echo "setup safety: $fails FAILED"; exit 1; }
