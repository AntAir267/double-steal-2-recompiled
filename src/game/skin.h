/*
 * skin.h - the settings overlay in the game's own look (skin.c).
 */
#ifndef DS2_SKIN_H
#define DS2_SKIN_H

#include <stdint.h>

/* Reads the OPTIONS screen from the save folder's Cache and the text font
 * from the game folder, and gives the overlay the game's look. Without the
 * cache (the game unpacks it on its first start) it stays the overlay's own
 * until ds2_skin_retry finds it. */
void ds2_skin_init(const char *game_dir, const char *save_dir);
/* Again, if the first time found no cache (before the overlay opens). */
void ds2_skin_retry(void);
/* PC SETTING in the headings' lettering, *w x 32, r g b a bytes; NULL while
 * there is no cache to cut it from. Kept here: don't free it. */
const uint8_t *ds2_skin_heading(int *w);
/* `n` characters in the game's text font, centred in a clear w x h picture
 * (r g b a bytes) on the baseline `base`, in the hints' amber with their
 * black edge. 0 without the font. */
int ds2_skin_text(const unsigned short *text, int n, uint8_t *rgba, int w, int h, int base);

#endif
