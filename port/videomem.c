/* shaderapidx9's texture memory estimate (0x2a026250, cdecl, two arguments): it makes 256x256
   textures until CreateTexture fails, which here it never does, so the runtime's object table
   fills first. Answered directly instead, with the value Unofficial Patch 11.1 returned (found by
   Bloodlines-MacOS-Metal, runtime/bl_shaderapi.c). */
#include "runtime.h"
#include "funcs.h"

static int texture_memory(CPU *c)
{
    api_return(c, 0x7f000000u, 0);
    return 1;
}

void videomem_install(void) { hook_texture_memory = texture_memory; }
