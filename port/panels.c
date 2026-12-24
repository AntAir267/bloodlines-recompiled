/* The game's screens as their panels: VGUI's tree read straight from its objects (panels.h), and each control's
   class with its base classes from the C++ type information the compiler left (MSVC's RTTI: the word before a
   function table -> locator -> hierarchy). VTMB_PANELS="690,990" (test runs): the visible tree at those frames. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "runtime.h"
#include "funcs.h"
#include "bases.h"
#include "panels.h"

static uint32_t root;
uint32_t panels_root(void) { return root; }

static int in_module(uint32_t a) { return a >= 0x10000 && !(a & 3) && module_at(a) != 0; }

/* the hierarchy: base i's type name, NULL past the last; base 0 is the class itself */
static const char *base_name(uint32_t vp, uint32_t i)
{
    uint32_t obj = VP_CLIENT(vp), vt = obj ? R32(obj) : 0, col = in_module(vt) ? R32(vt - 4) : 0;
    if (!in_module(col) || R32(col)) return NULL;
    uint32_t h = R32(col + 16);
    if (!in_module(h) || i >= R32(h + 8) || R32(h + 8) > 64) return NULL;
    uint32_t arr = R32(h + 12), b = in_module(arr) ? R32(arr + 4 * i) : 0, td = in_module(b) ? R32(b) : 0;
    return in_module(td) && !strncmp(gptr(td + 8), ".?AV", 4) ? gptr(td + 12) : NULL;
}

const char *panel_class(uint32_t vp)
{
    static char out[4][64];
    static int k;
    const char *n = base_name(vp, 0);
    if (!n) return "?";
    k = (k + 1) & 3;
    snprintf(out[k], sizeof out[k], "%s", n);
    char *e = strstr(out[k], "@@");
    if (e) *e = 0;
    return out[k];
}

int panel_is(uint32_t vp, const char *cls)
{
    size_t n = strlen(cls);
    const char *b;
    for (uint32_t i = 0; (b = base_name(vp, i)); i++)
        if (!strncmp(b, cls, n) && !strncmp(b + n, "@@", 2)) return 1;
    return 0;
}

int panel_shown(uint32_t vp)
{
    if (VP_CLIP(vp, 2) <= VP_CLIP(vp, 0) || VP_CLIP(vp, 3) <= VP_CLIP(vp, 1)) return 0;
    for (; vp; vp = VP_PARENT(vp))
        if (!VP_VISIBLE(vp)) return 0;
    return 1;
}

static void dump(uint32_t vp, int depth)
{
    if (!VP_VISIBLE(vp) || depth > 24) return;
    char bases[160] = "";
    const char *b;
    for (uint32_t i = 1; i < 5 && (b = base_name(vp, i)); i++)
        snprintf(bases + strlen(bases), sizeof bases - strlen(bases), " < %.*s", (int)strcspn(b, "@"), b);
    LOG(LOG_ALWAYS, "panel %*s%s%s at %d,%d %dx%d clip %d,%d-%d,%d%s", depth * 2, "", panel_class(vp), bases, VP_X(vp), VP_Y(vp),
        VP_WIDE(vp), VP_TALL(vp), VP_CLIP(vp, 0), VP_CLIP(vp, 1), VP_CLIP(vp, 2), VP_CLIP(vp, 3), VP_POPUP(vp) ? " popup" : "");
    for (uint32_t i = 0; i < VP_NCHILD(vp) && i < 512; i++) dump(VP_CHILD(vp, i), depth + 1);
}

unsigned long panels_now;                       /* the frame, for test aids run from the game's own calls */

void panels_frame(unsigned long frame)
{
    panels_now = frame;
    static const char *at;
    static int asked;
    if (!asked) { asked = 1; at = port_getenv("PANELS"); }
    char *e;
    while (at && *at && strtoul(at, &e, 10) <= frame) {
        LOG(LOG_ALWAYS, "panels at frame %lu:", frame);
        if (root) dump(root, 0);
        at = *e == ',' ? e + 1 : "";
    }
}

/* vgui2 0x10014000: a panel's place worked out, for every visible one before each frame is drawn (thiscall):
   the one with no parent is the whole screen's */
static int solve(CPU *c)
{
    if (!VP_PARENT(c->ecx)) root = c->ecx;
    return 0;
}

void panels_install(void) { hook_vpanel_solve = solve; }
