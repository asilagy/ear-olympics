/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 asilagy */
/* THE CUTSCENES: scenes 2 to 7 of the story, drawn and played live, like the prologue (eo_prologue.h). The six lowest keys start them on
 * the power-on title or on the game select, lowest first: 2 The skip, 3 The Silence, 4 The Key, 5 The First Medallion, 6 Every Ear for
 * Itself, 7 The First Jam.
 *
 * The locked videos are 16 minutes and some 100 MB, so nothing here is video. Each shot is drawn again from the scripts that made it (the
 * project's story/locked-scene*, named in the comments), with the game's own characters. What cannot be worked out (rooms, lettering, the
 * scores) is in the resource region: tools/gen_cutscenes.py.
 *
 * HOW A PICTURE IS MADE: 30 strips of 240 x 8, top to bottom. The shot's function runs once for each strip and draws everything in it; what
 * lies outside the strip is skipped early. A strip is worked out in 24-bit colour and laid down in the screen's 16 bits as fine ordered dots.
 * A wide view's sky, hills, grass and temple stand still, so they are worked out once and kept (cs_back, 240 x 194). In all other shots that
 * memory holds the picture itself: it goes to the screen when it is finished, all at once, so a cut or a moving camera shows no half-drawn picture.
 *
 * THE SOUND is made on the second core, a block ahead (cs_ahead in eo_prologue_sound.h), so the first one can draw.
 *
 * MEMORY: borrowed like the prologue's: the drawing canvas and Van's room (the kept view), the games' words (tables, a title's letters)
 * and their tape echo (cs_work: strips, a room). All are given back empty (pl_borrow).
 * The sprites' cache stays in use. */
#pragma once

typedef struct { uint8_t shot, cps; uint16_t card, at; const char *s; } cs_say;     /* a line: from the shot's start, 1/100 s: when its card comes, when its first letter does; letters a second */

#define CS_SH 8
#define CS_FPS 15
#define CS_MID ((CV_MAX * 2u) / 480u)                             /* the kept view's rows in the canvas; the rest are in Van's room */
_Static_assert(CV_MAX * 2u % 480u == 0u && sizeof van_room_ix >= (194u - CS_MID) * 480u + 240u * CS_SH * 4u, "the kept view and the strip fit");
#define CS_HELD (CS_MID + (sizeof van_room_ix - 240u * CS_SH * 4u) / 480u)      /* how many rows a whole picture has there, when nothing else is kept (cs_picture) */
_Static_assert(CS_HELD % CS_SH == 0u && CS_HELD >= 194u && CS_MID % CS_SH == 0u, "a held picture ends with a strip, under the captions' line");
#define CS_PX ((uint32_t *)(void *)(van_room_ix + (CS_HELD - CS_MID) * 480u))
static uint32_t *cs_px;                                           /* the strip being drawn, 0xRRGGBB: CS_PX, but where the canvas ends while the prologue's own painter is at work (the dream's city) */
#define CS_AT_0 PL_AT_SPOT                                        /* (in the words' buffer: before this are the sums' tables and the sound's waves) */
typedef struct { uint8_t halo[2][22][60]; const char *of[2]; uint16_t disc[32][36]; uint8_t temple[1 + 95 * 4 + 192 * 76]; } cs_lent;
#define cs_l (*(cs_lent *)(void *)(eo_tx_ram + CS_AT_0))
#define cs_mask cs_l.temple                                       /* or a title's letters and their edge, 240 x 240 bits each; or the big Van of the dream */
_Static_assert(CS_AT_0 + sizeof(cs_lent) <= EO_TX_CAP && sizeof cs_l.temple >= 14400u, "the temple, or a title's letters, fit");
static uint32_t cs_have_temple, cs_have_mask;                    /* which of the two is there */
typedef struct {                                                  /* working memory, borrowed from the games' tape echo (app.c eo_td_buf), which is silent meanwhile */
    uint16_t out[2][240 * CS_SH];                                 /* two finished strips: one is on its way to the screen while the next is drawn */
    pl_c row[240];                                                /* a row being worked out */
    union { float ha[22][60], ga[60][4]; };
    float hb[60];                                         /* the lettering's light, and the dream's blurred Van, while they are made */
    uint32_t col[96], col2[120], slide[240];
    uint8_t room[5880];                                           /* a room's colours and dots, or the coin's face behind it */
    uint8_t coin[320], al[5 * 112], tem[1 + 95 * 4], van[240], edge[CS_SH];
} cs_work;
#define cs_w (*(cs_work *)(void *)eo_td_buf)
_Static_assert(sizeof(cs_work) <= sizeof eo_td_buf, "the cutscenes' working memory fits the tape echo's");
#define cs_out cs_w.out
#define cs_row cs_w.row
#define cs_room_px cs_w.room
#define cs_coin cs_w.coin
#define cs_tem cs_w.tem
#define cs_van_row cs_w.van
#define cs_van_rle ((uint8_t *)(void *)sk_dl)                     /* Van's room, its colour runs unpacked when a scene begins, where the select's pad keeps its echoes (silent meanwhile) */
_Static_assert(sizeof sk_dl >= EO_RAW_ROOM_RLE, "Van's room fits the pad's echoes");
#define cs_edge cs_w.edge                                         /* in each row of the strip, where the rainbow ends and the game's screen begins */

static int32_t cs_y0, cs_h, cs_dx, cs_dy;                         /* the strip's first row; how many rows the picture has (194 over the captions' bar, or 240); everything moved by this */
static uint32_t cs_back_id, cs_have_room, cs_i;                   /* which view is kept (0: none), which room is unpacked; the picture's number at 15 a second */
static float cs_T, cs_t;                                          /* the scene's clock and the shot's */
static float cs_zk;                                               /* the lightning on whoever stands there: how bright, and from which side */
static int32_t cs_zs;

#define CS_QK static __attribute__((noinline))                    /* (these few run for every dot: quick matters more) */
#ifdef PLAT_HOST
#define CS_FN static
#else
#define CS_FN static __attribute__((minsize))                     /* (the scenes are long, and each part runs seldom: small matters more than quick) */
#endif
PL_IN uint32_t cs_gry(uint32_t v) { return v << 16 | v << 8 | v; }
#define cs_ease(x) pl_ease(x)
PL_IN uint32_t cs_hash(uint32_t n) { n = (n ^ 61u) ^ (n >> 16); n *= 9u; n ^= n >> 4; n *= 0x27D4EB2Du; return n ^ (n >> 15); }
PL_SUM float cs_rnd(uint32_t n) { return (float)(cs_hash(n) & 0xFFFFu) * (1.0f / 65536.0f); }
PL_SUM int32_t cs_int(float x) { return (int32_t)fm_floorf(x); }
PL_SUM float cs_sin(float x) { return pl_s(x); }
PL_SUM float cs_abs1(float x) { return pl_abs(x); }
#define CSH(r, g, b) ((uint32_t)(r) << 16 | (uint32_t)(g) << 8 | (uint32_t)(b))

/* ---- a dot of the strip ---- */
PL_IN uint32_t cs_mix_i(uint32_t a, uint32_t b, uint32_t k)       /* a to b, k of 256 */
{
    uint32_t rb = a & 0xFF00FFu, g = a & 0xFF00u;
    rb += (((b & 0xFF00FFu) - rb) * k) >> 8;
    g += (((b & 0xFF00u) - g) * k) >> 8;
    return (rb & 0xFF00FFu) | (g & 0xFF00u);
}
PL_SUM uint32_t cs_mix(uint32_t a, uint32_t b, float k) { return cs_mix_i(a, b, (uint32_t)(pl_cl(k) * 256.0f)); }
PL_SUM uint32_t cs_mul(uint32_t a, float k) { return cs_mix(0, a, k); }
PL_IN pl_c cs_un(uint32_t c) { return (pl_c){(float)(c >> 16) * (1.0f / 255.0f), (float)(c >> 8 & 255u) * (1.0f / 255.0f), (float)(c & 255u) * (1.0f / 255.0f)}; }
PL_IN uint32_t cs_lev(float v) { return v <= 0.0f ? 0u : v >= 1.0f ? 255u : (uint32_t)(v * 255.0f + 0.5f); }
PL_IN uint32_t cs_to(pl_c c) { return cs_lev(c.r) << 16 | cs_lev(c.g) << 8 | cs_lev(c.b); }
PL_IN uint32_t cs_lev31(float v) { int32_t q = (int32_t)(v * 31.0f + 0.5f); q = v <= 0.0f ? 0 : q > 31 ? 31 : q; return (uint32_t)(q * 255 + 15) / 31u; }
PL_IN uint32_t cs_dot(pl_c c, int32_t x, int32_t y, float amp)    /* a colour as the film lays it down: 32 levels, in ordered dots */
{
    float d = ((float)pl_bay[y & 7][x & 7] * (1.0f / 64.0f) - 0.49f) * amp;
    return cs_lev31(c.r + d) << 16 | cs_lev31(c.g + d) << 8 | cs_lev31(c.b + d);
}
PL_SUM uint32_t *cs_line(int32_t y)                               /* a row of the strip (moved with the picture), or 0 when it is not in this one */
{
    y -= cs_y0;
    return (uint32_t)y < CS_SH && y + cs_y0 < cs_h ? cs_px + y * 240 : 0;
}
CS_FN void cs_rect(int32_t x0, int32_t y0, int32_t x1, int32_t y1, uint32_t c, uint32_t a)      /* corners included, like the scripts'; a of 256 */
{
    int32_t x, y;
    x0 += cs_dx;
    x1 += cs_dx;
    y0 += cs_dy;
    y1 += cs_dy;
    x0 = x0 < 0 ? 0 : x0;
    x1 = x1 > 239 ? 239 : x1;
    for (y = y0 < cs_y0 ? cs_y0 : y0; y <= y1 && y < cs_y0 + CS_SH; y++) {
        uint32_t *p = cs_line(y);
        for (x = x0; p && x <= x1; x++)
            p[x] = a >= 256u ? c : cs_mix_i(p[x], c, a);
    }
}
PL_SUM void cs_box(int32_t x0, int32_t y0, int32_t x1, int32_t y1, uint32_t c, uint32_t edge)
{
    cs_rect(x0, y0, x1, y1, edge, 256);
    cs_rect(x0 + 1, y0 + 1, x1 - 1, y1 - 1, c, 256);
}
CS_FN void cs_oval(float x, float y, float rx, float ry, uint32_t c, uint32_t a)
{
    int32_t j, y0 = cs_int(y - ry), y1 = cs_int(y + ry) + 1;
    for (j = y0; j <= y1; j++) {
        float v = ((float)j - y) / (ry + 0.3f), w;
        if (!cs_line(j + cs_dy) || v * v >= 1.0f)
            continue;
        w = (rx + 0.3f) * pl_sqrt(1.0f - v * v);
        cs_rect((int32_t)(x - w + 0.5f), j, (int32_t)(x + w + 0.5f) - (w >= 0.5f), j, c, a);
    }
}
CS_FN void cs_seg(float x0, float y0, float x1, float y1, int32_t w, uint32_t c, uint32_t a)     /* a straight line w dots thick */
{
    float dx = x1 - x0, dy = y1 - y0, n = pl_max(pl_abs(dx), pl_abs(dy));
    int32_t i, k = (int32_t)n;
    if (pl_max(y0, y1) + (float)(w + cs_dy) < (float)cs_y0 || pl_min(y0, y1) - (float)(w - cs_dy) > (float)(cs_y0 + CS_SH))
        return;
    for (i = 0; i <= k; i++) {
        float u = k ? (float)i / (float)k : 0.0f;
        int32_t x = cs_int(x0 + dx * u + 0.5f) - (w - 1) / 2, y = cs_int(y0 + dy * u + 0.5f) - (w - 1) / 2;
        if (pl_abs(dx) > pl_abs(dy))
            cs_rect(x, y, x, y + w - 1, c, a);
        else
            cs_rect(x, y, x + w - 1, y, c, a);
    }
}
CS_FN void cs_fill(uint32_t c)
{
    int32_t i;
    for (i = 0; i < 240 * CS_SH && i < (cs_h - cs_y0) * 240; i++)
        cs_px[i] = c;
}
/* light added round a point (halo in board5.py): e^-(d/r)^1.4 */
CS_FN void cs_glow(float x, float y, float r, float k, uint32_t col)
{
    static const uint8_t G[41] = {255, 246, 232, 215, 196, 177, 159, 141, 124, 109, 94, 81, 70, 59, 51, 43, 36, 30, 25, 21, 17, 14, 12, 10, 8, 6, 5, 4, 3, 3, 2, 2, 1, 1, 1, 1, 0, 0, 0, 0, 0};       /* a tenth of r a step */
    float R = r * 3.5f, q = 10.0f / r;
    int32_t i, j, x0, x1;
    x += (float)cs_dx;
    y += (float)cs_dy;
    x0 = cs_int(x - R);
    x1 = cs_int(x + R);
    x0 = x0 < 0 ? 0 : x0;
    x1 = x1 > 239 ? 239 : x1;
    for (j = cs_y0; j < cs_y0 + CS_SH; j++) {
        uint32_t *p = cs_line(j);
        float dy = (float)j - y;
        if (!p || pl_abs(dy) > R)
            continue;
        for (i = x0; i <= x1; i++) {
            float d = pl_sqrt_i(dy * dy + ((float)i - x) * ((float)i - x)) * q;
            int32_t n = (int32_t)d;
            uint32_t a, c, rr, g, b;
            if (n >= 36)
                continue;
            a = (uint32_t)(((float)G[n] + (float)(G[n + 1] - G[n]) * (d - (float)n)) * k);
            c = p[i];
            rr = c >> 16;
            g = c >> 8 & 255u;
            b = c & 255u;
            rr += (col >> 16) * a * (510u - rr) >> 17;
            g += (col >> 8 & 255u) * a * (510u - g) >> 17;
            b += (col & 255u) * a * (510u - b) >> 17;
            p[i] = (rr > 255u ? 255u : rr) << 16 | (g > 255u ? 255u : g) << 8 | (b > 255u ? 255u : b);
        }
    }
}
PL_SUM void cs_fade(float k)                                      /* the whole picture, words too */
{
    int32_t i;
    uint32_t a = (uint32_t)(pl_cl(k) * 256.0f);
    if (a < 256u)
        for (i = 0; i < 240 * CS_SH; i++)
            cs_px[i] = cs_mix_i(0, cs_px[i], a);
}

/* ---- letters ---- */
/* the cutscenes' own faces: 0 to 2 the captions' (19, 17 and 15 pixels; their letters stand 15 rows below y), 3 the big one (22) */
PL_SUM const uint8_t *cs_face(uint32_t n)
{
    const uint8_t *f = EO_CS_FACE;
    while (n--)
        f += 578u + (f[576] | (uint32_t)f[577] << 8);
    return f;
}
PL_SUM const uint8_t *cs_glyph(const uint8_t *f, char c) { return f + (c >= 32 ? (uint32_t)c - 32u : 0u) * 6u; }
PL_SUM int32_t cs_cw(const uint8_t *f, const char *s)              /* a line's width, in 1/16 (the big face: in 1/8) */
{
    int32_t w = 0;
    for (; *s; s++)
        w += *s == '|' || *s == '_' ? 0 : cs_glyph(f, *s)[0];
    return w;
}
CS_FN void cs_letter(const uint8_t *f, char c, int32_t x, int32_t y, uint32_t col, uint32_t al)      /* al of 256 */
{
    const uint8_t *g = cs_glyph(f, c), *d = f + 578u + (g[4] | (uint32_t)g[5] << 8);
    int32_t i, j;
    for (j = 0; j < g[3]; j++) {
        int32_t yy = y + (g[1] >> 4) + j;
        uint32_t *p = (uint32_t)(yy - cs_y0) < CS_SH && yy < 240 ? cs_px + (yy - cs_y0) * 240 : 0;
        for (i = 0; p && i < g[2]; i++) {
            int32_t xx = x + (g[1] & 15) - 8 + i, o = j * g[2] + i;
            uint32_t a = o & 1 ? d[o >> 1] & 15u : d[o >> 1] >> 4;
            if (a && (uint32_t)xx < 240u)
                p[xx] = cs_mix_i(p[xx], col, (a * 17u + 1u) * al >> 8);
        }
    }
}
CS_FN void cs_caption(const char *s, int32_t n, int32_t y, uint32_t size)      /* the first n letters of a line, set where the whole line is centred */
{
    const uint8_t *f = cs_face(size);
    int32_t x = (240 * 16 - cs_cw(f, s)) / 2;
    if (y + 20 < cs_y0 || y > cs_y0 + CS_SH)
        return;
    for (; *s && n > 0; s++) {
        if (*s == '|') {                                             /* a breath: twelve letters' time at 30 a second */
            n -= 12;
            continue;
        }
        if (*s == '_') {                                             /* a short one: five letters' */
            n -= 5;
            continue;
        }
        n--;
        cs_letter(f, *s, (x + 8) >> 4, y, CSH(240, 240, 240), 256);
        x += cs_glyph(f, *s)[0];
    }
}
/* the game's own faces, over the picture; the letters' tops at y */
static int32_t cs_track;                                          /* dots taken out between the letters */
CS_FN int32_t cs_text(const felucca_font_t *f, const char *s, int32_t x, int32_t y, uint32_t c, uint32_t al)
{
    x += cs_dx;
    y += cs_dy;
    for (; *s; s++) {
        uint32_t gi = glyph(f, (uint8_t)*s), w = f->bw[gi], bpr = (w + 1u) / 2u, i, j;
        const uint8_t *g = f->data + f->off[gi];
        for (j = 0; j < g[2]; j++) {
            int32_t yy = y + g[1] + (int32_t)j;
            uint32_t *p = cs_line(yy);
            for (i = 0; p && i < w; i++) {
                int32_t xx = x - f->pad + g[0] + (int32_t)i;
                uint32_t a = g[3u + j * bpr + i / 2u];
                a = i & 1u ? a & 15u : a >> 4;
                if (a && (uint32_t)xx < 240u)
                    p[xx] = cs_mix_i(p[xx], c, (a * 17u + 1u) * al >> 8);
            }
        }
        x += f->adv[gi] - cs_track;
    }
    return x - cs_dx;
}
PL_SUM void cs_mtext(const felucca_font_t *f, const char *s, int32_t cx, int32_t y, uint32_t c) { cs_text(f, s, cx - text_w(f, s) / 2, y, c, 256); }

/* ---- the characters ---- */
enum { CS_CAST, CS_VAN, CS_DOG, CS_EASEL, CS_HOTDOG, CS_GRAYDOG, CS_CRABF, CS_COAT };     /* CS_HOTDOG: Van's snack with no mustard; CS_GRAYDOG: gone gray; CS_EASEL 1: the raccoon with his magnifying glass; CS_CRABF: the crab with a face (idx); CS_COAT: Diggie, her coat running on below */
typedef struct {
    uint8_t kind, idx, z, flip;
    int16_t x, y;                                                /* its picture's top left corner on the screen */
    float cold, rim, a;                                          /* how far into the night's light; how bright its lit edge; how solid */
    float mul;                                                   /* darker than that by this */
    int8_t side;                                                 /* where the lit edge is: 1 right, -1 left */
    uint8_t x0, x1, y0, y1;                                      /* only this part of it (in its own dots) */
    uint8_t fx;                                                  /* CSX_*: something of its own */
    float k;                                                     /* and how much */
    const uint8_t *px;
    const uint16_t *pal;
} cs_sp;
enum { CSX_NONE, CSX_ZAP, CSX_ZAPR, CSX_RED, CSX_GRAY, CSX_BIRDS, CSX_MELT, CSX_BALL };
#define CS_CLEAR 0xFFFFFFFFu
PL_SUM uint32_t cs_565(uint32_t v) { return ((v >> 11) * 255u / 31u) << 16 | ((v >> 5 & 63u) * 255u / 63u) << 8 | (v & 31u) * 255u / 31u; }
PL_SUM const uint8_t *cs_bbox(const cs_sp *s)
{
    return EO_CS_BOX + 4u * (s->kind == CS_CAST ? s->idx : s->kind == CS_CRABF ? 8u : s->kind == CS_EASEL ? 29u + s->idx : 22u + (s->kind == CS_VAN ? s->idx : 4u));
}
CS_FN const uint8_t *cs_pic(uint32_t n, uint32_t *len)           /* a picture of EO_CS_PICS, still packed */
{
    const uint8_t *b = EO_CS_PICS;
    uint32_t a = eo_le32(b + 4u * n);
    *len = eo_le32(b + 4u * n + 4u) - a;
    return b + a;
}
CS_FN void cs_room(uint32_t n)                                   /* unpacks a room (0..7), the easel (9) or the raccoon's glass (28), once */
{
    uint32_t len;
    const uint8_t *p = cs_pic(n, &len);
    if (cs_have_room == n + 1u)
        return;
    eo_inflate(p, len, cs_room_px, sizeof cs_room_px);
    cs_have_room = n + 1u;
}
PL_SUM uint32_t cs_rgb3(const uint8_t *p) { return CSH(p[0], p[1], p[2]); }
CS_FN uint32_t cs_eye(int32_t x, int32_t y, int32_t cx, int32_t lx, int32_t ly)      /* the crab's open eye (face in crab6.py), or CS_CLEAR */
{
    int32_t ex = cx - 1 + lx * 2, ey = 12 - ly * 2;
    if (x == ex - 1 && y == ey)
        return CSH(255, 222, 164);
    if (x >= ex && x <= ex + 1 && y >= ey + 1 && y <= ey + 2)
        return CSH(8, 12, 8);
    if (x >= ex - 1 && x <= ex + 2 && y >= ey && y <= ey + 3)
        return CSH(58, 32, 16);
    if (x >= cx - 2 && x <= cx + 2 && y >= 9 && y <= 10)
        return CSH(255, 222, 164);
    if ((x >= cx - 3 && x <= cx + 3 && y >= 11 && y <= 16) || (x >= cx - 2 && x <= cx + 2 && y == 17))
        return CSH(246, 206, 131);
    return CS_CLEAR;
}
enum { CSF_SHUT, CSF_LIDS, CSF_OPEN, CSF_HOLE, CSF_PEEK, CSF_WORRY };        /* the crab's faces */
CS_FN uint32_t cs_worry(int32_t x, int32_t y)                    /* she is worried (worry7.py): eyes wide, brows up in the middle, a wobbly mouth */
{
    int32_t cx = x < 49 ? 40 : 57, dx = x - cx, dy = y - 12, m = x < 49 ? x - 36 : 61 - x;
    if (dx >= -1 && dx <= 0 && dy >= -2 && dy <= 1)
        return CSH(0, 4, 0);
    if (dx * dx + dy * dy <= 18)
        return CSH(255, 222, 164);
    if (m >= 0 && m <= 5 && y == 6 - (2 * m + 2) / 5)
        return CSH(0, 4, 0);
    if (x >= 47 && x <= 57 && y == 26 - (x / 2 & 1 ? 0 : 1))
        return CSH(57, 32, 16);
    return x >= 46 && x <= 58 && y >= 23 && y <= 28 ? CSH(246, 113, 49) : CS_CLEAR;
}
CS_QK uint32_t cs_src(const cs_sp *s, int32_t x, int32_t y)      /* the colour of a character's dot, or CS_CLEAR */
{
    uint32_t v, c;
    if (x < s->x0 || x >= s->x1 || y < s->y0 || y >= s->y1)
        return CS_CLEAR;
    if (s->kind == CS_DOG || s->kind == CS_COAT) {
        char q = (char)s->px[(uint32_t)(y > 63 ? 63 : y) * (EO_DOG_W + 1) + (uint32_t)x];
        static const uint8_t D[10][3] = {{11, 11, 11}, {46, 46, 46}, {90, 90, 90}, {184, 184, 184}, {255, 255, 255}, {44, 62, 153}, {143, 180, 255}, {214, 214, 214}, {244, 162, 89}, {139, 76, 50}};
        return q == '.' ? CS_CLEAR : q >= 'A' && q <= 'J' ? cs_rgb3(D[q - 'A']) : 0u;
    }
    if (s->kind == CS_CRABF && s->idx) {
        c = CS_CLEAR;
        if (s->idx == CSF_WORRY)
            c = cs_worry(x, y);
        else if (s->idx == CSF_OPEN)
            c = x < 49 ? cs_eye(x, y, 41, 0, 0) : cs_eye(x, y, 57, 0, 0);
        else if (s->idx == CSF_HOLE)
            c = x < 49 ? cs_eye(x, y, 41, 1, 1) : cs_eye(x, y, 57, 1, 1);
        else if (s->idx == CSF_PEEK && x >= 49)
            c = cs_eye(x, y, 57, 1, 1);
        if (c != CS_CLEAR)
            return c;
        if (s->idx <= CSF_HOLE && x >= 43 && x <= 54 && y >= 23 && y <= 28)
            return x >= 46 && x <= 51 && y >= 26 && y <= 27 ? y == 26 ? CSH(8, 12, 8) : CSH(131, 72, 49) : CSH(247, 113, 49);
    }
    v = s->px[(uint32_t)y * 48u + (uint32_t)x / 2u];
    v = x & 1 ? v & 15u : v >> 4;
    if (s->fx == CSX_BIRDS && y >= 66 && !((x >= 10 && x <= 25) || (x >= 39 && x <= 54) || (x >= 69 && x <= 84)))
        return CS_CLEAR;                                             /* the birds without their wire */
    if (s->kind == CS_HOTDOG) {                                      /* the squiggle along the sausage, painted over in the sausage's own tones */
        static const uint8_t A[6][2] = {{72, 74}, {67, 76}, {65, 77}, {64, 76}, {64, 72}, {64, 69}};
        if (y >= 29 && y <= 34 && x >= A[y - 29][0] && x < A[y - 29][1])
            return y > 30 ? CSH(150, 92, 56) : CSH(184, 120, 74);
    }
    if (!v)
        return CS_CLEAR;
    c = s->kind == CS_EASEL ? cs_rgb3(cs_room_px + 3u * v) : cs_565(s->pal[v]);
    if (s->kind == CS_HOTDOG && y >= 28 && y <= 30 && x >= 67 && x < 78 && (c >> 8 & 255u) > 95u)
        return CSH(16, 24, 16);
    if (s->kind == CS_GRAYDOG && x >= 57 && x <= 80 && y >= 27 && y <= 41 && (c >> 8 & 255u) <= (c >> 16) + 6u) {
        v = ((c >> 16) * 77u + (c >> 8 & 255u) * 151u + (c & 255u) * 28u) >> 8;
        return CSH(v, v, v);
    }
    return c;
}
PL_SUM pl_c cs_lamp(pl_c c)                                       /* the cold light (lamp in night5.py) */
{
    float m = pl_max(c.r, pl_max(c.g, c.b));
    return (pl_c){c.r * 0.31f, c.g * 0.46f, c.b * 0.70f + m * 0.28f};
}
PL_SUM float cs_lum(pl_c c) { return c.r * 0.36f + c.g * 0.56f + c.b * 0.08f; }
CS_FN uint32_t cs_lit(const cs_sp *s, uint32_t c, int32_t x, int32_t y, const uint8_t *al)      /* a dot in the scene's light. al: which dots of the five rows round it are solid (its own is the third) */
{
    pl_c o = cs_un(c), n;
    float m = pl_max(o.r, pl_max(o.g, o.b));
    int32_t d, sd = s->flip ? -s->side : s->side;
#define AL(dx, dy) al[(2 + (dy)) * 112 + 8 + x + (dx)]
    if (s->fx == CSX_GRAY) {
        float g = pl_cl((cs_lum(o) - 0.502f) * 1.15f + 0.463f);
        o = pl_lerp(o, (pl_c){g, g, g}, s->k);
    }
    if (s->fx == CSX_RED)
        o = (pl_c){o.r + (1.0f - o.r) * s->k, o.g * (1.0f - 0.75f * s->k), o.b * (1.0f - 0.75f * s->k)};
    if (s->fx == CSX_MELT) {                                         /* (dream23.py lit) the air's light in her blacks, the city's on her edges */
        float f = 0.141f * (1.0f - m) * (1.0f - s->mul), e = (!AL(2, -1) || !AL(-2, -1)) ? 0.30f * (1.0f - s->mul) : 0.0f;
        return cs_to((pl_c){pl_cl(o.r + f + e), pl_cl(o.g + 0.93f * f + 0.87f * e), pl_cl(o.b + 1.24f * f + 0.63f * e)});
    }
    if (s->fx == CSX_BALL) {                                         /* Simone in the dark: only her crystal ball has light of its own (s->k) */
        float dx = (float)(x - 48) * 0.85f, dy = (float)(y - 9), ds = pl_sqrt(dx * dx + dy * dy), dark = m < 60.0f / 255.0f ? 0.3f : 1.0f, l = fm_floorf(pl_cl(1.5f - ds / 38.0f) * 5.0f) * 0.2f + (!AL(0, -1) && dark == 1.0f && ds < 56.0f ? 0.35f : 0.0f);
        if (y < 16 && s->idx & 1u)
            l = 1.0f;
        return cs_to(pl_lerp(cs_lamp(o), (pl_c){pl_cl(o.r * 1.06f + 0.047f), pl_cl(o.g * 1.04f + 0.047f), pl_cl(o.b * 0.94f + 0.047f)}, pl_cl(l) * s->k * dark));
    }
    if (s->cold > 0.0f) {
        n = cs_lamp(o);
        if (s->rim > 0.0f && m > 75.0f / 255.0f)
            for (d = 1; d <= 4; d++)
                if (!AL(d * sd, 0) || !AL(d * sd, -(d / 2))) {       /* open air within a few dots: the edge that is lit */
                    n = pl_lerp(n, (pl_c){pl_cl(o.r * 1.05f + 0.039f), pl_cl(o.g * 1.02f + 0.039f), pl_cl(o.b * 0.80f + 0.039f)}, s->rim);
                    break;
                }
        o = pl_lerp(o, n, s->cold);
    }
    if ((s->fx == CSX_ZAP || s->fx == CSX_ZAPR) && cs_zk > 0.02f) {  /* caught by the lightning (zap in scene5_v8.py): two hard steps of pink-white, the far side in shadow, a white edge */
        const uint8_t *b = cs_bbox(s);
        float cx = s->fx == CSX_ZAPR ? 34.0f : s->kind == CS_COAT ? 23.5f : 0.5f * (float)(b[0] + b[2] - 1), hw = s->fx == CSX_ZAPR ? 23.0f : s->kind == CS_COAT ? 22.0f : 0.5f * (float)(b[2] - 1 - b[0]);
        float xx = s->flip ? 2.0f * cx - (float)x : (float)x, w = (xx - cx) * (float)cs_zs / hw + 0.10f * pl_s((float)y * 0.35f), st = w > 0.28f ? 1.0f : w > -0.12f ? 0.55f : 0.0f, lum = pl_max(o.r, pl_max(o.g, o.b)), bk = (0.42f + 0.66f * lum) * 0.8f * st;
        int32_t zs = s->flip ? -cs_zs : cs_zs;
        if (!AL(zs, 0) || !AL(2 * zs, 0) || !AL(zs, -1) || !AL(2 * zs, -1) || !AL(0, -1))
            n = PLC(255, 226, 250);
        else if (lum < 0.24f)
            n = pl_mul(o, 0.6f);
        else {
            float u = (1.0f - st), v = 0.2f * st;
            n = (pl_c){o.r * (0.62f * u + v) + bk, o.g * (0.36f * u + v) + bk * 0.745f, o.b * (0.62f * u + v) + bk * 0.933f};
        }
        o = pl_lerp(o, n, cs_zk);
    }
#undef AL
    return cs_to(pl_mul(o, s->mul));
}
CS_FN cs_sp cs_new(uint32_t kind, uint32_t idx)
{
    cs_sp s = {0};
    s.kind = (uint8_t)kind;
    s.idx = (uint8_t)idx;
    s.z = 2;
    s.a = 1.0f;
    s.mul = 1.0f;
    s.side = 1;
    s.x1 = 96;
    s.y1 = 72;
    if (kind == CS_DOG || kind == CS_COAT) {
        s.x1 = EO_DOG_W;
        s.y1 = kind == CS_DOG ? 64 : 80;
        s.px = (const uint8_t *)EO_DOGP(idx);
    } else if (kind == CS_CAST || kind == CS_CRABF) {
        uint32_t w = kind == CS_CRABF ? 8u : idx;
        s.px = eo_pic(EO_PIC_CAST, w);
        s.pal = EO_CAST_PAL[w / 2u];
    } else if (kind == CS_EASEL) {
        cs_room(idx ? 28u : 9u);
        s.px = cs_room_px + 48;
    } else {
        s.px = EO_VANP(kind == CS_VAN ? idx : 4u);
        s.pal = EO_CAST_PAL[2];
    }
    return s;
}
/* Most characters are a stored picture in 16 colours in an even light. Those (plain) take a short way: a dot's colour depends on nothing but its
 * number and whether it is on a lit edge, so each is worked out once a strip. */
CS_QK void cs_draw(const cs_sp *s)
{
    uint8_t *al = cs_w.al;
    uint32_t *col = cs_w.col, tone[2][16], done[2] = {0, 0};
    int32_t W = s->kind == CS_DOG || s->kind == CS_COAT ? EO_DOG_W : 96, z = s->z, j, i, k, was = -99, x = s->x + cs_dx, y = s->y + cs_dy, y1 = y + (int32_t)s->y1 * z, h = cs_h, lo = x < 0 ? -x / z : 0, hi = 240 - x <= 0 ? 0 : (239 - x) / z + 1, a0, a1;
    uint32_t a = (uint32_t)(s->a * 256.0f), edge = s->cold > 0.0f || s->fx == CSX_MELT || s->fx == CSX_BALL || s->fx == CSX_ZAP || s->fx == CSX_ZAPR;
    uint32_t plain = !s->fx && (s->kind == CS_CAST || s->kind == CS_VAN || (s->kind == CS_CRABF && !s->idx)), rim = s->cold > 0.0f && s->rim > 0.0f;
    int32_t sd = s->flip ? -s->side : s->side;
    hi = hi > W ? W : hi;
    if (y >= cs_y0 + CS_SH || y1 <= cs_y0 || !a || lo >= hi)
        return;
    a0 = s->flip ? W - hi : lo;                                      /* the columns of it that are on the screen */
    a1 = s->flip ? W - lo : hi;
    a0 = a0 < s->x0 ? s->x0 : a0;
    a1 = a1 > s->x1 ? s->x1 : a1;
    for (j = y < cs_y0 ? cs_y0 : y; j < y1 && j < cs_y0 + CS_SH && j < h; j++) {
        uint32_t *p = cs_px + (j - cs_y0) * 240;
        int32_t v = (j - y) / z;
        if (v < s->y0)
            continue;
        if (s->fx == CSX_MELT)                                       /* in the void she has no floor: her coat melts into the dark */
            a = (uint32_t)(256.0f * s->a * (1.0f - s->rim * pl_ease(((float)j - (196.0f - 46.0f * s->k)) * (1.0f / 40.0f))));
        if (v != was) {                                              /* a new row of its dots, coloured once */
            const uint8_t *px = s->px + (uint32_t)v * 48u;
            if (edge)                                                /* (which dots round it are solid: only some lights ask. The next row down needs one new row of them) */
                for (k = -2; k <= 2; k++) {
                    uint8_t *q = al + (k + 2) * 112;
                    int32_t e0 = a0 - 8 < s->x0 ? s->x0 : a0 - 8, e1 = a1 + 8 > s->x1 ? s->x1 : a1 + 8;
                    if (v == was + 1 && k < 2) {
                        for (i = 0; i < 112; i++)
                            q[i] = q[i + 112];
                        continue;
                    }
                    for (i = 0; i < 112; i++)
                        q[i] = 0;
                    if (v + k < s->y0 || v + k >= s->y1)
                        continue;
                    if (plain) {
                        const uint8_t *r = px + k * 48;
                        for (i = e0; i < e1; i++)
                            q[i + 8] = (i & 1 ? r[i >> 1] & 15u : r[i >> 1] >> 4) != 0u;
                    } else
                        for (i = e0; i < e1 && i < W; i++)
                            q[i + 8] = cs_src(s, i, v + k) != CS_CLEAR;
                }
            for (i = 0; i < W; i++)
                col[i] = CS_CLEAR;
            for (i = a0; i < a1; i++)
                if (plain) {
                    uint32_t n = i & 1 ? px[i >> 1] & 15u : px[i >> 1] >> 4, e = 0;
                    if (!n)
                        continue;
                    if (rim) {                                       /* (the same test as in cs_lit) */
                        const uint8_t *q = al + 2 * 112 + 8 + i;
                        for (k = 1; k <= 4 && !e; k++)
                            e = !q[k * sd] || !q[k * sd - (k / 2) * 112];
                    }
                    if (!(done[e] >> n & 1u)) {
                        done[e] |= 1u << n;
                        tone[e][n] = cs_lit(s, cs_565(s->pal[n]), i, v, al);
                    }
                    col[i] = tone[e][n];
                } else {
                    uint32_t c = cs_src(s, i, v);
                    if (c != CS_CLEAR)
                        col[i] = cs_lit(s, c, i, v, al);
                }
            was = v;
        }
        for (i = lo; i < hi; i++) {
            uint32_t c = col[s->flip ? W - 1 - i : i];
            int32_t xx = x + i * z;
            if (c != CS_CLEAR)
                for (k = 0; k < z; k++)
                    if ((uint32_t)(xx + k) < 240u)
                        p[xx + k] = a >= 256u ? c : cs_mix_i(p[xx + k], c, a);
        }
    }
}
/* a character standing at x (the left edge of what is drawn of it), its feet at row `feet` (screen) */
PL_SUM void cs_place(cs_sp *s, int32_t x, int32_t feet)
{
    const uint8_t *b = cs_bbox(s);
    s->x = (int16_t)(x - (s->flip ? 96 - b[2] : b[0]) * s->z);
    s->y = (int16_t)(feet - b[3] * s->z);
}
PL_SUM int32_t cs_wide(const cs_sp *s) { const uint8_t *b = cs_bbox(s); return (b[2] - b[0]) * s->z; }
/* walking (stepping in scene5_v8.py): the foot that is off the ground. p: how many steps so far */
CS_FN void cs_step(const cs_sp *s, float p)
{
    const uint8_t *b = cs_bbox(s);
    int32_t k = (int32_t)p & 1, up = cs_int(2.0f * pl_s(PL_PI * pl_frac(p)) + 0.5f), mid = (b[0] + b[2]) / 2;
    cs_sp q = *s;
    q.y1 = (uint8_t)(b[3] - 7);
    cs_draw(&q);
    q.y0 = q.y1;
    q.y1 = b[3];
    if (k) q.x0 = (uint8_t)mid; else q.x1 = (uint8_t)mid;           /* the foot that stands */
    cs_draw(&q);
    q.x0 = k ? 0 : (uint8_t)mid;
    q.x1 = k ? (uint8_t)mid : 96;
    q.y = (int16_t)(q.y - up * q.z);
    cs_draw(&q);
}
/* a character at any size, not only whole ones: z screen dots to one of its own, (x, y) its corner */
CS_FN void cs_draw_at(const cs_sp *s, float x, float y, float z)
{
    static const uint8_t none[5 * 112] = {0};
    int32_t W = s->kind == CS_DOG || s->kind == CS_COAT ? EO_DOG_W : 96, i, j;
    float iz = 1.0f / z;
    for (j = cs_y0; j < cs_y0 + CS_SH && j < cs_h; j++) {
        int32_t v = cs_int(((float)j + 0.5f - y) * iz), was = -1;
        uint32_t c = CS_CLEAR;
        if (v < 0 || v >= s->y1)
            continue;
        for (i = 0; i < 240; i++) {
            int32_t u = cs_int(((float)i + 0.5f - x) * iz);
            if (u < 0 || u >= W)
                continue;
            if (u != was) {
                c = cs_src(s, s->flip ? W - 1 - u : u, v);
                if (c != CS_CLEAR)
                    c = cs_lit(s, c, 0, 0, none);
                was = u;
            }
            if (c != CS_CLEAR)
                cs_px[(j - cs_y0) * 240 + i] = c;
        }
    }
}
