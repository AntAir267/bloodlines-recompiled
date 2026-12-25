/* The controller's buttons by name on the screen, while a controller is what was used last:
   - a line along the bottom of menus and conversations saying what each button does there;
   - the whole layout beside the main and pause menu;
   - the use button beside the game's own "this can be used" icon;
   - the game's written hints (the tutorial's pages, "left-click to continue") with buttons in place of keys.
   The round buttons are drawn from filled rectangles, in the colours of an Xbox pad; the text is the game's own font.
   Painted from menus.c inside the engine's overlay panel, which is over everything. */
#include <ctype.h>
#include <math.h>
#include <string.h>
#include <strings.h>
#include "runtime.h"
#include "bases.h"
#include "menus.h"

#define CL(a) AT_CLIENT(a)

/* vguimatsurface.dll's surface, by its table [verified: the calls client.dll makes through it (its chat line's and
   text field's paint); colour and fill as in menus.c] */
enum { S_COLOUR = 0x2c, S_FILL = 0x30, S_FONT = 0x44, S_TEXT_COLOUR = 0x4c, S_TEXT_POS = 0x50, S_PRINT = 0x54, S_TALL = 0xfc, S_ABC = 0x100 };

static CPU *cpu;
static uint32_t srf, font, words, abc;          /* the font's number; program memory for text and answers */
static int tall;

static uint32_t call(uint32_t obj, uint32_t slot, int n, const uint32_t *a)
{
    cpu->ecx = obj;
    return guest_callv(cpu, R32(R32(obj) + slot), n, a);
}
#define SURF(slot, ...) call(srf, slot, sizeof((uint32_t[]){__VA_ARGS__}) / 4, (const uint32_t[]){__VA_ARGS__})

/* the game's text font for this screen, by way of the use icon's panel (its scheme: 0x101AC830, GetFont +0x10; the
   name with its size: 0x1018C870) */
static int have_font(void)
{
    if (font) return 1;
    uint32_t icon = R32(CL(0x103EEDE0));
    if (!icon) return 0;
    if (!words) {
        words = galloc(1024);
        abc = galloc(16);
        strcpy(gptr(words), "Trebuchet");
    }
    cpu->ecx = icon;
    uint32_t scheme = guest_call(cpu, CL(0x101AC830), 0);
    if (!scheme) return 0;
    strcpy(gptr(words), "Trebuchet");
    uint32_t name = guest_call(cpu, CL(0x1018C870), 1, words);
    font = call(scheme, 0x10, 1, &name);
    tall = font ? (int)SURF(S_TALL, font) : 0;
    LOG(LOG_ALWAYS, "controller labels: font %u, %d high", font, tall);
    if (tall < 6) font = 0;
    return font != 0;
}

static int width(const char *s)
{
    int w = 0;
    for (; *s; s++) {
        SURF(S_ABC, font, (uint8_t)*s, abc, abc + 4, abc + 8);
        w += (int)R32(abc) + (int)R32(abc + 4) + (int)R32(abc + 8);
    }
    return w;
}

static void box(int x0, int y0, int x1, int y1, uint32_t rgb, int alpha)
{
    SURF(S_COLOUR, rgb >> 16 & 255, rgb >> 8 & 255, rgb & 255, (uint32_t)alpha);
    SURF(S_FILL, (uint32_t)x0, (uint32_t)y0, (uint32_t)x1, (uint32_t)y1);
}

static void text(int x, int y, const char *s, uint32_t rgb, int alpha)
{
    int n = 0;
    for (; s[n] && n < 500; n++) W16(words + 2 * n, (uint8_t)s[n]);
    W16(words + 2 * n, 0);
    SURF(S_FONT, font);
    SURF(S_TEXT_COLOUR, rgb >> 16 & 255, rgb >> 8 & 255, rgb & 255, (uint32_t)alpha);
    SURF(S_TEXT_POS, (uint32_t)x, (uint32_t)y);
    SURF(S_PRINT, words, (uint32_t)n);
}

/* a disc or a pill (round ends), d high: rows of one width drawn together */
static void round_box(int x, int y, int w, int d, uint32_t rgb, int alpha)
{
    double r = d / 2.0;
    int from = 0, was = -1;
    for (int i = 0; i <= d; i++) {
        double k = i + 0.5 - r;
        int in = i < d ? (int)lround(r - sqrt(r * r - k * k > 0 ? r * r - k * k : 0)) : -2;
        if (in == was) continue;
        if (was >= 0 && w - 2 * was > 0) box(x + was, y + from, x + w - was, y + i, rgb, alpha);
        from = i, was = in;
    }
}

/* a button: "A" "B" "X" "Y" round in their colours, anything else a grey pill; its width (drawn when alpha > 0) */
static int button(int x, int y, const char *s, int alpha)
{
    static const struct { char c; uint32_t rgb; } face[] = {{'A', 0x3a8a2e}, {'B', 0xb02a24}, {'X', 0x2a5cb0}, {'Y', 0xc09a1c}};
    int d = tall + tall / 4, tw = width(s), w = tw + d * 3 / 4;
    uint32_t rgb = 0x4a4a4a;
    if (!s[1]) for (int i = 0; i < 4; i++) if (face[i].c == *s) rgb = face[i].rgb, w = d;
    if (w < d) w = d;
    if (alpha > 0) {
        int e = d / 14 > 0 ? d / 14 : 1;
        round_box(x, y, w, d, 0xd8d0c0, alpha);
        round_box(x + e, y + e, w - 2 * e, d - 2 * e, rgb, alpha);
        text(x + (w - tw) / 2, y + (d - tall) / 2, s, 0xffffff, alpha);
    }
    return w;
}

typedef struct { const char *key, *does; } Hint;

/* hints in a row along the bottom, in the middle */
static void bar(int w, int h, const Hint *k, int n)
{
    int gap = tall / 3, apart = tall, d = tall + tall / 4, sum = -apart;
    for (int i = 0; i < n; i++) sum += button(0, 0, k[i].key, 0) + gap + width(k[i].does) + apart;
    int x = (w - sum) / 2, y = h - d - d / 8;
    box(x - apart, y - d / 8, x + sum + apart, h, 0x000000, 190);
    for (int i = 0; i < n; i++) {
        x += button(x, y, k[i].key, 255) + gap;
        text(x, y + (d - tall) / 2, k[i].does, 0xe8e0d0, 255);
        x += width(k[i].does) + apart;
    }
}

/* the whole layout, right of the menu (gamepad.c's table) */
static void layout(int w, int h)
{
    static const Hint k[] = {
        {"Left stick", "Move (press: walk)"}, {"Right stick", "Look (press: camera)"}, {"RT", "Attack"}, {"LT", "Use discipline"},
        {"A", "Jump"}, {"B", "Crouch"}, {"X", "Use, talk, open"}, {"Y", "Feed"}, {"LB", "Previous choice"}, {"RB", "Next choice"},
        {"Back", "Inventory (hold: hotkeys)"}, {"Start", "Menu"}, {"D-pad up", "Reload"}, {"D-pad down", "Block, second attack"},
        {"D-pad left", "Quest log"}, {"D-pad right", "Character sheet"},
    };
    enum { N = sizeof k / sizeof *k };
    int d = tall + tall / 4, step = d + d / 4, kw = 0, tw = 0;
    for (int i = 0; i < N; i++) {
        int a = button(0, 0, k[i].key, 0), b = width(k[i].does);
        if (a > kw) kw = a;
        if (b > tw) tw = b;
    }
    int all = kw + tall / 2 + tw, x = w - all - tall * 2, y = (h - N * step) / 2;
    if (x < w * 5 / 8) return;                  /* (no room beside the menu's buttons) */
    box(x - tall, y - tall, x + all + tall, y + N * step + tall * 3 / 4, 0x000000, 170);
    for (int i = 0; i < N; i++, y += step) {
        int a = button(0, 0, k[i].key, 0);
        button(x + kw - a, y, k[i].key, 255);
        text(x + kw + tall / 2, y + (d - tall) / 2, k[i].does, 0xe8e0d0, 255);
    }
}

/* the game's use icon (CHudUseIcon, one, at 0x103EEDE0): +0x194 x, y, wide, tall, its strength now (a float, 0 to 255)
   [verified: disassembly of its paint, 0x1005E8F0] */
static void use_icon(void)
{
    uint32_t o = R32(CL(0x103EEDE0));
    float a;
    memcpy(&a, gptr(o + 0x1a4), 4);
    if (!(a > 24) || !R8(o + 0x1ac)) return;
    int x = (int)R32(o + 0x194), y = (int)R32(o + 0x198), w = (int)R32(o + 0x19c), h = (int)R32(o + 0x1a0), d = tall + tall / 4;
    if (w <= 0 || h <= 0) return;
    button(x + w - d / 2, y + h - d, "X", a > 255 ? 255 : (int)a);
}

void prompts_paint(CPU *c, uint32_t surf, int w, int h, uint32_t control, int tabs, int main_menu, int slider)
{
    (void)control;
    cpu = c, srf = surf;
    if (!have_font()) return;
    Hint k[8];
    int n = 0;
    switch (menus_mode()) {
    case MODE_PLAY:
        use_icon();
        return;
    case MODE_ANSWERS:
        k[n++] = (Hint){"A", "Answer"}, k[n++] = (Hint){"LB", "Earlier"}, k[n++] = (Hint){"RB", "Later"};
        break;
    case MODE_MENU:
        if (main_menu) layout(w, h);
        if (menus_naming_key()) return;
        if (slider) k[n++] = (Hint){"Left / Right", "Change"};
        else if (menus_name()) k[n++] = (Hint){"A", "Another name"};
        else if (menus_trait()) k[n++] = (Hint){"A", "Add a point"}, k[n++] = (Hint){"X", "Take it back"};
        else k[n++] = (Hint){"A", "Select"};
        k[n++] = (Hint){"B", "Back"};
        if (tabs) k[n++] = (Hint){"LB", "Page left"}, k[n++] = (Hint){"RB", "Page right"};
        break;
    default:                                    /* (a note says it itself: site_sign_text) */
        return;
    }
    bar(w, h, k, n);
}

/* the game's hints: what they say about keys, in buttons. Most follow one pattern, "the Use key (default E)" */
static const struct { const char *was, *is; } swaps[] = {
    {"left-click to continue", "press A to continue"},
    {"Use the mouse to look around", "Use the right stick to look around"},
    {"Use W, A, S and D keys (default) to move", "Use the left stick to move"},
    {"Use the walk key (default ALT) to walk and the toggle walk/run and toggle auto-move keys (default INS and DEL) to toggle walk/run and auto moving.",
     "Press the left stick in to walk."},
    {"the Toggle View key (default Z)", "the right stick, pressed in,"},
    {" Use the Camera keys (default numpad) to move the camera in third-person.", ""},
    {"Use the Hotkey Menu key (defaul k) to assign actions to Hotkeys (default 1-0)", "Hold Back to see the hotkeys"},
    {"Scroll the mouse wheel to select", "Press LB or RB to select"},
    {"scroll the mouse wheel to select", "press LB or RB to select"},
    {"scroll your mouse wheel until", "press LB or RB until"},
    {"Select items with any mouse button", "Select items with A"},
    {"the Melee Weapons key (default F1) until", "LB or RB until"},
    {"the Ranged Weapons key (default F2) until", "LB or RB until"},
    {", and then click the left mouse button", ""},
    {", and then left-click", ""},
    {"by pressing the Armor key (default F3) until the armor is highlighted, and then clicking the left mouse button", "in the inventory (Back)"},
    {"the Holster Weapon key (default H)", "LB or RB until none is shown"},
    {"or using the End key (default F8)", ""},
    {"the Use key (default E)", "X"}, {"Use key (default E)", "X button"}, {"the Feed key (default F)", "Y"}, {"Feed (default F)", "Y"},
    {"a Pray key (default F)", "Y to pray"},
    {"the Power key (default right-click)", "LT"}, {"the Attack key (default left-click)", "RT"},
    {"the Crouch key (default CTRL)", "B"}, {"the Jump key (default SPACE)", "A"}, {"the Mode key (default TAB)", "D-pad down"},
    {"the Character Editor key (default C)", "D-pad right"}, {"the Inventory key (default I)", "Back"},
    {"the Quest Log key (default L)", "D-pad left"},
};

uint32_t site_sign_text(CPU *c)
{
    static uint32_t room;
    enum { ROOM = 8192 };
    if (!pad_prompts() || !c->eax || !R8(c->eax)) return 0;
    const char *s = gstr(c->eax);
    char b[ROOM];
    size_t o = 0;
    int n = 0;
    while (*s && o < ROOM - 200) {
        size_t i = 0;
        for (; i < sizeof swaps / sizeof *swaps; i++) if (!strncmp(s, swaps[i].was, strlen(swaps[i].was))) break;
        if (i == sizeof swaps / sizeof *swaps) { b[o++] = *s++; continue; }
        o += (size_t)snprintf(b + o, 200, "%s", swaps[i].is);
        s += strlen(swaps[i].was);
        n++;
    }
    if (!n || *s) return 0;
    b[o] = 0;
    if (!room) room = galloc(ROOM);
    memcpy(gptr(room), b, o + 1);
    c->eax = room;                              /* (copied by what follows) */
    return 0;
}
