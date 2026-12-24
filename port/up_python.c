/* The Unofficial Patch's scripts before the original game's. The engine and vampire.dll add script folders
   with lines like
       import sys; sys.path.append("C:\\Bloodlines\\vampire\\python")
   (engine 0x200DAA4E: "vampire" is written into it; vampire.dll 0x1019A1F0 "<game>/python/lib/", 0x1019A601 the
   level's folder), so Python found the original vamputil.py and never the patch's: its quests' code did not
   run, and its tutorial says so in a pop-up. The 12.0 loader ("Fix sys.path", "Delete Paths") catches each line
   at PyRun_SimpleString and adds the folder of every game in the mod's chain, the mod's first; it takes the last
   level's folders away when a new level's come, and names the mod in sys.moddir and sys.modchain for the
   patch's fileutil.py and zvtool. [verified: the loader's disassembly, 0x408F50, 0x409470 and 0x4092A0] */
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include "runtime.h"
#include "funcs.h"
#include "edition.h"

static const char *chain[] = {"", "vampire"};             /* the edition's folder first */
#define NCHAIN 2
static int inside;
static char level[NCHAIN][512];                         /* the last level's folders, as in the line */

static int run(CPU *c, const char *line)                /* the original, on another line */
{
    static uint32_t buf;
    if (!buf) buf = galloc(2048);
    snprintf(gptr(buf), 2048, "%s", line);
    inside++;
    int r = (int)guest_call(c, 0x1e1527f0u, 1, buf);
    inside--;
    return r;
}

/* the folder's game: the part of the path before "python" (between slashes, one or doubled); its place in p */
static int game_part(const char *p, size_t *at, size_t *len)
{
    for (const char *q = p; *q; q++) {
        if (strncasecmp(q, "python", 6) || q == p || !strchr("/\\", q[-1])) continue;
        const char *e = q - 1;
        while (e > p && strchr("/\\", e[-1])) e--;
        const char *s = e;
        while (s > p && !strchr("/\\", s[-1])) s--;
        if (s == e) return 0;
        *at = (size_t)(s - p);
        *len = (size_t)(e - s);
        /* what follows "python": 0 nothing, 1 "lib", 2 a level's folder */
        q += 6;
        while (*q && strchr("/\\", *q)) q++;
        return *q == 0 ? 1 : !strncasecmp(q, "lib", 3) && (!q[3] || strchr("/\\", q[3])) ? 2 : 3;
    }
    return 0;
}

static int py_run(CPU *c)                               /* PyRun_SimpleString(line), cdecl */
{
    static const char add[] = "sys.path.append(\"";
    static int named;
    if (inside) return 0;
    const char *line = gstr(ARG(0)), *p = line ? strstr(line, add) : NULL, *e = p ? strchr(p + sizeof add - 1, '"') : NULL;
    char path[512], out[1400];
    size_t at, len;
    if (!e || (size_t)(e - p) - (sizeof add - 1) >= sizeof path) return 0;
    snprintf(path, sizeof path, "%.*s", (int)(e - p - (sizeof add - 1)), p + sizeof add - 1);
    int kind = game_part(path, &at, &len);
    if (!kind || (len != 7 && len != strlen(chain[0]))) return 0;
    if (!named) {
        named = 1;
        if (edition_patched()) {
            snprintf(out, sizeof out, "import sys; sys.moddir = \"%s\"; sys.modchain = [\"%s\", \"vampire\"]\n", chain[0], chain[0]);
            run(c, out);
        }
        /* the patch swaps files as a game starts (vampire or hunter versions) and first asks whether each
           may be written. The runtime shows the game's folder as read-only, but what a program writes there
           goes to the user's folder and is read from it: any file that exists may be. */
        run(c, "import nt; nt.access = lambda p, m, was=nt.access: was(p, nt.F_OK)\n");
    }
    if (kind == 3 && level[0][0]) {
        snprintf(out, sizeof out, "import sys; sys.path = filter(lambda p: p not in (\"%s\", \"%s\"), sys.path)\n", level[0], level[1]);
        run(c, out);
    }
    int r = 0;
    for (int k = 0; k < NCHAIN; k++) {
        char one[512];
        snprintf(one, sizeof one, "%.*s%s%s", (int)at, path, chain[k], path + at + len);
        snprintf(out, sizeof out, "import sys; sys.path.append(\"%s\")\n", one);
        r |= run(c, out);
        if (kind == 3) snprintf(level[k], sizeof level[k], "%s", one);
    }
    LOG(LOG_ALWAYS, "scripts: %s, the patch's first%s", path, r ? " (Python refused a line)" : "");
    api_return(c, (uint32_t)r, 0);
    return 1;
}

/* VTMB_PY="900:line" (test runs): a line of the game's Python at that frame, to start what a test needs */
void python_frame(CPU *c, unsigned long frame)
{
    static const char *line;
    static int asked;
    if (!asked) { asked = 1; line = port_getenv("PY"); }
    char *e;
    if (!line || strtoul(line, &e, 10) > frame) return;
    int r = *e == ':' ? run(c, e + 1) : -1;
    LOG(LOG_ALWAYS, "VTMB_PY at frame %lu: %s -> %d", frame, e, r);
    line = NULL;
}

void python_install(void) { chain[0] = edition_folder(); hook_py_run = py_run; }
