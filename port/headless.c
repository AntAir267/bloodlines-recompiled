/* VTMB_VIDEO_DRIVER=offscreen: SDL's screen for a PC with no display (test runs in a container). Set before
   anything starts SDL; in the port's own name, as the release test hands only VTMB_ variables on. */
#include <stdlib.h>

__attribute__((constructor)) static void video_driver(void)
{
    const char *d = getenv("VTMB_VIDEO_DRIVER");
    if (d && *d) setenv("SDL_VIDEO_DRIVER", d, 0);
}
