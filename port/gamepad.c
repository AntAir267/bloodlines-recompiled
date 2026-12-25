/* Controllers, step 1 (playing): AntiStatic's merged player-1 controller (pad.c: any controller,
   plugged in at any time, GAME-GOALS) as the keys and mouse the game already takes, so its own
   bindings, prompts and the keyboard keep working beside it. The layout is the one Alyx-ML's
   Bloodlines-MacOS-Metal settled on (runtime/bl_gamecontroller.m), on the keys of the game's default
   bindings (Unofficial_Patch/cfg/default.cfg).
   Playing: left stick move, right stick look, RT attack, LT discipline, A jump, B crouch, X use,
   Y feed, LB / RB previous / next item, L3 walk or run, R3 camera, D-pad up reload, down secondary
   attack, left quest log, right character sheet, Start the menu, Back the inventory,
   held the hotkeys.
   Menus (menus.c): D-pad or left stick move the highlight, A picks, B or Start back, X the right mouse button,
   LB / RB the tab before or after (no tabs: the wheel), right stick scrolls. Dialogue: up and down the answers,
   A picks, LB / RB back through what was said. No stick-driven cursor. */
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include "runtime.h"
#include "input.h"
#include "options.h"
#include "pad.h"
#include "win.h"
#include "menus.h"

enum { LMB = 0x100, RMB = 0x101 };          /* beside the DIK codes */

static const struct { int button, out; } play[] = {
    {PAD_A, DIK_SPACE}, {PAD_B, DIK_LCONTROL}, {PAD_X, DIK_E}, {PAD_Y, DIK_F}, {PAD_LSTICK, DIK_LSHIFT},
    {PAD_RSTICK, DIK_Z}, {PAD_DUP, DIK_R}, {PAD_DDOWN, DIK_TAB}, {PAD_DLEFT, DIK_L}, {PAD_DRIGHT, DIK_C},
    {PAD_START, DIK_ESCAPE},
};

static uint8_t held[0x102];

/* A held as the mouse's button, or let go less than three frames ago (the game has yet to see it) */
static unsigned long let_go;
int pad_clicking(void) { return held[LMB] || (let_go && panels_now - let_go < 3); }

static void set_out(int out, int down)
{
    if (held[out] == down) return;
    held[out] = (uint8_t)down;
    if (out == LMB && !down) let_go = panels_now;
    if (out >= LMB) {
        input_mouse_button(out - LMB, down);
        static const uint32_t msgs[2][2] = {{0x0202, 0x0201}, {0x0205, 0x0204}};
        post_message(msgs[out - LMB][down != 0], 0, host_mouse_moved(1, 0, 0));   /* where it is */
    } else {
        win_key(out, down);
    }
}

/* a stick past its rest, squared for fine aim (pad.c has taken the dead zone) */
static double curve(int v)
{
    double a = v / 32767.0;
    return fabs(a) < 0.02 ? 0 : a * fabs(a);
}

/* option pad_look (1.0): how fast the right stick looks */
static double look_scale(void)
{
    double v = atof(option_str("pad_look", "1.0"));
    return v > 0 ? v : 1.0;
}

/* Back: the inventory when let go, the hotkeys when held 0.4 s; the key is down for 60 ms */
static void back_button(int down, double t, uint8_t *want)
{
    static double since, until;
    static int key;
    if (down && !since) since = t;
    if (since && (!down || t - since >= 400) && since > 0) {
        key = t - since >= 400 ? DIK_K : DIK_I;
        until = t + 60;
        since = down ? -1 : 0;              /* (held on: once) */
    }
    if (!down) since = 0;
    if (t < until) want[key] = 1;
}

/* the D-pad or left stick as steps: one at once, then, held, more after a while */
static void steps(const PadState *st, double t)
{
    static int dx0, dy0;
    static double next;
    const int S = 18000;
    int lx = st->axis[PAD_LX], ly = st->axis[PAD_LY];
    int dx = st->button[PAD_DRIGHT] - st->button[PAD_DLEFT], dy = st->button[PAD_DDOWN] - st->button[PAD_DUP];
    if (!dx && !dy) {
        if (abs(ly) >= abs(lx)) dy = (ly > S) - (ly < -S);
        else dx = (lx > S) - (lx < -S);
    }
    if (dy) dx = 0;
    if (dx == dx0 && dy == dy0 && t < next) return;
    if (dx || dy) menus_step(dx, dy);
    next = t + (dx == dx0 && dy == dy0 ? 110 : 400);
    dx0 = dx, dy0 = dy;
}

void panels_frame(unsigned long frame);

void port_pad_frame(unsigned long frame)
{
    panels_frame(frame);
    static PadState was;
    static uint8_t stale[PAD_BUTTONS];      /* held since the last screen: nothing here until let go */
    static double last, fx, fy, scroll_at;
    static int mode0, closed;
    PadState st;
    double t = now_ms(), dt = (t - last) / 1000;
    last = t;
    if (dt < 0 || dt > 0.1) dt = 0.1;       /* after a load, no jump */
    uint8_t want[sizeof held] = {0};
    if (pad_player_state(0, &st)) {
        const int S = 16384;
        int mode = menus_mode();
        for (int i = 0; i < PAD_BUTTONS; i++) {
            if (mode != mode0) stale[i] = st.button[i];
            if (!st.button[i]) stale[i] = 0;
            if (stale[i]) st.button[i] = 0;
        }
        if (mode != mode0) LOG(port_getenv("PAD") ? LOG_ALWAYS : LOG_INPUT, "controller: %s, frame %lu", (const char *const[]){"playing", "answers", "a menu", "a note", "no menu"}[mode], frame);
        mode0 = mode;
        int lx = st.axis[PAD_LX], ly = st.axis[PAD_LY];
        int wheel = (st.button[PAD_LB] && !was.button[PAD_LB]) - (st.button[PAD_RB] && !was.button[PAD_RB]);
        switch (mode) {
        case MODE_PLAY:                     /* the game holds the mouse */
            for (size_t i = 0; i < sizeof play / sizeof *play; i++)
                want[play[i].out] |= st.button[play[i].button];
            back_button(st.button[PAD_BACK], t, want);
            want[DIK_W] = ly < -S, want[DIK_S] = ly > S, want[DIK_A] = lx < -S, want[DIK_D] = lx > S;
            want[LMB] = st.axis[PAD_RT] > S, want[RMB] = st.axis[PAD_LT] > S;
            /* pixels a second at full deflection, before the game's own mouse sensitivity */
            double speed = 1400 * look_scale();
            fx += curve(st.axis[PAD_RX]) * speed * dt;
            fy += curve(st.axis[PAD_RY]) * speed * dt;
            int dx = (int)fx, dy = (int)fy;
            fx -= dx, fy -= dy;
            if (dx || dy) post_message(0x0200, 0, host_mouse_moved(1, dx, dy));
            break;
        case MODE_ANSWERS:
            steps(&st, t);
            if (st.button[PAD_A]) want[DIK_1 + menus_answer()] = 1;
            want[DIK_ESCAPE] = st.button[PAD_START];
            break;
        case MODE_MENU:
            steps(&st, t);
            if (wheel && menus_tab(-wheel)) wheel = 0;
            if (!wheel && abs(st.axis[PAD_RY]) > S && t >= scroll_at) {
                wheel = st.axis[PAD_RY] < 0 ? 1 : -1;
                scroll_at = t + 90;
            }
            if (!menus_naming_key()) {
                int dot = menus_trait();        /* on a trait, A and X buy and take back a dot */
                if (dot && st.button[PAD_A] && !was.button[PAD_A]) menus_dot(1);
                if (dot && st.button[PAD_X] && !was.button[PAD_X]) menus_dot(0);
                int name = menus_name();
                if (name && st.button[PAD_A] && !was.button[PAD_A]) menus_name_next();
                want[LMB] = (st.button[PAD_A] && !dot && !name) | menus_tap(), want[RMB] = st.button[PAD_X] && !dot;
            }
            if (st.button[PAD_B] || st.button[PAD_START]) {
                if (!was.button[PAD_B] && !was.button[PAD_START]) closed = menus_back();
                want[DIK_ESCAPE] = !closed;
            }
            break;
        case MODE_NOTE:                     /* "left-click to continue" */
            want[LMB] = st.button[PAD_A] || st.button[PAD_B] || st.axis[PAD_RT] > S;
            want[DIK_ESCAPE] = st.button[PAD_START];
            break;
        default:                            /* films, loading */
            want[DIK_RETURN] = st.button[PAD_A];
            want[DIK_ESCAPE] = st.button[PAD_B] || st.button[PAD_START];
        }
        if (wheel) post_message(0x020a, (uint32_t)(wheel * 120) << 16, 0);
        was = st;
    } else {
        memset(&was, 0, sizeof was);
    }
    int by_pad = pad_prompts();             /* (what is sent below counts as the keyboard and mouse) */
    /* releases first, so going between play and menus never leaves a key down */
    for (int o = 0; o < (int)sizeof held; o++) if (!want[o]) set_out(o, 0);
    for (int o = 0; o < (int)sizeof held; o++) if (want[o]) set_out(o, 1);
    if (by_pad) input_used(1);
}
