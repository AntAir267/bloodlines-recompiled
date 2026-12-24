/* First-start defaults for the game's own settings (HKCU\Software\Troika\Vampire\Settings, which
   engine.dll opens with a \ at the end [verified: registry log, run 20261221-144843-505]). Each is
   set only when missing, so a player's saved choice wins. The screen: the desktop's size, windowed
   (the port's window goes full screen with Alt+Enter); VTMB_SIZE=WxH for test runs. */
#include <stdio.h>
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

void settings_defaults(void)
{
    int w = 0, h = 0;
    const char *e = port_getenv("SIZE");
    if (!e || sscanf(e, "%dx%d", &w, &h) != 2) program_screen_size(&w, &h);
    if (w < 800 || h < 600) w = 1280, h = 960;
    seed("ScreenWidth", (uint32_t)w);
    seed("ScreenHeight", (uint32_t)h);
    seed("ScreenBPP", 32);
    seed("ScreenWindowed", 1);
}
