/* The Unofficial Patch's own settings (Bin/loader/<file>.ini in the player's game folder): what its plugins and
   loader have switched on is what the port's versions of them do. A file that isn't there means the plugin isn't
   installed, so its options are off. The files are one set for all editions, so by edition: the original game has none
   of it, and vtmb-tweaks comes with Plus only. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "runtime.h"
#include "up_options.h"
#include "edition.h"
#include "options.h"
int option_count(void);                  /* the options in force (options.c) */
const char *option_key(int i), *option_value(int i);

int up_options_now = 1;
void up_options_changed(void) { up_options_now++; }

/* "name = value ; comment" in file: value as a number, or missing. What the main menu's Patch Options set
   (options.txt, patch.<name>) goes before the file. */
int up_option(const char *file, const char *name, int missing)
{
    char g[600], host[4096], line[1024];
    int v = missing;
    if (!edition_patched() || (edition() != ED_PLUS && !strcasecmp(file, "vtmb-tweaks.ini"))) return 0;
    snprintf(g, sizeof g, "patch.%s", name);
    /* (not option_str: it remembers a missing key by its address, and g is every name's) */
    for (int i = 0; i < option_count(); i++)
        if (!strcasecmp(option_key(i), g)) return !strcasecmp(option_value(i), "on");
    snprintf(g, sizeof g, "%s\\Bin\\loader\\%s", virtual_game_root(), file);
    if (!path_to_host(g, host, sizeof host, 0)) return missing;
    FILE *f = fopen(host, "r");
    if (!f) return missing;
    size_t n = strlen(name);
    while (fgets(line, sizeof line, f)) {
        const char *p = line + strspn(line, " \t");
        if (strncasecmp(p, name, n)) continue;
        p += n, p += strspn(p, " \t");
        if (*p == '=') { v = atoi(p + 1); break; }
    }
    fclose(f);
    LOG(LOG_ALWAYS, "patch option: %s, %s = %d", file, name, v);
    return v;
}
