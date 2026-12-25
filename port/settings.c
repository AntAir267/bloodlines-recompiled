/* First-start defaults for the game's own settings (HKCU\Software\Troika\Vampire\Settings, which
   engine.dll opens with a \ at the end [verified: registry log, run 20261221-144843-505]). Each is
   set only when missing, so a player's saved choice wins. The screen: the desktop's size, windowed
   (the port's window goes full screen with Alt+Enter); VTMB_SIZE=WxH for test runs. */
#include <stdio.h>
#include <string.h>
#include <strings.h>
#include "runtime.h"

#define KEY "HKCU\\Software\\Troika\\Vampire\\Settings"
int registry_get_str(const char *key, const char *name, char *out, int n);

void program_screen_size(int *w, int *h);

static void seed(const char *name, uint32_t v)
{
    char b[8];
    if (!registry_get_str(KEY, name, b, sizeof b))
        registry_set_dword(KEY, name, v);
}

/* The size: the desktop's at each start (the monitor can be another one than last time), until the player
   picks one in the game's options. PORT_KEY holds what the port set, so a size that differs is the player's.
   No note there: set by a build before 2026-12-24, which kept no note of it. */
#define PORT_KEY "HKCU\\Software\\Troika\\Vampire\\Port"
static uint32_t get(const char *key, const char *name)     /* (from the file: the toolkit reads back strings only) */
{
    char path[1200], line[8192];
    size_t k = strlen(key), n = strlen(name);
    uint32_t v = 0;
    snprintf(path, sizeof path, "%s/registry.txt", user_dir);
    FILE *f = fopen(path, "r");
    while (f && fgets(line, sizeof line, f))
        if (!strncasecmp(line, key, k) && line[k] == '\t' && !strncasecmp(line + k + 1, name, n) && line[k + 1 + n] == '\t') {
            unsigned b[4];
            if (sscanf(line + k + n + 2, "4\t%2x%2x%2x%2x", b, b + 1, b + 2, b + 3) == 4)
                v = b[0] | b[1] << 8 | b[2] << 16 | b[3] << 24;
        }
    if (f) fclose(f);
    return v;
}

void settings_defaults(void)
{
    int w = 0, h = 0;
    const char *e = port_getenv("SIZE");
    if (!e || sscanf(e, "%dx%d", &w, &h) != 2) program_screen_size(&w, &h);
    if (w < 800 || h < 600) w = 1280, h = 960;
    uint32_t w0 = get(KEY, "ScreenWidth"), h0 = get(KEY, "ScreenHeight");
    uint32_t pw = get(PORT_KEY, "ScreenWidth"), ph = get(PORT_KEY, "ScreenHeight");
    if (!w0 || !h0 || !pw || !ph || (w0 == pw && h0 == ph)) {
        if (w0 && h0 && (w0 != (uint32_t)w || h0 != (uint32_t)h))
            LOG(LOG_ALWAYS, "settings: the screen is %dx%d now (last time %ux%u)", w, h, w0, h0);
        registry_set_dword(KEY, "ScreenWidth", (uint32_t)w);
        registry_set_dword(KEY, "ScreenHeight", (uint32_t)h);
        registry_set_dword(PORT_KEY, "ScreenWidth", (uint32_t)w);
        registry_set_dword(PORT_KEY, "ScreenHeight", (uint32_t)h);
    }
    seed("ScreenBPP", 32);
    seed("ScreenWindowed", 1);
}
