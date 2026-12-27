/*
 * screen_res.h - the game's screens as data: reading and drawing a screen
 * file's textures, and writing its layout (screen_res.c). What the screens
 * this port adds to are built with (options_row.c, main_menu.c).
 */
#ifndef DS2_SCREEN_RES_H
#define DS2_SCREEN_RES_H

#include <stddef.h>
#include <stdint.h>
#include <string.h>

/* The layout block, offsets from its start, names from its string pool:
 *   +04 +08  textures: count, offset (8 bytes each: name, texture)
 *   +0C +10  pictures: count, offset (24: texture index, u0 | v0 << 16,
 *            u1 | v1 << 16 in 1/4096 of the texture, width | height << 16
 *            on screen, 0, 1)
 *   +14 +18  picture sets: count, offset (offsets of a count and indices)
 *   +1C +20  texts: count, offset (8: the first text, a style)
 *   +24 +28  pages: count, offset (offsets of the page records)
 *   +2C      the string pool
 * A page: name, element count and offset (from the page), two zero words,
 * animation count and offset (from the page), 0xFFFF0000. An element (36
 * bytes): name, kind | picture << 16, alignment | x << 16, y | 100 << 16,
 * colour, item | up << 16, down, parent << 16, select animation | deselect
 * animation << 16 (up and down: element index deltas). An animation: name,
 * track count, track list offset, the list's entries the tracks' offsets,
 * all from the animation's own record. A track: type, size, then for 3
 * (move) and 6 (colour) element, start, curve, end frame, from, to (a
 * position y << 16 | x), for 8 and 9 (start, stop) an animation's index.
 */

extern ptrdiff_t g_xbox_mem_offset;
#define GP(a) ((uint8_t *)((uintptr_t)(uint32_t)(a) + g_xbox_mem_offset))

static inline uint32_t rd32(uint32_t a) { uint32_t v; memcpy(&v, GP(a), 4); return v; }
static inline void wr32(uint32_t a, uint32_t v) { memcpy(GP(a), &v, 4); }

/* ── a screen's resource ───────────────────────────────────────────── */

/* The screen resource object (thiscall `this` of sub_000EB7A0) about to
 * parse its layout: the address of its list of resources (0 the layout, 1 on
 * the textures) and the layout's, when it has a layout and two textures at
 * least. */
int scr_open(uint32_t res, uint32_t *list, uint32_t *layout);
/* A texture resource's blocks as the CPU sees them, 0 when its format word
 * is not `fmt`. */
uint32_t scr_texture(uint32_t t, uint32_t fmt);

/* ── pictures ──────────────────────────────────────────────────────── */

#define SCR_TEX_1024x512_DXT5 0x09A10F29u
#define SCR_TEX_512x512_DXT1  0x09910C29u
#define SCR_TEX_512x256_DXT1  0x08910C29u

typedef struct { uint8_t r, g, b, a; } px;

/* A whole texture, w x h, to RGBA (free() it; NULL when out of memory). dxt
 * 1 or 5. */
px *scr_dxt_decode(const uint8_t *src, int w, int h, int dxt);
/* The same, as r, g, b, a bytes. */
uint8_t *ds2_dxt_to_rgba(const uint8_t *src, int w, int h, int dxt);
/* An RGBA picture w x h (multiples of 4) into a texture's blocks at block
 * (bx0, by0); `tw` the texture's width. */
void scr_dxt_encode(const px *img, int w, int h, uint8_t *tex, int tw, int bx0, int by0, int dxt);

/* A piece of lettering: `h` rows from (x, y) of the source picture, each
 * row's first column from `left` (or x0 for all), to `right`'s (or x1), put
 * down shifted by dx, dy. Over what is there already. */
typedef struct {
    int y, h, x0, x1, dx, dy;
    const unsigned short *left, *right;     /* per row, or NULL */
} piece;
void scr_put(px *dst, int dw, int dh, const px *src, int sw, const piece *p);
/* Nothing drawn in rows [y0, y1) of a picture w wide, or in columns
 * [x0, x1) of them. */
int scr_empty(const px *img, int w, int x0, int y0, int x1, int y1);

/* ── layouts ───────────────────────────────────────────────────────── */

int scr_name_is(uint32_t pool, uint32_t off, const char *want);
/* The end of the pool's last name, from every name the layout uses. */
uint32_t scr_pool_size(uint32_t layout);
/* Copy a track to `at`; the elements [e0, e0 + ne) in it (move, colour)
 * become those `de` on, the animation a0 (start, stop) the one `da` on. Its
 * size. */
uint32_t scr_copy_track(uint32_t at, uint32_t src, int e0, int ne, int de, int a0, int da);

void scr_elem(uint32_t a, uint32_t name, uint32_t kind, uint32_t pic, uint32_t align, int x, int y,
              uint32_t colour, int item, int up, int down, int parent, int anim);

#define XY(x, y) ((uint32_t)(y) << 16 | (uint16_t)(x))

/* Being written: D the layout, `at` the next free offset. */
typedef struct { uint32_t D, at; } out_t;
/* A move (3) or colour (6) of an element over `end` frames; its offset. */
uint32_t scr_tween(out_t *o, uint32_t type, int elem, uint32_t end, uint32_t from, uint32_t to);
/* Any other track: `n` words after the type and size. */
uint32_t scr_track(out_t *o, uint32_t type, int n, uint32_t a, uint32_t b);
/* An animation's record at `rec`, its `n` tracks' list where the writing is. */
void scr_anim(out_t *o, uint32_t rec, uint32_t name, const uint32_t *t, int n);

#endif
