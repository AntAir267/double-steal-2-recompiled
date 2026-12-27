/*
 * screen_res.c - the game's screens as data (screen_res.h): their textures
 * read and drawn into, and the parts of a layout written.
 */
#include "screen_res.h"

#include <stdlib.h>

/* ── a screen's resource ───────────────────────────────────────────── */

int scr_open(uint32_t res, uint32_t *list, uint32_t *layout)
{
    uint32_t xpr;

    if (GP(res)[0x14] == 1 || rd32(res + 0x10) < 3)
        return 0;
    xpr = rd32(res + 4);
    *list = rd32(xpr + 0x3C);
    /* Resource 0 the layout: the loader's sizes at +0x40 and types at
     * +0x44 (user data is 0x80000000), as sub_000EB7A0 checks the size. */
    if (!*list || !rd32(xpr + 0x40) || !rd32(xpr + 0x44)
            || rd32(rd32(xpr + 0x44)) != 0x80000000u
            || rd32(rd32(xpr + 0x40)) < 0x30 || rd32(rd32(xpr + 0x40)) > 0x4000)
        return 0;
    *layout = rd32(*list);
    return *layout && rd32(*list + 4) && rd32(*list + 8);
}

/* A registered texture's data is its physical address (D3D keeps VA &
 * 0x0FFFFFFF for the GPU); the CPU sees it at 0x80000000 up. */
uint32_t scr_texture(uint32_t t, uint32_t fmt)
{
    uint32_t a = rd32(t + 4);

    if (rd32(t + 0xC) != fmt)
        return 0;
    return a < 0x10000000u ? a | 0x80000000u : a;
}

/* ── DXT ───────────────────────────────────────────────────────────── */

static void c565(uint16_t c, px *o)
{
    int r = c >> 11 & 31, g = c >> 5 & 63, b = c & 31;
    o->r = (uint8_t)(r << 3 | r >> 2);
    o->g = (uint8_t)(g << 2 | g >> 4);
    o->b = (uint8_t)(b << 3 | b >> 2);
    o->a = 255;
}

static uint16_t to565(px p)
{
    return (uint16_t)((p.r * 31 + 127) / 255 << 11 | (p.g * 63 + 127) / 255 << 5 | (p.b * 31 + 127) / 255);
}

static px mix(px a, px b, int wa, int wb)
{
    px o;
    int w = wa + wb;
    o.r = (uint8_t)((a.r * wa + b.r * wb) / w);
    o.g = (uint8_t)((a.g * wa + b.g * wb) / w);
    o.b = (uint8_t)((a.b * wa + b.b * wb) / w);
    o.a = 255;
    return o;
}

/* The four colours of a block; `four` 0 is DXT1's three and transparent. */
static void palette(uint16_t c0, uint16_t c1, int four, px pal[4])
{
    c565(c0, &pal[0]);
    c565(c1, &pal[1]);
    if (four) {
        pal[2] = mix(pal[0], pal[1], 2, 1);
        pal[3] = mix(pal[0], pal[1], 1, 2);
    } else {
        pal[2] = mix(pal[0], pal[1], 1, 1);
        pal[3].r = pal[3].g = pal[3].b = pal[3].a = 0;
    }
}

px *scr_dxt_decode(const uint8_t *src, int w, int h, int dxt)
{
    px *img = calloc((size_t)w * h, sizeof *img);
    int bx, by, i, bs = dxt == 1 ? 8 : 16;

    if (!img)
        return NULL;
    for (by = 0; by < h / 4; by++)
        for (bx = 0; bx < w / 4; bx++) {
            const uint8_t *b = src + ((size_t)by * (w / 4) + bx) * bs;
            const uint8_t *c = dxt == 1 ? b : b + 8;
            uint16_t c0 = (uint16_t)(c[0] | c[1] << 8), c1 = (uint16_t)(c[2] | c[3] << 8);
            uint32_t idx = (uint32_t)c[4] | (uint32_t)c[5] << 8 | (uint32_t)c[6] << 16 | (uint32_t)c[7] << 24;
            uint8_t al[8];
            uint64_t ai = 0;
            px pal[4];

            palette(c0, c1, dxt != 1 || c0 > c1, pal);
            if (dxt == 5) {
                al[0] = b[0];
                al[1] = b[1];
                if (al[0] > al[1])
                    for (i = 1; i < 7; i++)
                        al[i + 1] = (uint8_t)(((7 - i) * al[0] + i * al[1]) / 7);
                else {
                    for (i = 1; i < 5; i++)
                        al[i + 1] = (uint8_t)(((5 - i) * al[0] + i * al[1]) / 5);
                    al[6] = 0;
                    al[7] = 255;
                }
                for (i = 0; i < 6; i++)
                    ai |= (uint64_t)b[2 + i] << (8 * i);
            }
            for (i = 0; i < 16; i++) {
                px p = pal[idx >> (2 * i) & 3];
                if (dxt == 5)
                    p.a = al[ai >> (3 * i) & 7];
                img[(size_t)(by * 4 + i / 4) * w + bx * 4 + i % 4] = p;
            }
        }
    return img;
}

uint8_t *ds2_dxt_to_rgba(const uint8_t *src, int w, int h, int dxt)
{
    return (uint8_t *)scr_dxt_decode(src, w, h, dxt);   /* px is r, g, b, a bytes */
}

static int dist2(px a, px b)
{
    int dr = a.r - b.r, dg = a.g - b.g, db = a.b - b.b;
    return dr * dr + dg * dg + db * db;
}

/* The colour half of a block: the two colours farthest apart among the
 * pixels that show (alpha > 0; for DXT1 >= 128), the rest the nearest of
 * the palette. DXT1 with a transparent pixel takes the three-colour mode. */
static void enc_color(const px p[16], int dxt1, uint8_t out[8])
{
    int i, j, best = -1, e0 = 0, e1 = 0, transp = 0, any = 0;
    uint16_t c0, c1;
    uint32_t idx = 0;
    px pal[4];

    for (i = 0; i < 16; i++) {
        int shows = dxt1 ? p[i].a >= 128 : p[i].a > 0;
        if (!shows) {
            transp = 1;
            continue;
        }
        any = 1;
        for (j = i; j < 16; j++) {
            int js = dxt1 ? p[j].a >= 128 : p[j].a > 0;
            int d = js ? dist2(p[i], p[j]) : -1;
            if (d > best) {
                best = d;
                e0 = i;
                e1 = j;
            }
        }
    }
    c0 = any ? to565(p[e0]) : 0;
    c1 = any ? to565(p[e1]) : 0;
    if (dxt1 && (transp || c0 == c1)) {
        uint16_t t;
        if (c0 > c1) { t = c0; c0 = c1; c1 = t; }      /* c0 <= c1: three colours */
        palette(c0, c1, 0, pal);
        for (i = 0; i < 16; i++) {
            int k, bk = 0, bd = 1 << 30;
            if (p[i].a < 128) {
                idx |= 3u << (2 * i);
                continue;
            }
            for (k = 0; k < 3; k++)
                if (dist2(p[i], pal[k]) < bd) { bd = dist2(p[i], pal[k]); bk = k; }
            idx |= (uint32_t)bk << (2 * i);
        }
    } else {
        uint16_t t;
        if (dxt1 && c0 < c1) { t = c0; c0 = c1; c1 = t; }      /* c0 > c1: four */
        palette(c0, c1, 1, pal);
        for (i = 0; i < 16; i++) {
            int k, bk = 0, bd = 1 << 30;
            for (k = 0; k < 4; k++)
                if (dist2(p[i], pal[k]) < bd) { bd = dist2(p[i], pal[k]); bk = k; }
            idx |= (uint32_t)bk << (2 * i);
        }
    }
    out[0] = (uint8_t)c0; out[1] = (uint8_t)(c0 >> 8);
    out[2] = (uint8_t)c1; out[3] = (uint8_t)(c1 >> 8);
    out[4] = (uint8_t)idx; out[5] = (uint8_t)(idx >> 8);
    out[6] = (uint8_t)(idx >> 16); out[7] = (uint8_t)(idx >> 24);
}

/* DXT5's alpha half: eight steps between the extremes, or six between
 * those of the rest with 0 and 255 exact, whichever is nearer. */
static int enc_alpha_mode(const px p[16], uint8_t a0, uint8_t a1, uint8_t out[8])
{
    uint8_t al[8];
    uint64_t ai = 0;
    int i, k, err = 0;

    al[0] = a0;
    al[1] = a1;
    if (a0 > a1)
        for (i = 1; i < 7; i++)
            al[i + 1] = (uint8_t)(((7 - i) * a0 + i * a1) / 7);
    else {
        for (i = 1; i < 5; i++)
            al[i + 1] = (uint8_t)(((5 - i) * a0 + i * a1) / 5);
        al[6] = 0;
        al[7] = 255;
    }
    for (i = 0; i < 16; i++) {
        int bk = 0, bd = 1 << 30;
        for (k = 0; k < 8; k++) {
            int d = (p[i].a - al[k]) * (p[i].a - al[k]);
            if (d < bd) { bd = d; bk = k; }
        }
        err += bd;
        ai |= (uint64_t)bk << (3 * i);
    }
    out[0] = a0;
    out[1] = a1;
    for (i = 0; i < 6; i++)
        out[2 + i] = (uint8_t)(ai >> (8 * i));
    return err;
}

static void enc_alpha(const px p[16], uint8_t out[8])
{
    uint8_t lo = 255, hi = 0, mlo = 255, mhi = 0, b8[8];
    int i, e8, e6;

    for (i = 0; i < 16; i++) {
        uint8_t a = p[i].a;
        if (a < lo) lo = a;
        if (a > hi) hi = a;
        if (a != 0 && a != 255) {
            if (a < mlo) mlo = a;
            if (a > mhi) mhi = a;
        }
    }
    if (mlo > mhi)                    /* only 0 and 255 */
        mlo = mhi = 0;
    e8 = hi > lo ? enc_alpha_mode(p, hi, lo, b8) : 1 << 30;
    e6 = enc_alpha_mode(p, mlo, mhi, out);
    if (e8 < e6)
        memcpy(out, b8, 8);
}

void scr_dxt_encode(const px *img, int w, int h, uint8_t *tex, int tw, int bx0, int by0, int dxt)
{
    int bx, by, i, bs = dxt == 1 ? 8 : 16;

    for (by = 0; by < h / 4; by++)
        for (bx = 0; bx < w / 4; bx++) {
            uint8_t *b = tex + ((size_t)(by0 + by) * (tw / 4) + bx0 + bx) * bs;
            px blk[16];
            for (i = 0; i < 16; i++)
                blk[i] = img[(size_t)(by * 4 + i / 4) * w + bx * 4 + i % 4];
            if (dxt == 5) {
                enc_alpha(blk, b);
                enc_color(blk, 0, b + 8);
            } else {
                enc_color(blk, 1, b);
            }
        }
}

/* ── lettering ─────────────────────────────────────────────────────── */

void scr_put(px *dst, int dw, int dh, const px *src, int sw, const piece *p)
{
    int k, x;

    for (k = 0; k < p->h; k++) {
        int ty = k + p->dy, l = p->left ? p->left[k] : p->x0, r = p->right ? p->right[k] : p->x1;
        if (ty < 0 || ty >= dh)
            continue;
        for (x = l; x <= r; x++) {
            px s = src[(size_t)(p->y + k) * sw + x], *d;
            int tx = x + p->dx, a, under, oa;
            if (tx < 0 || tx >= dw || !s.a)
                continue;
            /* Straight alpha, source over: what shows of the pixel under. */
            d = &dst[(size_t)ty * dw + tx];
            a = s.a;
            under = d->a * (255 - a) / 255;
            oa = a + under;
            d->r = (uint8_t)((s.r * a + d->r * under + oa / 2) / oa);
            d->g = (uint8_t)((s.g * a + d->g * under + oa / 2) / oa);
            d->b = (uint8_t)((s.b * a + d->b * under + oa / 2) / oa);
            d->a = (uint8_t)oa;
        }
    }
}

int scr_empty(const px *img, int w, int x0, int y0, int x1, int y1)
{
    int x, y;
    for (y = y0; y < y1; y++)
        for (x = x0; x < x1; x++)
            if (img[(size_t)y * w + x].a)
                return 0;
    return 1;
}

/* ── layouts ───────────────────────────────────────────────────────── */

static const char *name_at(uint32_t pool, uint32_t off)
{
    return (const char *)GP(pool + off);
}

int scr_name_is(uint32_t pool, uint32_t off, const char *want)
{
    return off < 0x1000 && !strcmp(name_at(pool, off), want);
}

uint32_t scr_pool_size(uint32_t L)
{
    uint32_t pool = L + rd32(L + 0x2C), end = 0, i, n, o, g;
#define SEE(off) do { uint32_t e_ = (off) + (uint32_t)strlen(name_at(pool, off)) + 1; if (e_ > end) end = e_; } while (0)
    for (i = 0, n = rd32(L + 4), o = L + rd32(L + 8); i < n; i++)
        SEE(rd32(o + 8 * i));
    for (i = 0, n = rd32(L + 0x1C), o = L + rd32(L + 0x20); i < n; i++)
        SEE(rd32(o + 8 * i));
    for (g = 0; g < rd32(L + 0x24); g++) {
        const uint32_t P = L + rd32(L + rd32(L + 0x28) + 4 * g);
        SEE(rd32(P));
        for (i = 0, n = rd32(P + 4), o = P + rd32(P + 8); i < n; i++)
            SEE(rd32(o + 36 * i));
        for (i = 0, n = rd32(P + 0x14), o = P + rd32(P + 0x18); i < n; i++)
            SEE(rd32(o + 12 * i));
    }
#undef SEE
    return end;
}

uint32_t scr_copy_track(uint32_t at, uint32_t src, int e0, int ne, int de, int a0, int da)
{
    uint32_t type = rd32(src), size = rd32(src + 4);
    int v;

    memcpy(GP(at), GP(src), size);
    v = (int)rd32(at + 8);
    if ((type == 3 || type == 6) && size >= 12 && v >= e0 && v < e0 + ne)
        wr32(at + 8, (uint32_t)(v + de));
    else if ((type == 8 || type == 9) && size >= 12 && v == a0)
        wr32(at + 8, (uint32_t)(v + da));
    return (size + 3) & ~3u;
}

void scr_elem(uint32_t a, uint32_t name, uint32_t kind, uint32_t pic, uint32_t align, int x, int y,
                     uint32_t colour, int item, int up, int down, int parent, int anim)
{
    wr32(a, name);
    wr32(a + 4, kind | pic << 16);
    wr32(a + 8, align | (uint32_t)(uint16_t)x << 16);
    wr32(a + 12, (uint32_t)y | 100u << 16);
    wr32(a + 16, colour);
    wr32(a + 20, (uint16_t)item | (uint32_t)(uint16_t)up << 16);
    wr32(a + 24, (uint16_t)down);
    wr32(a + 28, (uint32_t)(uint16_t)parent << 16);
    wr32(a + 32, anim < 0 ? 0xFFFFFFFFu : (uint32_t)(anim + 2) << 16 | (uint32_t)anim);
}

uint32_t scr_tween(out_t *o, uint32_t type, int elem, uint32_t end, uint32_t from, uint32_t to)
{
    const uint32_t t = o->at, w[8] = { type, 32, (uint32_t)elem, 0, type == 3, end, from, to };
    memcpy(GP(o->D + t), w, sizeof w);
    o->at += sizeof w;
    return t;
}

uint32_t scr_track(out_t *o, uint32_t type, int n, uint32_t a, uint32_t b)
{
    const uint32_t t = o->at, w[4] = { type, 8 + 4 * (uint32_t)n, a, b };
    memcpy(GP(o->D + t), w, 8 + 4 * (size_t)n);
    o->at += 8 + 4 * (uint32_t)n;
    return t;
}

void scr_anim(out_t *o, uint32_t rec, uint32_t name, const uint32_t *t, int n)
{
    int k;
    wr32(o->D + rec, name);
    wr32(o->D + rec + 4, (uint32_t)n);
    wr32(o->D + rec + 8, o->at - rec);
    for (k = 0; k < n; k++)
        wr32(o->D + o->at + 4 * (uint32_t)k, t[k] - rec);
    o->at += 4 * (uint32_t)n;
}
