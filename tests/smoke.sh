#!/usr/bin/env bash
# tests/smoke.sh: a level loads and draws 900 frames with no display, no crash, no hang (SMOKE_BIN, GAME)
set -u
B=${SMOKE_BIN:-build/vtmb}; G=${GAME:-game}; mkdir -p build; O=$(mktemp -d "$PWD/build/smoke-XXXXXX"); trap 'rm -rf "$O"' EXIT
VTMB_VIDEO_DRIVER=${VTMB_VIDEO_DRIVER:-offscreen} VTMB_LOGOS=0 VTMB_ARGS="+map sp_theatre" VTMB_RENDERER=vulkan timeout -k 10 "${LIMIT:-600}" "$B" --game "$G" --user "$O" --test --hidden \
    --frames 900 --logfile "$O/run.log" > "$O/run.out" 2>&1; st=$?
grep -aE 'FATAL|frame limit|no SPIR-V|cannot be compiled' "$O/run.log" | head -5
[ $st = 0 ] || { echo "FAIL: exit $st"; tail -5 "$O/run.log"; exit 1; }
grep -aq 'frame limit 900 reached' "$O/run.log" || { echo "FAIL: it stopped before frame 900"; exit 1; }
! grep -aqE 'FATAL|no SPIR-V|cannot be compiled' "$O/run.log" || { echo "FAIL"; exit 1; }
echo "smoke ok"
