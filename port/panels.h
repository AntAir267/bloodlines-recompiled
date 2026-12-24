/* The game's screens as their panels (panels.c), for the controller (menus.c). */
#pragma once
#include <stdint.h>

/* a panel (vgui2.dll's own object, one per panel): what is read here [verified: its accessors, vgui2.dll's
   function table at 0x10023C2C, disassembly] */
#define VP_NCHILD(p)  R32((p) + 0x04)
#define VP_CHILD(p, i) R32(R32((p) + 0x0c) + 4 * (i))
#define VP_PARENT(p)  R32((p) + 0x10)
#define VP_CLIENT(p)  R32((p) + 0x1c)          /* the control itself, a C++ object of client.dll's or gameui.dll's */
#define VP_S16(p, o)  ((int)*(int16_t *)gptr((p) + (o)))
#define VP_WIDE(p)    VP_S16(p, 0x24)
#define VP_TALL(p)    VP_S16(p, 0x26)
#define VP_CLIP(p, i) VP_S16(p, 0x34 + 2 * (i)) /* the part not cut off: left, top, right, bottom on the screen */
#define VP_X(p)       VP_S16(p, 0x3c)          /* on the screen */
#define VP_Y(p)       VP_S16(p, 0x3e)
#define VP_VISIBLE(p) (*(uint8_t *)gptr((p) + 0x42) != 0)
#define VP_POPUP(p)   (*(uint8_t *)gptr((p) + 0x43) != 0)

uint32_t panels_root(void);                     /* 0 before the first screen */
const char *panel_class(uint32_t vp);           /* "CVMenuButton", "Button@vgui2"; "?" without type information */
int panel_is(uint32_t vp, const char *cls);     /* of that class or derived from it */
int panel_shown(uint32_t vp);                   /* it and every parent visible, and some of it on the screen */
