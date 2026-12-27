/*
 * main_menu.h - QUIT GAME, a row of the game's own main menu that ends the
 * program (main_menu.c).
 */
#ifndef DS2_MAIN_MENU_H
#define DS2_MAIN_MENU_H

#include <stdint.h>

/* The row's item number in the menu's A handler (0 to 6 are the menu's own,
 * EXIT the last). */
#define DS2_MENU_QUIT_ITEM 7
#define DS2_MENU_EXIT_ITEM 6

/* The screen resource object about to parse its layout, as
 * ds2_options_row_patch takes it: when it is MainMenu.xpr, a layout with
 * the row added is parsed instead. 1 when it did. */
int ds2_main_menu_patch(uint32_t res);

/* A on the row: the menu's owner is about to ask "Are you sure?" for it. */
void ds2_main_menu_quit_asked(uint32_t owner);
/* After each step of the owner: NO takes the question back; YES, once the
 * screen has faded out, ends the program. */
void ds2_main_menu_step(uint32_t owner);

#endif
