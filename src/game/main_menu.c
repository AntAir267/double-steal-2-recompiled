/*
 * main_menu.c - QUIT GAME, a seventh row of the game's own main menu. The
 * menu's EXIT goes back to the title screen, and nothing in the game ends
 * it: on the console the player switched it off.
 *
 * The menu is data like OPTIONS (screen_res.h): data\Screen\MainMenu.xpr
 * holds a layout of two pages, MainMenuPage and SurePage ("Are you sure?"),
 * and two DXT textures, MainMenu.tga (1024x512 DXT5: the rows' labels, the
 * arrows, the backdrop with the rows' boxes) and Help.tga (512x256 DXT1: the
 * hint lines, English or Japanese). When the resource is about to parse its
 * layout (sub_000EB7A0, recomp_hooks.c) a copy with the row is made and
 * parsed instead. The rows are 40 lines apart from 89 on, and the seventh
 * place, under EXIT, is free: nothing else moves.
 *
 * All of it is made at run time from the player's own copy (nothing of it is
 * in this repository): the box is the sixth one's blocks copied down the
 * backdrop, the label is cut from the menu's lettering (O of OPTIONS with
 * the foot of an I as its tail for the Q, U of DUEL MODE, a row the game
 * does not show, IT of EXIT, GAME of PLAY GAME), and the hint, "Close the
 * game", from the other hints. The Japanese hints have no such words, so
 * there it is written in the game's text font (skin.c). They go in the
 * textures' empty parts, the new layout after them.
 *
 * A on the row asks as EXIT does: the same page, the same sound, NO back to
 * the menu. YES fades the screen out, and where EXIT then goes to the title,
 * this ends the program. The game writes its saves inside its main thread's
 * own step (0x00020FD0) [verified: decompiled, its callers], so none is
 * being written when the menu's step asks to end.
 */
#include "main_menu.h"
#include "screen_res.h"
#include "settings.h"
#include "skin.h"

#include <stdio.h>
#include <stdlib.h>

#define LOGP "[DS2] "

/* What this layout is (anything else is left alone). */
#define N_SPR     23
#define N_ELEM    28
#define N_ANIM    19
#define E_FIRST   2                   /* MissionMode, PLAY GAME */
#define E_EXIT    22                  /* then its two arrows and its hint */
#define A_EXIT    16                  /* Sel_, Flash_, UnSel_Exit */

/* What is added: two pictures, four elements, three animations. */
#define SPR_LABEL N_SPR               /* 23: the label, MainMenu.tga (0, 452)-(300, 480) */
#define SPR_HINT  (N_SPR + 1)         /* 24: the hint, Help.tga (0, 224)-(512, 256) */
#define E_QUIT    N_ELEM              /* 28; 29, 30 its arrows, 31 its hint */
#define A_QUIT    N_ANIM              /* 19 Sel_, 20 Flash_, 21 UnSel_Quit */

#define ROW_PITCH 40
#define ROW_Y     (289 + ROW_PITCH)   /* EXIT is at 289 */
#define LABEL_Y   452                 /* in the texture; 28 rows, where a label's cell has 30: its rows 2 to 29 */
#define LABEL_H   28
#define LABEL_CUT 2
#define HINT_Y    224
#define LAYOUT_Y  484                 /* a block row after the backdrop (to 480), so that filtering at its edge reads none of it */

/* ── the pictures ──────────────────────────────────────────────────── */

/* The label's cuts on the letters' slant, per row of a 30-row cell: the last
 * column of the O of OPTIONS, the first and last of the U of DUEL MODE, the
 * first of the I of EXIT. */
#define R6(a)  a, a, a, a, a, a
#define R3(a)  a, a, a
static const unsigned short k_o_right[30] = { R6(114), R6(114), R6(113), R6(112), R6(112) };
static const unsigned short k_u_left[30]  = { R6(95), R6(95), R3(95), R6(94), R3(93), R6(94) };
static const unsigned short k_u_right[30] = { R6(113), R6(113), R3(112), R6(111), 110, R6(111), 111, 111 };
static const unsigned short k_i_left[30]  = { R6(156), R3(156), 156, 155, R6(154), R3(154), R6(153), R3(153), 153 };

static const piece k_label[] = {
    { 120, 30,  94,   0, -14, -LABEL_CUT, NULL, k_o_right },
    {  60, 30,   0,   0,   4, -LABEL_CUT, k_u_left, k_u_right },
    { 210, 30,   0, 181, -38, -LABEL_CUT, k_i_left, NULL },
    {  30, 30, 151, 226,  -4, -LABEL_CUT, NULL, NULL },
    { 230,  6,   0, 160, -60, 21, k_i_left + 20, NULL },    /* the Q's tail: the I's last rows, one lower */
};

/* "Close the game": C of Check, l of files, o of Follow, s and e of the
 * same line as C, the, game of Set game options; the hints' own spacing. */
static const piece k_hint_en[] = {
    { 160, 32, 125, 141,  49, 0, NULL, NULL },
    { 160, 32, 223, 227, -32, 0, NULL, NULL },
    {   0, 32, 179, 191,  18, 0, NULL, NULL },
    { 160, 32, 265, 276, -55, 0, NULL, NULL },
    { 160, 32, 153, 165,  69, 0, NULL, NULL },
    {   0, 32, 120, 154, 121, 0, NULL, NULL },
    {  96, 32, 206, 263,  74, 0, NULL, NULL },
};
/* "End the game", in the text font. */
static const unsigned short k_hint_ja[] = { 0x30B2, 0x30FC, 0x30E0, 0x3092, 0x7D42, 0x4E86, 0x3059, 0x308B };

/* 0 when the textures are not the ones expected, else 1, or 2 with the
 * Japanese hint. */
static int draw_pictures(uint32_t tex0, uint32_t tex1)
{
    px *a = scr_dxt_decode(GP(tex0), 1024, 512, 5), *b = scr_dxt_decode(GP(tex1), 512, 256, 1);
    px *label = calloc(304 * LABEL_H, sizeof *label), *hint = calloc(512 * 32, sizeof *hint);
    int ok = 0, ja, i, y;

    if (!a || !b || !label || !hint)
        goto out;
    /* Where the box, the label, the layout and the hint go must be empty,
     * and what they are cut from not. */
    if (!scr_empty(a, 1024, 476, 324, 936, 364) || !scr_empty(a, 1024, 0, 450, 384, 480)
            || !scr_empty(a, 1024, 0, 480, 1024, 512) || !scr_empty(b, 512, 0, HINT_Y, 512, 256)
            || scr_empty(a, 1024, 476, 284, 936, 324) || scr_empty(a, 1024, 0, 60, 300, 90)
            || scr_empty(a, 1024, 0, 210, 300, 240) || scr_empty(b, 512, 0, 160, 512, 192)) {
        fprintf(stderr, LOGP "MainMenu.xpr: its pictures are not the ones expected; no QUIT GAME row\n");
        goto out;
    }
    ja = scr_empty(b, 512, 0, 32, 512, 64);         /* the hint of DUEL MODE, in the English one only */
    for (y = 284 / 4; y < 324 / 4; y++)
        memcpy(GP(tex0) + ((size_t)(y + ROW_PITCH / 4) * 256 + 476 / 4) * 16,
               GP(tex0) + ((size_t)y * 256 + 476 / 4) * 16, (936 - 476) / 4 * 16);
    for (i = 0; i < (int)(sizeof k_label / sizeof k_label[0]); i++)
        scr_put(label, 304, LABEL_H, a, 1024, &k_label[i]);
    if (ja)
        ds2_skin_text(k_hint_ja, (int)(sizeof k_hint_ja / sizeof k_hint_ja[0]), (uint8_t *)hint, 512, 32, 24);
    else
        for (i = 0; i < (int)(sizeof k_hint_en / sizeof k_hint_en[0]); i++)
            scr_put(hint, 512, 32, b, 512, &k_hint_en[i]);
    scr_dxt_encode(label, 304, LABEL_H, GP(tex0), 1024, 0, LABEL_Y / 4, 5);
    scr_dxt_encode(hint, 512, 32, GP(tex1), 512, 0, HINT_Y / 4, 1);
    ok = ja ? 2 : 1;
out:
    free(a);
    free(b);
    free(label);
    free(hint);
    return ok;
}

/* ── the layout ────────────────────────────────────────────────────── */

/* The layout at L checked; its first page in *page. */
static int layout_is_main_menu(uint32_t L, uint32_t *page)
{
    static const char *const elems[] = { "Exit", "Exit_Arrow", "Exit_Arrow_L", "Exit_Setumei" };
    static const char *const anims[] = { "Sel_Exit", "Flash_Exit", "UnSel_Exit" };
    uint32_t pool, P, E, A;
    int i;

    /* The counts first, and offsets inside a block of this size, before
     * anything is read through them: every screen's resource comes here. */
    if (rd32(L + 4) != 2 || rd32(L + 0xC) != N_SPR || rd32(L + 0x24) != 2
            || rd32(L + 0x28) >= 0x4000 || rd32(L + 0x2C) >= 0x4000 || rd32(L + rd32(L + 0x28)) >= 0x4000)
        return 0;
    pool = L + rd32(L + 0x2C);
    P = L + rd32(L + rd32(L + 0x28));
    if (rd32(P) >= 0x1000 || rd32(P + 8) >= 0x4000 || rd32(P + 0x18) >= 0x4000)
        return 0;
    if (!scr_name_is(pool, rd32(P), "MainMenuPage") || rd32(P + 4) != N_ELEM || rd32(P + 0xC) != 0
            || rd32(P + 0x14) != N_ANIM)
        return 0;
    E = P + rd32(P + 8);
    A = P + rd32(P + 0x18);
    for (i = 0; i < 4; i++)
        if (!scr_name_is(pool, rd32(E + 36 * (E_EXIT + i)), elems[i]))
            return 0;
    for (i = 0; i < 3; i++)
        if (!scr_name_is(pool, rd32(A + 12 * (A_EXIT + i)), anims[i]))
            return 0;
    /* EXIT's place, item and links, and the first row's link up to it. */
    if ((rd32(E + 36 * E_EXIT + 12) & 0xFFFF) != ROW_Y - ROW_PITCH
            || (rd32(E + 36 * E_EXIT + 20) & 0xFFFF) != DS2_MENU_EXIT_ITEM
            || (rd32(E + 36 * E_EXIT + 24) & 0xFFFF) != (uint16_t)(E_FIRST - E_EXIT)
            || rd32(E + 36 * E_FIRST + 20) >> 16 != E_EXIT - E_FIRST)
        return 0;
    *page = P;
    return 1;
}

static void set_lo(uint32_t a, int v) { wr32(a, (rd32(a) & 0xFFFF0000u) | (uint16_t)v); }
static void set_hi(uint32_t a, int v) { wr32(a, (rd32(a) & 0xFFFFu) | (uint32_t)(uint16_t)v << 16); }

/* A move's two places, by dx and dy. */
static void shift_move(uint32_t t, int dx, int dy)
{
    int k;
    for (k = 24; k <= 28; k += 4) {
        const uint32_t v = rd32(t + k);
        wr32(t + k, XY((int)(v & 0xFFFF) + dx, (v >> 16) + (uint32_t)dy));
    }
}

/* Build the layout with the row at D; its size, or 0 when it does not fit in
 * `room` or is not as expected. SurePage and every track stay where they
 * are, at the same offsets. */
static uint32_t build_layout(uint32_t L, uint32_t P0, uint32_t D, uint32_t room)
{
    static const char k_names[] = "Quit\0Quit_Arrow\0Quit_Arrow_L\0Quit_Setumei\0Sel_Quit\0Flash_Quit\0UnSel_Quit";
    static const uint32_t k_new[2][6] = {
        { 0, 0u | (4u * 2 * LABEL_Y) << 16, 1200u | (4u * 2 * (LABEL_Y + LABEL_H)) << 16, 300u | (uint32_t)LABEL_H << 16, 0, 1 },
        { 1, 0u | (4u * 4 * HINT_Y) << 16, 4096u | (4u * 4 * (HINT_Y + 32)) << 16, 512u | 32u << 16, 0, 1 },
    };
    const uint32_t pool_off = rd32(L + 0x2C), psize = scr_pool_size(L);
    const uint32_t p0 = P0 - L;                          /* the old page, as an offset */
    const uint32_t e0 = p0 + rd32(P0 + 8), a0 = p0 + rd32(P0 + 0x18);
    uint32_t at, spr, pages, page, elem, anim, pool, nm[7], i, k, n;
    int arrow_dx[2];                                     /* from EXIT's, to stand as far apart as PLAY GAME's, a label as wide */

    if (pool_off + psize + 0x1000 > room)
        return 0;
    memcpy(GP(D), GP(L), pool_off);
    at = (pool_off + 3) & ~3u;

    spr = at;                                            /* the pictures, and the two new ones */
    memcpy(GP(D + spr), GP(L + rd32(L + 0x10)), N_SPR * 24);
    memcpy(GP(D + spr + N_SPR * 24), k_new, sizeof k_new);
    wr32(D + 0x0C, N_SPR + 2);
    wr32(D + 0x10, spr);
    pages = spr + 24 * (N_SPR + 2);
    page = pages + 8;
    wr32(D + 0x28, pages);
    wr32(D + pages, page);
    wr32(D + pages + 4, rd32(L + rd32(L + 0x28) + 4));   /* SurePage where it was */

    memcpy(GP(D + page), GP(L + p0), 0x20);
    elem = page + 0x20;
    anim = elem + 36 * (N_ELEM + 4);
    wr32(D + page + 4, N_ELEM + 4);
    wr32(D + page + 8, elem - page);
    wr32(D + page + 0x14, N_ANIM + 3);
    wr32(D + page + 0x18, anim - page);
    at = anim + 12 * (N_ANIM + 3);

    for (i = 0, k = 0; i < 7; i++) {                     /* the new names, after the old in the pool */
        nm[i] = psize + k;
        k += (uint32_t)strlen(k_names + k) + 1;
    }

    /* The elements: EXIT's four again one row down, and the links EXIT -
     * QUIT GAME - PLAY GAME, both ways. */
    memcpy(GP(D + elem), GP(L + e0), 36 * N_ELEM);
    memcpy(GP(D + elem + 36 * E_QUIT), GP(L + e0 + 36 * E_EXIT), 36 * 4);
    {
        const uint32_t q = D + elem + 36 * E_QUIT;
        for (i = 0; i < 4; i++)
            wr32(q + 36 * i, nm[i]);
        set_hi(q + 4, SPR_LABEL);
        set_lo(q + 12, ROW_Y + LABEL_CUT);
        set_lo(q + 20, DS2_MENU_QUIT_ITEM);
        set_hi(q + 20, E_EXIT - E_QUIT);
        set_lo(q + 24, E_FIRST - E_QUIT);
        set_lo(q + 32, A_QUIT);
        set_hi(q + 32, A_QUIT + 2);
        for (i = 1; i < 3; i++) {                        /* the arrows */
            const uint32_t like = rd32(L + e0 + 36 * (E_FIRST + i) + 8) >> 16;
            arrow_dx[i - 1] = (int)like - (int)(rd32(q + 36 * i + 8) >> 16);
            set_hi(q + 36 * i + 8, (int)like);
            set_lo(q + 36 * i + 12, ROW_Y);
            set_hi(q + 36 * i + 28, E_QUIT);
        }
        set_hi(q + 36 * 3 + 4, SPR_HINT);
        set_lo(D + elem + 36 * E_EXIT + 24, E_QUIT - E_EXIT);
        set_hi(D + elem + 36 * E_FIRST + 20, E_QUIT - E_FIRST);
    }

    /* The old animations at their new records: each list's entries (from
     * the record) follow the record. */
    for (i = 0; i < N_ANIM; i++) {
        const uint32_t ro = a0 + 12 * i, rn = anim + 12 * i, list = ro + rd32(L + ro + 8);
        n = rd32(L + ro + 4);
        wr32(D + rn, rd32(L + ro));
        wr32(D + rn + 4, n);
        wr32(D + rn + 8, list - rn);
        for (k = 0; k < n; k++)
            wr32(D + list + 4 * k, ro + rd32(L + list + 4 * k) - rn);
    }

    /* Start's list again, EXIT's slide and fade followed by the row's, which
     * end one step (5 frames) later. */
    {
        const uint32_t ro = a0, rn = anim, list = ro + rd32(L + ro + 8);
        uint32_t mine[2], to, exits = 0;

        n = rd32(L + ro + 4);
        for (k = 0; k < n; k++) {
            const uint32_t t = ro + rd32(L + list + 4 * k), type = rd32(L + t);
            if ((type != 3 && type != 6) || rd32(L + t + 8) != E_EXIT)
                continue;
            if (exits == 2)
                return 0;
            mine[exits++] = at;
            scr_copy_track(D + at, L + t, E_EXIT, 1, E_QUIT - E_EXIT, -1, 0);
            wr32(D + at + 20, rd32(D + at + 20) + 5);
            if (type == 3)
                shift_move(D + at, 0, ROW_PITCH + LABEL_CUT);
            at += 32;
        }
        if (exits != 2)
            return 0;
        wr32(D + rn + 4, n + 2);
        wr32(D + rn + 8, at - rn);
        for (k = 0, to = at, exits = 0; k < n; k++) {
            const uint32_t t = ro + rd32(L + list + 4 * k), type = rd32(L + t);
            wr32(D + to, t - rn);
            to += 4;
            if ((type == 3 || type == 6) && rd32(L + t + 8) == E_EXIT && ++exits == 2) {
                wr32(D + to, mine[0] - rn);
                wr32(D + to + 4, mine[1] - rn);
                to += 8;
            }
        }
        at = to;
    }

    /* Sel_, Flash_ and UnSel_Quit: EXIT's three, on the new elements and
     * starting and stopping the new Flash_; the arrows' moves with them. */
    for (i = 0; i < 3; i++) {
        const uint32_t ro = a0 + 12 * (A_EXIT + i), rn = anim + 12 * (A_QUIT + i);
        const uint32_t list = ro + rd32(L + ro + 8), nl = at;
        n = rd32(L + ro + 4);
        wr32(D + rn, nm[4 + i]);
        wr32(D + rn + 4, n);
        wr32(D + rn + 8, nl - rn);
        at = nl + 4 * n;
        for (k = 0; k < n; k++) {
            const uint32_t t = D + at;
            wr32(D + nl + 4 * k, at - rn);
            at += scr_copy_track(t, L + ro + rd32(L + list + 4 * k), E_EXIT, 4, E_QUIT - E_EXIT, A_EXIT + 1, A_QUIT - A_EXIT);
            if (rd32(t) == 3 && (rd32(t + 8) == E_QUIT + 1 || rd32(t + 8) == E_QUIT + 2))
                shift_move(t, arrow_dx[rd32(t + 8) - (E_QUIT + 1)], ROW_PITCH);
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

int ds2_main_menu_patch(uint32_t res)
{
    uint32_t list, L, P, tex0, tex1, D, size;
    int art;

    if (!scr_open(res, &list, &L) || !layout_is_main_menu(L, &P))
        return 0;
    tex0 = scr_texture(rd32(list + 4), SCR_TEX_1024x512_DXT5);
    tex1 = scr_texture(rd32(list + 8), SCR_TEX_512x256_DXT1);
    if (!tex0 || !tex1) {
        fprintf(stderr, LOGP "MainMenu.xpr: textures not as expected; no QUIT GAME row\n");
        return 0;
    }
    art = draw_pictures(tex0, tex1);
    if (!art)
        return 0;
    D = tex0 + LAYOUT_Y / 4 * 256 * 16;
    size = build_layout(L, P, D, (512 - LAYOUT_Y) / 4 * 256 * 16);
    if (!size) {
        fprintf(stderr, LOGP "MainMenu.xpr: the layout did not fit; no QUIT GAME row\n");
        return 0;
    }
    wr32(list, D);
    fprintf(stderr, LOGP "MAIN MENU: QUIT GAME row added (%s hint; layout %u bytes at 0x%08X)\n",
            art == 2 ? "Japanese" : "English", size, D);
    return 1;
}

/* ── the question and the end ──────────────────────────────────────── */

/* The menu's owner (MainMenuPages, its step 0x00103950) [verified:
 * decompiled]: +0x40 the state: 1 the menu, 9 and 10 "Are you sure?" made and
 * asked, 0xB answered YES and faded out; +0x3C 1 when it is done, +0x38 with
 * what: 2 the title screen. */
static uint32_t s_asked;              /* the owner asking for QUIT GAME, 0 none */

void ds2_main_menu_quit_asked(uint32_t owner)
{
    s_asked = owner;
    fprintf(stderr, "[MAIN MENU] QUIT GAME: are you sure?\n");
}

void ds2_main_menu_step(uint32_t owner)
{
    static int ended;

    if (!s_asked || owner != s_asked)
        return;
    if (rd32(owner + 0x40) == 1) {
        s_asked = 0;
        fprintf(stderr, "[MAIN MENU] QUIT GAME: no\n");
    } else if (rd32(owner + 0x40) == 0xB && GP(owner)[0x3C] && rd32(owner + 0x38) == 2) {
        GP(owner)[0x3C] = 0;          /* not to the title: the screen stays black until the window closes */
        if (!ended) {
            ended = 1;
            ds2_quit_game("the main menu's QUIT GAME");
        }
    }
}
