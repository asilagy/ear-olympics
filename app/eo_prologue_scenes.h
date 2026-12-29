/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 asilagy */
/* The prologue's shots (eo_prologue.h). Each is the film's own formula (gen16.py, the function named in the comment) in three parts:
 * what holds for the whole picture, what a row of light needs, and the sharp things drawn over it. */
#pragma once

#define PL_STEPS 138                     /* how many steps a flight looks ahead */
static float pl_zs[PL_STEPS] PLAT_POOL;  /* and how far each is */
#define PL_STAR EO_PL_LAYOUT             /* 70 x (x, y, phase) */
#define PL_SPR (EO_PL_LAYOUT + 210)      /* 24 flowers' sizes */
#define PL_TH (EO_PL_LAYOUT + 234)       /* 34 buildings' places */
#define PL_MNT (EO_PL_LAYOUT + 268)      /* two far ranges, 240 columns each */

enum { PL_BLACK, PL_NOISE, PL_NOTHING, PL_LAND, PL_STORY, PL_RIVER, PL_HARMONY, PL_AGES, PL_HISTORY, PL_CLOUDS };
typedef struct {
    uint8_t id, slot;
    float t;                             /* the shot's own clock */
    uint32_t s0, s1, s2;                 /* its soft lights: s0..s1 in the sky, s1..s2 over everything */
    pl_light l[3];
    uint32_t nl;
    pl_c top, bot;
    /* the landscape */
    float clouds, sea, sweep, joy, sad, flow, starsk, line, open, ct;
    pl_c lite, shade, rock[2], green[2];
    float dim;
    /* the flight */
    float cx, cz, sy, cy, cam, hor, tr, roll, u, w, a, b;
    pl_c c[6];
    float pw[66], fog[PL_STEPS];
    uint8_t s[PL_W], at[PL_W], land[PL_W];
    float ys[PL_W], wx[PL_W], wz[PL_W];
    pl_c col[PL_W];
    /* the sky's clock */
    float day, rate, bl, ages, gone, ck, chy, ax[2], ay[2];
} pl_scene;
#define pl_sc PL_LENT(pl_scene, [2], PL_AT_SC)
static float pl_hilly[PL_W] PLAT_POOL;   /* the near hill, by column */

PL_IN float pl_powt_i(const pl_scene *q, float x)        /* x (0..1) to the shot's own power, by table */
{
    float f = pl_cl(x) * 64.0f;
    int32_t i = (int32_t)f;
    return q->pw[i] + (q->pw[i + 1] - q->pw[i]) * (f - (float)i);
}
PL_SUM float pl_powt(const pl_scene *q, float x) { return pl_powt_i(q, x); }
PL_ONCE void pl_powers(pl_scene *q, float p)
{
    uint32_t i;
    for (i = 0; i < 66u; i++)
        q->pw[i] = pl_pow((float)i * (1.0f / 64.0f), p);
}
PL_SUM float pl_flower(uint32_t i) { return (float)PL_SPR[i % 24u] * (1.0f / 255.9f); }
PL_SUM float pl_frac(float x) { return x - fm_floorf(x); }
PL_SUM float pl_flx(uint32_t i) { return (float)(int32_t)(6.0f + (float)(i % 24u) * (228.0f / 23.0f)); }

/* ---- shared pieces ---- */
static PLAT_RAM_CODE __attribute__((noinline)) void pl_orbs(const pl_scene *q, float Y, pl_c *L, float t)
{
    uint32_t i, j;
    for (i = 0; i < q->nl; i++) {
        const pl_light *o = &q->l[i];
        if (o->y < 140.0f && o->y > -110.0f && o->i > 0.0f)
            for (j = 0; j < PL_W; j++)
                L[j] = pl_orb_i(L[j], o, (float)(2u * j) + 0.5f, Y, t);
    }
}
PL_ONCE void pl_ring(pl_c *L, float Y, float x, float y, float p, pl_c col, float k)     /* a widening ring, flattened a little */
{
    uint32_t j;
    float dy = (Y - y) * (1.0f / 0.86f), dy2 = dy * dy;
    if (k <= 0.01f || p <= 0.0f || dy2 > (p + 5.0f) * (p + 5.0f))
        return;
    for (j = 0; j < PL_W; j++) {
        float dx = (float)(2u * j) + 0.5f - x, d2 = dx * dx + dy2, d;
        if (d2 > (p + 5.0f) * (p + 5.0f) || (p > 5.0f && d2 < (p - 5.0f) * (p - 5.0f)))
            continue;
        d = (pl_sqrt(d2) - p) * (1.0f / 1.8f);
        L[j] = pl_add(L[j], col, pl_e(d * d) * k);
    }
}
PL_ONCE void pl_stars(const pl_scene *q, float k, float al, uint32_t shake)
{
    uint32_t i;
    if (k * al <= 0.02f)
        return;
    for (i = 0; i < 70u; i++) {
        float x = PL_STAR[i * 3u], y = PL_STAR[i * 3u + 1u], b = k * (0.55f + 0.45f * pl_s(q->t * 2.0f + (float)PL_STAR[i * 3u + 2u]));
        uint8_t *p;
        pl_c c;
        if (shake) {                                                 /* in harmony they stand in rows */
            x = pl_mix(x, (float)(18u + (i % 40u) % 8u * 29u), q->line);
            y = pl_mix(y, (float)(12u + (i % 40u) / 8u * 20u), q->line);
        }
        if ((int32_t)y >= (int32_t)pl_clip[(int32_t)x >> 1])
            continue;
        p = &pl_fb[(int32_t)y * 240 + (int32_t)x];
        c = pl_mul(PLC(255, 250, 225), b);
        if (pl_avg(pl_rgb[*p < 96u ? *p : 0u]) < pl_avg(c))
            pl_put((int32_t)x, (int32_t)y, c, al);
    }
}

/* ---- the one landscape the story keeps coming back to (vista) ---- */
PL_ONCE void pl_vista_at(pl_scene *q)
{
    pl_c bare = PLC(66, 52, 62);
    float b = pl_avg(q->bot), l = 0.35f * pl_cl(b * 2.0f - 0.55f), g;
    uint32_t i;
    pl_powers(q, 1.25f);
    q->lite = pl_lerp(pl_mul(q->bot, 1.08f), PLC(255, 236, 200), l);
    q->shade = pl_lerp(q->top, q->bot, 0.45f);
    g = q->joy * 0.7f * (1.0f - q->sad * 0.7f);
    q->rock[0] = pl_lerp(pl_mul(bare, 1.1f), q->bot, 0.42f);
    q->rock[1] = pl_lerp(bare, q->bot, 0.2f);
    for (i = 0; i < 2u; i++)
        q->rock[i] = pl_lerp(q->rock[i], pl_lerp(PLC(88, 110, 96), q->bot, 0.35f - 0.15f * (float)i), g);
    q->dim = 0.55f + 0.45f * pl_cl(b * 1.5f);
}
static PLAT_RAM_CODE __attribute__((noinline)) void pl_vista_row(pl_scene *q, float Y, pl_c *L)
{
    float k = pl_powt_i(q, Y * (1.0f / 132.0f)), t = q->ct, y0 = 172.0f - 36.0f * q->sea, cy = Y * 1.7f + 20.0f, sw, rw;
    pl_c base = pl_lerp_i(q->top, q->bot, k), wat, dk = pl_lerp_i(PLC_I(8, 6, 18), PLC_I(40, 24, 40), k);
    uint32_t j, i, sky = 0;
    const uint8_t *m0 = PL_MNT, *m1 = PL_MNT + 240;
    wat = pl_lerp_i(pl_mul_i(q->bot, 0.86f), pl_mul_i(pl_lerp_i(q->top, PLC_I(16, 40, 84), 0.45f), 0.8f), pl_cl((Y - y0) * (1.0f / 34.0f)));
    for (j = 0; j < PL_W; j++) {
        float X = (float)(2u * j) + 0.5f, h = pl_hilly[j], a, n, v;
        if (Y > h + 1.0f)
            continue;
        a = 90.0f + 0.125f * (float)(m0[2u * j] + m0[2u * j + 1u]);
        v = 90.0f + 0.125f * (float)(m1[2u * j] + m1[2u * j + 1u]);
        if (Y > pl_min(a, v) + 1.0f)
            continue;
        sky = 1;
        L[j] = base;
        if (q->open < 1.0f) {
            float e = pl_cl(q->open * 1.9f - Y * (0.9f / 184.0f) + 0.18f * (pl_nz_i(X * 0.55f + t * 6.0f, cy) - 0.5f));
            L[j] = pl_lerp_i(dk, base, e * e * (3.0f - 2.0f * e));
        }
        n = pl_nz_i(X * 0.55f + t * 3.0f, cy);
        if (n > 0.48f)
            L[j] = pl_lerp_i(L[j], pl_lerp_i(q->shade, q->lite, pl_cl((n - 0.48f) * 1.8f + k * 0.55f)), pl_step_i(0.48f, 0.76f, n) * q->clouds);
    }
    if (sky)
        pl_orbs(q, Y, L, q->t);
    sw = 5.0f * pl_s_i(Y * 0.6f + t * 3.0f);
    rw = 1.0f / (5.0f + pl_max(Y - y0, 0.0f) * 0.55f);
    for (j = 0; j < PL_W; j++) {
        float X = (float)(2u * j) + 0.5f, h = pl_hilly[j], d, o;
        pl_c f;
        if (Y < h + 1.0f)
            for (i = 0; i < 2u; i++) {                               /* the ranges */
                d = Y - (90.0f + 0.125f * (float)(PL_MNT[i * 240u + 2u * j] + PL_MNT[i * 240u + 2u * j + 1u]));
                if (d > -1.0f)
                    L[j] = pl_lerp_i(L[j], pl_lerp_i(q->rock[i], q->bot, pl_e_i(d * (1.0f / 12.0f)) * 0.3f), pl_cl(d * 0.5f + 0.5f));
            }
        if (q->sea > 0.0f && Y < h + 1.0f && (d = Y - y0 - pl_s_i(X * (1.0f / 9.0f) + t)) > -1.0f) {     /* the water */
            float r = pl_s_i(Y * 1.45f + X * 0.05f + t * 3.4f + 4.0f * pl_nz_i(X * 2.0f, Y * 4.0f));
            f = wat;
            if (r > 0.72f) {
                f.r += 0.1f;
                f.g += 0.1f;
                f.b += 0.1f;
            }
            if (r > -0.15f)
                for (i = 0; i < q->nl; i++)
                    f = pl_add_i(f, q->l[i].c, pl_e_i(pl_abs(X - q->l[i].x + sw) * rw) * 0.62f * q->l[i].i);
            L[j] = pl_lerp_i(L[j], f, pl_cl(d * 0.5f + 0.5f));
        }
        d = Y - h;
        if (d > -1.0f) {                                             /* the near hill */
            float g = pl_cl((q->sweep - X) * (1.0f / 26.0f)) * q->joy, x = 0.72f + 0.6f * pl_nz_i(X * 3.0f, Y * 3.0f), rim;
            f = pl_mul_i(pl_lerp_i(PLC_I(66, 52, 62), pl_lerp_i(PLC_I(150, 184, 84), PLC_I(40, 82, 52), pl_cl(d * (1.0f / 30.0f))), g), x);
            f = pl_mul_i(pl_lerp_i(f, PLC_I(30, 52, 96), 0.6f * q->sad), q->dim);
            rim = pl_e_i(d * (1.0f / 2.2f));
            for (i = 0; i < q->nl; i++) {
                const pl_light *l = &q->l[i];
                float dx = X - l->x, dy = (Y - l->y) * 0.8f;
                o = pl_e_i(pl_sqrt_i(dx * dx + dy * dy) * (1.0f / 60.0f)) * 0.28f;
                if (rim > 0.01f)
                    o += rim * pl_e_i(pl_abs(dx) * (1.0f / 70.0f)) * 0.75f;
                f = pl_add_i(f, l->c, o * l->i);
            }
            L[j] = pl_lerp_i(L[j], f, pl_cl(d * 0.5f + 0.5f));
        }
    }
}
PL_ONCE void pl_flowers(const pl_scene *q, float al, float under)       /* `under`: the row the water has reached */
{
    static const uint8_t C[4][3] = {{255, 130, 126}, {255, 214, 120}, {255, 246, 220}, {190, 112, 160}};
    float dm = 0.45f + 0.55f * pl_cl(pl_avg(q->bot) * 1.6f);
    uint32_t i;
    for (i = 0; q->flow > 0.05f && i < 48u; i++) {
        float x = pl_flx(i), r = pl_flower(i), w, hh, y, le, z, a;
        const uint8_t *c;
        if (i >= 24u) {
            x += 5.0f;
            r = pl_frac(r * 7.0f);
        }
        w = q->flow * pl_cl((q->sweep - 12.0f - x) * (1.0f / 40.0f));
        if (w <= 0.05f)
            continue;
        hh = (7.0f + 9.0f * r) * w;
        y = pl_hill(x) + 3.0f + 6.0f * pl_frac(r * 5.0f);
        le = q->sad * 6.0f + 1.5f * pl_s(q->t * 1.4f + x * 0.05f);
        a = y > under ? al * 0.2f : al;
        pl_line(x, y, x + le, y - hh + q->sad * 4.0f, pl_mul(PLC(58, 104, 58), dm * (1.0f - 0.4f * q->sad)), a, 1);
        c = C[(uint32_t)(r * 4.0f) & 3u];
        z = 2.3f * w + 0.4f;
        pl_oval(x + le + 0.5f, y - hh + q->sad * 4.0f + 0.5f, z, z, pl_lerp(pl_mul(PLC(c[0], c[1], c[2]), dm), PLC(70, 90, 160), q->sad * 0.7f), a);
    }
}

/* ---- flying: every column walks outward over a map of heights (fly) ---- */
PL_ONCE void pl_fly_at(pl_scene *q, float cx, float cz, float yaw, float cam, float hor, float roll, float far, float p, float skyp)
{
    uint32_t i;
    q->cx = cx;
    q->cz = cz;
    q->sy = fm_sinf(yaw);
    q->cy = fm_cosf(yaw);
    q->cam = cam;
    q->hor = hor;
    q->roll = roll;
    q->tr = fm_tanf(roll);
    pl_powers(q, p);
    for (i = 0; i < PL_STEPS; i++)
        q->fog[i] = pl_powt(q, pl_zs[i] / far);
    pl_powers(q, skyp);
    for (i = 0; i < PL_W; i++) {
        q->s[i] = 255;                                               /* (no step taken yet) */
        q->at[i] = 254;
        q->ys[i] = 9999.0f;
        q->land[i] = 0;
    }
}
PL_IN float pl_rivx_i(float z) { return 46.0f * pl_s_i(z * (1.0f / 97.0f)) + 20.0f * pl_s_i(z * (1.0f / 41.0f) + 1.0f); }
PL_IN float pl_N_i(float x, float z) { return pl_nz_i(x * 0.5f, z * 0.5f); }
PL_IN float pl_N2_i(float x, float z) { return pl_nz_i(x * 0.5f + 80.0f, z * 0.5f + 40.0f); }
PL_SUM float pl_rivx(float z) { return pl_rivx_i(z); }
PL_SUM float pl_N(float x, float z) { return pl_N_i(x, z); }
PL_SUM float pl_N2(float x, float z) { return pl_N2_i(x, z); }
PL_IN int32_t pl_block(float v, float *f)                  /* which city block, and where in it (0..1) */
{
    int32_t i;
    v = v * (1.0f / 15.0f) + 1024.0f;
    i = (int32_t)v;
    *f = v - (float)i;
    return i;
}
PL_IN float pl_ground_(const pl_scene *q, float x, float z, float zz)   /* how high the land is at x, z */
{
    float n, d, w, op, bk;
    switch (q->id) {
    case PL_LAND:
        n = pl_N_i(x, z) * 0.75f + pl_N2_i(x * 2.1f, z * 2.1f) * 0.25f - 0.30f;
        return n <= 0.0f ? 0.0f : n * 120.0f * pl_cl((q->a + 60.0f - (z - q->cz)) * (1.0f / 60.0f));
    case PL_RIVER:
        op = pl_cl((z - 300.0f) * (1.0f / 130.0f));
        w = 11.0f + z * 0.018f + op * 150.0f;
        d = pl_abs(x - pl_rivx_i(z)) - w;
        if (d < 0.0f)
            return 0.0f;
        bk = pl_cl(d * (1.0f / 46.0f));
        n = pl_N_i(x, z) * 0.7f + pl_N2_i(x * 2.3f, z * 2.3f) * 0.3f;
        return 2.0f + bk * (18.0f + n * 92.0f) * (1.0f - op * 0.75f);
    case PL_HARMONY:
        d = pl_abs(x - pl_rivx_i(z) * 1.6f) - 13.0f;
        if (d <= 0.0f)
            return 0.0f;
        n = pl_N_i(x, z) * 0.75f + pl_N2_i(x * 2.1f, z * 2.1f) * 0.25f - 0.36f;
        return n <= 0.0f ? 0.0f : n * 118.0f * pl_cl(d * (1.0f / 40.0f));
    case PL_HISTORY:
        if (z < 430.0f || pl_abs(x) < 15.0f)
            return 0.0f;
        {
            float fx, fz;
            int32_t ix = pl_block(x, &fx), iz = pl_block(z, &fz);
            if (fx < 0.24f || fz < 0.24f)
                return 0.0f;
            n = (float)pl_city[(iz & 63) * 64 + (ix & 63)] * (1.0f / 255.0f);
            if (q->sad > 0.0f)                                       /* (in Diggie's dream, eo_cs_scenes.h: each tower goes back into the ground in its own time) */
                return n < 0.03f ? 0.0f : (12.0f + n * 66.0f) * (1.0f - pl_ease_i((q->sad - 0.1f - n * 0.9f) * (1.0f / 1.9f)));
            return n < 0.03f ? 0.0f : (12.0f + n * 66.0f) * pl_cl((z - 430.0f) * (1.0f / 70.0f));
        }
    default:                                                         /* above the clouds */
        n = pl_nz_i(x * 0.55f, z * 0.55f) * 0.7f + pl_nz_i(x * 1.3f + 80.0f, z * 1.3f + 40.0f) * 0.3f - 0.34f;
        (void)zz;
        return n <= 0.0f ? 0.0f : n * 46.0f;
    }
}
PL_SUM float pl_ground(const pl_scene *q, float x, float z, float zz) { return pl_ground_(q, x, z, zz); }
PL_SUM pl_c pl_soil(const pl_scene *q, uint32_t j, float x, float z, uint32_t s)   /* and what colour */
{
    float zz = pl_zs[s], n, sl, v, d, r, X = (float)(2u * j) + 0.5f;
    pl_c c;
    switch (q->id) {
    case PL_LAND:
        n = pl_N(x, z) * 0.75f + pl_N2(x * 2.1f, z * 2.1f) * 0.25f;
        sl = pl_N(x + 3.0f, z) - pl_N(x - 3.0f, z);
        v = 0.6f + sl * fm_tanhf((q->cx - x) * (1.0f / 22.0f)) * 8.0f;
        v = v < 0.05f ? 0.05f : v > 1.5f ? 1.5f : v;
        c = pl_mul(PLC(46, 28, 36), 0.6f + 0.9f * n);
        c = pl_add(c, PLC(255, 146, 66), v * pl_e(pl_abs(x - q->cx) / (40.0f + zz * 0.5f)) * 0.95f);
        d = (zz - q->a) * (1.0f / 16.0f);
        c = pl_add(c, PLC(255, 220, 150), pl_e(d * d) * 1.2f);
        break;
    case PL_RIVER: {
        float op = pl_cl((z - 300.0f) * (1.0f / 130.0f)), w = 11.0f + z * 0.018f + op * 150.0f;
        d = pl_abs(x - pl_rivx(z)) - w;
        if (d < 0.0f) {
            r = pl_s(z * 1.15f + 6.0f * pl_nz(x * 6.0f, z * 3.0f) + q->t * 4.0f);
            c = pl_lerp(q->c[0], q->c[1], pl_pow(pl_cl(zz * (1.0f / 170.0f)), 0.8f));
            if (r > 0.62f) {
                v = 0.12f * pl_e(zz * (1.0f / 120.0f));
                c.r += v;
                c.g += v;
                c.b += v;
            }
            if (r > -0.2f)
                c = pl_add(c, PLC(255, 190, 140), pl_e(pl_abs(X - 120.0f) / (8.0f + 260.0f / zz)) * (0.14f + 0.42f * q->w));
        } else if (d < 3.0f) {
            c = q->c[2];
        } else {
            sl = pl_N(x + 3.0f, z) - pl_N(x - 3.0f, z);
            v = 0.72f + sl * 5.0f;
            v = v < 0.4f ? 0.4f : v > 1.3f ? 1.3f : v;
            c = pl_mul(pl_lerp(q->c[3], PLC(70, 66, 84), pl_cl((pl_ground(q, x, z, zz) - 26.0f) * (1.0f / 40.0f))), v * pl_mix(0.62f, 1.0f, q->w));
        }
        return pl_lerp(c, q->c[4], q->fog[s]);
    }
    case PL_HARMONY:
        v = pl_ground(q, x, z, zz);
        if (v <= 0.5f) {
            r = pl_s(z * 1.1f + q->t * 4.0f + 5.0f * pl_nz(x * 6.0f, z * 3.0f));
            c = pl_lerp(PLC(40, 84, 166), q->bot, pl_pow(pl_cl(zz * (1.0f / 420.0f)), 1.4f));
            if (r > 0.75f)
                c = pl_add(c, PLC(220, 236, 255), 0.30f * pl_e(zz * (1.0f / 160.0f)));
        } else if (v < 30.0f && pl_nz(x * 31.0f, z * 27.0f) > 0.70f) {
            c = PLC(255, 150, 140);                                  /* flowers */
        } else {
            sl = 0.8f + (pl_N(x + 3.0f, z) - pl_N(x - 3.0f, z)) * 7.0f;
            c = pl_mul(pl_mixh(PLH(120, 170, 76), PLH(240, 206, 140), pl_cl((v - 22.0f) * (1.0f / 38.0f))), sl < 0.4f ? 0.4f : sl > 1.35f ? 1.35f : sl);
        }
        break;
    case PL_HISTORY: {
        static const uint8_t F[5][3] = {{150, 176, 84}, {214, 176, 92}, {110, 146, 76}, {188, 146, 84}, {236, 206, 120}};
        float ct = pl_cl((z - 430.0f) * (1.0f / 70.0f)), fx, fz;
        int32_t ix = pl_block(x, &fx), iz = pl_block(z, &fz);
        c = q->bot;
        if (ct < 1.0f) {                                             /* fields, and the road through them */
            float zi = fm_floorf(z * (1.0f / 34.0f)), gx = x * (1.0f / 26.0f) + 0.3f * pl_s(zi), gi = fm_floorf(gx);
            int32_t p = ((int32_t)(gi * 7.0f + zi * 13.0f) % 5 + 5) % 5;
            if (pl_abs(x - 6.0f * pl_s(z * (1.0f / 60.0f))) < 2.6f)
                c = PLC(214, 190, 150);
            else if (gx - gi < 0.07f || z * (1.0f / 34.0f) - zi < 0.06f)
                c = PLC(92, 104, 66);
            else
                c = pl_mul(PLC(F[p][0], F[p][1], F[p][2]), 0.82f + 0.16f * pl_s(p & 1 ? x * 2.0f : z * 1.6f) * pl_e(zz * (1.0f / 70.0f)) + 0.25f * (pl_N(x, z) - 0.5f));
        }
        if (ct > 0.0f) {                                             /* streets and roofs */
            float ho = (float)pl_city[(iz & 63) * 64 + (ix & 63)] * (1.0f / 255.0f);
            pl_c b;
            if (fx < 0.24f || fz < 0.24f || pl_abs(x) < 15.0f) {
                b = PLC(74, 68, 80);
                if (pl_abs(x) < 15.0f) {                             /* cars */
                    float ln = fm_floorf(x * (1.0f / 3.8f)), lx = x * (1.0f / 3.8f) - ln, cz = z + (x > 0.0f ? -34.0f : 34.0f) * q->b + ln * 11.0f;
                    if (lx > 0.3f && lx < 0.75f && cz - 24.0f * fm_floorf(cz * (1.0f / 24.0f)) < 2.6f)
                        b = PLC(255, 220, 140);
                }
            } else {
                b = pl_mul(PLC(100, 92, 112), 0.62f + 0.5f * pl_frac(ho * 17.0f));
            }
            c = pl_lerp(c, b, ct);
        }
        v = pl_avg(c);
        c = pl_lerp(c, (pl_c){v, v, v}, q->w * 0.45f);
        break;
    }
    default:
        n = pl_nz(x * 0.55f, z * 0.55f) * 0.7f + pl_nz(x * 1.3f + 80.0f, z * 1.3f + 40.0f) * 0.3f;
        sl = pl_nz(x * 0.5f, z * 0.55f + 2.75f) - pl_nz(x * 0.5f, z * 0.55f - 2.75f);
        c = pl_lerp(q->c[0], q->c[1], pl_cl((n - 0.32f) * 2.1f - sl * 2.0f));
        c = pl_add(c, PLC(255, 196, 110), pl_e(pl_abs(X - 120.0f) / (16.0f + zz * 0.12f)) * pl_cl(n * 1.4f - 0.3f) * 0.5f * q->w);
        break;
    }
    return pl_lerp(c, q->bot, q->fog[s]);
}
static PLAT_RAM_CODE __attribute__((noinline)) uint32_t pl_fly_walk(pl_scene *q, float Y)                    /* on to what this row sees, and how many columns see sky */
{
    uint32_t j, n = 0;
    for (j = 0; j < PL_W; j++) {
        uint32_t s = q->s[j];
        float sx, slope, ys = q->ys[j];
        if (s == PL_STEPS) {
            n++;
            continue;
        }
        if (ys <= Y)
            continue;
        sx = ((float)(2u * j) + 0.5f - 120.0f) * (1.0f / 128.0f);
        slope = q->hor + sx * 128.0f * q->tr;
        do {
            float z, x;
            s = s == 255u ? 0u : s + 1u;
            if (s == PL_STEPS)
                break;
            z = pl_zs[s];
            x = q->cx + z * q->sy + sx * z * q->cy;
            q->wx[j] = x;
            q->wz[j] = q->cz + z * q->cy - sx * z * q->sy;
            ys = (q->cam - pl_ground_(q, x, q->wz[j], z)) * 128.0f / z + slope;
        } while (ys > Y);
        q->s[j] = (uint8_t)s;
        q->ys[j] = ys;
        if (s == PL_STEPS) {
            q->land[j] = (uint8_t)(Y + 1.5f);
            n++;
        }
    }
    return n;
}
static PLAT_RAM_CODE __attribute__((noinline)) void pl_flysky(const pl_scene *q, float Y, pl_c *L, float t, float clouds)
{
    pl_c mid = pl_lerp_i(q->top, q->bot, 0.5f), hi = pl_add_i(pl_mul_i(q->bot, 0.5f), PLC_I(255, 232, 196), 0.5f);
    uint32_t j;
    for (j = 0; j < PL_W; j++) {
        float X = (float)(2u * j) + 0.5f, yy = Y - (X - 120.0f) * q->tr, k, n;
        if (q->s[j] != PL_STEPS)
            continue;
        k = pl_powt_i(q, yy / q->hor);
        L[j] = pl_lerp_i(q->top, q->bot, k);
        n = pl_nz_i(X * 0.5f + t * 4.0f, yy * 1.8f + 70.0f);
        if (n > 0.48f)
            L[j] = pl_lerp_i(L[j], pl_lerp_i(mid, hi, pl_cl((n - 0.45f) * 2.0f + 0.4f * k)), pl_step_i(0.48f, 0.76f, n) * clouds);
    }
}
PL_ONCE void pl_fly_land(pl_scene *q, float Y, pl_c *L)
{
    uint32_t j;
    for (j = 0; j < PL_W; j++) {
        uint32_t s = q->s[j];
        if (s == PL_STEPS)
            continue;
        if (q->at[j] != s) {
            q->at[j] = (uint8_t)s;
            q->col[j] = pl_soil(q, j, q->wx[j], q->wz[j], s);
        }
        L[j] = q->col[j];
        if (q->id == PL_HISTORY && q->wz[j] > 470.0f) {              /* the walls, and their windows going out one by one */
            float zz = pl_zs[s], dn = (Y - q->ys[j]) * zz * (1.0f / 128.0f), x = q->wx[j], z = q->wz[j], fx, fz, a, b;
            int32_t ix, iz;
            if (dn <= 1.5f || pl_abs(x) < 15.0f)
                continue;
            ix = pl_block(x, &fx);
            iz = pl_block(z, &fz);
            if (fx <= 0.2533f)
                continue;
            L[j] = pl_mul(L[j], 0.80f);
            a = dn * (1.0f / 5.2f);
            b = (x + z) * (1.0f / 3.2f);
            if (zz < 190.0f && a - (float)(int32_t)a > 0.5f && b - fm_floorf(b) < 0.53f) {
                uint32_t w = (uint32_t)((int32_t)a * 7 + (int32_t)fm_floorf(b) * 13 + (int32_t)((uint32_t)pl_city[(iz & 63) * 64 + (ix & 63)] * 50u / 255u) + 5000) % 5u;
                if ((float)w < q->a)
                    L[j] = pl_lerp(PLC(255, 216, 132), q->bot, zz * (1.0f / 260.0f));
                else
                    L[j] = pl_mul(L[j], 0.72f);
            }
        }
    }
}

/* ---- sun and moon, the clock, and the chord nobody looks at (overhead) ---- */
PL_ONCE void pl_overhead_at(pl_scene *q, float s)
{
    static const uint8_t C[2][3] = {{255, 224, 140}, {214, 224, 246}};
    uint32_t o;
    int32_t i;
    q->day = pl_days(s);
    q->rate = pl_rate(pl_min(s, PL_STOP - 0.05f));
    q->bl = pl_ease((q->rate - 0.5f) * (1.0f / 1.6f));
    q->gone = pl_ease((s - 20.6f) * (1.0f / 4.6f));
    q->ages = pl_ease((s - 27.0f) * 0.25f);
    q->chy = 70.0f - 16.0f * pl_ease(s * 0.4f);
    q->ck = pl_ease((s - 1.0f) * 0.5f) * (1.0f - pl_ease((s - 41.6f) * 0.4f));
    q->s0 = pl_nspot;
    for (o = 0; o < 2u; o++) {
        int32_t tail = (int32_t)(2.0f + 9.0f * pl_min(1.0f, q->rate * 0.5f));
        float r = o ? 13.6f : 18.7f, a = 6.2831853f * pl_frac(q->day + 0.5f * (float)o);
        q->ax[o] = 120.0f - 126.0f * fm_cosf(a);
        q->ay[o] = 134.0f - 104.0f * fm_sinf(a);
        for (i = q->bl < 1.0f ? tail : -1; i >= 0; i--) {
            float b = 6.2831853f * pl_frac(q->day + 0.5f * (float)o - (float)i * q->rate * (1.0f / 45.0f)), y = 134.0f - 104.0f * fm_sinf(b), k = 1.0f - (float)i / (float)(tail + 1);
            if (y < 150.0f)
                pl_spot_add(120.0f - 126.0f * fm_cosf(b), y, r * r, PLC(C[o][0], C[o][1], C[o][2]), (i ? 0.45f * k * k : 0.5f) * pl_ease(s * (1.0f / 1.5f)) * (1.0f - q->bl));
        }
    }
    q->s1 = pl_nspot;
    pl_chord_at(&pl_chs[q->slot], pl_exag(s), 120.0f, q->chy, 0.86f, 1.0f - 0.35f * q->ages, q->gone * 0.95f, 0.8f);
}
PL_ONCE void pl_overhead_row(const pl_scene *q, float Y, pl_c *L, float s)
{
    uint32_t j, o;
    PLAT_FAR(pl_spots)(Y, L, q->s0, q->s1);
    for (o = 0; o < 2u && q->bl < 1.0f; o++) {
        float r = o ? 8.0f : 11.0f, dy = Y - q->ay[o];
        if (q->ay[o] >= 150.0f || pl_abs(dy) > r + 1.0f)
            continue;
        for (j = 0; j < PL_W; j++) {
            float dx = (float)(2u * j) + 0.5f - q->ax[o], m;
            if (pl_abs(dx) > r + 1.0f)
                continue;
            m = pl_cl(r - pl_sqrt(dx * dx + dy * dy) + 0.5f) * (1.0f - q->bl);
            if (o)
                m *= 1.0f - pl_cl(r - 0.5f - pl_sqrt((dx - 5.0f) * (dx - 5.0f) + (dy + 2.0f) * (dy + 2.0f)));
            L[j] = pl_lerp(L[j], o ? PLC(214, 224, 246) : PLC(255, 224, 140), m * pl_ease(s * (1.0f / 1.5f)));
        }
    }
    if (q->bl > 0.0f && Y < 140.0f) {                                /* too fast to tell apart: one band of light */
        float v = (Y - 134.0f) * (1.0f / 104.0f), k = q->bl * (1.0f - 0.5f * q->ages);
        v *= v;
        for (j = 0; j < PL_W; j++) {
            float u = ((float)(2u * j) + 0.5f - 120.0f) * (1.0f / 126.0f), d;
            u = u * u + v;
            if (u < 0.72f || u > 1.32f)
                continue;
            d = (pl_sqrt(u) - 1.0f) * 110.0f;
            d *= d;
            L[j] = pl_add(L[j], PLC(255, 226, 160), (pl_e(d * (1.0f / 36.0f)) * 0.38f + pl_e(d * 0.25f) * 0.4f) * k);
        }
    }
    pl_chord_glow(&pl_chs[q->slot], Y, L);
}
PL_ONCE void pl_hand(float a, float cy, float r0, float r1, float k, int32_t w)
{
    float sn = fm_sinf(a), cs = fm_cosf(a);
    pl_line(120.0f + r0 * sn, cy - r0 * cs, 120.0f + r1 * sn, cy - r1 * cs, PLC(255, 246, 220), k, w);
}
PL_ONCE void pl_overhead_over(const pl_scene *q, float al)
{
    float cy = q->chy + 2.0f, k = q->ck * al * (0.75f / 255.0f);
    int32_t i, h, px = -1, py = -1;
    if (k * 255.0f > 0.02f) {
        for (i = 0; i < 400; i++) {
            int32_t x = (int32_t)(120.5f + 49.5f * pl_c0s((float)i * 0.01570796f)), y = (int32_t)(cy + 0.5f + 49.5f * pl_s((float)i * 0.01570796f));
            if (x != px || y != py)
                pl_put(x, y, PLC(255, 246, 220), 150.0f * k);
            px = x;
            py = y;
        }
        for (i = 0; i < 12; i++)
            pl_hand((float)i * PL_PI / 6.0f, cy, i % 3 ? 46.0f : 43.0f, 50.0f, 190.0f * k, i % 3 ? 1 : 2);
        for (h = 0; h < 2; h++) {
            float turn = pl_frac(q->day * (h ? 12.0f : 1.0f)), sw = pl_min(0.9f, q->rate * (h ? 12.0f : 1.0f) * (1.0f / 15.0f));
            for (i = 7; i >= 0; i--) {
                float b = i ? 60.0f * (1.0f - (float)i * 0.125f) * pl_min(1.0f, sw * 8.0f) : 200.0f;
                if (b > 4.0f)
                    pl_hand(6.2831853f * (turn - 0.25f - sw * (float)i * 0.125f), cy, 0.0f, h ? 42.0f : 28.0f, b * k, h ? 1 : 2);
            }
        }
    }
    pl_chord_draw(&pl_chs[q->slot], al);
}

/* ---- before anything: dust that never settled (noise) ---- */
PL_ONCE void pl_noise_row(const pl_scene *q, float Y, pl_c *L)
{
    float t = q->t, a = pl_min(1.0f, t / 1.2f);
    uint32_t j, r = ((uint32_t)(t * 15.0f) * 7919u + (uint32_t)Y * 104729u) * 2654435761u + 12345u;
    for (j = 0; j < PL_W; j++) {
        float X = (float)(2u * j) + 0.5f, n = 0.6f * pl_nz(X * 0.9f + t * 6.0f, Y * 0.9f - t * 3.0f) + 0.4f * pl_nz(X * 2.3f - t * 9.0f, Y * 2.3f + t * 5.0f), g;
        r ^= r << 13;
        r ^= r >> 17;
        r ^= r << 5;
        g = (float)(r >> 24) * (1.0f / 256.0f);
        L[j] = pl_add(pl_mul(PLC(5, 5, 12), a), PLC(196, 184, 220), pl_cl(n * n * 0.62f + g * g * g * 0.42f * n) * a);
    }
}

/* ---- the key, and Doh (nothing) ---- */
static struct { float kf, dn, li, ht, y, r, u, light, burst; pl_c kc; } pl_key;
#define PL_ZC 11.7f
#define PL_HL 2.95f
PL_ONCE void pl_nothing_at(pl_scene *q)
{
    float t = q->t;
    pl_key.kf = pl_ease((t - 23.4f) / 1.6f) * (1.0f - pl_ease((t - 29.0f) / 9.0f));
    pl_key.dn = pl_ease((t - 26.55f) / 0.12f) * (1.0f - pl_ease((t - 27.6f) * 2.0f));
    pl_key.li = pl_ease((t - 26.56f) / 0.12f) * (1.0f - 0.8f * pl_ease((t - 29.4f) / 6.5f));
    pl_key.ht = 0.50f - 0.22f * pl_key.dn;
    pl_key.kc = pl_mixh(PLH(208, 210, 226), PLH(150, 96, 62), pl_ease((t - 26.6f) * 0.5f));
    pl_key.u = pl_ease((t - 26.6f) / 1.6f);
    pl_key.y = 97.0f - 29.0f * pl_key.u;
    pl_key.r = (15.0f + 1.2f * pl_s((t - PL_D) * 2.6f)) * (0.3f + 0.7f * pl_key.u);
    pl_key.light = pl_ease((t - 40.8f) / 3.0f);
    pl_key.burst = pl_ease(t - 43.2f);
    q->nl = t >= 26.6f;
    q->l[0] = (pl_light){120.0f, pl_key.y, pl_key.r, pl_min(1.0f, 0.3f + pl_key.u) * (1.0f + 0.5f * pl_key.light), PL_DO};
}
PL_SUM float pl_pill(float x, float z, float r)
{
    z = pl_max(pl_abs(z) - PL_HL, 0.0f);
    return pl_sqrt(x * x + z * z) - r;
}
PL_ONCE void pl_nothing_row(const pl_scene *q, float Y, pl_c *L)
{
    float t = q->t, dy = Y - pl_key.y, k = pl_ease((t - 26.6f) / 3.0f), light = pl_key.light, u = pl_key.u;
    uint32_t j;
    int32_t z;
    for (j = 0; j < PL_W; j++)
        L[j] = pl_mul(PLC(8, 7, 18), k);
    if (t >= 26.6f) {
        float q1 = 1.0f / (60.0f + 40.0f * u), q2 = 1.0f / (60.0f + 150.0f * light), rk = 0.18f * u + light;
        for (j = 0; j < PL_W; j++) {
            float X = (float)(2u * j) + 0.5f, dx = X - 120.0f, d = pl_sqrt(dx * dx + dy * dy), a = pl_atan2(dy, dx), n = pl_nz(X * 0.7f + t * 5.0f, Y + 40.0f);
            float ray = (0.5f + 0.5f * pl_s(a * 9.0f + t * 0.25f)) * (0.55f + 0.45f * pl_s(a * 5.0f - t * 0.17f + 1.0f));
            L[j] = pl_add(L[j], PLC(150, 60, 70), pl_e(d * q1) * n * 0.55f * u);
            L[j] = pl_add(L[j], PLC(255, 150, 76), pl_e(d * q2) * ray * rk * (0.5f + 0.8f * n) * pl_cl((light * 320.0f + 60.0f - d) * 0.02f));
        }
        for (z = 0; z < 2; z++) {
            float p = (t - 26.8f - 0.5f * (float)z) * 46.0f;
            if (p > 0.0f && p < 200.0f)
                pl_ring(L, Y, 120.0f, pl_key.y, p, PL_DO, 0.55f * (1.0f - p * 0.005f));
        }
        for (z = 0; z < 3 && t > 31.0f; z++) {
            float p = (t - 31.0f) * 22.0f + (float)z * 60.0f;
            p -= 180.0f * fm_floorf(p * (1.0f / 180.0f));
            pl_ring(L, Y, 120.0f, pl_key.y, p, PL_DO, 0.16f * (1.0f - p * (1.0f / 180.0f)) * pl_ease((t - 31.0f) * 0.5f));
        }
    }
    PLAT_FAR(pl_orbs)(q, Y, L, t);
    if (pl_key.burst > 0.0f)
        for (j = 0; j < PL_W; j++) {
            float dx = (float)(2u * j) + 0.5f - 120.0f;
            L[j] = pl_add(L[j], PLC(255, 214, 150), pl_key.burst * pl_e(pl_sqrt(dx * dx + dy * dy) * (1.0f / 90.0f)) * 1.6f);
        }
    if (pl_key.kf > 0.0f) {                                          /* the table the key lies on, just visible around it */
        float zz = 232.0f * 5.2f / pl_max(Y - 14.0f, 4.0f), zc = zz - PL_ZC, near = pl_cl(1.5f - zz * (1.0f / 16.0f)), m = pl_min(1.0f, pl_key.kf * 2.5f);
        static pl_c was[PL_W] PLAT_POOL;
        for (j = 0; j < PL_W; j++)
            was[j] = L[j];
        for (j = 0; j < PL_W && zz < 60.0f; j++) {
            float x = ((float)(2u * j) + 0.5f - 120.0f) * zz * (1.0f / 232.0f), p = pl_pill(x, zc, 1.0f), e;
            e = (x * x + zc * zc * 0.36f) * (1.0f / 11.56f);
            L[j] = pl_add(L[j], PLC(150, 150, 190), near * pl_e(e) * 0.13f * pl_key.kf);
            L[j] = pl_mul(L[j], 1.0f - 0.85f * pl_key.kf * pl_e(pl_max(p - 0.02f, 0.0f) * (1.0f / 0.22f)));
            if (p > 0.0f)
                L[j] = pl_add(L[j], PLC(255, 146, 66), near * pl_e(p * (1.0f / 1.5f)) * pl_key.li * 0.62f * pl_key.kf);
        }
        if (t > 26.8f)
            pl_ring(L, Y, 120.0f, pl_key.y, (t - 26.8f) * 46.0f, PL_DO, 0.5f * pl_max(0.0f, 1.0f - (t - 26.8f) / 3.0f));
        PLAT_FAR(pl_orbs)(q, Y, L, t);
        for (j = 0; j < PL_W; j++)
            L[j] = pl_lerp(was[j], L[j], m);
    }
}
/* one FM-1 key: a long, pale silicone pill with a sliver down its middle, where the light gets out. Built of slices; the eye goes down through them from the top until it meets the key */
PL_ONCE void pl_key_over(const pl_scene *q)
{
    float t = q->t, li = pl_key.li, kf = pl_key.kf, lit = pl_min(1.0f, kf * 2.5f), up = pl_ease((t - 26.6f) / 0.9f);
    float yt = 14.0f + 232.0f * (5.2f - pl_key.ht) / (PL_ZC + PL_HL * 0.8f), yb = 14.0f + 232.0f * (5.2f - pl_key.ht) / (PL_ZC - PL_HL * 0.8f);
    int32_t x, y, n;
    pl_c side = PLC(255, 158, 82), face = PLC(255, 184, 104), sliver = pl_mixh(PLH(44, 42, 54), PLH(255, 250, 228), li), beam = PLC(255, 196, 116);
    if (kf <= 0.0f)
        return;
    for (y = (int32_t)(yt - 52.0f * up) - 4; y < 176; y++) {
        float Y = (float)y + 0.5f, pz[17], z0, half;
        for (n = 0; n <= 16; n += 2)
            pz[n] = 232.0f * (5.2f - pl_key.ht * (float)n * 0.0625f) / (Y - 14.0f);
        z0 = pz[0];
        half = 1.1f * 232.0f / pz[16] + 1.5f;
        for (x = 76; x < 164; x++) {
            float X = (float)x + 0.5f - 120.0f, left = 1.0f, up_, b;
            uint8_t *p = &pl_fb[y * 240 + x];
            pl_c c = {0, 0, 0}, base = pl_rgb[*p < 96u ? *p : 0u];
            if (pl_abs(X) < half && (pl_pill(X * z0 * (1.0f / 232.0f), z0 - PL_ZC, 1.0f) < 0.4f || pl_pill(X * pz[16] * (1.0f / 232.0f), pz[16] - PL_ZC, 1.0f) < 0.4f))
                for (n = 16; n >= 0 && left > 0.02f; n -= 2) {
                    float f = (float)n * 0.0625f, z2 = pz[n], x1 = X * z2 * (1.0f / 232.0f), z1 = z2 - PL_ZC, e = pl_max(0.0f, (f - 0.55f) * (1.0f / 0.45f)), rd = 1.0f - 0.26f * e * e * (1.1f - 0.1f * e), qv = pl_pill(x1, z1, rd), m = pl_cl(0.5f - qv * 232.0f / z2) * kf, sd;
                    pl_c k;
                    if (m <= 0.0f)
                        continue;
                    if (n < 16) {
                        e = (x1 + 0.45f) * (1.0f / 0.35f);
                        sd = 0.20f + 0.30f * f + 0.20f * pl_e_i(e * e) * f;
                        k = pl_lerp_i(pl_mul_i(pl_key.kc, sd), pl_mul_i(side, 0.34f + 0.5f * f), li);
                    } else {
                        float sl = pl_abs(x1), in = pl_abs(z1) < PL_HL * 0.80f ? 1.0f : 0.0f, w;
                        e = (x1 + 0.52f) * (1.0f / 0.12f);
                        sd = 0.70f + 0.16f * pl_cl(-qv * 2.0f) - 0.05f * z1 / PL_HL + (pl_abs(z1) < PL_HL ? 0.16f * pl_e_i(e * e) : 0.0f);
                        k = pl_mul_i(pl_key.kc, sd);
                        k = pl_lerp_i(k, pl_mul_i(face, 0.50f + 0.62f * pl_e_i(sl * (1.0f / 0.42f)) * pl_e_i(pl_max(pl_abs(z1) - PL_HL * 0.8f, 0.0f) * (1.0f / 0.35f))), li);
                        w = pl_cl((0.115f - sl) * 232.0f / z2 + 0.5f) * in;
                        k = pl_lerp_i(k, sliver, w);
                        if (x1 > 0.0f) {
                            w = pl_cl(1.0f - pl_abs(sl - 0.165f) * 232.0f / z2 * (1.0f / 1.1f)) * in * (1.0f - li) * 0.12f;
                            k = pl_add_i(k, (pl_c){1, 1, 1}, w);
                        }
                    }
                    c = pl_add_i(c, k, m * left);
                    left *= 1.0f - m;
                }
            b = 0.0f;
            if (li > 0.0f && Y < yb) {                               /* the light standing up out of the sliver */
                up_ = pl_cl((yb - Y) / (yb - yt + 46.0f * up));
                b = pl_e_i(pl_abs(X) / (2.2f + 9.0f * up_)) * pl_cl((Y - (yt - 52.0f * up)) * (1.0f / 40.0f)) * li * kf * 0.85f;
            }
            if (left >= 0.98f && b <= 0.02f)
                continue;
            c = pl_add_i(c, base, left);
            c = pl_screen(c, beam, b);
            if (left < 0.98f && t >= 26.6f) {                        /* Doh shines on the key too */
                float d = (Y - pl_key.y) * (1.0f / 0.86f);
                d = (pl_sqrt_i(X * X + d * d) - (t - 26.8f) * 46.0f) * (1.0f / 1.8f);
                if (t > 26.8f && t < 29.8f)
                    c = pl_add_i(c, PL_DO, pl_e_i(d * d) * 0.5f * (1.0f - (t - 26.8f) / 3.0f));
                c = pl_orb(c, &q->l[0], X + 120.0f, Y, t);
            }
            c = pl_lerp_i(base, c, lit);
            *p = (uint8_t)pl_near(c.r, c.g, c.b, (uint32_t)x, (uint32_t)y, 0.13f);
        }
    }
}

/* ---- the light comes to rest, and it is ground (newland) ---- */
PL_ONCE void pl_land_at(pl_scene *q)
{
    float t = q->t, u = (t - 44.2f) / 6.4f;
    q->u = u;
    q->top = PLC(8, 6, 20);
    q->bot = pl_mixh(PLH(70, 30, 44), PLH(196, 92, 60), pl_ease(u * 1.5f));
    q->a = pl_ease(u * 1.25f) * 420.0f;                              /* how far the light has run */
    pl_fly_at(q, 30.0f * pl_s(u * 3.0f), u * 150.0f, 0.10f * pl_s(u * 3.0f + 1.0f), 66.0f - 10.0f * pl_ease(u), 78.0f, 0.10f * pl_s(u * 4.2f), 430.0f, 1.4f, 1.3f);
    q->nl = 1;
    q->l[0] = (pl_light){120.0f - 10.0f * pl_s(u * 4.0f), 46.0f, 15.0f, 1.15f, PL_DO};
}
PL_ONCE void pl_land_over(pl_scene *q, float al)
{
    float t = q->t, a = 0.9f * (1.0f - pl_ease((t - 48.8f) / 1.6f)) * al;
    uint32_t i, j;
    for (j = 0; j < PL_W; j++)
        pl_clip[j] = q->land[j];
    pl_stars(q, 0.6f, al, 0);
    for (j = 0; j < PL_W; j++)
        pl_clip[j] = 255;
    for (i = 0; i < 60u && a > 0.02f; i++) {                         /* the last of the light, falling as we pass */
        float x = (float)(i * 71u % 240u), v = pl_frac(t * 0.55f + (float)i * 0.137f), s = v * v;
        int32_t xx = (int32_t)(120.0f + (x - 120.0f) * (0.3f + 1.5f * s)), yy = (int32_t)(20.0f + v * 150.0f);
        pl_glow(xx, yy, PL_DO, a);
        pl_glow(xx, yy + 1, PL_DO, a);
        if (v > 0.6f) {
            pl_glow(xx + 1, yy, PL_DO, a);
            pl_glow(xx + 1, yy + 1, PL_DO, a);
        }
    }
}

/* ---- following the tears down to the sea (river) ---- */
PL_ONCE void pl_river_at(pl_scene *q)
{
    float m = q->t, u = (m - 62.0f) / 7.2f, w = pl_ease((u - 0.62f) / 0.38f), cz = 40.0f + u * 430.0f, yaw = pl_atan2((pl_rivx(cz + 60.0f) - pl_rivx(cz)) * (1.0f / 60.0f), 1.0f) * 0.75f;
    q->u = u;
    q->w = w;
    q->top = pl_mixh(PLH(14, 17, 42), PLH(34, 40, 88), w);
    q->bot = pl_mixh(PLH(84, 84, 112), PLH(170, 122, 138), w);
    q->c[0] = pl_mixh(PLH(20, 30, 64), PLH(34, 52, 102), w);
    q->c[1] = pl_mul(q->bot, 0.92f);
    q->c[2] = pl_mul(PLC(126, 112, 112), 0.8f * pl_mix(0.62f, 1.0f, w));
    q->c[3] = pl_mixh(PLH(64, 82, 74), PLH(104, 124, 84), w);
    q->c[4] = pl_mul(q->bot, pl_mix(0.86f, 1.0f, w));
    pl_fly_at(q, pl_rivx(cz), cz, yaw, 17.0f + 5.0f * pl_ease(u * 2.0f) + 26.0f * pl_ease((u - 0.5f) * 2.0f), 70.0f - 8.0f * pl_ease(u * 2.0f), -yaw * 0.45f, pl_mix(190.0f, 330.0f, w), 1.1f, 1.3f);
    q->nl = 2;
    q->l[0] = (pl_light){92.0f - yaw * 90.0f, 34.0f, 15.0f, 0.55f, PL_DO};
    q->l[1] = (pl_light){150.0f - yaw * 90.0f, 38.0f, 12.0f, 0.5f, pl_lerp(PLC(120, 140, 226), PL_MI, w)};
}
PL_ONCE void pl_rain(float m, float n, float al, float h, uint32_t slant)
{
    uint32_t i;
    int32_t j;
    for (i = 0; i < (uint32_t)n; i++) {
        float z = 0.6f + 0.1f * (float)(i * 7u % 5u), x, y;
        int32_t len = 8;
        pl_c c = slant ? PLC(160, 190, 244) : PLC(170, 196, 240);
        if (slant) {
            x = (float)(i * 67u) - m * 14.0f + 24000.0f;
            x -= 240.0f * fm_floorf(x * (1.0f / 240.0f));
            y = pl_frac(m * (1.0f + (float)(i % 4u) * 0.14f) + (float)i * 0.271f) * h;
            len = (int32_t)(6.0f + 7.0f * z);
        } else {
            x = (float)(i * 67u % 240u);
            y = pl_frac(m * (1.2f + (float)(i % 4u) * 0.12f) + (float)i * 0.271f) * h;
            z = 1.0f;
        }
        for (j = 0; j < len; j++)
            pl_put((int32_t)x, (int32_t)y + j, c, al * z);
    }
}

/* ---- the finished world, all three lights ahead (harmony) ---- */
PL_ONCE void pl_harmony_at(pl_scene *q)
{
    static const struct { uint8_t x, r; } P[3] = {{66, 13}, {176, 12}, {120, 17}};
    float m = q->t, u = (m - 105.4f) / 4.8f, roll = 0.16f * pl_s(u * 3.6f - 0.5f), cz = 90.0f + u * 210.0f;
    uint32_t i;
    q->u = u;
    q->top = PLC(40, 52, 132);
    q->bot = PLC(255, 166, 112);
    pl_fly_at(q, pl_rivx(cz) * 1.6f, cz, 0.22f * pl_s(u * 3.2f), 62.0f - 12.0f * pl_s(u * 3.0f), 80.0f, roll, 400.0f, 1.8f, 1.3f);
    q->nl = 3;
    for (i = 0; i < 3u; i++) {
        float x = P[i].x;
        q->l[i] = (pl_light){x - roll * 60.0f, 44.0f + (x - 120.0f) * q->tr - (i == 2u ? 8.0f : 0.0f) + 2.0f * pl_s(m * 2.0f + x), P[i].r, 0.8f, i == 0u ? PL_DO : i == 1u ? PL_MI : PL_SOL};
    }
}

/* ---- history, flown over ---- */
PL_ONCE void pl_history_at(pl_scene *q)
{
    float s = q->t, n = pl_min(s, PL_STOP), g = n - 25.0f, dr = pl_ease((s - 26.0f) * 0.2f);
    q->w = dr;
    q->sad = 0.0f;
    q->b = n;
    q->a = s < PL_STOP ? 2.6f : 2.6f * (1.0f - 0.85f * pl_ease((s - 34.0f) / 7.0f));
    q->top = pl_mixh(PLH(66, 66, 120), PLH(52, 50, 70), dr);
    q->bot = pl_mixh(PLH(244, 166, 124), PLH(170, 144, 142), dr);
    pl_fly_at(q, 0.0f, 46.0f * g + 5.6f * g * g, 0.10f * pl_s(n * 0.9f + 1.0f), 40.0f + 16.0f * pl_ease((s - 28.6f) * 0.4f), 76.0f, 0.09f * pl_s(n * 1.5f), 330.0f, 1.4f, 1.3f);
    q->nl = 0;
    pl_overhead_at(q, n);
}
PL_ONCE void pl_history_over(pl_scene *q, float al)
{
    static const uint8_t H[3] = {9, 17, 25}, K[3] = {PL_HOUSE, PL_TEMPLE, PL_CASTLE};
    int32_t i;
    uint32_t j;
    for (j = 0; j < PL_W; j++)
        pl_clip[j] = q->land[j];
    pl_overhead_over(q, al);
    for (j = 0; j < PL_W; j++)
        pl_clip[j] = 255;
    if (q->cz < 470.0f && al > 0.5f)                                 /* houses, temples, castles: flat cut-outs that grow as they come */
        for (i = 33; i >= 0; i--) {
            float z = 70.0f + (float)i * 13.5f, x = (i & 1 ? 1.0f : -1.0f) * (15.0f + (float)PL_TH[i] * (52.0f / 255.9f)), dz = z - q->cz, zc = dz * q->cy + x * q->sy, xc = x * q->cy - dz * q->sy, X0, y0, sc;
            uint32_t k = z < 215.0f || i % 3 == 0 ? 0u : z < 330.0f ? 1u : 2u;
            const uint8_t *h = EO_PL_ART + K[k] * 10u;
            if (zc < 9.0f || zc > 250.0f)
                continue;
            sc = (float)H[k] / zc * 128.0f / (float)h[1];
            X0 = 120.0f + xc / zc * 128.0f;
            y0 = q->cam / zc * 128.0f + q->hor + (X0 - 120.0f) * q->tr;
            if (sc * (float)h[1] < 3.0f || X0 < -90.0f || X0 > 330.0f)
                continue;
            pl_fig(K[k], X0 - (float)h[0] * sc * 0.5f, y0, sc, 1.0f, q->bot, pl_pow(pl_min(1.0f, zc / 330.0f), 1.3f), 0);
        }
}

/* ---- above the clouds, toward the chord, as the light returns (clouds_) ---- */
PL_ONCE void pl_clouds_at(pl_scene *q, float ch)
{
    float s = q->t, u = (s - 42.6f) / 12.0f, w = pl_ease((s - 43.4f) / 9.0f);
    q->w = w;
    q->top = pl_mixh(PLH(8, 8, 20), PLH(46, 50, 124), w);
    q->bot = pl_mixh(PLH(26, 22, 40), PLH(255, 164, 110), w);
    q->c[0] = pl_mixh(PLH(18, 18, 42), PLH(104, 76, 148), w);
    q->c[1] = pl_mixh(PLH(70, 66, 92), PLH(255, 208, 164), w);
    pl_fly_at(q, 14.0f * pl_s(u * 5.0f), u * 330.0f, 0.05f * pl_s(u * 4.0f), 34.0f, 92.0f, 0.05f * pl_s(u * 6.0f), 320.0f, 1.4f, 1.8f);
    q->nl = 0;
    pl_chord_at(&pl_chs[q->slot], pl_exag(s), 120.0f, 68.0f, 1.0f + 0.12f * u, ch, 0.9f * (1.0f - pl_ease((s - 43.2f) / 3.0f)), 0.4f + 0.8f * w);
}
PL_ONCE void pl_clouds_sky(const pl_scene *q, float Y, pl_c *L)
{
    float s = q->t, dy = Y - 66.0f;
    uint32_t j;
    for (j = 0; j < PL_W; j++) {
        float dx = (float)(2u * j) + 0.5f - 120.0f;
        if (q->s[j] != PL_STEPS)
            continue;
        L[j] = pl_lerp(q->top, q->bot, pl_powt(q, (Y - dx * q->tr) / q->hor));
        if (q->w > 0.02f) {
            float a = pl_atan2(dy, dx);
            L[j] = pl_add(L[j], PLC(255, 196, 110), (0.5f + 0.5f * pl_s(a * 10.0f + s * 0.3f)) * (0.5f + 0.5f * pl_s(a * 6.0f - s * 0.2f)) * pl_e(pl_sqrt(dx * dx + dy * dy) * (1.0f / 90.0f)) * 0.42f * q->w);
        }
    }
}

/* ---- the slow part of the time-lapse, seen from the hill (ages) ---- */
typedef struct { uint8_t k, x; int8_t v; } pl_who;
static const struct { float a, b; pl_who w[5]; uint8_t n; } PL_AGE[7] = {
    {9.0f, 11.3f, {{PL_LIZARD, 30, 14}, {PL_LIZARD, 150, 10}}, 2}, {11.1f, 13.6f, {{PL_SAUR, 14, 7}, {PL_REX, 150, -12}, {PL_SAUR, 178, 6}}, 3},
    {13.9f, 15.6f, {{PL_DEER, 30, 22}, {PL_DEER, 86, 20}, {PL_DEER, 172, 16}}, 3}, {15.4f, 16.9f, {{PL_APE, 40, 10}, {PL_APE, 96, 7}, {PL_APE, 170, -6}}, 3},
    {16.7f, 18.2f, {{PL_MAN, 52, 0}, {PL_FIRE, 86, 0}, {PL_MAN, 116, 0}, {PL_MAN, 178, 0}}, 4}, {18.0f, 19.7f, {{PL_MAMMOTH, 30, 16}, {PL_MAN, 112, -9}, {PL_MAN, 140, -9}, {PL_MAN, 184, -9}}, 4},
    {19.5f, 25.6f, {{PL_TENT, 24, 0}, {PL_MAN, 66, 3}, {PL_TENT, 100, 0}, {PL_FIRE, 140, 0}, {PL_TENT, 172, 0}}, 5}};
PL_SUM float pl_age_k(uint32_t i, float s) { return s <= PL_AGE[i].a || s >= PL_AGE[i].b ? 0.0f : i == 6u ? pl_ease((s - 19.5f) / 0.45f) : pl_min(pl_ease((s - PL_AGE[i].a) / 0.45f), 1.0f - pl_ease((s - PL_AGE[i].b + 0.4f) / 0.4f)); }
PL_SUM float pl_age_foot(uint32_t i, uint32_t j, float s, float *x)
{
    const pl_who *w = &PL_AGE[i].w[j];
    *x = (float)(int32_t)((float)w->x + (float)w->v * (s - PL_AGE[i].a));
    return pl_hill(pl_min(239.0f, pl_max(0.0f, *x + (float)EO_PL_ART[w->k * 10u]))) + 14.0f + (float)(j & 1u) * 7.0f;
}
PL_ONCE void pl_ages_at(pl_scene *q)
{
    float s = q->t, lit;
    int32_t i;
    pl_overhead_at(q, s);
    lit = pl_ease((0.5f + 0.5f * fm_sinf(6.2831853f * pl_frac(q->day))) * 1.5f - 0.25f);
    lit += (0.8f - lit) * q->bl;
    q->u = lit;
    q->top = pl_mixh(PLH(8, 12, 40), PLH(44, 54, 124), lit);
    q->bot = pl_mixh(PLH(36, 34, 86), PLH(255, 160, 112), lit);
    q->sea = 1.0f + 0.9f * pl_ease((s - 2.0f) * 0.5f) * (1.0f - pl_ease((s - 7.8f) / 2.4f));
    q->ct = 124.6f + s + s * s * 0.12f;
    q->clouds = 0.65f;
    q->sweep = 999.0f;
    q->joy = 1.0f;
    q->sad = q->line = 0.0f;
    q->flow = 1.0f - pl_ease((s - 2.5f) / 1.5f);
    q->starsk = (1.0f - lit) * 0.9f * (1.0f - q->bl);
    q->open = 1.0f;
    q->nl = 0;
    q->c[0] = pl_lerp(PLC(28, 60, 112), pl_mul(q->bot, 0.8f), 0.25f);                /* the sea in front */
    q->c[1] = pl_lerp(PLC(16, 14, 40), q->bot, 0.12f);                               /* what is dark */
    if (s > 12.9f && s < 13.6f)                                                      /* the one bad day */
        for (i = 0; i < 10; i++) {
            float z = (s - 12.9f) / 0.7f - (float)i * 0.03f, r = 6.0f - 0.4f * (float)i;
            pl_spot_add(250.0f - 150.0f * z, -10.0f + 130.0f * z, r * r, PLC(255, 170, 80), 1.0f - 0.1f * (float)i);
        }
    q->s2 = pl_nspot;
    pl_vista_at(q);
}
PL_ONCE void pl_ages_row(pl_scene *q, float Y, pl_c *L)
{
    float s = q->t, lv = 184.0f - 64.0f * (q->sea - 1.0f) * (1.0f / 0.9f), k;
    uint32_t j, i;
    static pl_c far[PL_W] PLAT_POOL;
    PLAT_FAR(pl_vista_row)(q, Y, L);
    if (Y < 142.0f) {                                                /* what passes over goes behind the ranges */
        for (j = 0; j < PL_W; j++)
            far[j] = L[j];
        pl_overhead_row(q, Y, L, s);
        for (j = 0; j < PL_W; j++)
            if (Y > (float)q->land[j])
                L[j] = far[j];
    }
    if (q->sea > 1.02f)
        for (j = 0; j < PL_W; j++) {
            k = Y - lv - 1.5f * pl_s((float)(2u * j) * (1.0f / 15.0f) + s * 2.0f);
            if (k > -1.0f)
                L[j] = pl_lerp(L[j], q->c[0], 0.8f * pl_cl(k * 0.5f + 0.5f));
        }
    for (i = 4; i < 7u; i += 2u)                                     /* firelight */
        if ((k = pl_age_k(i, s)) > 0.0f) {
            float x, f = pl_age_foot(i, i == 4u ? 1u : 3u, s, &x);
            k *= 0.8f * (0.85f + 0.15f * pl_s(s * 23.0f));
            for (j = 0; j < PL_W; j++) {
                float dx = (float)(2u * j) + 0.5f - x - 8.0f, dy = Y - f + 8.0f, d = pl_sqrt(dx * dx + dy * dy);
                L[j] = pl_add(L[j], PLC(255, 130, 50), pl_e(d * 0.05f) * k);
            }
        }
    PLAT_FAR(pl_spots)(Y, L, q->s1, q->s2);
    if (s >= 13.6f && s < 14.1f)
        for (j = 0; j < PL_W; j++)
            L[j] = pl_lerp(L[j], PLC(255, 190, 130), 0.5f * (1.0f - pl_ease((s - 13.6f) * 2.0f)));
}
PL_ONCE void pl_ages_over(pl_scene *q, float al)
{
    float s = q->t, k;
    pl_c g = q->c[0], dk = q->c[1];
    int32_t i, j;
    uint32_t a;
    for (a = 0; a < PL_W; a++)
        pl_clip[a] = q->land[a];
    pl_stars(q, q->starsk, al, 0);
    pl_overhead_over(q, al);
    for (a = 0; a < PL_W; a++)
        pl_clip[a] = 255;
    pl_flowers(q, al, 184.0f - 64.0f * (q->sea - 1.0f) * (1.0f / 0.9f));
    if (s > 2.8f && s < 6.8f && (k = pl_ease((s - 2.8f) / 0.8f) * (1.0f - pl_ease((s - 5.9f) / 0.7f))) > 0.02f)     /* the first cells */
        for (i = 0; i < 11; i++) {
            float x = 10.0f + (float)i * 22.0f + 5.0f * pl_s(s * 1.3f + (float)i * 2.0f), y = 152.0f + 17.0f * pl_s((float)i * 2.4f + s * 0.7f), r = (float)(6 + i % 3 * 2) * k, w = 1.0f + 0.25f * pl_s(s * 3.0f + (float)i);
            pl_c c = pl_lerp(g, PLC(130, 226, 206), 0.6f * k);
            if (s > 4.6f && (i & 1))
                pl_oval(x - 15.0f * pl_ease(s - 4.6f), y, r, r, c, 1.0f);
            pl_oval(x, y, r * w + 0.5f, r / w + 0.5f, pl_lerp(g, PLC(210, 250, 236), 0.7f * k), 1.0f);
            pl_oval(x, y, r * w - 0.5f, r / w - 0.5f, c, 1.0f);
            pl_oval(x, y, 2.5f * k, 2.5f * k, pl_lerp(g, PLC(255, 120, 130), k), 1.0f);
        }
    if (s > 6.0f && s < 9.8f && (k = pl_ease((s - 6.0f) / 0.6f) * (1.0f - pl_ease((s - 9.0f) / 0.7f))) > 0.02f) {     /* jellies, then fish */
        for (i = 0; i < 5; i++) {
            float x = 20.0f + (float)i * 50.0f + 4.0f * pl_s(s + (float)i), y = 146.0f + 8.0f * pl_s(s * 2.4f + (float)i * 1.7f);
            pl_c c = pl_lerp(g, PLC(255, 160, 176), 0.85f * k);
            for (j = -9; j <= 0; j++) {
                float w = pl_sqrt(81.0f - (float)(j * j));
                pl_line(x - w, y + (float)j, x + w, y + (float)j, c, 1.0f, 1);
            }
            for (j = -6; j <= 6; j += 4)
                pl_line(x + (float)j, y, x + (float)j + 2.0f * pl_s(s * 5.0f + (float)j), y + 12.0f, c, 1.0f, 1);
        }
        for (i = 0; i < 6; i++) {
            float x = (float)i * 47.0f + s * 26.0f, y = 170.0f + 8.0f * pl_s((float)i * 2.0f + s);
            pl_c c = pl_lerp(g, PLC(236, 244, 255), 0.9f * k);
            x -= 270.0f * fm_floorf(x * (1.0f / 270.0f)) + 15.0f;
            pl_oval(x, y, 8.5f, 3.5f, c, 1.0f);
            for (j = 0; j < 7; j++)
                pl_line(x - 7.0f - (float)j, y - (float)j * 0.8f, x - 7.0f - (float)j, y + (float)j * 0.8f, c, 1.0f, 1);
        }
    }
    for (a = 0; a < 7u; a++)                                         /* who lives here now */
        if ((k = pl_age_k(a, s)) > 0.02f && al > 0.5f)
            for (i = 0; i < PL_AGE[a].n; i++) {
                float x, f = pl_age_foot(a, (uint32_t)i, s, &x);
                f -= PL_AGE[a].w[i].v ? (float)(((int32_t)(s * 6.0f) + i) & 1) : 0.0f;
                pl_fig(PL_AGE[a].w[i].k, x, f, 2.0f, k, dk, 0.10f + 0.45f * (1.0f - q->u), 1);
            }
    if (pl_h > 184 && al > 0.5f) {                                   /* the bank we are watching from, close to the eye */
        pl_c fr = pl_lerp(dk, PLC(40, 82, 52), 0.35f), lt = pl_lerp(fr, PLC(150, 184, 84), 0.25f + 0.2f * q->u);
        for (i = 0; i < 240; i++)
            for (j = (int32_t)(216.0f + 7.0f * pl_s((float)i * (1.0f / 27.0f) + 2.0f) + 3.0f * pl_s((float)i * (1.0f / 9.0f))); j < 240; j++) {
                pl_c c = pl_dk > 0.0f ? pl_lerp(fr, PL_DARK, pl_dk) : fr;
                pl_fb[j * 240 + i] = (uint8_t)pl_near(c.r, c.g, c.b, (uint32_t)i, (uint32_t)j, 0.13f);
            }
        for (i = 0; i < 64; i++) {
            float x = (float)(i * 37 % 244 - 2), y = 217.0f + 7.0f * pl_s(x * (1.0f / 27.0f) + 2.0f) + 3.0f * pl_s(x * (1.0f / 9.0f)), h = (float)(7 + i * 13 % 12), le = 3.0f * pl_s(s * 1.6f + x * 0.04f) + (float)(i * 7 % 5 - 2);
            pl_c c = i % 4 ? fr : lt;
            pl_line(x, y + 2.0f, x + le * 0.4f, y - h * 0.55f, c, 1.0f, 1);
            pl_line(x + le * 0.4f, y - h * 0.55f, x + le, y - h, c, 1.0f, 1);
        }
    }
}

/* ---- the story itself, on the one landscape (story) ---- */
static const struct { float t; uint8_t a[3], b[3]; } PL_SKY[] = {
    {26.0f, {8, 6, 18}, {66, 34, 46}}, {36.0f, {12, 9, 26}, {96, 46, 52}}, {45.0f, {12, 9, 26}, {96, 46, 52}}, {50.0f, {46, 44, 120}, {255, 150, 108}}, {52.6f, {46, 44, 120}, {255, 150, 108}},
    {55.5f, {10, 16, 46}, {46, 64, 114}}, {66.0f, {12, 18, 50}, {56, 74, 126}}, {72.6f, {34, 44, 104}, {196, 130, 132}}, {77.0f, {30, 38, 96}, {176, 112, 124}}, {82.0f, {42, 62, 146}, {255, 172, 116}},
    {90.4f, {42, 62, 146}, {255, 172, 116}}, {92.0f, {44, 34, 96}, {246, 120, 84}}, {93.2f, {6, 8, 30}, {30, 32, 84}}, {94.2f, {6, 8, 30}, {30, 32, 84}}, {96.4f, {56, 58, 140}, {255, 164, 110}},
    {101.0f, {42, 62, 146}, {255, 176, 118}}, {110.0f, {40, 46, 120}, {255, 158, 108}}};
#define PL_NSKY (sizeof PL_SKY / sizeof PL_SKY[0])
PL_ONCE void pl_story_at(pl_scene *q)
{
    float m = q->t, up = pl_ease((m - 110.2f) / 1.2f) * 130.0f, up2 = pl_ease(m - 110.4f) * 130.0f, op = pl_ease((m - 45.0f) * 0.2f), mb, w = pl_ease((m - 77.0f) / 3.0f), k;
    uint32_t i, j;
    for (i = 0; i + 1u < PL_NSKY && m >= PL_SKY[i + 1u].t; i++)
        ;
    j = i + 1u < PL_NSKY ? i + 1u : i;
    k = j > i ? pl_ease((m - PL_SKY[i].t) / (PL_SKY[j].t - PL_SKY[i].t)) : 0.0f;
    q->top = pl_mixh(PLH(PL_SKY[i].a[0], PL_SKY[i].a[1], PL_SKY[i].a[2]), PLH(PL_SKY[j].a[0], PL_SKY[j].a[1], PL_SKY[j].a[2]), k);
    q->bot = pl_mixh(PLH(PL_SKY[i].b[0], PL_SKY[i].b[1], PL_SKY[i].b[2]), PLH(PL_SKY[j].b[0], PL_SKY[j].b[1], PL_SKY[j].b[2]), k);
    q->joy = pl_ease((m - 32.2f) * 0.5f);
    q->sad = pl_ease((m - 52.8f) * 0.5f) * (1.0f - pl_ease((m - 67.0f) * 0.2f));
    q->sweep = (m - 28.0f) * (270.0f / 3.2f) - 15.0f;
    q->sea = m >= 60.0f ? pl_ease((m - 57.4f) * 0.2f) : pl_ease((m - 58.4f) / 6.0f);
    q->flow = pl_ease(m - 29.0f);
    q->line = pl_ease((m - 100.6f) / 2.6f);
    q->open = m < 52.0f ? op : 1.0f;
    q->clouds = 0.35f + 0.45f * op;
    q->ct = m;
    k = pl_ease((m - 90.9f) * 0.5f) * (1.0f - pl_ease((m - 94.0f) * 0.5f));
    k = pl_max(k, 0.55f * pl_ease((m - 100.0f) * 0.5f));
    q->starsk = m < 50.0f ? pl_max(k, 0.55f * (1.0f - op)) : k;
    q->nl = 1;
    q->l[0] = (pl_light){120.0f - 34.0f * pl_ease((m - 26.0f) * 0.5f) - 30.0f * w, 62.0f + (m > 77.0f ? 5.0f * pl_s(m * 1.1f) : 0.0f) - up, 15.0f + 1.2f * pl_s(m * 2.6f), 0.95f, PL_DO};
    mb = pl_max(0.75f * q->sad, pl_ease((m - 87.4f) / 0.6f) * (1.0f - pl_ease((m - 89.2f) / 0.6f)));
    if (m > 27.3f)
        q->l[q->nl++] = (pl_light){154.0f + 30.0f * w, 62.0f + 5.0f * pl_s(m * 1.3f + 2.0f) + 8.0f * q->sad - up2, 12.0f + 0.8f * pl_s(m * 3.0f), 0.85f, pl_lerp(PL_MI, PLC(100, 124, 226), mb)};
    if (m > 77.0f) {
        float sx = 120.0f, sy = 158.0f - pl_ease((m - 77.0f) / 4.5f) * 112.0f, u;
        if (m > 90.2f && m < 93.4f) {
            u = pl_ease((m - 90.2f) / 2.6f);
            sx = 120.0f + 128.0f * u;
            sy = 46.0f + 118.0f * u * u;
        } else if (m >= 93.4f && m < 96.6f) {
            u = pl_ease((m - 93.4f) / 3.0f);
            sx = -8.0f + 128.0f * u;
            sy = 46.0f + 118.0f * (1.0f - u) * (1.0f - u);
        }
        q->l[q->nl++] = (pl_light){sx, sy - pl_ease((m - 110.5f) / 1.1f) * 130.0f, 17.0f, 1.0f, PL_SOL};
    }
    q->s0 = q->s1 = pl_nspot;
    if (m > 26.0f && m < 28.0f)                                      /* Mi comes in like a comet */
        for (i = 0; i < 14u; i++) {
            float u = (m - (float)i * 0.035f - 26.0f) / 1.35f, r = 10.0f - 0.5f * (float)i;
            if (u >= 0.0f && u <= 1.0f)
                pl_spot_add(260.0f - 106.0f * u, -10.0f + 72.0f * u, r * r, PL_MI, (1.0f - (float)i * (1.0f / 14.0f)) * 0.8f);
        }
    if (m > 37.5f && m < 50.0f)                                      /* joy, leaving the ground */
        for (i = 0; i < 90u; i++) {
            float x0 = pl_flx(i), r = pl_flower(i), u = (m - 38.0f - pl_frac((float)i * 0.137f) * 5.5f) / (3.4f + r), z = 1.6f + r * 1.4f;
            if (u > 0.0f && u < 1.0f)
                pl_spot_add(x0 + 10.0f * pl_s(u * 5.0f + (float)i) + (120.0f - x0) * u * u * 0.35f, pl_hill(x0) - 6.0f - (pl_hill(x0) - 8.0f) * u, z * z * 1.6f, i % 3u == 0u ? PLC(255, 214, 120) : i % 3u == 1u ? PLC(255, 150, 130) : PLC(255, 240, 190), 0.95f);
        }
    if (m > 69.6f && m < 71.3f) {                                    /* the drops the first living thing leaves */
        float u = (m - 69.6f) / 1.7f;
        for (i = 0; i < 9u; i++) {
            float z = u * 1.7f - 0.05f * (float)i;
            if (z > 0.0f && z < 0.7f)
                pl_spot_add(100.0f + ((float)i - 4.0f) * z * 9.0f, 137.0f - 26.0f * z + 40.0f * z * z, 3.0f, (pl_c){1, 1, 1}, 0.8f);
        }
    }
    q->s2 = pl_nspot;
    if (m >= 113.2f)
        pl_chord_at(&pl_chs[q->slot], 0.0f, 120.0f, 70.0f, 0.92f, pl_ease((m - 113.4f) / 1.4f), 0.0f, 1.0f);
    pl_vista_at(q);
}
PL_ONCE void pl_story_row(pl_scene *q, float Y, pl_c *L)
{
    float m = q->t, k, d;
    uint32_t j, i;
    PLAT_FAR(pl_vista_row)(q, Y, L);
    PLAT_FAR(pl_spots)(Y, L, q->s1, q->s2);
    if (m > 28.0f && m < 31.6f)                                      /* the light that sweeps the ground */
        for (j = 0; j < PL_W; j++)
            L[j] = pl_add(L[j], pl_lerp(PL_MI, PLC(255, 240, 200), 0.5f), pl_e(pl_abs((float)(2u * j) - q->sweep) * (1.0f / 14.0f)) * pl_e(pl_max(pl_hilly[j] - Y, 0.0f) * (1.0f / 16.0f)) * 0.8f);
    if (m > 42.0f && m < 50.0f && (k = pl_e(pl_abs(Y - (160.0f - 170.0f * pl_ease((m - 42.5f) / 6.0f))) * (1.0f / 30.0f)) * 0.30f * pl_ease((m - 42.0f) * 0.5f) * (1.0f - pl_ease((m - 48.5f) / 1.5f))) > 0.005f)
        for (j = 0; j < PL_W; j++)
            L[j] = pl_add(L[j], PLC(255, 190, 130), k);
    if (m > 69.6f && m < 73.3f && Y > 135.0f)                        /* where it left the water, and where it came back */
        for (i = 0; i < 2u; i++) {
            float p = (m - (i ? 71.3f : 69.6f)) * 22.0f, dy = (Y - 140.0f) * (1.0f / 0.24f);
            for (j = 0; j < PL_W && p > 0.0f && p < 44.0f; j++) {
                float dx = (float)(2u * j) + 0.5f - (i ? 148.0f : 100.0f);
                if (Y < pl_hilly[j]) {
                    d = (pl_sqrt(dx * dx + dy * dy) - p) * (1.0f / 2.2f);
                    L[j] = pl_add(L[j], PLC(230, 240, 255), pl_e(d * d) * (1.0f - p * (1.0f / 44.0f)) * 0.8f);
                }
            }
        }
    if (m > 100.6f && m < 106.0f)
        for (i = 0; i < 3u; i++) {
            float p = (m - 100.8f - 0.6f * (float)i) * 60.0f;
            if (p > 0.0f && p < 200.0f)
                pl_ring(L, Y, 120.0f, 56.0f, p, PL_GOLD, 0.35f * (1.0f - p * 0.005f));
        }
    if (m > 110.2f && m < 113.4f && Y < 150.0f)                      /* three columns of light, where they went up */
        for (i = 0; i < 3u; i++) {
            float f = pl_ease((m - 110.2f - 0.15f * (float)i) / 0.7f) * (1.0f - pl_ease((m - 111.6f) / 1.5f)) * pl_cl((150.0f - Y) * (1.0f / 60.0f)) * 0.8f;
            for (j = 0; j < PL_W; j++)
                L[j] = pl_add(L[j], i == 0u ? PL_DO : i == 1u ? PL_SOL : PL_MI, pl_e(pl_abs((float)(2u * j) + 0.5f - 56.0f - 64.0f * (float)i) * (1.0f / 7.0f)) * f);
        }
    if (m >= 113.2f) {
        k = pl_cl(1.0f - Y * (1.0f / 170.0f)) * pl_ease((m - 113.4f) / 1.4f) * (1.0f - pl_ease((m - 123.0f) / 1.6f));
        d = 1.0f / (22.0f + Y * 0.12f);
        for (j = 0; j < PL_W && k > 0.01f; j++) {
            float X = (float)(2u * j) + 0.5f;
            L[j] = pl_add(L[j], PLC(255, 226, 160), pl_e(pl_abs(X - 120.0f) * d) * k * (0.35f + 0.5f * pl_nz(X * 3.0f + m * 4.0f, Y * 0.3f)));
        }
        pl_chord_glow(&pl_chs[q->slot], Y, L);
    }
}
PL_SUM int32_t pl_in(const int8_t (*v)[2], uint32_t n, float x, float y)       /* inside a shape? */
{
    uint32_t i, j = n - 1u;
    int32_t c = 0;
    for (i = 0; i < n; j = i++)
        if (((float)v[i][1] > y) != ((float)v[j][1] > y) && x < (float)(v[j][0] - v[i][0]) * (y - (float)v[i][1]) / (float)(v[j][1] - v[i][1]) + (float)v[i][0])
            c ^= 1;
    return c;
}
PL_ONCE void pl_fish(float x, float y, float a, float wag)            /* the first living thing (drawn 160 wide in the film, 52 on the screen) */
{
    static const int8_t FIN[3][2] = {{-6, -10}, {12, -30}, {18, -10}};
    int8_t tail[4][2] = {{-28, 0}, {-54, -20}, {-46, 0}, {-54, 20}};
    float ca = fm_cosf(a), sa = fm_sinf(a);
    int32_t i, j;
    tail[1][1] = (int8_t)(-20.0f + wag);
    tail[3][1] = (int8_t)(20.0f + wag);
    for (j = -22; j <= 22; j++)
        for (i = -22; i <= 22; i++) {
            float u = ((float)i * ca + (float)j * sa) * 3.077f, v = ((float)j * ca - (float)i * sa) * 3.077f, e = (u - 7.0f) * (u - 7.0f) * (1.0f / 1681.0f) + v * v * (1.0f / 324.0f);
            pl_c c;
            if ((u - 32.0f) * (u - 32.0f) + (v + 4.0f) * (v + 4.0f) < 18.0f)
                c = PLC(12, 10, 30);
            else if ((u - 17.0f) * (u - 17.0f) + (v - 7.0f) * (v - 7.0f) < 25.0f)
                c = PLC(255, 150, 140);
            else if (e < 1.0f)
                c = v > 3.0f + pl_abs(u - 7.0f) * 0.17f ? PLC(255, 246, 220) : PLC(150, 186, 232);
            else if (pl_in(tail, 4, u, v) || pl_in(FIN, 3, u, v))
                c = PLC(110, 150, 214);
            else
                continue;
            pl_put((int32_t)x + i, (int32_t)y + j, c, 1.0f);
        }
}
PL_ONCE void pl_story_over(pl_scene *q, float al)
{
    float m = q->t, k;
    int32_t i;
    uint32_t a;
    for (a = 0; a < PL_W; a++)
        pl_clip[a] = q->land[a];
    pl_stars(q, q->starsk, al, 1);
    for (a = 0; a < PL_W; a++)
        pl_clip[a] = 255;
    pl_flowers(q, al, 999.0f);
    if (m > 28.6f && m < 33.0f && (k = pl_ease((m - 28.8f) / 0.8f) * (1.0f - pl_ease((m - 31.6f) / 1.2f))) > 0.0f)      /* the two of them, joined */
        for (i = (int32_t)q->l[0].x; i <= (int32_t)q->l[1].x; i++) {
            float xs = pl_cl(((float)i - q->l[0].x) / (q->l[1].x - q->l[0].x)), y = 62.0f + 9.0f * pl_s(xs * PL_PI) * pl_s(m * 9.0f + xs * 12.0f);
            int32_t j;
            for (j = (int32_t)y - 3; j <= (int32_t)y + 4; j++) {
                float d = ((float)j - y) * (1.0f / 1.6f);
                pl_glow(i, j, PLC(255, 190, 140), pl_e(d * d) * k * al);
            }
        }
    k = q->sad * pl_ease((m - 53.0f) / 3.0f) * (1.0f - pl_ease((m - 65.5f) / 3.0f));
    if (k > 0.0f)
        pl_rain(m, 8.0f + 80.0f * k, k * 0.75f * al, 172.0f, 1);
    if (m > 69.6f && m < 71.3f) {
        float u = (m - 69.6f) / 1.7f;
        pl_fish(100.0f + 48.0f * u, 137.0f - 172.8f * u * (1.0f - u), pl_atan2(-172.8f * (1.0f - 2.0f * u), 48.0f), 5.0f * pl_s(m * 22.0f));
    }
    if (m > 100.6f && m < 106.0f && q->nl == 3u) {                   /* Do, Sol and Mi find each other */
        static const uint8_t O[4] = {0, 2, 1, 0};
        k = pl_ease((m - 100.6f) / 1.4f) * (1.0f - pl_ease((m - 105.0f) / 0.8f)) * al * 0.9f;
        for (i = 0; i < 3; i++) {
            const pl_light *p = &q->l[O[i]], *r = &q->l[O[i + 1]];
            pl_line(p->x, p->y, r->x, r->y, PLC(255, 240, 190), k, 1);
            pl_line(p->x, p->y + 1.0f, r->x, r->y + 1.0f, PLC(255, 240, 190), k * 0.6f, 1);
            pl_line(p->x, p->y - 1.0f, r->x, r->y - 1.0f, PLC(255, 240, 190), k * 0.6f, 1);
        }
    }
    if (m >= 113.2f)
        pl_chord_draw(&pl_chs[q->slot], al);
}

/* ---- which shot, and one picture of it ---- */
PL_ONCE void pl_scene_at(uint32_t n, uint32_t id, float t, float ch)
{
    pl_scene *q = &pl_sc[n];
    uint32_t j;
    q->id = (uint8_t)id;
    q->slot = (uint8_t)n;
    q->t = t;
    q->nl = 0;
    q->line = 0.0f;
    q->s0 = q->s1 = q->s2 = pl_nspot;
    switch (id) {
    case PL_NOTHING: pl_nothing_at(q); break;
    case PL_LAND: pl_land_at(q); break;
    case PL_STORY: pl_story_at(q); break;
    case PL_RIVER: pl_river_at(q); break;
    case PL_HARMONY: pl_harmony_at(q); break;
    case PL_AGES: pl_ages_at(q); break;
    case PL_HISTORY: pl_history_at(q); break;
    case PL_CLOUDS: pl_clouds_at(q, ch); break;
    default: break;
    }
    if (id == PL_STORY || id == PL_AGES)                             /* what the ranges hide */
        for (j = 0; j < PL_W; j++) {
            float a = pl_min((float)PL_MNT[2u * j], (float)PL_MNT[240u + 2u * j]) * 0.25f + 90.0f;
            q->land[j] = (uint8_t)(id == PL_AGES ? pl_max(a, 112.0f) : a);
        }
}
PL_ONCE void pl_scene_row(pl_scene *q, float Y, pl_c *L)
{
    uint32_t j, sky;
    float t = q->t, d, k;
    switch (q->id) {
    case PL_NOISE: pl_noise_row(q, Y, L); return;
    case PL_NOTHING: pl_nothing_row(q, Y, L); return;
    case PL_STORY: pl_story_row(q, Y, L); return;
    case PL_AGES: pl_ages_row(q, Y, L); return;
    case PL_BLACK:
        for (j = 0; j < PL_W; j++)
            L[j] = (pl_c){0, 0, 0};
        return;
    default: break;
    }
    sky = PLAT_FAR(pl_fly_walk)(q, Y);
    if (sky) {
        if (q->id == PL_CLOUDS)
            pl_clouds_sky(q, Y, L);
        else
            PLAT_FAR(pl_flysky)(q, Y, L, q->id == PL_HISTORY ? q->b * 3.0f : t, q->id == PL_LAND ? 0.35f : q->id == PL_RIVER ? 0.95f : q->id == PL_HISTORY ? 0.6f : 0.7f);
        if (q->id == PL_HISTORY)
            pl_overhead_row(q, Y, L, q->b);
        else if (q->id == PL_RIVER)
            for (j = 0; j < PL_W; j++) {                             /* the two lights, still up there behind the cloud */
                uint32_t i;
                for (i = 0; i < 2u && q->s[j] == PL_STEPS; i++) {
                    float dx = (float)(2u * j) + 0.5f - q->l[i].x, dy = Y - q->l[i].y;
                    d = pl_sqrt(dx * dx + dy * dy) / q->l[i].r;
                    L[j] = pl_screen(L[j], q->l[i].c, (pl_e(d * (1.0f / 1.76f)) * 0.75f + pl_e(d * (1.0f / 6.4f)) * 0.35f) * q->l[i].i);
                }
            }
        else
            PLAT_FAR(pl_orbs)(q, Y, L, t);
    }
    pl_fly_land(q, Y, L);
    if (q->id == PL_CLOUDS)
        pl_chord_glow(&pl_chs[q->slot], Y, L);
    if (q->id == PL_RIVER) {                                         /* mist on the water */
        d = (Y - q->hor - 4.0f) * (1.0f / 13.0f);
        k = pl_e(d * d) * 0.55f * (1.0f - 0.6f * q->w);
        for (j = 0; j < PL_W && k > 0.01f; j++)
            L[j] = pl_lerp(L[j], pl_mul(q->bot, 0.9f), k * pl_step(0.35f, 0.7f, pl_nz((float)(2u * j) * 0.7f + t * 9.0f, Y * 2.2f + 90.0f)));
    }
    if (q->id == PL_LAND && t < 45.1f) {
        k = pl_ease((t - 44.2f) / 0.9f);
        for (j = 0; j < PL_W; j++)
            L[j] = pl_lerp(PLC(255, 214, 150), L[j], k);
    }
}
PL_ONCE void pl_scene_over(pl_scene *q, float al)
{
    float k;
    if (al <= 0.02f)
        return;
    switch (q->id) {
    case PL_NOTHING: pl_key_over(q); break;
    case PL_LAND: pl_land_over(q, al); break;
    case PL_STORY: pl_story_over(q, al); break;
    case PL_AGES: pl_ages_over(q, al); break;
    case PL_HISTORY: pl_history_over(q, al); break;
    case PL_RIVER:
        k = 1.0f - pl_ease((q->t - 65.6f) / 2.6f);
        pl_rain(q->t, 84.0f * k, 0.55f * k * al, 175.0f, 0);
        break;
    case PL_CLOUDS: {
        uint32_t j;
        for (j = 0; j < PL_W; j++)
            pl_clip[j] = q->land[j];
        pl_stars(q, 0.8f * (1.0f - q->w * 0.7f), al, 0);
        for (j = 0; j < PL_W; j++)
            pl_clip[j] = 255;
        pl_chord_draw(&pl_chs[q->slot], al);
        break;
    }
    default: break;
    }
}

/* a row of dots from two rows of light: a is the nearer one (3 parts to 1). Red and blue go through as one number */
static uint16_t pl_r5[40] PLAT_POOL;
static uint8_t pl_b5[40] PLAT_POOL;                                  /* a level (+ 4), kept inside 0..31, in its place in the paint table */
static PLAT_RAM_CODE __attribute__((noinline)) void pl_dots(uint8_t *p, const uint32_t *a, const uint32_t *b, uint32_t y, uint32_t grain)
{
    const uint8_t *bay = pl_bay[y & 7u];
    const uint32_t *ag = a + PL_W + 2, *bg = b + PL_W + 2;
    uint32_t i, k, d[8], rb0, rb1, rb2, g0, g1, g2;
    for (i = 0; i < 8u; i++)
        d[i] = ((uint32_t)bay[i] * 4127u) / 64u + 4096u + 512u - 2022u;      /* 0.13 x 31 levels, 1024 to a level; the half that rounds; and 4 levels, so nothing is below 0 */
#define PL_DOT(rb, g, e) \
    do { \
        uint32_t v = (rb) + (e) * 65537u, w = (g) + (e); \
        *p++ = pl_lut[(uint32_t)pl_r5[v >> 26] + ((uint32_t)pl_b5[w >> 10] << 5) + pl_b5[v >> 10 & 63u]]; \
    } while (0)
    rb0 = 3u * a[0] + b[0];
    g0 = 3u * ag[0] + bg[0];
    rb1 = 3u * a[1] + b[1];
    g1 = 3u * ag[1] + bg[1];
    for (i = 2, k = 0; i <= PL_W + 1u; i++, k = (k + 2u) & 7u) {
        rb2 = 3u * a[i] + b[i];
        g2 = 3u * ag[i] + bg[i];
        if (grain) {                                                 /* dust keeps its square corners */
            PL_DOT(4u * rb1, 4u * g1, d[k]);
            PL_DOT(4u * rb1, 4u * g1, d[k + 1u]);
        } else {
            PL_DOT(3u * rb1 + rb0, 3u * g1 + g0, d[k]);
            PL_DOT(3u * rb1 + rb2, 3u * g1 + g2, d[k + 1u]);
        }
        rb0 = rb1;
        g0 = g1;
        rb1 = rb2;
        g1 = g2;
    }
#undef PL_DOT
}
PL_IN uint32_t pl_whole(float v)
{
    int32_t c = (int32_t)(v * 1984.0f);
    return (uint32_t)(c > 1984 ? 1984 : c < 0 ? 0 : c);
}
PL_ONCE void pl_keep(uint32_t *row, const pl_c *L)                    /* a row of light as whole numbers, an extra one at each end */
{
    uint32_t j, *g = row + PL_W + 2;
    for (j = 0; j < PL_W; j++) {
        row[j + 1u] = pl_whole(L[j].r) << 16 | pl_whole(L[j].b);
        g[j + 1u] = pl_whole(L[j].g);
    }
    row[0] = row[1];
    g[0] = g[1];
    row[PL_W + 1] = row[PL_W];
    g[PL_W + 1] = g[PL_W];
}
PL_ONCE void pl_light_up(float cross, pl_c dimc, float dim)           /* the whole picture, bottom to top; cross: how far into the next shot */
{
    int32_t y, i, n = pl_h / 2;
    uint32_t cur = 0, grain = pl_sc[0].id == PL_NOISE;
    for (y = n - 1; y >= 0; y--) {
        float Y = (float)(2 * y) + 0.5f;
        uint32_t *now = &pl_row[cur][0][0], *was = &pl_row[cur ^ 1u][0][0];
        pl_scene_row(&pl_sc[0], Y, pl_L);
        if (cross > 0.0f) {
            pl_scene_row(&pl_sc[1], Y, pl_L2);
            for (i = 0; i < PL_W; i++)
                pl_L[i] = pl_lerp(pl_L[i], pl_L2[i], cross);
        }
        if (dim > 0.0f)
            for (i = 0; i < PL_W; i++)
                pl_L[i] = pl_lerp(pl_L[i], dimc, dim);
        pl_keep(now, pl_L);
        if (y == n - 1) {
            PLAT_FAR(pl_dots)(pl_fb + (2 * y + 1) * 240, now, now, (uint32_t)(2 * y + 1), grain);
        } else if (grain) {
            PLAT_FAR(pl_dots)(pl_fb + (2 * y + 2) * 240, was, was, (uint32_t)(2 * y + 2), 1);
            PLAT_FAR(pl_dots)(pl_fb + (2 * y + 1) * 240, now, now, (uint32_t)(2 * y + 1), 1);
        } else {
            PLAT_FAR(pl_dots)(pl_fb + (2 * y + 2) * 240, was, now, (uint32_t)(2 * y + 2), 0);
            PLAT_FAR(pl_dots)(pl_fb + (2 * y + 1) * 240, now, was, (uint32_t)(2 * y + 1), 0);
        }
        if (y == 0)
            PLAT_FAR(pl_dots)(pl_fb, now, now, 0, grain);
        cur ^= 1u;
        if (!(y & 7))
            pl_poll();
    }
}

/* ---- the words ---- */
static uint8_t pl_halo[22][60] PLAT_POOL;                            /* how much light the opening's line gives off, by 4 x 4 pixels from row 152 */
static const char *pl_halo_of;
PL_ONCE void pl_halo_make(const char *s)                              /* the line's letters, blurred twice: near them and far from them */
{
    float (*a)[60] = (float (*)[60])(void *)pl_chs;                  /* (no chord is written yet, this early in the film) */
    static const float K[2] = {0.75f, 2.25f}, G[2] = {0.85f * 200.0f, 1.5f * 200.0f};
    uint32_t i, x, y;
    int32_t k;
    _Static_assert(sizeof pl_chs >= 22u * 60u * sizeof(float), "the blur fits");
    for (i = 0; i < 2u; i++) {
        float g[7], sum = 0.0f, t[60];
        for (y = 0; y < 22u; y++)
            for (x = 0; x < 60u; x++) {
                uint32_t v = 0, j;
                for (j = 0; j < 16u; j++) {
                    uint8_t p = pl_fb[(152u + 4u * y + j / 4u) * 240u + 4u * x + (j & 3u)];
                    v += p >= 128u ? p & 15u : 0u;
                }
                a[y][x] = (float)v * (1.0f / 240.0f);
                if (!i)
                    pl_halo[y][x] = 0;
            }
        for (k = 0; k < 7; k++) {
            g[k] = fm_expf(-0.5f * (float)(k * k) / (K[i] * K[i]));
            sum += k ? 2.0f * g[k] : g[k];
        }
        for (y = 0; y < 22u; y++) {
            for (x = 0; x < 60u; x++) {
                float v = 0.0f;
                for (k = -6; k <= 6; k++)
                    if ((uint32_t)((int32_t)x + k) < 60u)
                        v += a[y][(int32_t)x + k] * g[k < 0 ? -k : k];
                t[x] = v / sum;
            }
            for (x = 0; x < 60u; x++)
                a[y][x] = t[x];
        }
        for (x = 0; x < 60u; x++)
            for (y = 0; y < 22u; y++) {
                float v = 0.0f;
                for (k = -6; k <= 6; k++)
                    if ((uint32_t)((int32_t)y + k) < 22u)
                        v += a[(int32_t)y + k][x] * g[k < 0 ? -k : k];
                v = v / sum * G[i] + (float)pl_halo[y][x];
                pl_halo[y][x] = (uint8_t)(v > 255.0f ? 255.0f : v);
            }
    }
    pl_halo_of = s;
}
/* a line of the opening, lit like a lighthouse: a wide light drifts across at 24 pixels a second, already moving as the line fades in and still moving as it fades out (beacon) */
PL_ONCE void pl_beacon(const char *s, float k, float q, float len, float warm)
{
    float cx = 120.0f + 24.0f * (q - len * 0.5f), face = (0.55f + 0.45f * pl_ease(q / (0.5f * len)) * pl_ease((len - q) / (0.5f * len))), bm[60];
    pl_c col = pl_mixh(PLH(176, 204, 255), PLH(255, 196, 110), warm), ink = pl_mixh(PLH(168, 170, 186), PLH(196, 180, 160), warm);
    uint32_t i, j, x, y, first = pl_halo_of != s;
    for (i = 0; i < 240u; i++) {
        float d = ((float)i - cx) * (1.0f / 27.0f), b = pl_e(d * d);
        pl_beam[i] = (uint8_t)(b * 7.0f + 0.5f);
        if (!(i & 3u))
            bm[i / 4u] = (0.05f + 1.15f * b) * face * k * (1.0f / 200.0f);
    }
    for (i = 0; i < 8u; i++)                                         /* the letters, at eight strengths of the light */
        for (j = 0; j < 16u; j++) {
            float b = (float)i * (1.0f / 7.0f);
            pl_c c = pl_mul(pl_lerp(ink, PLC(255, 253, 244), pl_cl(0.16f + 0.9f * b)), (float)j * (1.0f / 15.0f) * k);
            c = pl_add(c, col, (0.05f + 1.15f * b) * face * k * 0.6f * (1.0f - (float)j * (1.0f / 15.0f)));
            pl_pal[128u + 16u * i + j] = swap16(RGB((uint32_t)(pl_cl(c.r) * 255.0f), (uint32_t)(pl_cl(c.g) * 255.0f), (uint32_t)(pl_cl(c.b) * 255.0f)));
        }
    if (first) {
        pl_text(19, s, 212.0f, (pl_c){1, 1, 1}, 1.0f, 128);
        pl_halo_make(s);
        for (i = 184u * 240u; i < 57600u; i++)
            pl_fb[i] = 0;
    }
    for (y = 156; y < 238u; y++) {
        uint32_t gy = (y - 152u) * 4u - 8u + 16u, y0 = (gy >> 4) - 1u, fy = gy & 15u;         /* between the spots, so no blocks show */
        const uint8_t *a = pl_halo[y0 > 21u ? 21u : y0], *b = pl_halo[y0 + 1u > 21u ? 21u : y0 + 1u];
        uint32_t any = 0;
        for (x = 0; x < 60u; x++)
            any |= a[x] | b[x];
        for (x = 2; x < 238u && any; x++) {
            uint32_t x0 = (x - 2u) >> 2, fx = ((x - 2u) & 3u) * 4u + 2u;
            float h = (float)((a[x0] * (16u - fx) + a[x0 + 1u] * fx) * (16u - fy) + (b[x0] * (16u - fx) + b[x0 + 1u] * fx) * fy) * (1.0f / 256.0f) * bm[x >> 2];
            if (h > 0.004f) {
                pl_c c = {0, 0, 0};
                uint8_t *p = &pl_fb[y * 240u + x];
                if (y < 184u)
                    c = pl_rgb[*p < 96u ? *p : 0u];
                h *= 1.0f - 0.6f * pl_avg(c);
                c = pl_add(c, col, h);
                *p = (uint8_t)pl_near(c.r, c.g, c.b, x, y, 0.10f);
            }
        }
    }
    pl_text(19, s, 212.0f, (pl_c){1, 1, 1}, 1.0f, 128);
}
PL_ONCE void pl_spoken(const char *s, float u)                        /* said out loud: the letters arrive one at a time in their final places */
{
    uint32_t lines = 1;
    pl_glyph g;
    float y, at = 0.0f;
    const char *p;
    for (p = s; *p; p++)
        lines += *p == '\n';
    for (y = 212.0f - 12.0f * (float)lines; *s; y += 24.0f) {
        float x = 120.0f - pl_width(19, s) * 0.5f;
        for (; *s && *s != '\n'; s++) {
            if (s[0] == 'o' && s[1] == 'f' && s[2] == 'f' && s[3] == '.')
                at += 0.40f;                                         /* a beat before the verdict */
            if (u >= at)
                pl_char(19, *s, x, y - (u - at < 0.07f ? 2.0f : 0.0f), PLC(255, 226, 150), 1.0f, u - at < 0.07f ? 80 : 64, 0.0f);
            at += *s == ' ' ? 0.13f : 0.075f;
            x += pl_letter(19, *s, &g) ? g.adv : 0.0f;
        }
        at += 0.13f;
        s += *s == '\n';
    }
}
PL_ONCE void pl_white(float k)                                        /* the caption's letters: white, this bright */
{
    uint32_t i;
    for (i = 0; i < 16u; i++) {
        uint32_t v = (uint32_t)((float)i * 17.0f * pl_cl(k));
        pl_pal[64u + i] = swap16(RGB(v, v, v));
    }
}
PL_ONCE void pl_caption(float t)
{
    uint32_t i = 0;
    float q, k, len, f;
    const char *s;
    while (i < PL_NCAPS && t >= PL_CAPS[i].at)
        i++;
    if (!i || !*(s = PL_CAPS[i - 1u].s))
        return;
    q = t - PL_CAPS[i - 1u].at;
    len = PL_CAPS[i].at - PL_CAPS[i - 1u].at;
    k = q / 0.3f;
    if (t > PL_V + 34.0f && t < PL_V + 42.6f && (s[0] == 'D' || s[0] == 'T')) {
        pl_white(1.0f);
        pl_flat(0, PLC(255, 226, 150));
        pl_spoken(s, q);
        return;
    }
    if (t < 78.0f) {                                                 /* the opening breathes: each line swells up out of the dark and sinks back before the next */
        f = t < 50.6f ? 1.0f : 0.55f;
        k = pl_ease(q / pl_min(1.1f * f, 0.32f * len)) * pl_ease((len - 0.08f - q) / pl_min(0.9f * f, 0.26f * len));
        if (t < 50.6f) {
            pl_beacon(s, k, q, len, pl_ease((t - 26.8f) / 1.5f));
            return;
        }
    }
    pl_white(k);
    pl_text(19, s, 212.0f, (pl_c){1, 1, 1}, 1.0f, 64);
}
/* the line the whole story turns on: it leaves the caption bar, and "the sacred harmony" slips out of line as the chord does (keyline) */
PL_ONCE void pl_big(uint32_t px, const char *s, float cy, pl_c col, float a, float slip, const int8_t (*j)[3])
{
    float x = 120.0f - pl_width(px, s) * 0.5f;
    pl_glyph g;
    uint32_t i, sh, at = px == 26u ? 87u : 85u;
    if (a <= 0.02f)
        return;
    pl_flat(at - 80u, col);
    for (i = 0; s[i]; i++) {
        float dx = 0.0f, dy = 0.0f, r = 0.0f;
        if (j) {
            dy = (float)j[i][0] * 0.1f * slip;
            r = -(float)j[i][1] * (PL_PI / 180.0f) * slip;
            dx = (float)j[i][2] * 0.1f * slip;
        }
        for (sh = 2; sh; sh -= 2u)
            pl_char(px, s[i], x + dx + 2.0f, cy - 22.0f + dy + 2.0f, (pl_c){0, 0, 0}, a * 0.8f, 0, r);
        pl_char(px, s[i], x + dx, cy - 22.0f + dy, col, a, at, r);
        if (pl_letter(px, s[i], &g))
            x += g.adv;
    }
}
PL_ONCE void pl_keyline(float s)
{
    static const int8_t SA[10][3] = {
        {51, 9, 44}, {100, 13, -37}, {60, -3, 36}, {34, -22, -48}, {-83, -12, -9}, {16, 1, 26}, {89, -20, -23}, {53, 12, -3}, {-25, 5, 1}, {-30, 4, -11}};
    static const int8_t HA[8][3] = {
        {-26, 11, -18}, {-54, 1, 26}, {74, -24, -27}, {-2, -9, -23}, {87, 1, 18}, {-63, -17, 16}, {67, 23, 18}, {63, 2, -26}};
    pl_c w = PLC(255, 250, 238), gold;
    float a = pl_ease((s - 17.1f) / 0.4f) * (1.0f - pl_ease((s - 25.5f) * 2.0f)), slip = pl_ease((s - 21.6f) / 3.4f);
    if (a <= 0.0f)
        return;
    if (s < 20.4f) {
        a *= 1.0f - pl_ease((s - 20.0f) / 0.4f);
        pl_big(38, "The world", 128.0f, w, a, 0.0f, 0);
        pl_big(38, "kept going,", 166.0f, w, a * pl_ease((s - 17.9f) * 2.0f), 0.0f, 0);
        return;
    }
    pl_chord_draw(&pl_chs[2], 1.0f);
    gold = pl_mixh(PLH(255, 208, 92), PLH(168, 160, 152), pl_ease((s - 20.6f) / 4.6f));
    pl_big(26, "and forgot", 124.0f, w, a * pl_ease((s - 20.5f) / 0.4f), 0.0f, 0);
    pl_big(38, "the sacred", 160.0f, gold, a * pl_ease((s - 21.0f) / 0.4f), slip, SA);
    pl_big(38, "harmony.", 202.0f, gold, a * pl_ease((s - 21.0f) / 0.4f), slip, HA);
}
PL_ONCE void pl_number(float s, float cy, float k)                    /* what the chord is tuned to */
{
    float gone = pl_ease((s - 20.6f) / 4.6f), x, w;
    uint32_t n = (uint32_t)(432.5f + 8.0f * gone), i, sh;
    char d[4] = {(char)('0' + n / 100u), (char)('0' + n / 10u % 10u), (char)('0' + n % 10u), 0};
    pl_c c = pl_mixh(PLH(255, 240, 205), PLH(200, 196, 196), gone);
    if (k <= 0.02f)
        return;
    pl_flat(6, c);
    w = pl_width(26, d);
    for (sh = 1; sh < 2u; sh--) {
        x = 166.0f + (float)sh;
        for (i = 0; i < 3u; i++) {
            pl_glyph g;
            pl_char(26, d[i], x, cy + 9.0f + (float)sh, sh ? PLC(30, 22, 40) : c, k, sh ? 0 : 86, 0.0f);
            x += pl_letter(26, d[i], &g) ? g.adv : 0.0f;
        }
        x = 170.0f + w + (float)sh;
        pl_char(19, 'H', x, cy + 13.0f + (float)sh, sh ? PLC(30, 22, 40) : c, k, sh ? 0 : 86, 0.0f);
        pl_char(19, 'z', x + pl_width(19, "H"), cy + 13.0f + (float)sh, sh ? PLC(30, 22, 40) : c, k, sh ? 0 : 86, 0.0f);
    }
}

/* ---- a whole picture, at t seconds into the film (frame, scene) ---- */
PL_ONCE void pl_scenes(float t)
{
    float m = t - PL_D, s = t - PL_V, x = 0.0f, dim = 0.0f, bar = 1.0f - pl_ease((t - 160.25f) / 1.3f) * (1.0f - pl_ease((t - 179.1f) / 1.25f));
    pl_c dimc = PL_DARK;
    uint32_t i, y;
    pl_h = bar < 1.0f ? 240 : 184;
    pl_nspot = 0;
    pl_dk = 0.0f;
#define A(id, at) pl_scene_at(0, id, at, 1.0f)
#define B(id, at) pl_scene_at(1, id, at, 1.0f)
    if (t < 10.4f) A(PL_NOISE, t);
    else if (t < 23.4f) A(PL_BLACK, t);
    else if (t < 44.2f) A(PL_NOTHING, t);
    else if (t < 50.9f) A(PL_LAND, t);
    else if (t < 51.7f) A(PL_LAND, 50.9f + (t - 50.9f) * 0.5f), B(PL_STORY, m), x = (t - 50.9f) / 0.8f;
    else if (m < 62.0f) A(PL_STORY, m);
    else if (m < 62.7f) A(PL_STORY, m), B(PL_RIVER, m), x = (m - 62.0f) / 0.7f;
    else if (m < 68.7f) A(PL_RIVER, m);
    else if (m < 69.4f) A(PL_RIVER, m), B(PL_STORY, m), x = (m - 68.7f) / 0.7f;
    else if (m < 105.4f) A(PL_STORY, m);
    else if (m < 106.0f) A(PL_STORY, m), B(PL_HARMONY, m), x = (m - 105.4f) / 0.6f;
    else if (m < 109.4f) A(PL_HARMONY, m);
    else if (m < 110.1f) A(PL_HARMONY, m), B(PL_STORY, m), x = (m - 109.4f) / 0.7f;
    else if (s < 0.0f) A(PL_STORY, m);
    else if (s < 0.8f) A(PL_STORY, pl_min(m, 124.6f)), B(PL_AGES, s), x = s / 0.8f;
    else if (s < 25.1f) A(PL_AGES, s);
    else if (s < 25.7f) A(PL_AGES, s), B(PL_HISTORY, s), x = (s - 25.1f) / 0.6f;
    else if (s < 41.6f) A(PL_HISTORY, s);
    else if (s < 43.0f) A(PL_HISTORY, PL_STOP + 8.0f), B(PL_CLOUDS, s), x = (s - 41.6f) / 1.4f;
    else if (s < 54.6f) A(PL_CLOUDS, s);
    else {
        pl_scene_at(0, PL_CLOUDS, 54.6f + (s - 54.6f) * 0.6f, 1.0f - pl_ease(s - 54.6f));
        dim = 0.66f * pl_ease(s - 54.6f);
        dimc = PLC(10, 9, 22);
    }
#undef A
#undef B
    x = pl_ease(x);
    if (s > 17.0f && s < 26.1f) {
        dim = pl_ease((s - 17.1f) / 0.4f) * (1.0f - pl_ease((s - 25.5f) * 2.0f)) * (s < 20.4f ? 0.60f : 0.60f + 0.22f * pl_ease((s - 20.4f) / 0.6f));
        pl_dk = dim;
    }
    if (pl_sc[0].id == PL_BLACK)
        for (i = 0; i < 184u * 240u; i++)
            pl_fb[i] = 0;
    else
        pl_light_up(x, dimc, dim);
    for (i = pl_h > 184 ? 57600u : 184u * 240u; i < 57600u; i++)     /* the caption's black bar */
        pl_fb[i] = 0;
    pl_scene_over(&pl_sc[0], x > 0.0f ? pl_min(1.0f, 2.0f * (1.0f - x)) : 1.0f);
    pl_poll();
    if (x > 0.0f)
        pl_scene_over(&pl_sc[1], pl_min(1.0f, 2.0f * x));
    pl_dk = 0.0f;
    pl_poll();
    if (bar > 0.0f && bar < 1.0f)
        for (y = (uint32_t)(240.5f - 56.0f * bar); y < 240u; y++)
            for (i = 0; i < 240u; i++)
                pl_fb[y * 240u + i] = 0;
    if (s >= 54.6f) {                                                /* the title, over the last of the light */
        float q = s - 54.6f + 100.4f;
        pl_flat(1, PLC(255, 206, 92));
        pl_flat(2, PLC(226, 224, 236));
        pl_flat(3, PLC(255, 255, 255));
        pl_flat(4, PLC(120, 230, 140));
        for (i = 1; i < 2u; i--) {
            float d = (float)i;
            pl_c k = PLC(8, 6, 16);
            pl_h = 240;
            if (q > 100.6f) pl_text(38, "EAR OLYMPICS", 54.0f + d, i ? k : PLC(255, 206, 92), 1.0f, i ? 0 : 81);
            if (q > 102.2f) pl_text(19, "Chapter 1: The Root", 98.0f + d, i ? k : PLC(226, 224, 236), 1.0f, i ? 0 : 82);
            if (q > 103.8f) pl_text(19, "Trust the root. Get good.", 140.0f + d, i ? k : PLC(255, 255, 255), 1.0f, i ? 0 : 83);
            if (q > 105.2f && !i && !((int32_t)(q * 2.0f) & 1)) pl_text(26, "PLAY", 212.0f, PLC(120, 230, 140), 1.0f, 84);
        }
        return;
    }
    if ((s > 0.0f && s < 20.6f) || (s > 25.6f && s < 29.8f))
        pl_number(s, 54.0f + 16.0f * (1.0f - pl_ease(s * 0.4f)), s < 21.0f ? 1.0f - pl_ease((s - 19.8f) / 0.7f) : pl_ease((s - 25.7f) / 0.8f) * (1.0f - pl_ease((s - 28.9f) / 0.8f)));
    else if (m >= 118.4f && s <= 0.0f)
        pl_number(0.0f, 70.0f, pl_ease((m - 118.4f) / 1.8f));
    if (s > 17.0f && s < 26.1f) {
        pl_chord_at(&pl_chs[2], pl_exag(s), 120.0f, 62.0f, 0.8f, 0.4f + 0.6f * pl_ease((s - 20.4f) / 0.4f), 0.9f * pl_ease((s - 20.6f) / 4.6f), 0.7f);
        pl_keyline(s);
    }
    pl_h = 240;
    pl_caption(t);
}
PL_ONCE void pl_tables(void)                                          /* everything that is worked out once */
{
    static const uint8_t B2[2][2] = {{0, 2}, {3, 1}};
    uint32_t i, j, r, g, b;
    float z = 6.0f;
    for (i = 0; i < 514u; i++)
        pl_ex[i] = fm_expf(-(float)i * (1.0f / 64.0f));
    for (i = 0; i < 257u; i++)
        pl_sn[i] = fm_sinf((float)i * (6.2831853f / 256.0f));
    for (i = 0; i < PL_STEPS; i++, z *= 1.0305f)
        pl_zs[i] = z;
    for (i = 0; i < PL_W; i++) {
        pl_hilly[i] = pl_hill((float)(2u * i) + 0.5f);
        pl_clip[i] = 255;
    }
    for (i = 0; i < 8u; i++)
        for (j = 0; j < 8u; j++)
            pl_bay[i][j] = (uint8_t)(B2[i & 1u][j & 1u] * 16u + B2[i >> 1 & 1u][j >> 1 & 1u] * 4u + B2[i >> 2][j >> 2]);
    for (i = 0; i < 60u; i++) {
        pl_rgb[i] = PLC(PL_PAINT[i][0], PL_PAINT[i][1], PL_PAINT[i][2]);
        pl_pal[i] = swap16(RGB(PL_PAINT[i][0], PL_PAINT[i][1], PL_PAINT[i][2]));
    }
    for (i = 0; i < 16u; i++) {
        pl_rgb[64u + i] = pl_mul((pl_c){1, 1, 1}, (float)i * (1.0f / 15.0f));
        pl_flat(i, (pl_c){0, 0, 0});
    }
    pl_rgb[60] = pl_rgb[61] = pl_rgb[62] = pl_rgb[63] = (pl_c){0, 0, 0};
    for (r = 0; r < 32u; r++)                                        /* the nearest paint to every colour */
        for (g = 0; g < 32u; g++)
            for (b = 0; b < 32u; b++) {
                uint32_t best = 0xFFFFFFFFu, at = 0;
                for (i = 0; i < 60u; i++) {
                    int32_t dr = (int32_t)(r * 255u / 31u) - PL_PAINT[i][0], dg = (int32_t)(g * 255u / 31u) - PL_PAINT[i][1], db = (int32_t)(b * 255u / 31u) - PL_PAINT[i][2];
                    uint32_t d = (uint32_t)(dr * dr * 18 + dg * dg * 25 + db * db * 15);
                    if (d < best) {
                        best = d;
                        at = i;
                    }
                }
                pl_lut[r * 1024u + g * 32u + b] = (uint8_t)at;
            }
    for (i = 0; i < 40u; i++) {
        pl_b5[i] = (uint8_t)(i < 4u ? 0u : i > 35u ? 31u : i - 4u);
        pl_r5[i] = (uint16_t)(pl_b5[i] * 1024u);
    }
    pl_halo_of = 0;
}
