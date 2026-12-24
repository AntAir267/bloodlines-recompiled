#pragma once
#include "runtime.h"
/* the game as sold, and the Unofficial Patch's two editions; each is a game folder of its own */
enum { ED_ORIGINAL, ED_BASIC, ED_PLUS, ED_COUNT };
int edition(void);
int edition_patched(void);                      /* Basic or Plus */
const char *edition_folder(void);
const char *edition_args(void);                 /* the program's arguments */
void edition_install(void);
void edition_frame(CPU *c);
