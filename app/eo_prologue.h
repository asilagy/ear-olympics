/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 asilagy */
/* THE PROLOGUE: the locked film (version 16, 3:33), drawn live. The highest key on the power-on title or on the game select starts it.
 *
 * The film's file is 34 MB and the FM-1 has 1 MB of flash, so nothing here is video. Every shot is worked out again from the film's
 * own formulas (the scripts that made it: the project's story/locked-final-painted/source), at the moment the sound has reached. The
 * numbers it is built from (noise, stars, letters, score) are in the resource region: tools/gen_prologue.py copies them out of the film.
 *
 * HOW A PICTURE IS MADE
 *   1. The light (sky, clouds, water, ground, glows) is worked out at half size, 120 x 92 (120 x 120 without the caption bar), a row at a
 *      time, bottom to top. The bottom comes first because the flights walk outward over a map of heights: what is near hides what is far.
 *   2. Each row is widened to full size and laid down as ordered dots in the film's 60 paints: a palette number a pixel, in pl_fb.
 *   3. What must be sharp (the written chord, flowers, stars, rain, animals, letters) is drawn over that at full size.
 *   4. The finished picture goes to the screen in one go, so no picture is seen half drawn.
 * A picture that takes long is simply late: the next one is drawn for wherever the sound is by then, so they never drift apart.
 *
 * MEMORY: it borrows what nothing else is using while it plays, and gives it back in pl_leave: the drawing canvas (the picture),
 * the picture cache (the noise) and Van's room (the paint table). */
#pragma once

#define PL_D 25.2f                       /* the film's two clocks: m = t - PL_D (the story), s = t - PL_V (the world goes on without the chord) */
#define PL_V 149.8f
#define PL_STOP 33.2f                    /* (in s) the world stops */
#define PL_END 213.0f
#define PL_W 120                         /* the light's width: half the screen's */
#define PL_PI 3.14159265f

typedef struct { float r, g, b; } pl_c;
#define PLC_I(r, g, b) ((pl_c){(r) / 255.0f, (g) / 255.0f, (b) / 255.0f})                      /* a colour, as numbers in the code */
#define PLC(r, g, b) pl_tint((uint32_t)(r) << 16 | (uint32_t)(g) << 8 | (uint32_t)(b))         /* and as a call, which is smaller */

/* borrowed memory */
#define pl_fb ((uint8_t *)cv_px)                                  /* 240 x 240 palette numbers; the canvas's last 11,520 bytes are the two strips being sent */
#define PL_STRIP 12
#define pl_out ((uint16_t *)((uint8_t *)cv_px + 57600))
_Static_assert(CV_MAX * 2u >= 57600u + 240u * PL_STRIP * 4u, "the canvas holds the prologue's picture and two strips");
#define pl_lut van_room_ix                                        /* the nearest paint to each of 32 x 32 x 32 colours */
#define pl_noise ((uint8_t *)eo_pic_buf)                          /* the noise, and after it the city */
#define pl_city (pl_noise + EO_PL_NOISE_BYTES)
_Static_assert(sizeof van_room_ix >= 32768u, "Van's room holds the paint table");
_Static_assert(sizeof eo_pic_buf >= EO_PL_NOISE_BYTES + EO_PL_CITY_BYTES, "the picture cache holds the noise and the city");

/* and the games' words (eo_tx_ram: no game is open while it plays, and the next one unpacks its own): the prologue's bigger tables, one after another */
enum { PLT_SIN, PLT_STR, PLT_FLU, PLT_CHO, PLT_HARP, PLT_SAW, PLT_C0, PLT_N = PLT_C0 + 10 };     /* the waves: C0.. the chord's, five registers, dull and bright */
#define PL_NSPOT 110
typedef struct { float x, y, k, iv; pl_c c; } pl_spot_t;
#define PL_LENT(type, dims, at) (*(type(*) dims)(void *)(eo_tx_ram + (at)))
#define PL_AFTER(at, x) ((at) + ((uint32_t)sizeof(x) + 7u) / 8u * 8u)
#define PL_AT_SN PL_AFTER(0u, float[514])
#define PL_AT_RGB PL_AFTER(PL_AT_SN, float[257])
#define PL_AT_WT PL_AFTER(PL_AT_RGB, pl_c[96])
#define PL_AT_SPOT PL_AFTER(PL_AT_WT, int16_t[PLT_N][257])
#define PL_AT_CHS PL_AFTER(PL_AT_SPOT, pl_spot_t[PL_NSPOT])
#define PL_AT_SC PL_AFTER(PL_AT_CHS, pl_chord[3])
#define PL_AT_END PL_AFTER(PL_AT_SC, pl_scene[2])                 /* (eo_prologue_sound.h checks that they fit) */
#define pl_ex PL_LENT(float, [514], 0u)                           /* e^-x for x 0 to 8 */
#define pl_sn PL_LENT(float, [257], PL_AT_SN)                     /* one turn of a sine */
static uint16_t pl_pal[256] PLAT_POOL;                            /* 0-59 the paints; 64-79 white letters (the caption's fade); 80-95 flat colours; 128-255 the lit letters */
static uint32_t pl_row[2][2][PL_W + 2] PLAT_POOL;                 /* two rows of light, red << 16 | blue and green, 0..1984 each, with a spare at each end */
static pl_c pl_L[PL_W] PLAT_POOL, pl_L2[PL_W] PLAT_POOL;          /* the row being worked out, and the other scene's during a dissolve */
static int32_t pl_h = 184;                                        /* the picture's rows: 184 over the caption bar, 240 without it */
static uint32_t pl_latch;                                         /* keys touched while a picture was being drawn */

static const uint8_t PL_PAINT[60][3] = {{0,0,0},{5,5,12},{12,10,24},{22,16,38},{36,24,54},{58,30,62},{86,40,66},{118,52,66},{152,68,64},{188,90,60},{220,120,62},{246,158,74},{255,194,98},{255,224,142},{255,244,206},{255,255,250},
    {10,18,46},{18,32,74},{28,48,104},{42,68,138},{62,96,170},{96,136,200},{146,180,222},{200,220,240},
    {44,36,96},{70,54,128},{104,76,148},{146,98,154},{190,112,140},{226,136,122},{250,172,132},{255,206,168},
    {10,28,32},{18,46,42},{34,70,50},{58,100,58},{90,134,64},{130,168,78},{176,200,102},{220,226,146},
    {36,34,46},{56,53,68},{80,76,92},{106,100,116},{134,126,138},{164,154,158},{194,182,178},{222,210,200},
    {36,24,24},{64,42,36},{98,66,48},{138,96,64},{178,132,88},{214,172,122},{60,150,160},{110,210,214},{190,246,240},{150,40,52},{210,70,84},{255,130,126}};
static uint8_t pl_bay[8][8] PLAT_POOL;                            /* the order the dots go down in, 0..63 */

/* ---- small sums ---- (always in line: the row loops run from RAM and may not call into the flash) */
#define PL_IN static inline __attribute__((always_inline))
#ifdef PLAT_HOST
#define PL_SUM static __attribute__((noinline))
#else
#define PL_SUM static __attribute__((noinline, minsize))
#endif
#define PL_ONCE PL_SUM
PL_IN float pl_cl(float x) { return x < 0.0f ? 0.0f : x > 1.0f ? 1.0f : x; }
PL_IN float pl_ease_i(float x) { x = pl_cl(x); return x * x * (3.0f - 2.0f * x); }
PL_IN float pl_mix(float a, float b, float k) { return a + (b - a) * k; }
PL_IN pl_c pl_lerp_i(pl_c a, pl_c b, float k) { a.r += (b.r - a.r) * k; a.g += (b.g - a.g) * k; a.b += (b.b - a.b) * k; return a; }
PL_IN pl_c pl_mul_i(pl_c a, float k) { a.r *= k; a.g *= k; a.b *= k; return a; }
PL_IN pl_c pl_add_i(pl_c a, pl_c b, float k) { a.r += b.r * k; a.g += b.g * k; a.b += b.b * k; return a; }
PL_IN float pl_avg(pl_c a) { return (a.r + a.g + a.b) * 0.3333333f; }
PL_IN float pl_abs(float x) { return x < 0.0f ? -x : x; }
PL_IN float pl_max(float a, float b) { return a > b ? a : b; }
PL_IN float pl_min(float a, float b) { return a < b ? a : b; }
PL_IN float pl_e_i(float x) { return x >= 8.0f ? 0.0f : x <= 0.0f ? 1.0f : pl_ex[(int32_t)(x * 64.0f)]; }          /* e^-x */
PL_IN float pl_s_i(float x) { return pl_sn[(int32_t)(x * 40.7436654f + 65536.0f) & 255]; }                       /* sin x, by table (|x| under 1600) */
PL_IN float pl_c0s(float x) { return pl_sn[(int32_t)(x * 40.7436654f + 65600.0f) & 255]; }
PL_IN float pl_rsqrt(float x)                                      /* 1 / sqrt x, to 1 in 1000 */
{
    fm_bits_t b;
    b.f = x;
    b.u = 0x5F375A86u - (b.u >> 1);
    return b.f * (1.5f - 0.5f * x * b.f * b.f);
}
PL_IN float pl_sqrt_i(float x) { return x <= 0.0001f ? 0.0f : x * pl_rsqrt(x); }
PL_IN float pl_atan2_i(float y, float x)
{
    float ax = pl_abs(x), ay = pl_abs(y), q, a;
    if (ax + ay < 0.0001f)
        return 0.0f;
    q = ax > ay ? ay / ax : ax / ay;
    a = q * (1.0584f - 0.273f * q);
    if (ay > ax)
        a = 1.5707963f - a;
    if (x < 0.0f)
        a = PL_PI - a;
    return y < 0.0f ? -a : a;
}
PL_SUM float pl_pow(float x, float y) { return x <= 0.0f ? 0.0f : fm_powf(x, y); }
PL_IN float pl_step_i(float a, float b, float x) { return pl_ease_i((x - a) / (b - a)); }      /* the film's sm() */
/* the noise at x, y of a tile 256 wide that wraps, 0..1 */
PL_IN float pl_nz_i(float x, float y)
{
    float fx = x * 0.5f + 4096.0f, fy = y * 0.5f + 4096.0f;
    int32_t ix = (int32_t)fx, iy = (int32_t)fy;
    const uint8_t *a = pl_noise + ((iy & 127) << 7), *b = pl_noise + (((iy + 1) & 127) << 7);
    int32_t x0 = ix & 127, x1 = (ix + 1) & 127;
    float u, v;
    fx -= (float)ix;
    fy -= (float)iy;
    u = (float)a[x0] + (float)(a[x1] - a[x0]) * fx;
    v = (float)b[x0] + (float)(b[x1] - b[x0]) * fx;
    return (u + (v - u) * fy) * (1.0f / 255.0f);
}
/* the same sums as functions: the code that runs once a picture, or on few points, calls them and stays small */
PL_SUM pl_c pl_lerp(pl_c a, pl_c b, float k) { return pl_lerp_i(a, b, k); }
PL_SUM pl_c pl_mul(pl_c a, float k) { return pl_mul_i(a, k); }
PL_SUM pl_c pl_add(pl_c a, pl_c b, float k) { return pl_add_i(a, b, k); }
PL_SUM float pl_ease(float x) { return pl_ease_i(x); }
PL_SUM float pl_sqrt(float x) { return pl_sqrt_i(x); }
PL_SUM float pl_atan2(float y, float x) { return pl_atan2_i(y, x); }
PL_SUM float pl_step(float a, float b, float x) { return pl_step_i(a, b, x); }
PL_SUM float pl_nz(float x, float y) { return pl_nz_i(x, y); }
PL_SUM float pl_e(float x) { return pl_e_i(x); }
PL_SUM float pl_s(float x) { return pl_s_i(x); }
PL_SUM pl_c pl_tint(uint32_t c) { return pl_mul_i((pl_c){(float)(c >> 16), (float)(c >> 8 & 255u), (float)(c & 255u)}, 1.0f / 255.0f); }
#define PLH(r, g, b) ((uint32_t)(r) << 16 | (uint32_t)(g) << 8 | (uint32_t)(b))
PL_SUM pl_c pl_mixh(uint32_t a, uint32_t b, float k)                                       /* between two set colours */
{
    pl_c x = pl_tint(a), y = pl_tint(b);
    return pl_lerp_i(x, y, k);
}
PL_SUM float pl_hill(float x) { return 152.0f + 5.0f * pl_s(x / 33.0f) + 3.0f * pl_s(x / 14.0f + 1.0f); }

/* ---- the paint: a full-size pixel from a colour ---- */
static uint32_t pl_near(float r, float g, float b, uint32_t x, uint32_t y, float amp)     /* the paint for a colour here, dotted (amp 0.13: the film's; 0: the nearest) */
{
    float d = ((float)pl_bay[y & 7u][x & 7u] * (1.0f / 64.0f) - 0.49f) * amp;
    int32_t ir = (int32_t)((r + d) * 31.0f + 1.5f) - 1, ig = (int32_t)((g + d) * 31.0f + 1.5f) - 1, ib = (int32_t)((b + d) * 31.0f + 1.5f) - 1;
    ir = ir < 0 ? 0 : ir > 31 ? 31 : ir;
    ig = ig < 0 ? 0 : ig > 31 ? 31 : ig;
    ib = ib < 0 ? 0 : ib > 31 ? 31 : ib;
    return pl_lut[ir * 1024 + ig * 32 + ib];
}
static uint8_t pl_clip[PL_W] PLAT_POOL;                           /* the first row the land hides, for each pair of columns (255: nothing hides) */
static float pl_dk;                                               /* how far the picture is dimmed behind the lines that matter */
#define PL_DARK PLC(7, 5, 14)
#define pl_rgb PL_LENT(pl_c, [96], PL_AT_RGB)                                 /* the first colours of the palette as numbers, to blend over */
static void pl_flat(uint32_t i, pl_c c)                           /* palette place 80 + i: a colour as it is, not one of the paints */
{
    pl_rgb[80u + i] = c;
    pl_pal[80u + i] = swap16(RGB((uint32_t)(c.r * 255.0f), (uint32_t)(c.g * 255.0f), (uint32_t)(c.b * 255.0f)));
}
static void pl_put(int32_t x, int32_t y, pl_c c, float a)         /* a colour over what is there */
{
    uint8_t *p;
    pl_c q;
    if ((uint32_t)x >= 240u || (uint32_t)y >= (uint32_t)pl_h || a <= 0.02f || y >= (int32_t)pl_clip[x >> 1])
        return;
    if (pl_dk > 0.0f)
        c = pl_lerp(c, PL_DARK, pl_dk);
    p = &pl_fb[y * 240 + x];
    q = pl_lerp(pl_rgb[*p < 96u ? *p : 0u], c, a > 1.0f ? 1.0f : a);
    *p = (uint8_t)pl_near(q.r, q.g, q.b, (uint32_t)x, (uint32_t)y, 0.06f);
}
static void pl_glow(int32_t x, int32_t y, pl_c c, float a)        /* light added to what is there */
{
    uint8_t *p;
    pl_c q;
    if ((uint32_t)x >= 240u || (uint32_t)y >= (uint32_t)pl_h || a <= 0.02f || y >= (int32_t)pl_clip[x >> 1])
        return;
    p = &pl_fb[y * 240 + x];
    q = pl_add(pl_rgb[*p < 96u ? *p : 0u], c, a);
    *p = (uint8_t)pl_near(q.r, q.g, q.b, (uint32_t)x, (uint32_t)y, 0.06f);
}
static void pl_line(float x0, float y0, float x1, float y1, pl_c c, float a, int32_t w)
{
    float dx = x1 - x0, dy = y1 - y0, n = pl_max(pl_abs(dx), pl_abs(dy));
    int32_t k = (int32_t)n + 1, i, j, flat = pl_abs(dx) > pl_abs(dy);
    for (i = 0; i <= k; i++) {
        float u = (float)i / (float)k;
        for (j = 0; j < w; j++)
            pl_put((int32_t)(x0 + dx * u) + (flat ? 0 : j), (int32_t)(y0 + dy * u) + (flat ? j : 0), c, a);
    }
}
static void pl_oval(float x, float y, float rx, float ry, pl_c c, float a)
{
    int32_t j, i, y0 = (int32_t)(y - ry), y1 = (int32_t)(y + ry) + 1;
    if (rx < 0.4f || ry < 0.4f)
        return;
    for (j = y0; j <= y1; j++) {
        float v = ((float)j + 0.5f - y) / ry, w;
        if (v * v >= 1.0f)
            continue;
        w = rx * pl_sqrt(1.0f - v * v);
        for (i = (int32_t)(x - w + 0.5f); i <= (int32_t)(x + w - 0.5f); i++)
            pl_put(i, j, c, a);
    }
}
/* one of the small figures of history: s times its size, its foot at y; k how much of it has come up (0..1), f how far it fades into c */
enum { PL_LIZARD, PL_SAUR, PL_REX, PL_DEER, PL_APE, PL_MAN, PL_MAMMOTH, PL_TENT, PL_FIRE, PL_TEMPLE, PL_HOUSE, PL_CASTLE };
static void pl_fig(uint32_t n, float x, float foot, float s, float k, pl_c c, float f, int32_t shade)
{
    const uint8_t *h = EO_PL_ART + n * 10u, *d = EO_PL_ART + 120u + (h[8] | (uint32_t)h[9] << 8);
    int32_t w = h[0], hh = h[1], bpr = (w + 3) / 4, pw = (int32_t)((float)w * s), ph = (int32_t)((float)hh * s * k), i, j, x0 = (int32_t)x, y0 = (int32_t)foot - ph;
    pl_c body = pl_lerp(PLC(h[2], h[3], h[4]), c, f), lite = pl_lerp(PLC(h[5], h[6], h[7]), c, f);
    uint32_t t = 65536u / (uint32_t)(s * 256.0f + 1.0f);                 /* figure pixels a screen pixel, in 1/256 */
    for (j = y0 < 0 ? -y0 : 0; j < ph && y0 + j < pl_h; j++) {
        const uint8_t *r = d + (((uint32_t)j * t) >> 8) * (uint32_t)bpr;
        if ((((uint32_t)j * t) >> 8) >= (uint32_t)hh)
            break;
        for (i = x0 < 0 ? -x0 : 0; i < pw && x0 + i < 240; i++) {
            uint32_t q = ((uint32_t)i * t) >> 8, v = q < (uint32_t)w ? (r[q >> 2] >> (6u - 2u * (q & 3u))) & 3u : 0u;
            if (v) {
                pl_put(x0 + i, y0 + j, v == 1u ? body : lite, 1.0f);
                if (shade)
                    if (!(i + 1 < pw && ((r[(((uint32_t)(i + 1) * t) >> 8) >> 2] >> (6u - 2u * ((((uint32_t)(i + 1) * t) >> 8) & 3u))) & 3u)))
                        pl_put(x0 + i + 1, y0 + j + 1, c, 1.0f);
            }
        }
    }
}

/* ---- the letters: three faces, only the letters the film uses (tools/gen_prologue.py font()) ---- */
static uint8_t pl_beam[240] PLAT_POOL;                            /* the light passing over the opening's lines, 0..7 */
typedef struct { float adv; int32_t left, top, w, rows; const uint8_t *bits; } pl_glyph;
static uint32_t pl_letter(uint32_t px, char ch, pl_glyph *g)      /* 19: Van's dialogue face, which the game has; 26 and 38: the film's big lines, their own letters only (tools/gen_prologue.py font()) */
{
    const uint8_t *f = px == 26u ? EO_PL_F26 : EO_PL_F38, *b;
    uint32_t i;
    if (ch < 32 || ch > 126)
        return 0;
    i = (uint32_t)ch - 32u;
    if (px == 19u) {
        b = FONT_V_DATA + FONT_V_OFF[i];
        g->adv = FONT_V_ADV[i];
        g->left = (int32_t)b[0] - FONT_V.pad;
        g->top = b[1] + 4;                                           /* (the film's captions hang from a line 4 pixels higher) */
        g->rows = b[2];
        g->w = FONT_V_BW[i];
        g->bits = b + 3;
        return 1;
    }
    if (!(i = f[2u + i]))
        return 0;
    b = f + 97 + (i - 1u) * 7u;
    g->adv = (float)b[0] * 0.25f;
    g->left = (int32_t)b[1] - 8;
    g->top = b[2];
    g->w = b[3];
    g->rows = b[4];
    g->bits = f + 97 + f[0] * 7u + (b[5] | (uint32_t)b[6] << 8);
    return 1;
}
PL_SUM float pl_width(uint32_t px, const char *s)
{
    float w = 0.0f;
    pl_glyph g;
    for (; *s && *s != '\n'; s++)
        if (pl_letter(px, *s, &g))
            w += g.adv;
    return w;
}
/* a letter at x, y (its line's top), in palette place `at` where it is solid (0: always blended), c its colour, a how much of it shows; turned by rot (radians) about its middle */
static void pl_char(uint32_t px, char ch, float x, float y, pl_c c, float a, uint32_t at, float rot)
{
    pl_glyph g;
    const uint8_t *bits;
    int32_t w, h, bpr, i, j, x0, y0;
    if (!pl_letter(px, ch, &g))
        return;
    bits = g.bits;
    w = g.w;
    h = g.rows;
    bpr = (w + 1) / 2;
    x0 = (int32_t)(x + 0.5f) + g.left;
    y0 = (int32_t)(y + 0.5f) + g.top;
    if (rot != 0.0f) {                                               /* each screen pixel looks back into the letter */
        float sn = fm_sinf(rot), cs = fm_cosf(rot), mx = x + g.adv * 0.5f, my = y + (float)px * 0.62f;
        int32_t r = (int32_t)px / 2 + 2;
        for (j = -r; j <= r; j++) {
            float u = (float)j * sn - (float)r * cs + mx - (float)x0 - cs, v = (float)j * cs + (float)r * sn + my - (float)y0 + sn;
            for (i = -r; i <= r; i++) {
                u += cs;
                v -= sn;
                int32_t iu = (int32_t)(u + 0.5f), iv = (int32_t)(v + 0.5f);
                if (u > -0.5f && v > -0.5f && iu < w && iv < h) {
                    uint32_t q = bits[iv * bpr + iu / 2];
                    q = iu & 1 ? q & 15u : q >> 4;
                    if (q == 15u && a >= 0.99f && at && (uint32_t)((int32_t)mx + i) < 240u && (uint32_t)((int32_t)my + j) < 240u)
                        pl_fb[((int32_t)my + j) * 240 + (int32_t)mx + i] = (uint8_t)at;
                    else if (q)
                        pl_put((int32_t)mx + i, (int32_t)my + j, c, a * (float)q * (1.0f / 15.0f));
                }
            }
        }
        return;
    }
    for (j = 0; j < h; j++)
        for (i = 0; i < w; i++) {
            uint32_t q = bits[j * bpr + i / 2];
            q = i & 1 ? q & 15u : q >> 4;
            if (!q || (uint32_t)(x0 + i) >= 240u || (uint32_t)(y0 + j) >= 240u)
                continue;
            if (at == 64u)                                           /* the caption: white on black, the ramp fades it */
                pl_fb[(y0 + j) * 240 + x0 + i] = (uint8_t)(64u + q);
            else if (at == 128u)                                     /* a line of the opening: as bright as the light passing over it is here */
                pl_fb[(y0 + j) * 240 + x0 + i] = (uint8_t)(128u + 16u * pl_beam[clamp(x0 + i - (y0 + j - 212) / 4, 0, 239)] + q);
            else if (at && q == 15u && a >= 0.99f)
                pl_fb[(y0 + j) * 240 + x0 + i] = (uint8_t)at;
            else
                pl_put(x0 + i, y0 + j, c, a * (float)q * (1.0f / 15.0f));
        }
}
static void pl_text(uint32_t px, const char *s, float cy, pl_c c, float a, uint32_t at)    /* centred, a line under another at each \n */
{
    uint32_t lines = 1, k;
    float lh = px == 19u ? 24.0f : 34.0f, y;
    const char *p;
    pl_glyph g;
    for (p = s; *p; p++)
        lines += *p == '\n';
    y = cy - (float)lines * lh * 0.5f;
    for (k = 0; k < lines; k++) {
        float x = 120.0f - pl_width(px, s) * 0.5f;
        for (; *s && *s != '\n'; s++) {
            pl_char(px, *s, x, y, c, a, at, 0.0f);
            if (pl_letter(px, *s, &g))
                x += g.adv;
        }
        s += *s == '\n';
        y += lh;
    }
}

/* ---- the captions: when each begins, in film seconds ---- */
typedef struct { float at; const char *s; } pl_cap_t;
static const pl_cap_t PL_CAPS[] = {
    {1.2f, "A long time ago,\nmany ages ago,"}, {4.4f, "before time,\nbefore synths,"}, {7.2f, "before games,\nbefore vibecoding."}, {10.2f, ""},
    {11.4f, "There was nothing...."}, {14.2f, "Just space,\nand silence."}, {17.4f, "An empty world."}, {20.0f, ""}, {20.8f, "And for no reason at all,"},
    {23.6f, "a key was pressed."}, {26.4f, ""}, {27.0f, "Doh."}, {29.8f, ""}, {30.4f, "Nobody knows how,\nor by whom."}, {34.0f, "Doh. Our Root."},
    {36.6f, "The foundation of all\nwe know and cherish."}, {40.4f, ""}, {41.0f, "Doh's light was cast\nin every direction,"},
    {44.4f, "and where it came to rest,\nit became the earth"}, {47.8f, "beneath our feet."}, {50.6f, ""}, {51.6f, "Then a Mi arrived,"},
    {54.0f, "and together,\nan interval was formed."}, {57.6f, "The ground felt joy."}, {60.4f, "More joy than the ground\ncould hold."},
    {63.8f, "So it rose, out of the\nhills and the flowers,"}, {67.2f, "until there was nowhere\nhigher to go."}, {70.6f, "There it opened,\nand became the heavens."},
    {74.2f, "And the sky was formed."}, {77.4f, ""}, {78.0f, "Then came sorrow,"}, {80.4f, "and the heavens wept."}, {83.6f, "The tears found the low\nplaces, and filled them."},
    {87.4f, "They became the rivers,\nand then the sea."}, {91.0f, "And where the sky\nhad cried the hardest,"}, {94.4f, "something stirred,\nand was alive."},
    {98.0f, "The world kept both."}, {100.8f, ""}, {102.0f, "Then came Sol."}, {105.0f, "It held the sky\nup off the ground,"}, {108.4f, "and in the space between,"},
    {111.0f, "it was decreed: there is\nno joy without sorrow,"}, {114.4f, "and there was\nroom for both."}, {116.2f, "Each night it went away."},
    {119.1f, "Each morning,\nit came back."}, {122.4f, "So the world learned\nwhat home is."}, {125.8f, "And a chord was created."}, {129.6f, ""},
    {130.8f, "The universe was\nin harmony."}, {134.2f, ""}, {135.4f, "Then the three went up,\nas notes do."}, {139.4f, "What they left behind\nnever stopped ringing."},
    {143.6f, "Three sacred pitches."}, {146.4f, "Pretty major, huh."}, {149.4f, ""}, {150.6f, "And the world went on."}, {154.2f, "And on."}, {157.2f, "And on."},
    {160.2f, ""}, {180.4f, "Nobody noticed."}, {183.2f, ""}, {184.8f, "Dost thou felt it?"}, {187.5f, ""}, {188.0f, "The vibes are most\nindubitably off."},
    {192.1f, ""}, {192.6f, "A time will come"}, {195.2f, "when we must honor\nthe sacred chord"}, {198.6f, "with the Ear Olympics,"}, {201.2f, "a celebration of music."},
    {204.2f, ""}, {999.0f, ""}};
#define PL_NCAPS (sizeof PL_CAPS / sizeof PL_CAPS[0] - 1u)

/* ---- the time-lapse's clock (the film's eons.py) ---- */
PL_SUM float pl_exag(float s) { return 3.0f * pl_ease((s - 20.6f) / 4.6f) - 2.0f * pl_ease((s - 30.6f) / 2.4f); }     /* how far the chord has slipped out of shape */
PL_SUM float pl_rate(float s) { return s >= PL_STOP ? 0.0f : s < 2.0f ? 0.1f : pl_min(14.0f, 0.1f * fm_expf((s - 2.0f) * 0.36f)); }     /* days a second */
static float pl_days(float s)                                                                                        /* days gone by; .25 is noon */
{
    s = pl_min(s, PL_STOP);
    if (s < 2.0f)
        return 0.25f + 0.1f * pl_max(s, 0.0f);
    if (s < 15.727f)
        return 0.45f + 0.277778f * (fm_expf((s - 2.0f) * 0.36f) - 1.0f);
    return 39.061f + 14.0f * (s - 15.727f);
}

/* ---- the lights: Do, Mi and Sol ---- */
typedef struct { float x, y, r, i; pl_c c; } pl_light;
PL_IN pl_c pl_screen_i(pl_c c, pl_c g, float k)             /* light shows less against a bright sky, so nothing burns out */
{
    float l = pl_cl(pl_avg(c));
    k *= 1.0f - 0.92f * l * (1.25f - 0.25f * l);
    return pl_add_i(c, g, k);
}
PL_IN pl_c pl_orb_i(pl_c c, const pl_light *o, float X, float Y, float t)
{
    float dx = X - o->x, dy = Y - o->y, d = pl_sqrt_i(dx * dx + dy * dy), r = o->r, k = o->i, kk = k > 1.0f ? 1.0f : k;
    c = pl_screen_i(c, o->c, pl_e_i(d / (r * 1.76f)) * 0.75f * k + pl_e_i(d / (r * 6.4f)) * 0.35f * k);
    if (d < r * 2.0f) {
        float a = pl_atan2_i(dy, dx), q = d / (r * 1.4f * (1.0f + 0.10f * pl_s_i(a * 7.0f + t * 2.0f) + 0.07f * pl_s_i(a * 11.0f - t * 3.0f))), v = d / (r * 0.62f);
        q *= q;
        c = pl_lerp_i(c, o->c, pl_e_i(q * q) * 0.6f * kk);
        c = pl_lerp_i(c, pl_lerp_i(o->c, PLC_I(255, 252, 236), pl_e_i(v * v)), pl_cl((r - d) / 1.5f + 0.5f) * kk);
    }
    return c;
}
PL_SUM pl_c pl_screen(pl_c c, pl_c g, float k) { return pl_screen_i(c, g, k); }
PL_SUM pl_c pl_orb(pl_c c, const pl_light *o, float X, float Y, float t) { return pl_orb_i(c, o, X, Y, t); }
#define PL_DO PLC(255, 176, 72)
#define PL_MI PLC(255, 112, 108)
#define PL_SOL PLC(120, 232, 236)
#define PL_GOLD PLC(255, 212, 98)

/* ---- the chord as it is written, its three notes sliding off the stem as it slips ---- */
typedef struct { float cx, cy, s, k, drain, glowk, slip, gx[6][PL_W], gy[6], ga[6], gsy[6], gcy[6]; uint8_t on; } pl_chord;
#define pl_chs PL_LENT(pl_chord, [3], PL_AT_CHS)                            /* the shot's, the next shot's during a dissolve, and the one behind the line that matters */
static const float PL_NOTE[3][3] = {{-18, -9, -5}, {3, -21, 3}, {24, 17, 7}};
static void pl_chord_at(pl_chord *h, float ex, float cx, float cy, float s, float k, float drain, float glowk)   /* where it is in this picture; its glow, as six soft spots */
{
    float slip = ex * 0.33f, sn = fm_sinf(slip * 0.1f), cs = fm_cosf(slip * 0.1f);
    uint32_t i, j;
    h->on = k > 0.01f;
    h->cx = cx;
    h->cy = cy;
    h->s = s;
    h->k = k;
    h->drain = drain;
    h->glowk = glowk;
    h->slip = slip;
    if (!h->on)
        return;
    for (i = 0; i < 6u; i++) {
        float ux = i < 3u ? PL_NOTE[i][1] * slip : 16.0f, uy = i < 3u ? PL_NOTE[i][0] + PL_NOTE[i][2] * slip : -44.0f + (float)(i - 3u) * 22.0f;
        float x = cx + (ux * cs - uy * sn) * s, y = cy + (ux * sn + uy * cs) * s, vx = i < 3u ? 64.0f : 0.0f, vy = i < 3u ? 28.0f : 40.0f;
        vx = 144.0f + vx * s * s;
        vy = 144.0f + vy * s * s;
        h->ga[i] = (i < 3u ? 561.0f : 70.0f) * s * s / (6.2831853f * fm_sqrtf(vx * vy)) * (1.0f - 0.8f * drain) * k * glowk * 0.95f;
        h->gcy[i] = y;
        h->gsy[i] = 0.5f / vy;
        for (j = 0; j < PL_W; j++) {
            float d = (float)(2u * j) + 0.5f - x;
            h->gx[i][j] = pl_e(d * d * 0.5f / vx);
        }
    }
}
static void pl_chord_glow(const pl_chord *h, float Y, pl_c *L)
{
    float g[6];
    uint32_t i, j, any = 0;
    if (!h->on)
        return;
    for (i = 0; i < 6u; i++) {
        float d = Y - h->gcy[i];
        g[i] = pl_e(d * d * h->gsy[i]) * h->ga[i];
        any |= g[i] > 0.002f;
    }
    if (any)
        for (j = 0; j < PL_W; j++) {
            float v = g[0] * h->gx[0][j] + g[1] * h->gx[1][j] + g[2] * h->gx[2][j] + g[3] * h->gx[3][j] + g[4] * h->gx[4][j] + g[5] * h->gx[5][j];
            if (v > 0.003f) {
                L[j].r += v;
                L[j].g += v * 0.7216f;
                L[j].b += v * 0.3373f;
            }
        }
}
PL_SUM float pl_chord_in(const pl_chord *h, float x, float y, float sn, float cs)    /* how much of the pixel at x, y the chord covers */
{
    float u, v, m = 0.0f, inv = 1.0f / h->s;
    uint32_t i;
    x = (x - h->cx) * inv;
    y = (y - h->cy) * inv;
    u = x * cs + y * sn;
    v = y * cs - x * sn;
    if (v > -54.0f && v < 22.0f)
        m = pl_cl((1.5f - pl_abs(u - 16.0f)) * h->s + 0.5f);
    for (i = 0; i < 3u && m < 1.0f; i++) {
        float a, b, q;
        /* (the notes keep their own tilt, -0.3, whatever the stem does) */
        a = PL_NOTE[i][1] * h->slip;
        b = PL_NOTE[i][0] + PL_NOTE[i][2] * h->slip;
        q = x - (a * cs - b * sn);
        b = y - (a * sn + b * cs);
        a = (q * 0.95534f - b * 0.29552f) * (1.0f / 17.0f);
        b = (q * 0.29552f + b * 0.95534f) * (1.0f / 10.5f);
        q = 1.0f - a * a - b * b;
        if (q > -0.12f)
            m = pl_max(m, pl_cl(q * 6.0f * h->s + 0.5f));
    }
    return m;
}
static void pl_chord_draw(const pl_chord *h, float al)
{
    static uint8_t mk[3][140] PLAT_POOL;                          /* the last three rows of it: its shadow is itself two pixels down and across, its lit edge one */
    float sn = fm_sinf(h->slip * 0.1f), cs = fm_cosf(h->slip * 0.1f), k = h->k * al, s = h->s, half = (24.0f + 22.0f * h->slip) * s;
    int32_t x0 = (int32_t)(h->cx - half), n = (int32_t)(half * 2.0f) + 4, y, y0 = (int32_t)(h->cy - 58.0f * s), y1 = (int32_t)(h->cy + (38.0f + 9.0f * h->slip) * s) + 3, i;
    pl_c g = pl_lerp(PL_GOLD, PLC(188, 176, 160), h->drain);
    if (!h->on || k <= 0.01f)
        return;
    if (n > 140)
        n = 140;
    for (i = 0; i < 140; i++)
        mk[0][i] = mk[1][i] = mk[2][i] = 0;
    for (y = y0; y < y1; y++) {
        uint8_t *a = mk[(uint32_t)(y + 300) % 3u], *b = mk[(uint32_t)(y + 299) % 3u], *c = mk[(uint32_t)(y + 298) % 3u];
        float yy = 1.08f - 0.42f * pl_cl(((float)y - h->cy + 50.0f) * (1.0f / 90.0f));
        for (i = 0; i < n; i++) {
            float m = pl_chord_in(h, (float)(x0 + i) + 0.5f, (float)y + 0.5f, sn, cs), sh, hi;
            int32_t v = (int32_t)(m * 255.0f);
            sh = i > 1 ? (float)((int32_t)c[i - 2] - v) * (0.45f / 255.0f) : 0.0f;
            hi = (float)(v - (i > 0 ? (int32_t)b[i - 1] : 0)) * (0.35f / 255.0f);
            if (m > 0.02f) {
                pl_c f = pl_mul(g, yy);
                if (hi > 0.0f) {
                    f.r += hi;
                    f.g += hi;
                    f.b += hi;
                }
                if (m * k > 0.02f && (uint32_t)(x0 + i) < 240u && (uint32_t)y < (uint32_t)pl_h && y < (int32_t)pl_clip[(x0 + i) >> 1]) {
                    uint8_t *p = &pl_fb[y * 240 + x0 + i];
                    if (pl_dk > 0.0f && h != &pl_chs[2])
                        f = pl_lerp(f, PL_DARK, pl_dk);
                    f = pl_lerp(pl_rgb[*p < 96u ? *p : 0u], f, m * k);
                    *p = (uint8_t)pl_near(f.r, f.g, f.b, (uint32_t)(x0 + i), (uint32_t)y, 0.13f);
                }
            } else if (sh > 0.02f) {
                pl_put(x0 + i, y, (pl_c){0, 0, 0}, sh * k);
            }
            a[i] = (uint8_t)v;
        }
    }
}

/* ---- soft spots of light, added to the half-size rows (sparks, the comet, the sweep) ---- */
#define pl_spot PL_LENT(pl_spot_t, [PL_NSPOT], PL_AT_SPOT)
static uint32_t pl_nspot;
static void pl_spot_add(float x, float y, float sig2, pl_c c, float k)    /* e^-(d2 / sig2) */
{
    if (pl_nspot < PL_NSPOT && k > 0.01f) {
        pl_spot[pl_nspot].x = x;
        pl_spot[pl_nspot].y = y;
        pl_spot[pl_nspot].iv = 1.0f / sig2;
        pl_spot[pl_nspot].c = c;
        pl_spot[pl_nspot++].k = k;
    }
}
static PLAT_RAM_CODE void pl_spots(float Y, pl_c *L, uint32_t from, uint32_t to)
{
    uint32_t i;
    for (i = from; i < to; i++) {
        float d = Y - pl_spot[i].y, e = d * d * pl_spot[i].iv;
        if (e < 5.0f) {
            float w = pl_sqrt_i((5.0f - e) / pl_spot[i].iv);
            int32_t a = (int32_t)((pl_spot[i].x - w) * 0.5f), b = (int32_t)((pl_spot[i].x + w) * 0.5f) + 1;
            a = a < 0 ? 0 : a;
            for (; a <= b && a < PL_W; a++) {
                float dx = (float)(a * 2) + 0.5f - pl_spot[i].x;
                L[a] = pl_add_i(L[a], pl_spot[i].c, pl_e_i(e + dx * dx * pl_spot[i].iv) * pl_spot[i].k);
            }
        }
    }
}
#include "eo_prologue_scenes.h"
#ifndef NOSOUND
#include "eo_prologue_sound.h"
#endif
