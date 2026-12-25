/* Menus by controller: a highlight that moves from control to control, no cursor.
   What can be picked is asked of the game: every button, slider and text field on the screen (panels.c) that the
   game's own "what is under this point" finds at its middle, so nothing behind another window counts. The one in
   focus gets the game's mouse on it, unseen, so the game lights it as it does for the mouse, and a frame drawn
   through the engine's overlay panel, which is over everything. gamepad.c makes A the click.
   Dialogue: the answers are no panels; the client paints each with one function, which dims all but the lit one
   here, and A sends the answer's number key. CHudDialog's fields are as the Mac port describes them
   (Alyx-ML, Bloodlines-MacOS-Metal, runtime/bl_dialog.c). */
#include <stdlib.h>
#include <string.h>
#include "runtime.h"
#include "funcs.h"
#include "bases.h"
#include "panels.h"
#include "menus.h"
#include "edition.h"
#include "win.h"

typedef struct { uint32_t vp; int row, x0, y0, x1, y1; } Item;     /* row: a list's, -1 none */


static Item item[256];
static int nitem, focus = -1, pad_used, cursor_shown;
static Item last;                               /* the focus as it was, to find it again */
static uint32_t last_in, box;                   /* the panel it was in; the drop-down whose list is open */
static int scrolling;                           /* frames left for a list to scroll to last.row */
static double painted_ms, answers_ms = -1000;
static uint32_t dialog, answers_key;
static int lit, tap, back;
static uint32_t options, controls, note;        /* the options window, its list of controls, a note or hint */
static int slide;                               /* steps the slider in focus is still to take */

/* vguimatsurface.dll's surface, by its table [verified: disassembly of vgui2.dll 0x10005B80 (a mouse move) and
   of CFocusOverlayPanel's and CHudDialog's Paint] */
enum { S_ROOT = 0x18, S_COLOUR = 0x2c, S_FILL = 0x30, S_CURSOR = 0xdc, S_NPOPUP = 0x124, S_POPUP = 0x128 };
#define SURFACE R32(AT_ENGINE(0x213874b8))

static uint32_t method(CPU *c, uint32_t obj, uint32_t slot, int n, const uint32_t *a)
{
    c->ecx = obj;
    return guest_callv(c, R32(R32(obj) + slot), n, a);
}
#define CALL(c, obj, slot, ...) \
    method(c, obj, slot, sizeof((uint32_t[]){__VA_ARGS__}) / 4, (const uint32_t[]){__VA_ARGS__})

/* the panel a click at x, y would go to: the popups from the top one down, then the rest */
static uint32_t under(CPU *c, uint32_t surf, int x, int y)
{
    for (int i = (int)CALL(c, surf, S_NPOPUP, 0) - 1; i >= -1; i--) {
        uint32_t vp = i >= 0 ? CALL(c, surf, S_POPUP, 0, (uint32_t)i) : method(c, surf, S_ROOT, 0, NULL);
        uint32_t obj = vp ? VP_CLIENT(vp) : 0;
        uint32_t hit = obj ? CALL(c, obj, 0x1c, (uint32_t)x, (uint32_t)y, 0) : 0;
        if (hit) return hit;
    }
    return 0;
}

/* a dot is square, give or take its scaling: 30 by 29 at 2560x1440 */
static int squarish(uint32_t vp) { return abs(VP_WIDE(vp) - VP_TALL(vp)) <= 2 + VP_TALL(vp) / 16; }

/* controls the highlight stops at; the ones left out have a button of their own (B closes a window, LB and RB
   turn the wheel) or are part of one that is in */
static int pickable(uint32_t vp)
{
    static const char *const no[] = {"FrameButton@vgui2", "FrameSystemButton@vgui2", "ScrollBarButton",
                                   "ComboBoxButton@vgui2", "ColumnButton"};
    static const char *const yes[] = {"Button@vgui2", "Slider@vgui2", "TextEntry@vgui2",
                                    "VBarterIconButton", "VMapIconButton", "TreeNode@vgui2"};
    const char *cls = panel_class(vp);
    for (size_t i = 0; i < sizeof no / sizeof *no; i++) if (!strncmp(cls, no[i], strlen(no[i]))) return 0;
    /* client.dll's text fields are mostly text to read (questions, notes, an item's); the quest log's scroll, and
       the character sheet's own is the name */
    if (panel_is(vp, "TextEntry@vgui2") && module_at(R32(VP_CLIENT(vp))) == module_at(AT_CLIENT(0x10001000))) {
        if (!strcmp(cls, "VQTextEntry")) return 1;
        return !strcmp(cls, "TextEntry@vgui2") && VP_PARENT(vp) && !strcmp(panel_class(VP_PARENT(vp)), "CharEditPanel");
    }
    /* a trait's dots: its name beside them is the one stop */
    if (!strcmp(cls, "VHButton") && squarish(vp)) return 0;
    for (size_t i = 0; i < sizeof yes / sizeof *yes; i++) if (panel_is(vp, yes[i])) return 1;
    return 0;
}

/* gameui.dll's ListPanel (loads, saves, the controls): +0xB0 its rows, +0x104 a row's height, +0x118 the first
   one's y, methods +0x23C the first row shown, +0x238 how many fit [verified: disassembly of its GetCellAtPos and
   GetCellBounds, 0x1002E470 and 0x1002E360] */
static void rows(CPU *c, uint32_t vp)
{
    uint32_t o = VP_CLIENT(vp);
    int first = (int)method(c, o, 0x23c, 0, NULL);
    method(c, o, 0x238, 0, NULL);               /* (a float, left on the x87 stack [verified: a trace of ftop]) */
    int fit = (int)ST(0);
    FPOP();
    int n = (int)R32(o + 0xb0), h = (int)R32(o + 0x104), y = VP_Y(vp) + (int)R32(o + 0x118);
    for (int i = first; i < n && i < first + fit && h > 3 && nitem < (int)(sizeof item / sizeof *item); i++, y += h)
        if (y + h <= VP_CLIP(vp, 3)) item[nitem++] = (Item){vp, i, VP_CLIP(vp, 0), y, VP_CLIP(vp, 2), y + h};
}

static void collect(CPU *c, uint32_t surf, uint32_t vp, int depth);

/* what is inside a control is part of it, but for a drop-down's open list (its arrow button's child) */
static void lists_in(CPU *c, uint32_t surf, uint32_t vp, int depth)
{
    for (uint32_t i = 0; i < VP_NCHILD(vp) && i < 512 && depth <= 24; i++) {
        uint32_t k = VP_CHILD(vp, i);
        if (!VP_VISIBLE(k)) continue;
        if (VP_POPUP(k)) collect(c, surf, k, depth + 1);
        else lists_in(c, surf, k, depth + 1);
    }
}

static void collect(CPU *c, uint32_t surf, uint32_t vp, int depth)
{
    if (!VP_VISIBLE(vp) || depth > 24) return;
    if (VP_POPUP(vp) && !strcmp(panel_class(vp), "COptionsDialog")) options = vp;
    int x0 = VP_CLIP(vp, 0), y0 = VP_CLIP(vp, 1), x1 = VP_CLIP(vp, 2), y1 = VP_CLIP(vp, 3);
    int list = panel_is(vp, "ListPanel@vgui2");
    if (x1 - x0 > 3 && y1 - y0 > 3 && nitem < (int)(sizeof item / sizeof *item) && (list || pickable(vp))) {
        uint32_t hit = under(c, surf, (x0 + x1) / 2, (y0 + y1) / 2);
        while (hit && hit != vp) hit = VP_PARENT(hit);
        if (hit) {
            if (list) {
                rows(c, vp);
                if (!strcmp(panel_class(vp), "VControlsListPanel")) controls = vp;
            }
            else item[nitem++] = (Item){vp, -1, x0, y0, x1, y1};
            lists_in(c, surf, vp, depth + 1);
            return;
        }
    }
    for (uint32_t i = 0; i < VP_NCHILD(vp) && i < 512; i++) collect(c, surf, VP_CHILD(vp, i), depth + 1);
}

/* a window of gameui.dll (options, "are you sure?") takes the highlight alone, the top one first: the main menu
   beside it is still under the mouse */
static void top_window(CPU *c, uint32_t surf)
{
    for (int i = (int)CALL(c, surf, S_NPOPUP, 0) - 1; i >= 0; i--) {
        uint32_t w = CALL(c, surf, S_POPUP, 0, (uint32_t)i);
        if (!w || !panel_shown(w) || !panel_is(w, "Frame@vgui2") ||
            module_at(R32(VP_CLIENT(w))) != module_at(AT_GAMEUI(0x10001000))) continue;
        int n = 0;
        for (int k = 0; k < nitem; k++) {
            uint32_t p = item[k].vp;
            while (p && p != w) p = VP_PARENT(p);
            if (p) item[n++] = item[k];
        }
        if (n) { nitem = n; return; }
    }
}

/* an open drop-down list takes the highlight alone; its box, to close it again */
static uint32_t open_list(void)
{
    int n = 0;
    uint32_t box = 0;
    for (int i = 0; i < nitem; i++) if (panel_is(item[i].vp, "MenuItem@vgui2")) {
        for (box = VP_PARENT(item[i].vp); box && !panel_is(box, "Menu@vgui2"); ) box = VP_PARENT(box);
        item[n++] = item[i];
    }
    if (n) nitem = n;
    return box ? VP_PARENT(box) : 0;
}

/* the gap between two stretches of a line, 0 when they overlap */
static int gap(int a0, int a1, int b0, int b1) { return b0 > a1 ? b0 - a1 : a0 > b1 ? a0 - b1 : 0; }

static void set_focus(int i)
{
    focus = i;
    if (i < 0) return;
    last = item[i];
    last_in = VP_PARENT(last.vp);
    if (port_getenv("PAD"))
        LOG(LOG_ALWAYS, "controller: frame %lu on %s in %s, %d,%d-%d,%d (%d of %d)", panels_now, panel_class(last.vp),
            last_in ? panel_class(last_in) : "-", last.x0, last.y0, last.x1, last.y1, i, nitem);
    host_mouse_at((last.x0 + last.x1) / 2, (last.y0 + last.y1) / 2);
}

/* the same control again after the list was made anew; gone: the nearest to where it was; a new screen: the first
   from the top */
static void refocus(void)
{
    int best = -1;
    long near = 0;
    focus = -1;
    for (int i = 0; i < nitem; i++) if (item[i].vp == last.vp && item[i].row == last.row) {
        scrolling = 0;
        if (memcmp(&item[i], &last, sizeof last)) set_focus(i);
        else focus = i;
        return;
    }
    /* never while A is down: its release would press what the highlight went to ("are you sure?"'s Okay) */
    if (pad_clicking()) return;
    if (scrolling > 0) { scrolling--; return; }
    int same = box != 0;                        /* (an open list starts by its box) */
    for (int i = 0; i < nitem && !same; i++) same = VP_PARENT(item[i].vp) == last_in || item[i].vp == last_in;
    for (int i = 0; i < nitem; i++) {
        long d = last.vp && same ? labs(item[i].x0 - last.x0) + 2l * labs(item[i].y0 - last.y0) : item[i].y0 * 4l + item[i].x0 +
                 (panel_is(item[i].vp, "TextEntry@vgui2") && !panel_is(item[i].vp, "ComboBox@vgui2") ? 1 << 20 : 0);  /* (not first on a text field) */
        if (best < 0 || d < near) best = i, near = d;
    }
    set_focus(best);
    if (best < 0) last.vp = 0;
}

void menus_step(int dx, int dy)
{
    if (menus_mode() == MODE_ANSWERS) {
        int n = (int)R32(dialog + 0x1228);
        if (dy && n > 0) lit = (lit + dy + n) % n;
        return;
    }
    if (focus < 0 || focus >= nitem) return;
    Item f = item[focus];
    if (dx && panel_is(f.vp, "Slider@vgui2")) { slide += dx; return; }
    if (dy && f.row >= 0) {                     /* to a row that is not in sight: the wheel brings it */
        int to = f.row + dy, seen = 0;
        for (int i = 0; i < nitem; i++) seen |= item[i].vp == f.vp && item[i].row == to;
        if (!seen && to >= 0 && to < (int)R32(VP_CLIENT(f.vp) + 0xb0)) {
            last.row = to;
            scrolling = 20;
            post_message(0x020a, (uint32_t)(-dy * 120) << 16, 0);
            return;
        }
    }
    int best = -1;
    long near = 0;
    for (int pass = 0; pass < 2 && best < 0; pass++)    /* the second: round to the other end */
        for (int i = 0; i < nitem; i++) {
            if (i == focus) continue;
            Item t = item[i];
            int ahead = dx ? dx * ((t.x0 + t.x1) - (f.x0 + f.x1)) / 2 : dy * ((t.y0 + t.y1) - (f.y0 + f.y1)) / 2;
            int aside = dx ? gap(f.y0, f.y1, t.y0, t.y1) : gap(f.x0, f.x1, t.x0, t.x1);
            int off = dx ? abs((t.y0 + t.y1) - (f.y0 + f.y1)) / 2 : abs((t.x0 + t.x1) - (f.x0 + f.x1)) / 2;
            if (pass ? (dx || ahead >= 0) : ahead <= 2) continue;
            /* (sideways, one on the same line first: from the sheet's Cancel, Left went to Auto-Spend above and never to
               Accept, run 20261224-131919-503) */
            long d = ahead + 4l * aside + off / 4 + (dx && aside ? 8l * (f.y1 - f.y0) : 0);
            if (best < 0 || d < near) best = i, near = d;
        }
    if (best >= 0) set_focus(best);
}

/* LB, RB: the tab before or after the open one (the tallest [verified: 28 against 26 lines, panel lists of run
   20261221-222706-843]), clicked; 0: this screen has none */
int menus_tab(int d)
{
    int open = -1, best = -1;
    for (int i = 0; i < nitem; i++)
        if (panel_is(item[i].vp, "PageTab@vgui2") && (open < 0 || VP_TALL(item[i].vp) > VP_TALL(item[open].vp))) open = i;
    if (open < 0) return 0;
    for (int i = 0; i < nitem; i++) {
        int off = d * (item[i].x0 - item[open].x0);
        if (off > 0 && panel_is(item[i].vp, "PageTab@vgui2") && (best < 0 || off < d * (item[best].x0 - item[open].x0))) best = i;
    }
    if (best >= 0) set_focus(best), tap = 4;
    return 1;
}

/* the Controls page's list while it waits for a key: +0x128 [verified: its own test, gameui.dll 0x100110C0's
   method +0x248] */
int menus_naming_key(void) { return controls && R8(VP_CLIENT(controls) + 0x128); }

int menus_back(void)
{
    if (box) {                                  /* an open list: a click on its box closes it */
        host_mouse_at((VP_CLIP(box, 0) + VP_CLIP(box, 2)) / 2, (VP_CLIP(box, 1) + VP_CLIP(box, 3)) / 2);
        tap = 4;
        return 1;
    }
    if (!options && !menus_naming_key() && edition_back()) return 1;
    if (!options || menus_naming_key()) return 0;
    back = 1;
    return 1;
}

/* A trait's dots on the character sheet: the square VHButtons on its line right of its name, up to the next name.
   A dot does not say whether it is filled; the trait's value does. client.dll keeps three groups (attributes,
   abilities, disciplines) at 0x105FB6E8: +0x0C the values, +0x18 those of the rows on the sheet (0 for the rest),
   +0x30 how many, +0x34 the rows, +0x38 the first row's place, +0x3C the rows (9 dwords; the second is the
   name's button), +0x40 some have no row [verified: disassembly of 0x1017F910 and a dump, run 20261221-233001-386:
   buying Strength made its value 2] */
static struct { int n, x[2], y[2]; } dots;      /* [0] the last filled, [1] the next empty; x < 0 none */
static int dot_back;                            /* frames until the mouse goes back to the name */

static int trait_value(uint32_t name)           /* -1: not found */
{
    for (int k = 0; k < 3; k++) {
        uint32_t g = R32(AT_CLIENT(0x105fb6e8) + 4 * k);
        if (!g || !R32(g + 0x3c)) continue;
        int n = (int)R32(g + 0x30), nrow = (int)R32(g + 0x34), row = 0;
        while (row < nrow && row < 64 && R32(R32(g + 0x3c) + 36 * row + 4) != name) row++;
        if (row >= nrow || row >= 64) continue;
        if (!R8(g + 0x40)) return (int)R32(R32(g + 0xc) + 4 * (R32(g + 0x38) + row));
        for (int i = 0; i < n; i++) {
            int v = (int)R32(R32(g + 0x18) + 4 * (R32(g + 0x38) + i));
            if (v > 0 && !row--) return v;
        }
        return -1;
    }
    return -1;
}

/* The character's name: the sheet's Accept wants one ("You have not named your character yet": 0x10174370, the field
   at 0x105FB120 still says Unnamed), and a controller cannot type. A on the field puts in the next of these, and
   going to Accept (the page's +0x2D4) the first of them if there is none. The field's text: +0x1B0 (buffer) and
   +0x1E4 [verified: their calls in 0x10174370 and the sheet's maker 0x10172900's SetText(name)] */
static int name_next;
#define NAME_FIELD R32(AT_CLIENT(0x105FB120))
int menus_name(void) { return focus >= 0 && NAME_FIELD && VP_CLIENT(item[focus].vp) == NAME_FIELD; }
void menus_name_next(void) { name_next = 1; }

static void names(CPU *c)
{
    static const char *const name[] = {"Fledgling", "Ash", "Raven", "Morgan", "Sable", "Quinn", "Vesper", "Rook", "Jade", "Lennox", "Blair", "Onyx"};
    static uint32_t buf;
    static unsigned at;
    if (focus < 0 || !NAME_FIELD) return;
    int mine = menus_name(), accept = last_in && !strcmp(panel_class(last_in), "CharEditStatsPanel") &&
                                      R32(VP_CLIENT(last_in) + 0x2d4) == VP_CLIENT(item[focus].vp);
    if (!(mine && name_next) && !accept) { name_next = 0; return; }
    if (!buf) buf = galloc(128);
    W8(buf, 0);
    CALL(c, NAME_FIELD, 0x1b0, 0, buf, 128);
    if (accept && strcasecmp(gstr(buf), "Unnamed")) return;
    for (unsigned i = 0; i < sizeof name / sizeof *name; i++) if (!strcmp(gstr(buf), name[i])) at = i + 1;
    /* (+0x1E4 types it in at the cursor: the old one emptied first. +0x58 its length, +0x70 the cursor, +0x9C the
       selection, +0xD0 the scroll [verified: 0x101B0390, 0x101B0160; without it "UnnamedFledgling"]) */
    W32(NAME_FIELD + 0x58, 0), W32(NAME_FIELD + 0x70, 0), W32(NAME_FIELD + 0x9c, 0xffffffffu), W32(NAME_FIELD + 0xd0, 0);
    strcpy(gptr(buf), name[accept ? 0 : at % (sizeof name / sizeof *name)]);
    LOG(LOG_ALWAYS, "controller: the character's name: %s", gstr(buf));
    CALL(c, NAME_FIELD, 0x1e4, buf);
    name_next = 0;
}

static void find_dots(void)
{
    dots.n = 0, dots.x[0] = dots.x[1] = -1;
    if (focus < 0 || strcmp(panel_class(item[focus].vp), "VHButton") || last_in == 0) return;
    int value = trait_value(VP_CLIENT(last.vp));
    if (value < 0) return;
    int mid = (last.y0 + last.y1) / 2, from = last.x1 - 4, size = 0;
    for (;;) {                                  /* the nearest one after the last, while they stay together */
        uint32_t next = 0;
        for (uint32_t i = 0; i < VP_NCHILD(last_in) && i < 512; i++) {
            uint32_t k = VP_CHILD(last_in, i);
            if (!VP_VISIBLE(k) || !squarish(k) || strcmp(panel_class(k), "VHButton") || VP_X(k) < from ||
                VP_Y(k) > mid || VP_Y(k) + VP_TALL(k) < mid || (next && VP_X(k) >= VP_X(next))) continue;
            next = k;
        }
        if (!next || VP_X(next) - from > (size ? size : 2 * VP_WIDE(next))) return;
        size = VP_WIDE(next), from = VP_X(next) + size;
        dots.n++;
        int k = dots.n - value;                 /* 0 the last filled, 1 the next empty */
        if (k == 0 || k == 1) dots.x[k] = VP_X(next) + size / 2, dots.y[k] = VP_Y(next) + size / 2;
    }
}

int menus_trait(void) { return dots.n > 0; }

void menus_dot(int buy)
{
    if (dots.x[buy] < 0) return;
    host_mouse_at(dots.x[buy], dots.y[buy]);
    tap = 4, dot_back = 8;
}

int menus_tap(void)                             /* the click of menus_tab: down for two frames, after the mouse got there */
{
    if (tap > 0) tap--;
    return tap == 1 || tap == 2;
}

int menus_mode(void)
{
    double t = now_ms();
    if (t - answers_ms < 200 && t >= answers_ms) return MODE_ANSWERS;
    if (note && panel_shown(note)) return MODE_NOTE;
    if (host_mouse_recentred()) return MODE_PLAY;
    /* (New Game's first page shows no cursor yet, but its choices are there) */
    return (cursor_shown || nitem) && t - painted_ms < 500 ? MODE_MENU : MODE_NONE;
}

int menus_answer(void) { return lit; }
static void fill(CPU *c, uint32_t surf, int x0, int y0, int x1, int y1)
{
    CALL(c, surf, S_FILL, (uint32_t)x0, (uint32_t)y0, (uint32_t)x1, (uint32_t)y1);
}

/* CSignUI: a note to read or the tutorial's "left-click to continue" (one panel, made once, shown at need) */
static uint32_t find_panel(uint32_t vp, const char *cls, int depth)
{
    if (!strcmp(panel_class(vp), cls)) return vp;
    uint32_t r = 0;
    for (uint32_t i = 0; depth < 6 && !r && i < VP_NCHILD(vp) && i < 512; i++) r = find_panel(VP_CHILD(vp, i), cls, depth + 1);
    return r;
}

/* The character sheet's "Skip Intro" tick (the page's +0x2E8; there once a save exists) is placed at 800,527, 208 by 27,
   in the screen's own pixels, where everything beside it is scaled from 1024 by 768 [verified: 0x1017F340 against
   0x1017C7C0]: over the abilities and cut short on any larger screen. Placed as the others are. */
static void skip_intro_place(CPU *c, uint32_t root)
{
    static uint32_t placed;
    uint32_t page = find_panel(root, "CharEditStatsPanel", 0), tick = page ? R32(VP_CLIENT(page) + 0x2e8) : 0;
    if (!tick || tick == placed) return;
    placed = tick;
    uint32_t w = (uint32_t)VP_WIDE(root), h = (uint32_t)VP_TALL(root);
    c->ecx = tick;
    guest_call(c, AT_CLIENT(0x101A9950), 4, 800 * w / 1024, 527 * h / 768, 208 * w / 1024, 27 * h / 768);
}

void python_frame(CPU *c, unsigned long frame);  /* up_python.c */

/* The main menu's lines start at a fixed place and are a fixed way apart (0x100660E0), room for six: with ours the last
   ones (Quit) fell off the screen. More than fit are set closer together. */
static void menu_fit(CPU *c, uint32_t root)
{
    uint32_t menu = find_panel(root, "CVMainMenu", 0), v[24];
    int n = 0;
    if (!menu || !VP_VISIBLE(menu)) return;
    for (uint32_t i = 0; i < VP_NCHILD(menu) && n < 24; i++)
        if (!strcmp(panel_class(VP_CHILD(menu, i)), "CVMenuButton")) v[n++] = VP_CHILD(menu, i);
    if (n < 2) return;
    for (int i = 1; i < n; i++)                 /* from the top */
        for (int k = i; k > 0 && VP_Y(v[k]) < VP_Y(v[k - 1]); k--) { uint32_t t = v[k]; v[k] = v[k - 1], v[k - 1] = t; }
    int top = VP_Y(v[0]) - VP_Y(menu), end = VP_TALL(root) * 95 / 100, tall = VP_TALL(v[n - 1]);
    if (VP_Y(v[n - 1]) + tall <= end || top + n * 8 >= end) return;
    int step = (end - top) / n;
    for (int i = 0; i < n; i++) {
        c->ecx = VP_CLIENT(v[i]);
        guest_call(c, AT_CLIENT(0x101A98F0), 2, (uint32_t)VP_WIDE(v[i]), (uint32_t)step);       /* SetSize */
        c->ecx = VP_CLIENT(v[i]);
        guest_call(c, AT_CLIENT(0x101A9890), 2, (uint32_t)(VP_X(v[i]) - VP_X(menu)), (uint32_t)(top + step * i));   /* SetPos */
    }
}

/* CFocusOverlayPanel::Paint (engine.dll; a debugging aid, over the whole screen and everything on it) */
/* CViewRender::DrawCinematicBars asks its mesh for one quad and then writes four (two for each bar), so the last
   three lie in vertices the next mesh may write over, or that a lock's range leaves out: the lower bar came and went
   [verified: disassembly of client.dll 0x101A067C-0x101A06C3; frames 2100-2130 of a run on the real clock]. The
   original's own bug. The call CMeshBuilder::Begin(mesh, 7 quads, 1): 4. */
uint32_t site_cinematic_bars(CPU *c)
{
    if (R32(c->esp) == 7 && R32(c->esp + 4) == 1) W32(c->esp + 4, 4);
    return 0;
}

/* VTMB_BARS=1: what the cutscene's black bars are drawn from (CViewRender::DrawCinematicBars, 0x101A03A0), logged when
   it changes: the wanted strength (CInput +0x100), the drawn one (CViewRender +0x450), the player's start and length */
static void bars_log(void)
{
    static int on = -1;
    static uint32_t was[4];
    if (on < 0) on = port_getenv("BARS") != NULL;
    uint32_t in = on ? R32(AT_CLIENT(0x1027BA58)) : 0, pl = on ? R32(AT_CLIENT(0x104A0D50)) : 0, now[4];
    if (!in || !pl) return;
    now[0] = R32(in + 0x100), now[1] = R32(AT_CLIENT(0x105FBF38) + 0x450), now[2] = R32(pl + 0x114), now[3] = R32(pl + 0x118);
    if (!memcmp(now, was, sizeof now)) return;
    memcpy(was, now, sizeof now);
    float f[4];
    memcpy(f, now, sizeof f);
    LOG(LOG_ALWAYS, "bars: want %g drawn %g from %g for %g", f[0], f[1], f[2], f[3]);
}

static int overlay_paint(CPU *c)
{
    uint32_t surf = SURFACE, root = panels_root();
    if (!surf || !root) return 0;
    painted_ms = now_ms();
    uint32_t ecx = c->ecx;
    python_frame(c, panels_now);
    edition_frame(c);
    bars_log();
    commands_frame(c, panels_now);
    cursor_shown = method(c, surf, S_CURSOR, 0, NULL) & 0xff;
    if (pad_prompts() != pad_used) {        /* a controller, or else the mouse or keyboard, was used last */
        pad_used = pad_prompts();
        host_cursor_visible(!pad_used);
    }
    if (slide && focus >= 0 && panel_is(item[focus].vp, "Slider@vgui2")) {
        /* a twentieth of its range (its least and most at +0x78, +0x7C, SetValue +0x1AC, which tells the screen it
           is on, GetValue +0x1B0 [verified: disassembly of client.dll's and gameui.dll's Slider]) */
        uint32_t o = VP_CLIENT(item[focus].vp);
        int lo = (int)R32(o + 0x78), hi = (int)R32(o + 0x7c), by = (hi - lo) / 20 > 0 ? (hi - lo) / 20 : 1;
        CALL(c, o, 0x1ac, (uint32_t)((int)method(c, o, 0x1b0, 0, NULL) + slide * by));
    }
    slide = 0;
    if (back && options)                        /* its Cancel button's command (OnCommand +0x138) */
        CALL(c, VP_CLIENT(options), 0x138, AT_GAMEUI(0x10063ac0));      /* "Close" */
    back = 0;
    options = controls = 0;
    static uint32_t note_root;
    static unsigned long look;
    if (note_root != root) note_root = root, note = 0;
    if (look++ % 30 == 0) {
        if (!note) note = find_panel(root, "CSignUI", 0);
        if (cursor_shown) skip_intro_place(c, root);
    }
    if (cursor_shown) menu_fit(c, root);
    nitem = 0;
    box = 0;
    if (pad_used && !host_mouse_recentred() && menus_mode() != MODE_ANSWERS && menus_mode() != MODE_NOTE) {
        collect(c, surf, root, 0);
        top_window(c, surf);
        box = open_list();
        refocus();
        if (focus >= 0) {
            Item f = item[focus];
            int w = VP_TALL(root) / 360 > 0 ? VP_TALL(root) / 360 : 1;     /* 2 at 720 lines, 6 at 2160 */
            CALL(c, surf, S_COLOUR, 200, 30, 30, 230);
            fill(c, surf, f.x0, f.y0, f.x1, f.y0 + w);
            fill(c, surf, f.x0, f.y1 - w, f.x1, f.y1);
            fill(c, surf, f.x0, f.y0 + w, f.x0 + w, f.y1 - w);
            fill(c, surf, f.x1 - w, f.y0 + w, f.x1, f.y1 - w);
        }
        if (dot_back && !--dot_back && focus >= 0) set_focus(focus);
        find_dots();
    } else {
        focus = -1;
        last.vp = 0;
        dots.n = dot_back = 0;
    }
    if (pad_used) {
        names(c);
        int tabs = 0;
        for (int i = 0; i < nitem; i++) tabs += panel_is(item[i].vp, "PageTab@vgui2");
        const char *cls = focus >= 0 && last_in ? panel_class(last_in) : "";
        prompts_paint(c, surf, VP_WIDE(root), VP_TALL(root), focus >= 0 ? VP_CLIENT(item[focus].vp) : 0, tabs > 1, !strcmp(cls, "CVMainMenu") && !edition_page(),
                      focus >= 0 && panel_is(item[focus].vp, "Slider@vgui2"));
    }
    c->ecx = ecx;
    return 0;
}

/* client.dll 0x10053C70, paints one answer (thiscall: ?, its number, its text, two kinds, where to: 6 arguments) */
static int dialog_answer(CPU *c)
{
    uint32_t d = c->ecx, n = ARG(1);
    if (R8(d + 0x1b3)) return 0;                /* only the picked one is up */
    dialog = d;
    answers_ms = now_ms();
    uint32_t key = R32(d + 0x1228);
    for (uint32_t i = 0; i < R32(d + 0x1228) && i < 4; i++)
        for (const char *s = gptr(d + 0x122c + 0x800 * i); *s; s++) key = key * 31 + (uint8_t)*s;
    if (key != answers_key) answers_key = key, lit = 0;
    if (!pad_used || (int)n == lit) return 0;
    uint32_t fade = R32(d + 0x1a8);
    float f;
    memcpy(&f, &fade, 4);
    f *= 0.4f;
    uint32_t dim;
    memcpy(&dim, &f, 4);
    W32(d + 0x1a8, dim);
    F_DIALOG_ANSWER_orig(c);
    W32(d + 0x1a8, fade);
    return 1;
}

void menus_install(void)
{
    hook_overlay_paint = overlay_paint;
    hook_dialog_answer = dialog_answer;
}
