/* Wide screens, as the Unofficial Patch 12.0 loader does them ([WideScreen] Auto AR and FOV Hor+ in
   Bin/loader/loader.ini, on by default): the 3D view's projection takes the screen's shape, and the
   field of view widens so the height seen is the 4:3 view's and the sides gain (Hor+). Sites found by
   Alyx-ML's Bloodlines-MacOS-Metal (PORTING_LOG.md, "Hor+ field of view on wide screens", 2026-10-26).
   VTMB_WIDESCREEN=stretch: the game's own 4:3 projection, stretched. */
#include <math.h>
#include <string.h>
#include "runtime.h"
#include "bases.h"

void program_screen_size(int *w, int *h);

static int on(void)
{
    static int v = -1;
    if (v < 0) {
        const char *e = port_getenv("WIDESCREEN");
        v = !(e && !strcmp(e, "stretch"));
    }
    return v;
}

/* the screen's shape over 4:3 (1 or more), from the client's own ScreenWide / ScreenTall */
static double widen(CPU *c)
{
    int w = (int)guest_call(c, AT_CLIENT(0x100CD100), 0), h = (int)guest_call(c, AT_CLIENT(0x100CD0F0), 0);
    return h > 0 && w * 3 > h * 4 ? (double)w / h * 0.75 : 1.0;
}

/* engine: the projection's aspect, 4/3 (or r_anamorphic's 16/9) at [esp+0x10], becomes the screen's */
uint32_t site_proj_aspect(CPU *c)
{
    if (!on()) return 0;
    float a = (float)(widen(c) * 4.0 / 3.0);
    uint32_t bits;
    memcpy(&bits, &a, 4);
    W32(c->esp + 0x10, bits);
    return AT_ENGINE(0x2007A452);
}

/* client, CViewRender::Render: in place of r_anamorphic's fov *= 4/3, the view's field of view
   (+0x38) and the hands' (+0x3c) widened for the screen: 2 atan(tan(fov/2) * (aspect / (4/3))) */
uint32_t site_hor_plus(CPU *c)
{
    if (!on()) return AT_CLIENT(0x10191FE3);
    double k = widen(c);
    for (int i = 0; i < 2; i++) {
        uint32_t a = c->ebp + 0x38 + 4 * i, bits = R32(a);
        float f;
        memcpy(&f, &bits, 4);
        if (k <= 1.0 || f <= 0 || f >= 179) continue;
        f = (float)(2 * atan(tan(f * M_PI / 360) * k) * 180 / M_PI);
        memcpy(&bits, &f, 4);
        W32(a, bits);
    }
    return AT_CLIENT(0x10191FE3);
}

/* engine, the list of screen sizes: it keeps only the five stock ones (a table at 0x201AD44C: 640x480 to
   1600x1200, none wide) of those the screen offers, and with none matching starts at 800x600. Every size of
   640x480 or more is kept (the checks before this one), as the 12.0 loader does. [verified: disassembly, and
   1920x1080 asked for gave 800x600, 2026-12-21] */
uint32_t site_any_mode(CPU *c) { (void)c; return AT_ENGINE(0x200FC8CB); }

/* ... and the list always holds the desktop's own size and the one asked for (the saved ScreenWidth and
   ScreenHeight, here at [esp+0x18] and [esp+0x1c]): what the screen lists may leave either out, and the
   engine then takes another (2560x1600 on a 1920x1080 screen gave 720x480, run 20261221-205737-023). A
   picture larger than the window is scaled to fit it (d3d9.c). ebx the count so far, ebp the video mode
   object: sizes from +4 on, 0x2c apart, {width, height, bits}; sorted after this. */
uint32_t site_own_modes(CPU *c)
{
    int w = 0, h = 0;
    program_screen_size(&w, &h);
    uint32_t want[2][2] = {{(uint32_t)w, (uint32_t)h}, {R32(c->esp + 0x18), R32(c->esp + 0x1c)}};
    for (int k = 0; k < 2; k++) {
        uint32_t ww = want[k][0], wh = want[k][1], i = 0;
        if (ww < 640 || wh < 480 || ww > 16384 || wh > 16384) continue;
        while (i < c->ebx && (R32(c->ebp + 4 + 0x2c * i) != ww || R32(c->ebp + 8 + 0x2c * i) != wh)) i++;
        if (i < c->ebx || c->ebx >= 512) continue;
        W32(c->ebp + 4 + 0x2c * i, ww);
        W32(c->ebp + 8 + 0x2c * i, wh);
        W32(c->ebp + 12 + 0x2c * i, 32);
        c->ebx++;
    }
    LOG(LOG_ALWAYS, "screen sizes: %u offered; desktop %dx%d, asked for %ux%u", c->ebx, w, h, want[1][0], want[1][1]);
    return 0;
}
