/* Three editions of the game in one: as sold, and the Unofficial Patch's Basic and Plus. The engine takes the
   folder whose files come before the original's (-game FOLDER) and keeps its saves and settings there, so each
   edition is a folder (tools/install.py makes them) and has saves and settings of its own. The DLLs are the same
   in all three [verified: SHA-256 of all 24]; what the patch's loader changes is on by edition (up_options.c).
   Which: options.txt's edition = original | basic | plus, else the game folder's edition.txt (what the player chose
   when it was set up). "Edition" in the main menu changes it: the game quits its own way (it writes its settings then)
   and the program starts again in the same process, so whatever started it still sees it running.
   VTMB_EDITION=... for test runs. */
#define _GNU_SOURCE
#include <dirent.h>
#include <fcntl.h>
#include <signal.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <unistd.h>
#include "funcs.h"
#include "bases.h"
#include "options.h"
#include "edition.h"
#include "up_options.h"

#define CL(a) AT_CLIENT(a)

static const struct { const char *key, *folder, *label; } ed[ED_COUNT] = {
    {"original", "Original_Game", "Original Game"},
    {"basic", "Unofficial_Patch_Basic", "Patch: Basic"},
    {"plus", "Unofficial_Patch", "Patch: Plus"},
};
static int now = -1, there[ED_COUNT], nthere, restart;
static char *args_before;                       /* VTMB_ARGS as the program was started */

static int by_key(const char *s)
{
    for (int i = 0; s && i < ED_COUNT; i++)
        if (!strncasecmp(s, ed[i].key, strlen(ed[i].key))) return i;
    return -1;
}

static int chosen_at_setup(void)
{
    char g[300], host[4096], line[64] = "";
    snprintf(g, sizeof g, "%s\\edition.txt", virtual_game_root());
    FILE *f = path_to_host(g, host, sizeof host, 0) ? fopen(host, "r") : NULL;
    if (!f) return -1;
    if (!fgets(line, sizeof line, f)) line[0] = 0;
    fclose(f);
    return by_key(line);
}

int edition(void) { return now; }
int edition_patched(void) { return now != ED_ORIGINAL; }
const char *edition_folder(void) { return ed[now].folder; }

const char *edition_args(void)
{
    static char b[80];
    snprintf(b, sizeof b, "-game %s", edition_folder());
    return b;
}

/* ---- the main menu, client.dll's CVMainMenu [verified: disassembly]: 0x100678A0 (int *n) gives the list of the
   items' numbers for where the game is, 0x10065EB0 (number) an item's text (in the buffer 0x103EF048, 64 bytes),
   0x10067610 (number) takes a press. +0x170 the buttons, +0x17C how many, +0x2E8 the item that is being done (-1
   none). 0 to 11 are the game's own items (10 quits); its table of button names holds up to 23. */
enum { M_QUIT = 10, M_RETURN = 9, M_EDITION = 12, M_PATCH, M_PICTURE, M_LINE = 12, M_LINES = 11 };
#define F_ITEMS_MAIN CL(0x1028837C)             /* the list outside a level: New Game, Load Game, Options, Quit */
/* The port adds "Edition", "Patch Options" and "Enhancements" before Quit, or, in a level, the last two before
   the way back to the main menu. Each opens a page in the menu's place, its lines on the numbers from 12 up. */
enum { P_MAIN, P_EDITION, P_PATCH, P_PICTURE };
static int page;
static uint32_t menu_shown;                     /* CVMainMenu, once pressed */
static uint32_t menu_again;                     /* the menu whose buttons are to be made anew */

int ao_on(void);
void ao_set(int on);

/* the Plus patch's own settings (Bin/loader/vtmb-tweaks.ini) that the port has; they apply at once */
static const struct { const char *name, *label; int inverted; } tweak[] = {
    {"bNoCorpseDespawn", "Bodies Stay", 0},
    {"bNPCsDropAllWeapons", "Enemies Drop All Weapons", 0},
    {"bStackableWeapons", "Carry Spare Weapons", 0},
    {"bNoTracers", "Bullet Tracers", 1},
};
enum { NTWEAK = sizeof tweak / sizeof *tweak };
static int tweak_on(int i) { return up_option("vtmb-tweaks.ini", tweak[i].name, 0) != 0; }

/* The picture's brightness: the game's cl_v_gamma (engine.dll's ConVar at 0x20A6B070, the one it stands for at +4, that one's number at +0x28), 1 to 3;
   the display's gamma is 2.45 - (it - 1) / 2, so its default 1.5 is 2.2, the picture as it is [verified: disassembly
   of 0x20071F10]. The game saves it itself. */
static int brightness(void)                     /* 1 to 9; 3 the default */
{
    float g;
    memcpy(&g, gptr(R32(AT_ENGINE(0x20A6B074)) + 0x28), 4);
    return g > 3 ? 9 : g > 1 ? 1 + (int)((g - 1) * 4 + 0.5f) : 1;
}
static void command(CPU *c, const char *s)      /* the client's engine->ClientCmd (its slot 28; 27 goes to the server) */
{
    static uint32_t buf;
    uint32_t e = R32(CL(0x104A57D4));
    if (!buf) buf = galloc(128);
    snprintf(gptr(buf), 128, "%s", s);
    c->ecx = e;
    guest_call(c, R32(R32(e) + 0x70), 1, buf);
}

/* VTMB_CMD="300:play a.wav;400:...": console commands at frames, for tests */
void commands_frame(CPU *c, unsigned long frame)
{
    static const char *p;
    static int read;
    if (!read) read = 1, p = port_getenv("CMD");
    while (p && *p) {
        char *e;
        unsigned long at = strtoul(p, &e, 10);
        if (at > frame || *e != ':') return;
        size_t n = strcspn(++e, ";");
        char b[120];
        snprintf(b, sizeof b, "%.*s\n", (int)(n < 110 ? n : 110), e);
        LOG(LOG_ALWAYS, "command: %s", b);
        command(c, b);
        p = e[n] ? e + n + 1 : NULL;
    }
}

static int own_renderer(void) { return !strcasecmp(option_str("renderer", ""), "vulkan"); }

/* a page's line: its text in b, 0 past the last */
static int line(int pg, int i, char *b, size_t n)
{
    if (pg == P_EDITION) {
        for (int k = 0; k < ED_COUNT; k++)
            if (there[k] && !i--) { snprintf(b, n, "%s%s", ed[k].label, k == now ? " (playing)" : ""); return 1; }
    } else if (pg == P_PATCH) {
        if (i < NTWEAK) { snprintf(b, n, "%s: %s", tweak[i].label, tweak_on(i) != tweak[i].inverted ? "On" : "Off"); return 1; }
        i -= NTWEAK;
    } else if (pg == P_PICTURE) {
        if (!i--) { snprintf(b, n, "Ambient Occlusion: %s", ao_on() ? "On" : "Off"); return 1; }
        if (!i--) { snprintf(b, n, "Brightness: %d of 9%s", brightness(), brightness() == 3 ? " (normal)" : ""); return 1; }
    }
    if (i) return 0;
    snprintf(b, n, "Back");
    return 1;
}

static int menu_items(CPU *c)
{
    static uint32_t list;
    uint32_t out = ARG(0);
    char b[64];
    F_MENU_ITEMS_orig(c);                       /* (it has returned to its caller: eax the list) */
    int main = c->eax == F_ITEMS_MAIN;
    if (!out || !c->eax || !R32(out)) { page = P_MAIN; return 1; }
    if (!main && page == P_EDITION) page = P_MAIN;
    if (!list) list = galloc(4 * 24);
    uint32_t n = 0, old = c->eax;
    if (page) {
        while (n < M_LINES && line(page, (int)n, b, sizeof b)) W32(list + 4 * n, M_LINE + n), n++;
    } else {
        for (uint32_t i = 0; i < R32(out) && i < 12; i++) {
            uint32_t it = R32(old + 4 * i);
            if (it == (main ? M_QUIT : M_RETURN)) {
                if (main && nthere > 1) W32(list + 4 * n++, M_EDITION);
                if (now == ED_PLUS) W32(list + 4 * n++, M_PATCH);
                if (own_renderer()) W32(list + 4 * n++, M_PICTURE);
            }
            W32(list + 4 * n++, it);
        }
    }
    W32(out, n);
    c->eax = list;
    return 1;
}

static int menu_label(CPU *c)
{
    uint32_t it = ARG(0), buf = CL(0x103EF048);
    if (it < M_LINE || it >= M_LINE + M_LINES) return 0;
    if (page) line(page, (int)it - M_LINE, gptr(buf), 64);
    else if (it == M_EDITION) snprintf(gptr(buf), 64, "Edition: %s", now == ED_PLUS ? "Plus" : now == ED_BASIC ? "Basic" : "Original");
    else snprintf(gptr(buf), 64, it == M_PATCH ? "Patch Options" : "Enhancements");
    api_return(c, buf, 1);
    return 1;
}

static int menu_press(CPU *c)
{
    uint32_t it = ARG(0), menu = c->ecx;
    char b[64];
    if (it < M_LINE || it >= M_LINE + M_LINES) return 0;
    menu_shown = menu;
    if (R32(menu + 0x2e8) == 0xffffffffu && !menu_again) {
        int i = (int)it - M_LINE;
        if (!page) page = it == M_EDITION ? P_EDITION : it == M_PATCH ? P_PATCH : P_PICTURE;
        else if (line(page, i, b, sizeof b) && !strcmp(b, "Back")) page = P_MAIN;
        else if (page == P_EDITION) {
            int to = 0;
            for (int k = i; to < ED_COUNT && !(there[to] && !k--); ) to++;
            if (to < ED_COUNT && to != now) {
                option_set("edition", ed[to].key);
                if (options_save()) {
                    LOG(LOG_ALWAYS, "edition: %s from now on; starting again", ed[to].key);
                    restart = 1;
                    W32(c->esp + 4, M_QUIT);
                    return 0;                   /* the game's own Quit */
                }
            }
            page = P_MAIN;
        } else if (page == P_PATCH && i < NTWEAK) {
            char key[80];
            snprintf(key, sizeof key, "patch.%s", tweak[i].name);
            option_set(key, tweak_on(i) ? "off" : "on");
            options_save();
            up_options_changed();
        } else if (page == P_PICTURE && i == 1) {
            snprintf(b, sizeof b, "cl_v_gamma %.2f\n", 1 + brightness() % 9 * 0.25);
            command(c, b);
        } else if (page == P_PICTURE) {
            ao_set(!ao_on());
            option_set("ao", ao_on() ? "on" : "off");
            options_save();
        }
        menu_again = menu;                      /* (not here: the pressed button is still at work) */
    }
    api_return(c, 0, 1);
    return 1;
}

int edition_page(void) { return page; }

/* B: back from a page of ours */
int edition_back(void) { if (!page) return 0; page = P_MAIN; menu_again = menu_shown; return menu_again != 0; }

static void menu_call(CPU *c, uint32_t fn, uint32_t self, int n, uint32_t a)
{
    c->ecx = self;
    guest_callv(c, fn, n, &a);
}

void edition_frame(CPU *c)
{
    uint32_t m = menu_again;
    if (!m) return;
    menu_again = 0;
    menu_call(c, CL(0x10066250), m, 0, 0);      /* the buttons go, new ones, their places; shown as 0x100662D0 does */
    menu_call(c, CL(0x10065F40), m, 0, 0);
    menu_call(c, CL(0x100660E0), m, 0, 0);
    for (uint32_t i = 0; i < R32(m + 0x17c) && i < 16; i++) {
        uint32_t b = R32(R32(m + 0x170) + 4 * i);
        menu_call(c, R32(R32(b) + 0x54), b, 1, 1);
        menu_call(c, R32(R32(b) + 0x100), b, 1, 1);
    }
}

/* every file but the first three closes when the program starts again (close_range() needs a newer glibc and
   Linux 5.11: each open one is marked by itself) */
static void close_at_exec(void)
{
    DIR *d = opendir("/proc/self/fd");
    if (!d) return;
    for (struct dirent *e; (e = readdir(d)); ) {
        int fd = atoi(e->d_name);
        if (fd > 2) fcntl(fd, F_SETFD, FD_CLOEXEC);
    }
    closedir(d);
}

/* the last of the exit work: this program again, with the arguments it had */
static void start_again(void)
{
    if (!restart) return;
    static char buf[65536];
    static char *argv[256];
    int f = open("/proc/self/cmdline", O_RDONLY), n = 0;
    ssize_t len = 0, r;
    while (f >= 0 && len < (ssize_t)sizeof buf - 1 && (r = read(f, buf + len, sizeof buf - 1 - (size_t)len)) > 0) len += r;
    if (len <= 0) return;
    for (char *p = buf; p < buf + len && n < 255; p += strlen(p) + 1) argv[n++] = p;
    if (args_before) setenv("VTMB_ARGS", args_before, 1);
    else unsetenv("VTMB_ARGS");
    unsetenv("VTMB_EDITION");
    fflush(NULL);
    close_at_exec();
    sigset_t none;
    sigemptyset(&none);
    pthread_sigmask(SIG_SETMASK, &none, NULL);
    execv("/proc/self/exe", argv);
    perror("starting again");
}

/* registered before everything else's exit work, so it runs after it */
static __attribute__((constructor)) void first(void) { runtime_at_exit(start_again); }

void edition_install(void)
{
    for (int i = 0; i < ED_COUNT; i++) {
        char g[300], host[4096];
        snprintf(g, sizeof g, "%s\\%s\\%s", virtual_game_root(), ed[i].folder, i == ED_ORIGINAL ? "original.txt" : "gameinfo.txt");
        nthere += there[i] = path_to_host(g, host, sizeof host, 0);
    }
    int asked[] = {by_key(port_getenv("EDITION")), by_key(option_str("edition", "")), chosen_at_setup(), ED_PLUS, ED_BASIC, ED_ORIGINAL};
    for (size_t i = 0; i < sizeof asked / sizeof *asked && now < 0; i++)
        if (asked[i] >= 0 && there[asked[i]]) now = asked[i];
    if (now < 0) now = ED_PLUS;
    if (port_getenv("EDITION") && by_key(port_getenv("EDITION")) != now)     /* (a test must not pass on another one) */
        fatal("edition: \"%s\" is not in this game folder", port_getenv("EDITION"));
    const char *more = port_getenv("ARGS");
    args_before = more ? strdup(more) : NULL;
    char all[1500];
    snprintf(all, sizeof all, "%s%s%s", edition_args(), more ? " " : "", more ? more : "");
    setenv("VTMB_ARGS", all, 1);                /* (the runtime puts it on the command line the program reads) */
    LOG(LOG_ALWAYS, "edition: %s (%s), %d here", ed[now].key, ed[now].folder, nthere);
    hook_menu_items = menu_items;
    hook_menu_label = menu_label;
    hook_menu_press = menu_press;
}
