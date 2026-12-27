/*
 * options_row.h - PC SETTING, a row of the game's own OPTIONS screen that
 * opens this port's settings, and the page they are on (options_row.c).
 */
#ifndef DS2_OPTIONS_ROW_H
#define DS2_OPTIONS_ROW_H

#include <stdint.h>

/* The row's item number in the screen's A handler (the screen's own are
 * 0 to 9). */
#define DS2_OPTIONS_PC_ITEM 10

/* PcSettingPage as options_row.c lays it out: `nv` settings in rows 0 to
 * nv - 1 (items the same), then the `np` plain rows, MORE SETTINGS (where
 * there is an overlay) and EXIT. Elements: 0 the backdrop, 1 the heading,
 * five a setting row (label, colon, left arrow, right arrow, value), one a
 * plain row, the hint, the two prompts. Animations: 0 the start, then three
 * a row: selected, flash, no longer selected. */
#define DS2_PC_PAGE_NAME "PcSettingPage"
#define DS2_PC_MAX_ROWS  7
#define DS2_PC_ITEM_MORE 20
#define DS2_PC_ITEM_EXIT 21
#define DS2_PC_VALUE_X   345
#define DS2_PC_E_ROW(nv, r)   ((r) < (nv) ? 2 + 5 * (r) : 2 + 5 * (nv) + (r) - (nv))
#define DS2_PC_E_HINT(nv, np) (2 + 5 * (nv) + (np))
#define DS2_PC_ELEMS(nv, np)  (DS2_PC_E_HINT(nv, np) + 3)
#define DS2_PC_A_SEL(r)       (1 + 3 * (r))
#define DS2_PC_FLASH_ARROW_R  4        /* the right arrow's move in a setting row's flash */

/* The screen resource object (thiscall `this` of sub_000EB7A0) about to
 * parse its layout: when it is Options.xpr, a layout with the row and its
 * page added is built and the resource made to parse that one instead, and
 * their pictures are drawn into the screen's textures. 1 when it did. */
int ds2_options_row_patch(uint32_t res);

#endif
