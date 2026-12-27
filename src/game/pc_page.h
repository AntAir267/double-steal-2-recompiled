/*
 * pc_page.h - PC SETTING, this port's settings as a page of the game's own
 * OPTIONS screen (pc_page.c).
 */
#ifndef DS2_PC_PAGE_H
#define DS2_PC_PAGE_H

#include <stdint.h>

/* 1 when this build can make the page (the toolkit has the shared rows). */
int ds2_pc_page_can(void);
/* The settings that will be on it, up to DS2_PC_MAX_ROWS (0: no page), and
 * whether MORE SETTINGS follows: asked when the screen's layout is built. */
int ds2_pc_page_plan(int *more);

/* From the hooks (recomp_hooks.c). `owner` is the game's OptionPages, `self`
 * one of its pages. */
/* PC SETTING chosen: fade to the page. 0 when the screen has none. */
int ds2_pc_page_open(uint32_t owner, uint32_t self);
/* After the owner's step: makes the page once OPTIONS has faded out. */
void ds2_pc_page_step(uint32_t owner);
/* Is this page ours? */
int ds2_pc_page_is(uint32_t self);
void ds2_pc_page_refresh(uint32_t self);        /* its words, before it is drawn */
void ds2_pc_page_leftright(uint32_t self, int item, uint32_t input);
void ds2_pc_page_a(uint32_t self, int item, uint32_t owner);
void ds2_pc_page_b(uint32_t self, uint32_t owner);

#endif
