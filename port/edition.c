/* Three editions of the game in one: as sold, and the Unofficial Patch's Basic and Plus. The engine takes the
   folder whose files come before the original's (-game FOLDER) and keeps its saves and settings there, so each
   edition is a folder (tools/install.py makes them) and has saves and settings of its own. The DLLs are the same
   in all three [verified: SHA-256 of all 24]; what the patch's loader changes is on by edition (up_options.c).
   Which: options.txt's edition = original | basic | plus, else the game folder's edition.txt (what the player chose
   when it was set up). "Edition" in the main menu changes it: the game quits its own way (it writes its settings then)
   and the program starts again in the same process, so whatever started it still sees it running.
   VTMB_EDITION=... for test runs. */
#define _GNU_SOURCE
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
enum { M_QUIT = 10, M_EDITION = 12, M_FIRST = 13, M_BACK = M_FIRST + ED_COUNT };
#define F_ITEMS_MAIN CL(0x1028837C)             /* the list outside a level: New Game, Load Game, Options, Quit */
static int choosing;                            /* the editions are what the menu shows */
static uint32_t menu_again;                     /* the menu whose buttons are to be made anew */

static int menu_items(CPU *c)
{
    static uint32_t list;
    uint32_t out = ARG(0);
    F_MENU_ITEMS_orig(c);                       /* (it has returned to its caller: eax the list) */
    if (nthere < 2 || c->eax != F_ITEMS_MAIN || !out) { choosing = 0; return 1; }
    if (!list) list = galloc(4 * 16);
    uint32_t n = 0;
    if (choosing) {
        for (int i = 0; i < ED_COUNT; i++) if (there[i]) W32(list + 4 * n++, (uint32_t)(M_FIRST + i));
        W32(list + 4 * n++, M_BACK);
    } else {
        for (uint32_t i = 0; i < R32(out) && i < 12; i++) {
            uint32_t it = R32(F_ITEMS_MAIN + 4 * i);
            if (it == M_QUIT) W32(list + 4 * n++, M_EDITION);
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
    if (it < M_EDITION || it > M_BACK) return 0;
    if (it == M_EDITION) snprintf(gptr(buf), 64, "Edition");
    else if (it == M_BACK) snprintf(gptr(buf), 64, "Back");
    else snprintf(gptr(buf), 64, "%s%s", ed[it - M_FIRST].label, (int)it - M_FIRST == now ? " (playing)" : "");
    api_return(c, buf, 1);
    return 1;
}

static int menu_press(CPU *c)
{
    uint32_t it = ARG(0), menu = c->ecx;
    if (it < M_EDITION || it > M_BACK) return 0;
    if (R32(menu + 0x2e8) == 0xffffffffu && !menu_again) {
        int to = (int)it - M_FIRST;
        if (it != M_EDITION && it != M_BACK && to != now) {
            option_set("edition", ed[to].key);
            if (options_save()) {
                LOG(LOG_ALWAYS, "edition: %s from now on; starting again", ed[to].key);
                restart = 1;
                W32(c->esp + 4, M_QUIT);
                return 0;                       /* the game's own Quit */
            }
        }
        choosing = it == M_EDITION;
        menu_again = menu;                      /* (not here: the pressed button is still at work) */
    }
    api_return(c, 0, 1);
    return 1;
}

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
    close_range(3, ~0u, CLOSE_RANGE_CLOEXEC);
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
