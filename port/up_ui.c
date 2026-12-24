/* The client's screens (HUD, menus, inventory, character sheet, quests, dialogue) in their own shape on wide
   screens, with text of the right size, as the Unofficial Patch 12.0 loader does ("Correct HUD", "Correct
   Dialogs", "Correct Char Model", "Separate Textures", "Add HiRes Fonts" in Bin/loader/loader.ini, on by default).

   The client places nearly everything at x * ScreenWide / 1024 and y * ScreenTall / 768: right at 4:3, stretched
   sideways on anything wider. The loader puts 768 * width / height in place of that 1024, so both ways scale by
   the height; windows with a place of their own move by half the room gained, and two HUD icons at the right by
   all of it. What and where: builds/ui_sites.py [verified: all 333 of the loader's changes explained by these
   rules, by stepping its routine for three screen sizes]. The game reads its constants through rm_ui_* here. */
#include <stdio.h>
#include <string.h>
#include "runtime.h"
#include "edition.h"
#include "funcs.h"
#include "bases.h"

#define CL(a) AT_CLIENT(a)

static uint32_t vals;                                   /* the constants' own copies, in program memory */
static uint32_t scr_w, scr_h;
enum { INV, WIDTH, MID254, MID301, MID444, MID587, INVF, SCALEF, TEXT0, TEXT1, NVALS };
static uint32_t slot(int k) { return vals + 16u * k; }

static void put_d(int k, double v) { memcpy(gptr(slot(k)), &v, 8); }
static void put_f(int k, float v) { memcpy(gptr(slot(k)), &v, 4); }

static void scale_for(uint32_t w, uint32_t h)
{
    const char *e = port_getenv("WIDESCREEN");          /* =stretch: as the original game */
    double vw = w && h && !(e && !strcmp(e, "stretch")) ? 768.0 * w / h : 1024.0, mid = (vw - 1024) / 2;
    put_d(INV, 1 / vw);
    put_d(WIDTH, vw);
    put_d(MID254, 254 + mid);
    put_d(MID301, 301 + mid);
    put_d(MID444, 444 + mid);
    put_d(MID587, 587 + mid);
    put_f(INVF, (float)(1 / vw));
    put_f(SCALEF, (float)(0.6 * 1024 / vw));
    /* the defaults of two console variables, read once as the client starts */
    snprintf(gptr(slot(TEXT0)), 16, "%d", (int)(950 + 2 * mid));
    snprintf(gptr(slot(TEXT1)), 16, "%d", (int)(886 + 2 * mid));
}

/* d3d9.c: the back buffer's size, at the device's creation (before client.dll loads) and each Reset */
void port_d3d9_screen(uint32_t w, uint32_t h)
{
    if (!w || !h) return;
    scr_w = w;
    scr_h = h;
    if (vals) scale_for(w, h);
    LOG(LOG_ALWAYS, "screens: %ux%u, %.1f units wide", w, h, 768.0 * w / h);
}

/* the backgrounds 12.0 ships drawn for wide screens (materials/interface/widescreen), from 1.55 up as its
   loader has it: the names in the client's data. Each is changed only while it reads as expected. */
static const struct { uint32_t at; const char *was, *wide; } pictures[] = {
    {0x102c9f50, "interface/TipInfoScreen/Overlay_Info", "interface/widescreen/overlay_info"},
    {0x102c9f78, "interface/TipInfoScreen/Overlay_Tip", "interface/widescreen/overlay_tip"},
    {0x102ca09c, "interface/TipInfoScreen/Background_Default", "interface/widescreen/background_default"},
    {0x102d0000, "interface/charactermaintenance/cm_topbar", "interface/widescreen/cm_topbar"},
    {0x102d02fc, "interface/charactermaintenance/background", "interface/widescreen/background"},
    {0x102d0b1c, "interface/charactermaintenance/infowindow3", "interface/widescreen/infowindow3"},
    {0x102d14c4, "interface/charactermaintenance/infowindow2", "interface/widescreen/infowindow2"},
    {0x102d1a70, "interface/charactermaintenance/experience", "interface/widescreen/experience"},
    {0x102d1ad4, "interface/charactermaintenance/infowindow", "interface/widescreen/infowindow"},
    {0x102d1b1c, "interface/charactermaintenance/featwindow", "interface/widescreen/featwindow"},
    {0x102d38c8, "interface/charactermaintenance/failedquest", "interface/widescreen/failedquest"},
    {0x102d390c, "interface/charactermaintenance/completedquest", "interface/widescreen/completedquest"},
    {0x102d3954, "interface/charactermaintenance/activequestwindow", "interface/widescreen/activequestwindow"},
};

static void wide_pictures(void)
{
    static int done;
    char host[2048];
    if (done || !scr_h || (double)scr_w / scr_h < 1.55) return;
    done = 1;
    char g[200];
    snprintf(g, sizeof g, "%s\\materials\\interface\\widescreen\\overlay_info.vmt", edition_folder());
    if (!edition_patched() || !path_to_host(g, host, sizeof host, 0)) {
        LOG(LOG_ALWAYS, "screens: no wide backgrounds here; the game's own");
        return;
    }
    int n = 0;
    for (size_t i = 0; i < sizeof pictures / sizeof *pictures; i++) {
        char *s = gptr(CL(pictures[i].at));
        if (strcmp(s, pictures[i].was)) continue;
        strcpy(s, pictures[i].wide);
        n++;
    }
    LOG(LOG_ALWAYS, "screens: %d of %d wide backgrounds", n, (int)(sizeof pictures / sizeof *pictures));
}

/* client 0x1018C870, cdecl: a scheme font's name for this screen, "<name>_<size>". The game knows the sizes up to
   1600; the patch's trackerscheme.res has three more. Its rule: the largest that fits, with its 4:3 height. */
static int font_name(CPU *c)
{
    static const uint32_t sizes[] = {640, 800, 1024, 1280, 1600, 1920, 2400, 2880};
    uint32_t w = guest_call(c, CL(0x100CD100), 0), h = guest_call(c, CL(0x100CD0F0), 0), size = 640;
    size_t known = edition_patched() ? sizeof sizes / sizeof *sizes : 5;
    for (size_t i = 0; i < known; i++)
        if (sizes[i] <= w && sizes[i] * 3 / 4 <= h) size = sizes[i];
    wide_pictures();
    snprintf(gptr(CL(0x105FBBE8)), 128, "%s_%u", gstr(ARG(0)), size);     /* the game's own buffer */
    api_return(c, CL(0x105FBBE8), 0);
    return 1;
}

/* the character sheet's figure (0x1018B8CD and 0x1018B8EB, two ScreenWide calls): the width of a 4:3 screen of this
   height for its field of view, and the middle of the screen it stands in moved with the room at the sides */
uint32_t site_figure_width(CPU *c)
{
    c->eax = guest_call(c, CL(0x100CD0F0), 0) * 4 / 3;
    return CL(0x1018B8D2);
}

uint32_t site_figure_place(CPU *c)
{
    int w = (int)guest_call(c, CL(0x100CD100), 0), h = (int)guest_call(c, CL(0x100CD0F0), 0);
    c->eax = (uint32_t)(w + (w - h * 4 / 3) / 2);
    return CL(0x1018B8F0);
}

void ui_install(void)
{
    vals = galloc(16 * NVALS);
    scale_for(scr_w, scr_h);
    rm_ui_inv = slot(INV);
    rm_ui_width = slot(WIDTH);
    rm_ui_mid254 = slot(MID254);
    rm_ui_mid301 = slot(MID301);
    rm_ui_mid444 = slot(MID444);
    rm_ui_mid587 = slot(MID587);
    rm_ui_invf = slot(INVF);
    rm_ui_scalef = slot(SCALEF);
    rc_ui_text0 = slot(TEXT0);
    rc_ui_text1 = slot(TEXT1);
    hook_font_name = font_name;
}
