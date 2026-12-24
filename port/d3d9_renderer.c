/* The renderer: DXVK (the default) or AntiStatic's own Vulkan
   renderer, runtime/vk9 (option renderer = vulkan, or VTMB_RENDERER=vulkan), which falls back to DXVK
   if it cannot start. As etm-native's runtime/port_d3d9_etm.c does. */
#include <strings.h>
#include "d3d9_bridge.h"             /* first: it takes back the d3d headers' LOG for runtime.h */
#include "options.h"

void *vk_create9(void);                  /* vk_d3d9.c: the renderer's IDirect3D9 */
void vk_buf_host(void *buf, void *host); /* vk_d3d9.c: a buffer's host copy is the program's */

/* (the download has no DXVK in it: tools/release/build.sh says "vulkan") */
#ifndef VTMB_RENDERER_DEFAULT
#define VTMB_RENDERER_DEFAULT "dxvk"
#endif

static int vulkan = -1;

void *port_d3d9_renderer(uint32_t sdk_version)
{
    (void)sdk_version;
    if (vulkan < 0) {
        const char *e = port_getenv("RENDERER");
        vulkan = !strcasecmp(e && *e ? e : option_str("renderer", VTMB_RENDERER_DEFAULT), "vulkan");
    }
    if (!vulkan)
        return NULL;
    void *d = vk_create9();
    if (!d) {
        LOG(LOG_ALWAYS, "renderer = vulkan: our renderer could not start; DXVK instead");
        vulkan = 0;
    }
    return d;
}

void port_d3d9_buffer_host(void *buffer, void *host_copy)
{
    if (vulkan > 0) vk_buf_host(buffer, host_copy);
}
