/*
 * pc_page.c - PC SETTING, this port's settings as a page of the game's own
 * OPTIONS screen. options_row.c puts the page's layout beside OPTIONS' own;
 * here are its rows and what the pad does on it.
 *
 * The page is one more OptionsScreen object of the game's (0x54 bytes, ctor
 * 0x0010A430), made from the page "PcSettingPage" and kept where the owner
 * keeps OPTIONS (OptionPages, +0x24, state 1), so the game steps, draws,
 * fades and deletes it as its own. Its slots for left and right, A and B and
 * for drawing are the class's, wrapped in recomp_hooks.c, which come here
 * when the object's page is ours (its layout's name says so, since an object
 * can be made at an address another had).
 *
 * The owner's state machine [verified: disassembly of 0x0010AB80]: +0x1C is
 * the state to go to once the screen has faded out (+0x20 = 2), +0x18 the
 * state now. 0 makes OPTIONS, 1 runs it, 2 and 3 are CONTROLLER SETTING, 4
 * leaves; one over 4 is stored and nothing else happens. So PC SETTING fades
 * to state 5, and the owner's step (ds2_pc_page_step) then makes the page
 * and sets 1; going back is state 0, as from CONTROLLER SETTING, with +0x30
 * the item OPTIONS opens on.
 *
 * The buttons are OPTIONS' own: left and right change a row, stopping at the
 * ends; A (Start) on any row keeps the changes and goes back; B (Back) puts
 * them back. What a setting is called to do, its values and steps, whether
 * this PC has it and what waits for a restart are the toolkit's
 * (xbox_settings_rows.h, which the overlay's rows read too).
 *
 * A setting added later: one line in k_rows. The first DS2_PC_MAX_ROWS that
 * are offered show, in its order.
 */
#include "pc_page.h"
#include "options_row.h"
#include "settings.h"

#include <stdio.h>
#include <string.h>

#include "recomp_types.h"

#if defined(XBOXRECOMP_HAVE_OVERLAY) && defined(__has_include)
#if __has_include("xbox_settings_rows.h")
#include "xbox_settings.h"
#include "xbox_settings_rows.h"
#endif
#endif

#ifdef XBOX_SETTINGS_HAS_ROWS

extern void sub_0011ABBA(void);         /* operator new(size), cdecl */
extern void sub_0010A430(void);         /* OptionsScreen ctor(reload volumes) */
extern void sub_0010A490(void);         /* and its deleting dtor(1), the class's slot 0 */
extern void sub_00110330(void);         /* UIElementList_TryCreate(page, resource, name, owner, item) */
extern void sub_0010FE80(void);         /* the fade's start(to, seconds, from now) */
extern void sub_000E9F20(void);         /* a text element's set(char *) */
extern void sub_000E9F00(void);         /* a text element's extent(float *w, float *h) */
extern void sub_0008B960(void);         /* the menu sound player's play */

#define SND_CONFIRM 0x2001u
#define SND_CANCEL  0x2002u
#define SND_CURSOR  0x2003u

/* ── the rows ──────────────────────────────────────────────────────── */

static const char *const k_area[] = { "WHOLE FRAME", "GAME PICTURE", NULL };

/* `values`: words of our own where the toolkit's or the title's are too long
 * for the space (about 190 of the screen's 640 pixels). */
static const struct { const char *key, *label; const char *const *values; } k_rows[] = {
    { "display.aspect",        "ASPECT RATIO",     NULL },
    { "display.hdtv",          "VIDEO MODE",       NULL },
    { "graphics.render_scale", "RESOLUTION",       NULL },
    { "graphics.aa",           "ANTIALIASING",     NULL },
    { "graphics.aniso",        "TEXTURE FILTER",   NULL },
    { "game.frame_rate",       "FRAME RATE",       NULL },
    { "game.engine_vibration", "ENGINE VIBRATION", NULL },
    /* Only where one of those isn't offered. */
    { "display.frame_pacing",  "FRAME PACING",     NULL },     /* a window's only */
    { "display.crop",          "PICTURE AREA",     k_area },
    { "display.fullscreen",    "FULLSCREEN",       NULL },
    { "game.skip_intro",       "SKIP LOGO MOVIE",  NULL },
};
#define N_ALL ((int)(sizeof k_rows / sizeof k_rows[0]))

static int s_row[DS2_PC_MAX_ROWS];      /* the rows shown: k_rows' index */
static xs_id s_id[DS2_PC_MAX_ROWS];
static int s_n, s_more;                 /* as the last layout was built */
static xbox_settings_edit s_edit;       /* what B goes back to */
static int s_edit_again;                /* the overlay was opened from here */
static int s_hint_row = -1;             /* the row the hint is for */
static char s_value[DS2_PC_MAX_ROWS][64], s_hint[128];  /* the words shown */

int ds2_pc_page_can(void) { return 1; }

int ds2_pc_page_plan(int *more)
{
    int i;

    s_n = 0;
    for (i = 0; i < N_ALL && s_n < DS2_PC_MAX_ROWS; i++) {
        xs_id id = xbox_SettingFind(k_rows[i].key);
        if (id == XS_COUNT || !xbox_SettingRowOffered(id))
            continue;
        s_row[s_n] = i;
        s_id[s_n++] = id;
    }
    *more = s_more = xbox_OverlayAvailable();
    return s_n;
}

/* ── calls into the game ───────────────────────────────────────────── */

static void play(uint32_t sound)
{
    PUSH32(g_esp, sound);
    PUSH32(g_esp, 0x0010A954u);
    g_ecx = 0x0042D708u;
    RECOMP_ABI_CALL(0x0008B960u, sub_0008B960);
}

/* The screen's fade: in (1.0) or out (0.0) over an eighth of a second, as
 * every page change of OPTIONS. */
static void fade(uint32_t owner, int in)
{
    PUSH32(g_esp, in ? 0u : 1u);
    PUSH32(g_esp, 0x3E000000u);
    PUSH32(g_esp, in ? 0x3F800000u : 0u);
    PUSH32(g_esp, 0x0010AA5Bu);
    g_ecx = MEM32(owner + 8);
    RECOMP_ABI_CALL(0x0010FE80u, sub_0010FE80);
}

/* Leave `self` for the owner's state `next`. */
static void go(uint32_t owner, uint32_t self, uint32_t next)
{
    MEM8(self + 0x20) = 0;              /* no more input (0x000E9C30) */
    MEM32(owner + 0x20) = 2;
    MEM32(owner + 0x1C) = next;
    fade(owner, 0);
}

/* OPTIONS' page or ours: the same class. */
static void delete_page(uint32_t page)
{
    PUSH32(g_esp, 1);
    PUSH32(g_esp, 0x0010AC50u);
    g_ecx = page;
    RECOMP_ABI_CALL(0x0010A490u, sub_0010A490);
}

/* A string in guest memory while the guest stack is lowered: under it. */
static uint32_t on_stack(const char *s)
{
    uint32_t n = (uint32_t)strlen(s);
    if (n > 127)
        n = 127;
    g_esp -= 160;
    memcpy((void *)XBOX_PTR(g_esp), s, n);
    MEM8(g_esp + n) = 0;
    return g_esp;
}

/* A text element's string; the game's font has the Latin-1 characters, and
 * these are all ASCII. */
static void set_text(uint32_t elem, const char *s)
{
    uint32_t sp0 = g_esp, buf = on_stack(s);

    PUSH32(g_esp, buf);
    PUSH32(g_esp, 0x00109F60u);
    g_ecx = elem;
    RECOMP_ABI_CALL(0x000E9F20u, sub_000E9F20);
    g_esp = sp0;
}

/* The width of a text element's string as it is drawn. */
static float text_width(uint32_t elem)
{
    uint32_t sp0 = g_esp, at;
    float w;

    g_esp -= 16;
    at = g_esp;
    MEMF(at) = 0;
    PUSH32(g_esp, at + 4);
    PUSH32(g_esp, at);
    PUSH32(g_esp, 0x00109F60u);
    g_ecx = elem;
    RECOMP_ABI_CALL(0x000E9F00u, sub_000E9F00);
    w = MEMF(at);
    g_esp = sp0;
    return w;
}

/* ── the page ──────────────────────────────────────────────────────── */

/* A page record's name (its first word, once the layout is parsed). */
static int is_named(uint32_t page_rec)
{
    return page_rec && !strcmp((const char *)XBOX_PTR(MEM32(page_rec)), DS2_PC_PAGE_NAME);
}

int ds2_pc_page_is(uint32_t self)
{
    return is_named(MEM32(self + 0x10));
}

/* Our page's record in the owner's OPTIONS resource, 0 when it has none or
 * was laid out for other rows than the ones bound now. The owner's list
 * (+4): its resources, 0x24 bytes each, +4 the parsed layout and +0x20 2
 * when it is in; the layout's pages at +0x24 (count) and +0x28. */
static uint32_t page_record(uint32_t owner)
{
    uint32_t res = MEM32(MEM32(owner + 4) + 4) + MEM32(owner + 0xC) * 0x24u, lay, rec;

    if (MEM32(res + 0x20) != 2 || !(lay = MEM32(res + 4)) || MEM32(lay + 0x24) < 2)
        return 0;
    rec = MEM32(MEM32(lay + 0x28) + 4);
    if (!is_named(rec) || !s_n || MEM32(rec + 4) != (uint32_t)DS2_PC_ELEMS(s_n, s_more ? 2 : 1))
        return 0;
    return rec;
}

static uint32_t elem(uint32_t self, int i)
{
    return MEM32(MEM32(self + 0x14) + 4u * (uint32_t)i);
}

/* The row the cursor is on. */
static int row_now(uint32_t self)
{
    int e = (int)MEM32(self + 0x24), r;

    for (r = 0; r < s_n + 2; r++)
        if (DS2_PC_E_ROW(s_n, r) == e)
            return r;
    return -1;
}

/* A value's words, in capitals like the screen's own, but "1920x1440" and
 * "720p". A size that follows the screen, "Match screen (1280x800)", is 80
 * pixels too long for a row: SCREEN 1280x800. */
static void value_text(int r, double v, char *out, unsigned n)
{
    const char *const *own = k_rows[s_row[r]].values;
    int i, k = (int)(v + 0.5);
    char *w, *e;

    for (i = 0; own && own[i]; i++)
        if (i == k) {
            snprintf(out, n, "%s", own[i]);
            return;
        }
    xbox_SettingRowValueText(s_id[r], v, out, n);
    if (!strncmp(out, "Match screen (", 14)) {
        char size[32];
        snprintf(size, sizeof size, "%.*s", (int)strcspn(out + 14, ")"), out + 14);
        snprintf(out, n, "SCREEN %s", size);
    }
    for (w = out; *w; w = e) {
        int digit = 0;
        while (*w == ' ')
            w++;
        for (e = w; *e && *e != ' '; e++)
            digit |= *e >= '0' && *e <= '9';
        for (; !digit && w < e; w++)
            if (*w >= 'a' && *w <= 'z')
                *w = (char)(*w - 'a' + 'A');
    }
}

/* The log's line for a row, which tools/dev/menu_check.sh reads. */
static void row_log(const char *what, int r)
{
    fprintf(stderr, "[PC SETTING] %s %s = %g \"%s\"%s%s\n", what, k_rows[s_row[r]].label,
            xbox_SettingValue(s_id[r]), s_value[r], xbox_SettingRowPending(s_id[r]) ? " (next start)" : "",
            xbox_SettingRowInactive(s_id[r]) ? " (held)" : "");
}

/* A setting's value on the page, when it is not there already: 1 then. */
static int show_value(uint32_t self, int r)
{
    char t[sizeof s_value[0]];

    value_text(r, xbox_SettingValue(s_id[r]), t, sizeof t);
    if (!strcmp(t, s_value[r]))
        return 0;
    snprintf(s_value[r], sizeof s_value[r], "%s", t);
    set_text(elem(self, DS2_PC_E_ROW(s_n, r) + 4), t);
    return 1;
}

static void show_hint(uint32_t self, int r)
{
    const char *t = "";
    xbox_setting_row m;

    if (r == s_n + (s_more ? 1 : 0))
        t = "Keep these settings and go back.";
    else if (r == s_n)
        t = "The rest of this version's settings.";
    else if (r >= 0) {
        xbox_SettingRow(s_id[r], &m);
        t = xbox_SettingRowInactive(s_id[r]) ? "This one is set outside the game and can't change here."
          : xbox_SettingRowPending(s_id[r]) ? "Used from the next start." : m.brief;
    }
    s_hint_row = r;
    if (!strcmp(t, s_hint))
        return;
    snprintf(s_hint, sizeof s_hint, "%s", t);
    set_text(elem(self, DS2_PC_E_HINT(s_n, s_more ? 2 : 1)), s_hint);
}

/* The right arrow beyond the row's longest value, as OPTIONS has it for its
 * own rows: where the flash moves it to, 20 pixels from where it starts (the
 * track, a layout record: +0x18 from, +0x1C to, y << 16 | x). */
static void place_arrow(uint32_t self, int r)
{
    const uint32_t value = elem(self, DS2_PC_E_ROW(s_n, r) + 4), rec = MEM32(self + 0x10);
    const uint32_t flash = MEM32(rec + 0x18) + 12u * (uint32_t)(DS2_PC_A_SEL(r) + 1);
    const uint32_t track = MEM32(MEM32(flash + 8) + 4u * DS2_PC_FLASH_ARROW_R);
    double v[16];
    float w, most = 0;
    uint32_t x;
    int i, n = xbox_SettingRowValues(s_id[r], v, 16);

    for (i = 0; i < n && i < 16; i++) {
        char t[sizeof s_value[0]];
        value_text(r, v[i], t, sizeof t);
        set_text(value, t);
        w = text_width(value);
        if (w > most)
            most = w;
        if (w > 200)
            fprintf(stderr, "[PC SETTING] %s: \"%s\" is %d pixels wide, too long for its row\n",
                    k_rows[s_row[r]].label, t, (int)w);
    }
    if (MEM32(track) != 3)
        return;
    x = DS2_PC_VALUE_X + 6 + (uint32_t)(most + 0.5f);
    MEM16(track + 0x18) = (uint16_t)(x - 20);
    MEM16(track + 0x1C) = (uint16_t)x;
}

static void begin(void)
{
    xbox_SettingsEditBegin(&s_edit, s_id, s_n);
    s_edit_again = 0;
}

int ds2_pc_page_open(uint32_t owner, uint32_t self)
{
    if (!page_record(owner)) {
        fprintf(stderr, "[DS2] PC SETTING: no page in this OPTIONS screen (%d settings bound)\n", s_n);
        return 0;
    }
    go(owner, self, 5);
    play(SND_CONFIRM);
    return 1;
}

void ds2_pc_page_step(uint32_t owner)
{
    uint32_t page, sp0 = g_esp, name;
    int r;

    if (MEM32(owner + 0x18) != 5)
        return;
    if (!page_record(owner)) {          /* gone meanwhile: OPTIONS again */
        MEM32(owner + 0x18) = 0;
        return;
    }
    if (MEM32(owner + 0x24)) {
        delete_page(MEM32(owner + 0x24));
        MEM32(owner + 0x24) = 0;
    }
    PUSH32(g_esp, 0x54);
    PUSH32(g_esp, 0x0010AC57u);
    RECOMP_ABI_CALL(0x0011ABBAu, sub_0011ABBA);
    g_esp += 4;
    page = g_eax;
    if (!page) {
        MEM32(owner + 0x18) = 0;
        return;
    }
    PUSH32(g_esp, 0);                   /* the volumes as they are, not reloaded */
    PUSH32(g_esp, 0x0010AC5Eu);
    g_ecx = page;
    RECOMP_ABI_CALL(0x0010A430u, sub_0010A430);
    MEM32(owner + 0x24) = page;
    name = on_stack(DS2_PC_PAGE_NAME);
    PUSH32(g_esp, 0);                   /* the first row */
    PUSH32(g_esp, owner);
    PUSH32(g_esp, name);
    PUSH32(g_esp, MEM32(owner + 0xC));
    PUSH32(g_esp, page);
    PUSH32(g_esp, 0x0010AD10u);
    g_ecx = MEM32(owner + 4);
    RECOMP_ABI_CALL(0x00110330u, sub_00110330);
    g_esp = sp0;
    MEM32(owner + 0x20) = 0;
    MEM32(owner + 0x18) = 1;
    fade(owner, 1);

    begin();
    s_hint[0] = 0;
    for (r = 0; r < s_n; r++) {
        s_value[r][0] = 0;
        set_text(elem(page, DS2_PC_E_ROW(s_n, r)), k_rows[s_row[r]].label);
        place_arrow(page, r);
        show_value(page, r);
        row_log("open", r);
    }
    if (s_more)
        set_text(elem(page, DS2_PC_E_ROW(s_n, s_n)), "MORE SETTINGS");
    set_text(elem(page, DS2_PC_E_ROW(s_n, s_n + (s_more ? 1 : 0))), "EXIT");
    set_text(elem(page, DS2_PC_E_HINT(s_n, s_more ? 2 : 1)), "");
    show_hint(page, row_now(page));
}

void ds2_pc_page_refresh(uint32_t self)
{
    int r, now = row_now(self);

    for (r = 0; r < s_n; r++)
        show_value(self, r);
    /* The hint fades in from the frame after the cursor moved (+0x40 counts
     * from the move), so its words change then too. */
    if (now == s_hint_row || MEM32(self + 0x40))
        show_hint(self, now);
}

void ds2_pc_page_leftright(uint32_t self, int item, uint32_t input)
{
    const int dir = input & 8 ? 1 : input & 4 ? -1 : 0;
    int r;

    if (!dir || item < 0 || item >= s_n)
        return;
    if (s_edit_again)
        begin();
    if (!xbox_SettingRowStep(s_id[item], dir, 0))
        return;
    show_value(self, item);
    row_log("set", item);
    for (r = 0; r < s_n; r++)           /* the aspect ratio and video mode change the resolution's words */
        if (show_value(self, r))
            row_log("now", r);
    play(SND_CURSOR);
}

void ds2_pc_page_a(uint32_t self, int item, uint32_t owner)
{
    xbox_SettingsFlush();
    if (item == DS2_PC_ITEM_MORE) {
        /* What is changed there is kept there: B here must not undo it. The
         * overlay stops the game while it is open, so the page's next input
         * comes after it. */
        fprintf(stderr, "[PC SETTING] more settings\n");
        play(SND_CONFIRM);
        s_edit_again = 1;
        ds2_pc_setting_open();
        return;
    }
    fprintf(stderr, "[PC SETTING] kept\n");
    MEM32(owner + 0x30) = DS2_OPTIONS_PC_ITEM;
    go(owner, self, 0);
    play(SND_CONFIRM);
}

void ds2_pc_page_b(uint32_t self, uint32_t owner)
{
    int r;

    if (s_edit_again)
        begin();
    xbox_SettingsEditCancel(&s_edit);
    xbox_SettingsFlush();
    for (r = 0; r < s_n; r++) {
        show_value(self, r);
        row_log("undone", r);
    }
    MEM32(owner + 0x30) = DS2_OPTIONS_PC_ITEM;
    go(owner, self, 0);
    play(SND_CANCEL);
}

#else   /* a toolkit without the shared rows: PC SETTING opens the overlay */

int ds2_pc_page_can(void) { return 0; }
int ds2_pc_page_plan(int *more) { *more = 0; return 0; }
int ds2_pc_page_open(uint32_t owner, uint32_t self) { (void)owner; (void)self; return 0; }
void ds2_pc_page_step(uint32_t owner) { (void)owner; }
int ds2_pc_page_is(uint32_t self) { (void)self; return 0; }
void ds2_pc_page_refresh(uint32_t self) { (void)self; }
void ds2_pc_page_leftright(uint32_t self, int item, uint32_t input) { (void)self; (void)item; (void)input; }
void ds2_pc_page_a(uint32_t self, int item, uint32_t owner) { (void)self; (void)item; (void)owner; }
void ds2_pc_page_b(uint32_t self, uint32_t owner) { (void)self; (void)owner; }

#endif
