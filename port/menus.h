/* Menus by controller (menus.c), driven from gamepad.c. */
#pragma once
#include <stdint.h>
#include "runtime.h"
#include "pad.h"

enum { MODE_PLAY, MODE_ANSWERS, MODE_MENU, MODE_NOTE, MODE_NONE };

int menus_mode(void);                           /* what the controller is for now */
/* a step of the D-pad or stick (dx, dy: -1, 0, 1), once per step: menus.c moves the highlight */
void menus_step(int dx, int dy);
int menus_answer(void);                         /* the lit answer's number, 0 the first */
int menus_tab(int d);                           /* LB, RB: another tab; 0 if the screen has none */
int menus_back(void);                           /* B: 1 when menus.c closes the window itself, else Escape does */
int menus_naming_key(void);                     /* the Controls page waits for the key to set */
int menus_tap(void);                            /* menus.c presses the mouse's button itself */
int menus_trait(void);                          /* the highlight is on a trait with dots */
void menus_dot(int buy);                        /* clicks its next empty dot, or its last filled one */
/* prompts.c: the controller's labels over the picture; control: a client panel (0 none) */
void prompts_paint(CPU *c, uint32_t surf, int w, int h, uint32_t control, int tabs, int main_menu, int slider);
int menus_name(void);                           /* the highlight is on the character's name */
void menus_name_next(void);                     /* another one, from a list */
int pad_clicking(void);                         /* gamepad.c: A is the mouse's button, or was just now */
extern unsigned long panels_now;                /* panels.c: this frame's number */
