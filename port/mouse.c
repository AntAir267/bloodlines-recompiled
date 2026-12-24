/* The host window's point as the game's pixel: the picture keeps its shape in the window, centred
   (PORT_D3D9_KEEP_ASPECT, d3d9.c present_dest), so a full screen or resized window scales it. */
#include "runtime.h"
#include "win.h"

static int picture(float *k, float *x0, float *y0)
{
    int gw, gh, ww, wh;
    host_game_size(&gw, &gh);
    host_window_pixels(&ww, &wh);
    if (gw <= 0 || gh <= 0 || ww <= 0 || wh <= 0) return 0;
    float kx = (float)ww / gw, ky = (float)wh / gh;
    *k = kx < ky ? kx : ky;
    *x0 = (ww - gw * *k) / 2;
    *y0 = (wh - gh * *k) / 2;
    return 1;
}

int port_window_to_game(float x, float y, float *gx, float *gy)     /* x, y in the window's pixels */
{
    float k, x0, y0;
    if (!picture(&k, &x0, &y0)) return 0;
    *gx = (x - x0) / k;
    *gy = (y - y0) / k;
    return 1;
}
