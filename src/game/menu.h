/* Menus: the title, level selector and end screens, the HUD, the level title card, the iris between scenes,
 * and the panels over the game (messages, pause, settings). game.js draws the screens in its canvas and the
 * panels in HTML; here everything is drawn by the game. */
#ifndef CJ_MENU_H
#define CJ_MENU_H

#include "game.h"

/* Once per rendered frame, before the physics: reads the menu keys, moves the iris and the panels.
 * Returns 0 while a panel holds the game. */
int  menu_frame(CjGame *g, double dt);
/* Over the scene: the menu screen's text and buttons, the HUD, the title card, the panels, the iris. */
void menu_draw(CjGame *g);

/* The window lost the focus: a level pauses (as in the browser tab). */
void menu_focus_lost(CjGame *g);

/* Messages the game shows. */
void menu_dialog(CjGame *g, const CjPage *pages, int n, const char *after);
void menu_ending(CjGame *g);    /* the princess saved: the ending, then the end screen */
void menu_story_l4(CjGame *g);  /* level 4's choice, shown once it has opened */
void menu_wrong_exit(CjGame *g, const char *kind, const char *dest);

#endif
