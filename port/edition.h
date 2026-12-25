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
void commands_frame(CPU *c, unsigned long frame);
int edition_page(void);                         /* one of them is open */
int edition_back(void);                         /* B on one of the menu's pages of ours: 1, back to the menu */
