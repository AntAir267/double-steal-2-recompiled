/*
 * options_row.c - PC SETTING, a row of the game's own OPTIONS screen that
 * opens this port's settings: a page of the same screen (pc_page.c), or the
 * settings overlay, as Burnout 3's TAKEDAWN SETTINGS does, where the page
 * can't be made (settings.c says whether there is a row).
 *
 * The screen is data. data\Screen\Options.xpr (in the player's
 * pkfiles0.<lang>.pk) holds a layout and two DXT textures: Options.tga
 * (1024x512 DXT5: the labels, values, arrows and the panel) and Help.tga
 * (512x512 DXT1: the hint lines, English or Japanese). The layout lists the
 * pictures, then one page of elements and animations; the screen's code
 * finds elements by name and switches on an element's item number, and the
 * menu code moves the cursor by the up and down links the elements carry.
 * So a row is data plus one case: when the resource is about to parse its
 * layout (sub_000EB7A0, recomp_hooks.c), a copy is made with the row added
 * and parsed instead, and A on the row opens the overlay (sub_0010A900).
 *
 * The layout's format is in screen_res.h, with what reads and writes it.
 *
 * The row goes under CONTROLLER SETTING, the rows below it one down; ten
 * rows take 31 lines each where nine took 33. Its label and hint are cut
 * from the screen's own lettering, at run time from the player's copy
 * (nothing of it is in this repository): PC from the P of GUIDE MAP and
 * the C of MUSIC VOLUME, then SETTING from CONTROLLER SETTING; the hint
 * "PC version settings" from words of the other hints, or in Japanese
 * 設定画面へ from the end of the controller setting's. They are drawn into
 * the textures' empty parts: the label under the labels, the hint under
 * the hints, and the new layout after it, in rows no picture uses (the
 * resource's own memory, freed with it).
 *
 * The layout also gets a second page, PcSettingPage, which the row opens
 * (pc_page.c): this screen's backdrop, arrows, colon, prompts, slide, fade
 * and flash, with the labels, values and hint as text elements, so that any
 * setting can go in any row. Its heading is the overlay's (skin.c), put in
 * the empty rows beside the label.
 */
#include "options_row.h"
#include "pc_page.h"
#include "screen_res.h"
#include "settings.h"
#include "skin.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define LOGP "[DS2] "

/* What this layout is (anything else is left alone). */
#define N_SPR     32
#define N_ELEM    46
#define N_ANIM    28
#define E_CTRL    38                  /* ControllerSetting; 39 its hint */
#define E_RESET   40
#define E_EXIT    42
#define A_CTRL    19                  /* Sel_, Flash_, UnSel_ControllerSetting */

/* What is added: two pictures, two elements, three animations. */
#define SPR_LABEL N_SPR               /* 32: the label, Options.tga (0, 480)-(300, 510) */
#define SPR_HINT  (N_SPR + 1)         /* 33: the hint, Help.tga (0, 384)-(512, 416) */
#define SPR_HEAD  (N_SPR + 2)         /* 34: PcSettingPage's heading, Options.tga (320, 480) on */
#define HEAD_X    320
#define E_PC      N_ELEM              /* 46; 47 its hint */
#define A_PC      N_ANIM              /* 28 Sel_, 29 Flash_, 30 UnSel_PcSetting */

/* The rows: nine at 77 + 33 n (a value 3 lower), ten at 77 + 31 n. */
#define ROW_Y0    77
#define ROW_OLD   33
#define ROW_NEW   31
#define PC_ROW    7

static uint32_t remap_y(uint32_t y)
{
    int i, d;

    if (y < 60 || y > 365)            /* the title, the hint line, the prompts */
        return y;
    i = ((int)y - ROW_Y0 + ROW_OLD / 2) / ROW_OLD;
    if (i < 0 || i > 8)
        return y;
    d = (int)y - (ROW_Y0 + ROW_OLD * i);
    if (i >= PC_ROW)
        i++;
    return (uint32_t)(ROW_Y0 + ROW_NEW * i + d);
}

/* ── the row's pictures ────────────────────────────────────────────── */

/* The label's two italic cuts, per row of a 30-row cell: the first column
 * of the P of GUIDE MAP (after the A's outline) and of the C of MUSIC
 * VOLUME (after the I's), measured on the letters' slant. */
static const unsigned short k_p_left[30] = {
    280, 280, 280, 280, 280, 280, 280, 280, 280, 280, 280, 280, 280,
    279, 279, 279, 279, 279, 278, 278, 278, 278, 277,
    278, 278, 278, 278, 278, 278, 278,
};
static const unsigned short k_c_left[30] = {
    181, 181, 181, 181, 181, 181, 181, 181, 180, 180, 179, 179, 179, 179,
    178, 178, 178, 178, 178, 177, 177,
    178, 178, 178, 178, 178, 178, 178, 178, 178,
};

/* PC SETTING in a 304 x 32 picture (the label's 300 x 30 and a margin):
 * P (lifted a line: GUIDE MAP sits one lower in its cell), C on the P's
 * outline, SETTING as far after it as after CONTROLLER, centred like it. */
static const piece k_label[] = {
    {  30, 30,   0, 299, -197, -1, k_p_left },
    {  60, 30,   0, 199,  -81,  0, k_c_left },
    { 210, 30, 171, 281,  -56,  0, NULL },
};

/* "PC version settings": P of Plays, C of Choose, v of voice, er of
 * Controller, si of music, on, settings; a column between letters, the
 * hints' own word space. Centred in the line. */
static const piece k_hint_en[] = {
    { 256, 32,  93, 105,  61, 0, NULL },
    { 352, 32,  93, 107,  75, 0, NULL },
    { 160, 32, 208, 219, -19, 0, NULL },
    { 192, 32, 249, 270, -48, 0, NULL },
    {  64, 32, 237, 254, -13, 0, NULL },
    { 256, 32, 293, 318, -51, 0, NULL },
    { 320, 32, 296, 380, -23, 0, NULL },
};
/* 設定画面へ, the end of コントローラー設定画面へ, centred. */
static const piece k_hint_ja[] = {
    { 192, 32, 264, 364, -58, 0, NULL },
};

/* *head_w: the width of PcSettingPage's heading, 0 without one. */
static int draw_pictures(uint32_t tex0, uint32_t tex1, int *head_w)
{
    px *a = scr_dxt_decode(GP(tex0), 1024, 512, 5);
    px *b = scr_dxt_decode(GP(tex1), 512, 512, 1);
    px *label = calloc(304 * 32, sizeof *label), *hint = calloc(512 * 32, sizeof *hint);
    int ok = 0, ja = 0, i, x, y;

    if (!a || !b || !label || !hint)
        goto out;
    /* The rows the row's pictures and the layout go to must be empty, and
     * the cells they are cut from not. */
    if (!scr_empty(a, 1024, 0, 480, 1024, 512) || !scr_empty(b, 512, 0, 384, 512, 512)
            || scr_empty(a, 1024, 0, 210, 1024, 240) || scr_empty(b, 512, 0, 192, 512, 224)) {
        fprintf(stderr, LOGP "Options.xpr: its pictures are not the ones expected; no PC SETTING row\n");
        goto out;
    }
    /* Help.tga in Japanese: the controller setting's hint starts further left. */
    for (y = 192; y < 224 && !ja; y++)
        for (x = 148; x < 162; x++)
            if (b[(size_t)y * 512 + x].a)
                ja = 1;
    for (i = 0; i < (int)(sizeof k_label / sizeof k_label[0]); i++)
        scr_put(label, 304, 32, a, 1024, &k_label[i]);
    if (ja)
        scr_put(hint, 512, 32, b, 512, &k_hint_ja[0]);
    else
        for (i = 0; i < (int)(sizeof k_hint_en / sizeof k_hint_en[0]); i++)
            scr_put(hint, 512, 32, b, 512, &k_hint_en[i]);
    scr_dxt_encode(label, 304, 32, GP(tex0), 1024, 0, 480 / 4, 5);
    scr_dxt_encode(hint, 512, 32, GP(tex1), 512, 0, 384 / 4, 1);
    *head_w = 0;
    {
        int hw = 0, w4;
        const uint8_t *hd = ds2_skin_heading(&hw);      /* 32 high */
        px *cell;
        w4 = (hw + 3) & ~3;
        if (hd && hw > 0 && w4 <= 1024 - HEAD_X && (cell = calloc((size_t)w4 * 32, sizeof *cell))) {
            for (y = 0; y < 32; y++)
                memcpy(cell + (size_t)y * w4, hd + (size_t)y * hw * 4, (size_t)hw * 4);
            scr_dxt_encode(cell, w4, 32, GP(tex0), 1024, HEAD_X / 4, 480 / 4, 5);
            free(cell);
            *head_w = w4;
        }
    }
    ok = ja ? 2 : 1;
out:
    free(a);
    free(b);
    free(label);
    free(hint);
    return ok;
}

/* ── the layout ────────────────────────────────────────────────────── */

/* The layout at L checked; its page in *page. */
static int layout_is_options(uint32_t L, uint32_t *page)
{
    uint32_t pool, P, E, A;
    static const char *const elems[] = { "ControllerSetting", "ControllerSetting_Setumei",
                                         "ResetDefault", "ResetDefault_Setumei", "Exit", "Exit_Setumei" };
    static const char *const anims[] = { "Sel_ControllerSetting", "Flash_ControllerSetting",
                                         "UnSel_ControllerSetting" };
    int i;

    /* The counts first, and offsets inside a block of this size, before
     * anything is read through them: every screen's resource comes here. */
    if (rd32(L + 4) != 2 || rd32(L + 0xC) != N_SPR || rd32(L + 0x24) != 1
            || rd32(L + 0x28) >= 0x4000 || rd32(L + 0x2C) >= 0x4000 || rd32(L + rd32(L + 0x28)) >= 0x4000)
        return 0;
    pool = L + rd32(L + 0x2C);
    P = L + rd32(L + rd32(L + 0x28));
    if (rd32(P) >= 0x1000 || rd32(P + 8) >= 0x4000 || rd32(P + 0x18) >= 0x4000)
        return 0;
    if (!scr_name_is(pool, rd32(P), "OptionPage") || rd32(P + 4) != N_ELEM || rd32(P + 0xC) != 0
            || rd32(P + 0x14) != N_ANIM)
        return 0;
    E = P + rd32(P + 8);
    A = P + rd32(P + 0x18);
    for (i = 0; i < 6; i++)
        if (!scr_name_is(pool, rd32(E + 36 * (E_CTRL + i)), elems[i]))
            return 0;
    for (i = 0; i < 3; i++)
        if (!scr_name_is(pool, rd32(A + 12 * (A_CTRL + i)), anims[i]))
            return 0;
    /* The rows' items and links as this code knows them. */
    if ((rd32(E + 36 * E_CTRL + 20) & 0xFFFF) != 6 || (rd32(E + 36 * E_CTRL + 24) & 0xFFFF) != 2
            || rd32(E + 36 * E_RESET + 20) != 0xFFFE0008u)
        return 0;
    *page = P;
    return 1;
}

/* ── PcSettingPage ─────────────────────────────────────────────────── */

/* Sizes of its parts: per setting row, per plain row (MORE SETTINGS, EXIT)
 * and once, tracks and their list entries; the header, elements and
 * animation records besides. build_pc_page checks its end against it. */
static uint32_t pc_page_size(int nv, int np)
{
    return 0x20 + 36u * (uint32_t)DS2_PC_ELEMS(nv, np) + 12u * (uint32_t)(1 + 3 * (nv + np))
         + (uint32_t)nv * (480 + 4 * 22) + (uint32_t)np * (160 + 4 * 12) + 284 + 4 * 7;
}

/* The page at `at`, from the old layout's first page's elements at E0 (an
 * address): `nv` setting rows, MORE SETTINGS with `more`, EXIT. Its colours,
 * frames and distances are OPTIONS' own. Its end, or 0. */
static uint32_t build_pc_page(uint32_t D, uint32_t at, uint32_t E0, uint32_t nm_page, uint32_t nm, int nv, int more)
{
    const uint32_t grey = 0xFF808080u, white = 0xFFFFFFFFu, amber = 0xFFFFA800u;
    const uint32_t page = at, elem = page + 0x20;
    const int np = more ? 2 : 1, rows = nv + np, ne = DS2_PC_ELEMS(nv, np), na = 1 + 3 * rows;
    const uint32_t anim = elem + 36 * (uint32_t)ne;
    const int e_hint = DS2_PC_E_HINT(nv, np);
    out_t o = { D, anim + 12 * (uint32_t)na };
    uint32_t start[2 + 6 * DS2_PC_MAX_ROWS + 2 * 2 + 5], t[8], end, loop, again, hint_in, hint_move;
    int r, ns = 0, i;

    wr32(D + page, nm_page);
    wr32(D + page + 4, (uint32_t)ne);
    wr32(D + page + 8, elem - page);
    wr32(D + page + 0xC, 0);
    wr32(D + page + 0x10, 0);
    wr32(D + page + 0x14, (uint32_t)na);
    wr32(D + page + 0x18, anim - page);
    wr32(D + page + 0x1C, 0xFFFF0000u);                 /* animation 0 when it opens */

    /* The backdrop, the heading and the prompts: OPTIONS' own. */
    for (i = 0; i < 4; i++) {
        static const int k_from[4] = { 0, 1, N_ELEM - 2, N_ELEM - 1 };
        const int to = i < 2 ? i : e_hint + i - 1;
        memcpy(GP(D + elem + 36 * (uint32_t)to), GP(E0 + 36 * (uint32_t)k_from[i]), 36);
        wr32(D + elem + 36 * (uint32_t)to, nm);
    }
    wr32(D + elem + 36 + 4, (uint32_t)SPR_HEAD << 16);
    scr_elem(D + elem + 36 * (uint32_t)e_hint, nm, 2, 0, 1, 320, 391, amber & 0x00FFFFFFu, -1, 0, 0, -1, -1);

    end = scr_track(&o, 0, 0, 0, 0);
    loop = scr_track(&o, 1, 1, 0x16, 0);
    again = scr_track(&o, 2, 0, 0, 0);
    hint_in = scr_tween(&o, 6, e_hint, 15, amber & 0x00FFFFFFu, amber);
    hint_move = scr_tween(&o, 3, e_hint, 15, XY(220, 391), XY(320, 391));
    start[ns++] = scr_tween(&o, 3, 1, 20, XY(-40, 30), XY(40, 30));
    start[ns++] = scr_tween(&o, 6, 1, 12, 0, white);

    for (r = 0; r < rows; r++) {
        const int e = DS2_PC_E_ROW(nv, r), y = ROW_Y0 + ROW_OLD * r, in = 5 * (r + 1), a = DS2_PC_A_SEL(r);
        const int up = DS2_PC_E_ROW(nv, r ? r - 1 : rows - 1) - e, down = DS2_PC_E_ROW(nv, r + 1 < rows ? r + 1 : 0) - e;
        const uint32_t E = D + elem + 36 * (uint32_t)e;
        int n;

        if (r < nv) {
            scr_elem(E, nm, 2, 0, 0x22, 290, y + 3, grey, r, up, down, -1, a);
            scr_elem(E + 36, nm, 0, 0, 0x200, 297, y, grey, -1, 0, 0, e, -1);         /* the colon */
            scr_elem(E + 72, nm, 0, 1, 0x300, 332, y, white, -1, 0, 0, e, -1);        /* the arrows */
            scr_elem(E + 108, nm, 0, 2, 0x300, DS2_PC_VALUE_X + 22, y, white, -1, 0, 0, e, -1);
            scr_elem(E + 144, nm, 2, 0, 0x200, DS2_PC_VALUE_X, y + 3, grey, -1, 0, 0, e, -1);
            start[ns++] = scr_tween(&o, 3, e, (uint32_t)in, XY(240, y + 3), XY(290, y + 3));
            start[ns++] = scr_tween(&o, 3, e + 1, (uint32_t)in, XY(197, y), XY(297, y));
            start[ns++] = scr_tween(&o, 3, e + 4, (uint32_t)in, XY(195, y + 3), XY(DS2_PC_VALUE_X, y + 3));
            start[ns++] = scr_tween(&o, 6, e, (uint32_t)in, 0, grey);
            start[ns++] = scr_tween(&o, 6, e + 1, (uint32_t)in, 0, grey);
            start[ns++] = scr_tween(&o, 6, e + 4, (uint32_t)in, 0, grey);
        } else {
            scr_elem(E, nm, 2, 0, 0x21, 320, y + 3, grey, r == rows - 1 ? DS2_PC_ITEM_EXIT : DS2_PC_ITEM_MORE,
                     up, down, -1, a);
            start[ns++] = scr_tween(&o, 3, e, (uint32_t)in, XY(220, y + 3), XY(320, y + 3));
            start[ns++] = scr_tween(&o, 6, e, (uint32_t)in, 0, grey);
        }

        t[0] = hint_in;                                 /* selected */
        t[1] = hint_move;
        t[2] = scr_track(&o, 8, 2, (uint32_t)a + 1, 0xFFFFFFFFu);
        t[3] = end;
        scr_anim(&o, anim + 12 * (uint32_t)a, nm, t, 4);

        n = 0;                                          /* the flash; pc_page.c finds the arrows' by place */
        t[n++] = scr_tween(&o, 6, e, 15, white, 0xFF3CFF00u);
        if (r < nv) {
            t[n++] = scr_tween(&o, 6, e + 1, 15, white, amber);
            t[n++] = scr_tween(&o, 6, e + 4, 15, white, amber);
            t[n++] = scr_tween(&o, 3, e + 2, 7, XY(332, y), XY(312, y));
            t[n++] = scr_tween(&o, 3, e + 3, 7, XY(DS2_PC_VALUE_X + 22, y), XY(DS2_PC_VALUE_X + 42, y));
        }
        t[n++] = loop;
        t[n++] = again;
        scr_anim(&o, anim + 12 * (uint32_t)(a + 1), nm, t, n);

        n = 0;                                          /* no longer selected */
        t[n++] = scr_track(&o, 9, 2, (uint32_t)a + 1, 0xFFFFFFFFu);
        t[n++] = scr_tween(&o, 6, e, 1, amber, grey);
        if (r < nv) {
            t[n++] = scr_tween(&o, 6, e + 1, 1, amber, grey);
            t[n++] = scr_tween(&o, 6, e + 4, 1, amber, grey);
        }
        t[n++] = end;
        scr_anim(&o, anim + 12 * (uint32_t)(a + 2), nm, t, n);
    }

    start[ns++] = scr_tween(&o, 3, e_hint + 1, 15, XY(-30, 420), XY(35, 420));
    start[ns++] = scr_tween(&o, 6, e_hint + 1, 15, 0, white);
    start[ns++] = scr_tween(&o, 3, e_hint + 2, 15, XY(-100, 420), XY(105, 420));
    start[ns++] = scr_tween(&o, 6, e_hint + 2, 15, 0, white);
    start[ns++] = end;
    scr_anim(&o, anim, nm, start, ns);
    return o.at == page + pc_page_size(nv, np) ? o.at : 0;
}

/* Build the layout with the row at D, and PcSettingPage when `nv` (its
 * setting rows) is not 0 and there is room; its size, or 0 when it does not
 * fit in `room`. *page_size: PcSettingPage's, 0 without it. */
static uint32_t build_layout(uint32_t L, uint32_t P0, uint32_t D, uint32_t room, int head_w, int nv, int more,
                             uint32_t *page_size)
{
    static const char k_names[] = "PcSetting\0PcSetting_Setumei\0Sel_PcSetting\0Flash_PcSetting\0UnSel_PcSetting"
                                  "\0" DS2_PC_PAGE_NAME;
    const uint32_t pool_off = rd32(L + 0x2C), psize = scr_pool_size(L);
    const uint32_t p0 = P0 - L;                          /* the old page, as an offset */
    const uint32_t e0 = p0 + rd32(P0 + 8), a0 = p0 + rd32(P0 + 0x18);
    uint32_t at, spr, page, elem, anim, start_list, pool, pages, nm[6], i, k, y_pc;
    uint32_t start_new[2];

    if (pool_off + psize + 0x2000 > room)
        return 0;
    /* Everything before the pool as it was: the tracks and their lists stay
     * where they are, at the same offsets. */
    memcpy(GP(D), GP(L), pool_off);
    at = (pool_off + 3) & ~3u;

    /* The pictures, and the two new ones. */
    spr = at;
    memcpy(GP(D + spr), GP(L + rd32(L + 0x10)), N_SPR * 24);
    {
        /* Without a heading of its own the page is headed by the row's label. */
        const uint32_t hx = head_w ? HEAD_X : 0, hw = head_w ? (uint32_t)head_w : 300;
        const uint32_t k_new[3][6] = {
            { 0, 0u | 3840u << 16, 1200u | 4080u << 16, 300u | 30u << 16, 0, 1 },
            { 1, 0u | 3072u << 16, 4096u | 3328u << 16, 512u | 32u << 16, 0, 1 },
            { 0, 4 * hx | 3840u << 16, 4 * (hx + hw) | 4080u << 16, hw | 30u << 16, 0, 1 },
        };
        for (i = 0; i < 3; i++)
            for (k = 0; k < 6; k++)
                wr32(D + spr + 24 * (N_SPR + i) + 4 * k, k_new[i][k]);
    }
    wr32(D + 0x0C, N_SPR + 3);
    wr32(D + 0x10, spr);
    at = spr + 24 * (N_SPR + 3);
    pages = at;                                        /* the pages list: this one and PcSettingPage */
    at += 8;

    /* The page: its header, then 48 elements, then 31 animations. */
    page = at;
    memcpy(GP(D + page), GP(L + p0), 0x20);
    elem = page + 0x20;
    anim = elem + 36 * (N_ELEM + 2);
    wr32(D + page + 4, N_ELEM + 2);
    wr32(D + page + 8, elem - page);
    wr32(D + page + 0x14, N_ANIM + 3);
    wr32(D + page + 0x18, anim - page);
    wr32(D + 0x28, pages);
    wr32(D + pages, page);
    wr32(D + pages + 4, 0);
    at = anim + 12 * (N_ANIM + 3);

    /* The string pool last, the new names after the old. */
    for (i = 0, k = 0; i < 6; i++) {
        nm[i] = psize + k;
        k += (uint32_t)strlen(k_names + k) + 1;
    }

    /* The elements, the rows below CONTROLLER SETTING one row down, its
     * down link and RESET TO DEFAULT's up link to the new row. */
    memcpy(GP(D + elem), GP(L + e0), 36 * N_ELEM);
    for (i = 0; i < N_ELEM; i++) {
        uint32_t w3 = rd32(D + elem + 36 * i + 12);
        wr32(D + elem + 36 * i + 12, (w3 & 0xFFFF0000u) | remap_y(w3 & 0xFFFF));
    }
    y_pc = ROW_Y0 + ROW_NEW * PC_ROW;
    {
        uint32_t c = D + elem + 36 * E_CTRL, r = D + elem + 36 * E_RESET;
        uint32_t n = D + elem + 36 * E_PC, h = D + elem + 36 * (E_PC + 1);
        wr32(c + 24, (rd32(c + 24) & 0xFFFF0000u) | (uint16_t)(E_PC - E_CTRL));
        wr32(r + 20, (uint32_t)(uint16_t)(E_PC - E_RESET) << 16 | (rd32(r + 20) & 0xFFFF));
        memcpy(GP(n), GP(c), 36);
        wr32(n + 0, nm[0]);
        wr32(n + 4, (uint32_t)SPR_LABEL << 16);
        wr32(n + 12, (rd32(c + 12) & 0xFFFF0000u) | y_pc);
        wr32(n + 20, (uint32_t)(uint16_t)(E_CTRL - E_PC) << 16 | DS2_OPTIONS_PC_ITEM);
        wr32(n + 24, (rd32(L + e0 + 36 * E_CTRL + 24) & 0xFFFF0000u) | (uint16_t)(E_RESET - E_PC));
        wr32(n + 32, (uint32_t)(A_PC + 2) << 16 | A_PC);
        memcpy(GP(h), GP(c + 36), 36);
        wr32(h + 0, nm[1]);
        wr32(h + 4, (uint32_t)SPR_HINT << 16);
    }

    /* The old animations at their new records: each list's entries (from
     * the record) follow the record; the rows' moves follow their rows. */
    for (i = 0; i < N_ANIM; i++) {
        uint32_t ro = a0 + 12 * i, rn = anim + 12 * i;
        uint32_t nt = rd32(L + ro + 4), list = ro + rd32(L + ro + 8);
        wr32(D + rn, rd32(L + ro));
        wr32(D + rn + 4, nt);
        wr32(D + rn + 8, list - rn);
        for (k = 0; k < nt; k++) {
            uint32_t t = ro + rd32(L + list + 4 * k);   /* the track, as an offset */
            wr32(D + list + 4 * k, t - rn);
            if (rd32(D + t) == 3) {
                uint32_t f = rd32(D + t + 24), to = rd32(D + t + 28);
                wr32(D + t + 24, remap_y(f >> 16) << 16 | (f & 0xFFFF));
                wr32(D + t + 28, remap_y(to >> 16) << 16 | (to & 0xFFFF));
            }
            /* Start: RESET TO DEFAULT and EXIT come in one step later. */
            if (i == 0 && (rd32(D + t) == 3 || rd32(D + t) == 6)
                    && (rd32(D + t + 8) == E_RESET || rd32(D + t + 8) == E_EXIT))
                wr32(D + t + 20, rd32(D + t + 20) + 5);
        }
    }

    /* Start's list again, with the row's slide and fade (CONTROLLER
     * SETTING's, ending where RESET TO DEFAULT's did) before its end. */
    {
        uint32_t ro = a0, rn = anim, nt = rd32(L + ro + 4), list = ro + rd32(L + ro + 8);
        uint32_t last = ro + rd32(L + list + 4 * (nt - 1)), n = 0;

        for (k = 0; k < nt; k++) {
            uint32_t t = ro + rd32(L + list + 4 * k);
            if ((rd32(D + t) == 3 || rd32(D + t) == 6) && rd32(D + t + 8) == E_CTRL && n < 2) {
                start_new[n] = at;
                memcpy(GP(D + at), GP(D + t), 32);
                wr32(D + at + 8, E_PC);
                wr32(D + at + 20, rd32(D + t + 20) + 5);
                if (rd32(D + at) == 3) {
                    wr32(D + at + 24, y_pc << 16 | (rd32(D + at + 24) & 0xFFFF));
                    wr32(D + at + 28, y_pc << 16 | (rd32(D + at + 28) & 0xFFFF));
                }
                at += 32;
                n++;
            }
        }
        if (n != 2 || rd32(D + last) != 0)
            return 0;
        start_list = at;
        for (k = 0; k + 1 < nt; k++)
            wr32(D + start_list + 4 * k, rd32(D + list + 4 * k));
        wr32(D + start_list + 4 * (nt - 1), start_new[0] - rn);
        wr32(D + start_list + 4 * nt, start_new[1] - rn);
        wr32(D + start_list + 4 * (nt + 1), last - rn);
        wr32(D + rn + 4, nt + 2);
        wr32(D + rn + 8, start_list - rn);
        at = start_list + 4 * (nt + 2);
    }

    /* Sel_, Flash_ and UnSel_PcSetting: CONTROLLER SETTING's three, on the
     * new elements and starting and stopping the new Flash_. */
    for (i = 0; i < 3; i++) {
        uint32_t ro = a0 + 12 * (A_CTRL + i), rn = anim + 12 * (A_PC + i);
        uint32_t nt = rd32(L + ro + 4), list = ro + rd32(L + ro + 8), nl = at;
        wr32(D + rn, nm[2 + i]);
        wr32(D + rn + 4, nt);
        wr32(D + rn + 8, nl - rn);
        at = nl + 4 * nt;
        for (k = 0; k < nt; k++) {
            uint32_t t = ro + rd32(L + list + 4 * k);
            wr32(D + nl + 4 * k, at - rn);
            at += scr_copy_track(D + at, L + t, E_CTRL, 2, E_PC - E_CTRL, A_CTRL + 1, A_PC - A_CTRL);
        }
    }

    *page_size = 0;
    if (nv > 0 && nv <= DS2_PC_MAX_ROWS
            && at + pc_page_size(nv, more ? 2 : 1) + psize + sizeof k_names <= room) {
        uint32_t e = build_pc_page(D, at, L + e0, nm[5], nm[0], nv, more);
        if (e) {
            wr32(D + 0x24, 2);
            wr32(D + pages + 4, at);
            *page_size = e - at;
            at = e;
        }
    }

    pool = at;
    if (pool + psize + sizeof k_names > room)
        return 0;
    memcpy(GP(D + pool), GP(L + pool_off), psize);
    memcpy(GP(D + pool + psize), k_names, sizeof k_names);
    wr32(D + 0x2C, pool);
    return pool + psize + (uint32_t)sizeof k_names;
}

int ds2_options_row_patch(uint32_t res)
{
    uint32_t list, L, tex0, tex1, P, D, size, page_size = 0;
    int art, head_w = 0, nv, more = 0;

    if (!scr_open(res, &list, &L) || !layout_is_options(L, &P))
        return 0;
    tex0 = scr_texture(rd32(list + 4), SCR_TEX_1024x512_DXT5);
    tex1 = scr_texture(rd32(list + 8), SCR_TEX_512x512_DXT1);
    if (!tex0 || !tex1) {
        fprintf(stderr, LOGP "Options.xpr: textures not as expected; no PC SETTING row\n");
        return 0;
    }
    art = draw_pictures(tex0, tex1, &head_w);
    if (!art)
        return 0;
    /* After the hint's rows and a blank block row (so that filtering at the
     * hint's lower edge reads nothing of it): rows 420 to 511 of Help.tga. */
    D = tex1 + 105 * 128 * 8;
    nv = ds2_pc_page_plan(&more);
    size = build_layout(L, P, D, 23 * 128 * 8, head_w, nv, more, &page_size);
    if (!size) {
        fprintf(stderr, LOGP "Options.xpr: the layout did not fit; no PC SETTING row\n");
        return 0;
    }
    if (!page_size && !ds2_pc_setting_overlay()) {
        fprintf(stderr, LOGP "Options.xpr: no room for the settings page and no overlay; no PC SETTING row\n");
        return 0;
    }
    wr32(list, D);
    fprintf(stderr, LOGP "OPTIONS: PC SETTING row added (%s hint; layout %u bytes at 0x%08X; its page %u, %d settings%s, %s heading)\n",
            art == 2 ? "Japanese" : "English", size, D, page_size, page_size ? nv : 0,
            page_size && more ? " and MORE SETTINGS" : "", head_w ? "its own" : "the row's");
    return 1;
}
