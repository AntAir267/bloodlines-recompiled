/* port.h: Vampire: The Masquerade - Bloodlines, for the AntiStatic runtime. First values, only
   compiled and linked so far. */
#pragma once

#define PORT_TITLE "Vampire: The Masquerade - Bloodlines"
#define PORT_SLUG "vtmb-native"
#define PORT_ENV "VTMB"
#define PORT_VROOT "C:\\Bloodlines"
#define PORT_START_DIR ""
#define PORT_EXE "vampire.exe"
/* engine.dll 0x200fde90 reports a button-up with that button still held and leaves the release to the WM_MOUSEMOVE
   that Windows sends after it [verified: disassembly; the tutorial note got the release only at the next move] */
#define PORT_MOUSE_MOVE_AFTER_UP 1
/* -game and the edition's folder: edition.c adds them */
#define PORT_CMDLINE_ARGS ""
/* a back buffer of another shape than the window is shown centred, not stretched */
#define PORT_D3D9_KEEP_ASPECT 1
/* option antialiasing = 2x | 4x | 8x: the game draws its world straight into the back buffer */
#define PORT_D3D9_MSAA_BACKBUFFER 1
#define PORT_D3D9_MSAA_FORCE 1       /* the game turns multisampling off for itself: ours goes on */
/* full screen (borderless) until the player picks a window with Alt+Enter */
#define PORT_DEFAULT_DISPLAY "fullscreen"
#define PORT_VOLUME_LABEL "BLOODLINES"
/* above every module that can't move (engine.dll ends at 0x213bb000; builds/mkconfig.py puts the rest
   below): 1.3 GB for the program */
#define PORT_ARENA_START 0x21400000u
