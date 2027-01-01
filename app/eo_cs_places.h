/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 asilagy */
/* The cutscenes' places (eo_cs.h): the wide view of the temple, the Key and the hole (key4.py, scene5_v8.py), the close views beside the Key,
 * the line-up, rooms, the beach, rain, and the effects laid over them. */
#pragma once

static pl_c cs_DO, cs_SOL;
static float cs_vx, cs_vy;                                       /* a view into a place: its left and top, and how many times larger it is shown */
static int32_t cs_vz = 1;                                        /* (0: by a part of a whole number, each dot cs_vs of the place's) */
static float cs_vs;

/* ---- the wide view ---- */
CS_FN float cs_noise2(const uint8_t *g, int32_t n, float x, float y)      /* fnoise: n x n numbers stretched over the picture */
{
    float u = x * (float)n * (1.0f / 240.0f) - 0.5f, v = y * (float)(n + 1) * (1.0f / 194.0f) - 0.5f;
    int32_t a, b;
    u = pl_max(0.0f, pl_min((float)n - 1.001f, u));
    v = pl_max(0.0f, pl_min((float)n - 0.001f, v));
    a = (int32_t)u;
    b = (int32_t)v;
    u = pl_ease_i(u - (float)a);
    v = pl_ease_i(v - (float)b);
    g += b * n + a;
    return pl_mix(pl_mix((float)g[0], (float)g[1], u), pl_mix((float)g[n], (float)g[n + 1], u), v) * (1.0f / 255.0f);
}
PL_SUM float cs_cloud(float x, float y) { return 0.6f * cs_noise2(EO_CS_SKY, 5, x, y) + 0.4f * cs_noise2(EO_CS_SKY + 30, 13, x, y); }
#define CS_STARS (EO_CS_SKY + 212)
/* the dust of nothingness: how bright a dot is, 0..1.1 (about .22): slow clouds of quick grain */
CS_QK float cs_dust(int32_t x, int32_t y, uint32_t frame)         /* (asked for dot after dot: a row's part of the sum and a grain, two dots wide, are kept from the last time) */
{
    static float row[15], grain;
    static int32_t wy = -1;
    static uint32_t wk;
    uint32_t k = (uint32_t)(x >> 1) + (uint32_t)(y >> 1) * 251u + frame * 40503u;
    float u = (float)(x & 255) * (14.0f / 256.0f);
    int32_t a = (int32_t)u;
    if (y != wy) {
        const uint8_t *g = CS_STARS + 2 + 92;
        float v = (float)((uint32_t)y % 194u) * (11.0f / 194.0f);
        int32_t b = (int32_t)v, i;
        for (i = 0; i < 15; i++)
            row[i] = pl_mix((float)g[b * 15 + i], (float)g[b * 15 + i + 15], v - (float)b) * (0.8f / 255.0f);
        wy = y;
        wk = ~k;
    }
    if (k != wk) {
        grain = 0.35f + 1.3f * (float)(cs_hash(k) & 255u) * (1.0f / 255.0f);
        wk = k;
    }
    return pl_mix(row[a], row[a + 1], u - (float)a) * grain;
}
CS_FN pl_c cs_orb(pl_c c, float X, float Y, float x, float y, float r, pl_c col, float k, float t)
{
    float d2 = (X - x) * (X - x) + (Y - y) * (Y - y), d = pl_sqrt_i(d2), g;
    if (k <= 0.0f)
        return c;
    g = (pl_e_i(d / (r * 1.76f)) * 0.75f + pl_e_i(d / (r * 6.4f)) * 0.35f) * k * (1.0f - 0.92f * pl_pow(pl_cl(pl_avg(c)), 0.8f));
    c = pl_add_i(c, col, g);
    if (d < r * 2.4f) {
        float a = pl_atan2_i(Y - y, X - x), f = d / (r * 1.4f * (1.0f + 0.10f * pl_s_i(a * 7.0f + t * 2.0f) + 0.07f * pl_s_i(a * 11.0f - t * 3.0f + 63.0f)));
        c = pl_lerp_i(c, col, pl_e_i(f * f * f * f) * 0.6f * k);
        g = d / (r * 0.62f);
        c = pl_lerp_i(c, pl_lerp_i(col, (pl_c){1.0f, 0.988f, 0.925f}, pl_e_i(g * g)), pl_cl((r - d) / 1.5f + 0.5f) * k);
    }
    return c;
}
/* stone or grass in the cold light, with Do's gold from the left and Sol's blue from the right (light); face: which way it faces, -1..1 */
PL_IN pl_c cs_shone(pl_c al, float face, float fd, float fs)      /* (fd, fs: how much of each reaches it) */
{
    float l = pl_avg(al);
    fd *= (0.55f + 0.75f * pl_max(face, -0.4f)) * 1.7f;
    fs *= (0.55f + 0.75f * pl_max(-face, -0.4f)) * 1.5f;
    return (pl_c){l * 0.22f + al.r * (fd + fs * 0.329f), l * 0.30f + al.g * (fd * 0.682f + fs * 0.808f), l * 0.56f + al.b * (fd * 0.259f + fs * 0.941f)};
}
CS_FN pl_c cs_shine(pl_c al, float face, float X, float Y, float kd, float ks)
{
    float y = (Y - 40.0f) * 0.8f;
    return cs_shone(al, face, kd > 0.0f ? pl_e_i(pl_sqrt_i((X - 52.0f) * (X - 52.0f) + y * y) * (1.0f / 95.0f)) * kd : 0.0f, ks > 0.0f ? pl_e_i(pl_sqrt_i((X - 188.0f) * (X - 188.0f) + y * y) * (1.0f / 95.0f)) * ks : 0.0f);
}
#define CS_TW 192
#define CS_TH 76
#define cs_temple cs_l.temple
PL_SUM uint16_t *cs_keep(int32_t y) { return y < (int32_t)CS_MID ? cv_px + (uint32_t)y * 240u : (uint16_t *)(void *)(van_room_ix + ((uint32_t)y - CS_MID) * 480u); }
PL_SUM uint32_t cs_16(uint32_t c) { return (c >> 19) << 11 | (c >> 10 & 63u) << 5 | (c >> 3 & 31u); }
CS_FN void cs_open_temple(void)                                  /* its picture, unpacked when a scene begins */
{
    uint32_t len, n;
    const uint8_t *p = cs_pic(8, &len);
    uint8_t *to = cs_temple;
    if (cs_have_temple)
        return;
    cs_have_temple = 1;
    cs_have_mask = 0;
    n = eo_inflate(p, len, to, 1u + 95u * 4u + CS_TW * CS_TH);
    if (!n)
        return;
    {
        uint32_t c = to[0], i, h = 1u + 4u * c;
        for (i = 0; i < h; i++)
            cs_tem[i] = to[i];
        for (i = 0; i < CS_TW * CS_TH; i++)
            to[i] = to[h + i];
    }
}
/* the kept view: sky, hills, the makers, grass, and the temple if `temple`. gone: the far hills are not there any more; 2: nor any star. The clouds and the
 * makers' light change slowly, so they are worked out at every fourth dot of every fourth row and drawn out between; the tables are in the strip, which is empty then */
#define CS_GX 61
CS_FN void cs_wide_grid(float *g, int32_t y)
{
    int32_t i, k;
    float Y = (float)y, q = (Y - 40.0f) * 0.8f;
    q *= q;
    for (i = 0; i < CS_GX; i++) {
        float X = (float)(4 * i);
        g[i] = cs_cloud(X, Y);
        for (k = 0; k < 2; k++) {
            float dx = X - (k ? 188.0f : 52.0f), d;
            dx *= dx;
            g[(1 + k) * CS_GX + i] = pl_e_i(pl_sqrt_i(dx + q) * (1.0f / 95.0f));
            d = pl_sqrt_i(dx + (Y - 42.0f) * (Y - 42.0f)) * (1.0f / 11.0f);
            g[(3 + k) * CS_GX + i] = pl_e_i(d * (1.0f / 1.76f)) * 0.75f + pl_e_i(d * (1.0f / 6.4f)) * 0.35f;
        }
    }
}
CS_FN void cs_make_wide(float dok, float solk, uint32_t temple, uint32_t gone)
{
    uint32_t id = 1u | (uint32_t)(dok * 24.0f) << 1 | (uint32_t)(solk * 24.0f) << 8 | temple << 16 | gone << 17, i, star[8];
    int32_t x, y;
    const uint8_t *st = CS_STARS;
    float *hf = (float *)(void *)cs_px, *h1 = hf + 240, *h2 = h1 + 240, *g0 = h2 + 240, *g1 = g0 + 5 * CS_GX, *g = g1 + 5 * CS_GX;
    _Static_assert(720 + 15 * CS_GX <= 240 * CS_SH, "the tables fit the strip");
    if (cs_back_id == id)
        return;
    if (temple)
        cs_open_temple();
    cs_back_id = id;
    for (x = 0; x < 240; x++) {
        float X = (float)x;
        hf[x] = 112.0f + 3.0f * pl_s(X / 33.0f) + 2.0f * pl_s(X / 14.0f + 1.0f);
        h1[x] = 104.0f - 14.0f * (0.5f + 0.5f * pl_s(X / 19.0f + 3.0f) * pl_s(X / 43.0f + 6.0f)) - 3.0f * pl_abs(pl_s(X / 7.0f + 3.0f));
        h2[x] = 112.0f - 10.0f * (0.5f + 0.5f * pl_s(X / 19.0f + 9.0f) * pl_s(X / 43.0f + 18.0f)) - 3.0f * pl_abs(pl_s(X / 7.0f + 9.0f));
    }
    cs_wide_grid(g1, 0);
    for (y = 0; y < 194; y++) {
        uint16_t *o = cs_keep(y);
        float Y = (float)y, d = pl_cl((Y - 112.0f) / 80.0f), v = (float)(y & 3) * 0.25f;
        pl_c sky = pl_lerp(PLC(9, 12, 34), PLC(33, 46, 94), pl_pow(pl_cl(Y / 112.0f), 1.2f));
        if (!(y & 3)) {
            float *w = g0;
            g0 = g1;
            g1 = w;
            cs_wide_grid(g1, y + 4);
        }
        for (i = 0; i < 5u * CS_GX; i++)
            g[i] = g0[i] + (g1[i] - g0[i]) * v;
        for (i = 0; i < 8u; i++)
            star[i] = 0;
        for (i = gone > 1u ? 255u : gone ? st[0] : 0u; y < 70 && i < (uint32_t)st[0] + st[1]; i++)      /* (the ones that go out are drawn live, when they do) */
            if (st[3u + 2u * i] == y)
                star[st[2u + 2u * i] >> 5] |= 1u << (st[2u + 2u * i] & 31u);
        for (x = 0; x < 240; x++) {
            const float *q = g + (x >> 2);
            float X = (float)x, u = (float)(x & 3) * 0.25f, cl = pl_mix(q[0], q[1], u), e0 = 0.0f, e1 = 0.0f;
            uint32_t t = temple && y >= 58 && y < 134 && x >= 24 && x < 216 ? cs_temple[(y - 58) * CS_TW + x - 24] : 0u;
            pl_c c;
            if (t || Y > hf[x]) {
                e0 = pl_mix(q[CS_GX], q[CS_GX + 1], u);
                e1 = pl_mix(q[2 * CS_GX], q[2 * CS_GX + 1], u);
            }
            if (t) {
                const uint8_t *e = cs_tem + 1u + 4u * t;
                c = cs_shone(cs_un((uint32_t)e[0] << 16 | (uint32_t)e[1] << 8 | e[2]), (float)((int32_t)e[3] - 63) * (1.0f / 63.0f), e0 * dok * 1.15f, e1 * solk * 1.15f);
            } else if (Y > hf[x])
                c = cs_shone(pl_mul_i(PLC_I(84, 150, 74), (0.72f + 0.5f * cl) * (1.0f - 0.45f * d)), 0.0f, e0 * dok * 0.7f, e1 * solk * 0.7f);
            else {
                c = pl_add_i(sky, PLC_I(110, 130, 210), pl_max(cl - 0.5f, 0.0f) * 0.28f);
                if (!gone && Y > h1[x])
                    c = PLC_I(24, 32, 72);
                if (!gone && Y > h2[x])
                    c = PLC_I(17, 24, 56);
                if (star[x >> 5] >> (x & 31) & 1u)
                    c = PLC_I(150, 170, 230);
                if (y >= 14 && y < 70 && pl_abs(X - 52.0f) < 28.0f)
                    c = cs_orb(c, X, Y, 52.0f, 42.0f, 11.0f, cs_DO, dok, 0.0f);
                else if (dok > 0.0f)
                    c = pl_add_i(c, cs_DO, pl_mix(q[3 * CS_GX], q[3 * CS_GX + 1], u) * dok * (1.0f - 0.92f * pl_pow(pl_cl(pl_avg(c)), 0.8f)));
                if (y >= 14 && y < 70 && pl_abs(X - 188.0f) < 28.0f)
                    c = cs_orb(c, X, Y, 188.0f, 42.0f, 11.0f, cs_SOL, solk, 1.0f);
                else if (solk > 0.0f)
                    c = pl_add_i(c, cs_SOL, pl_mix(q[4 * CS_GX], q[4 * CS_GX + 1], u) * solk * (1.0f - 0.92f * pl_pow(pl_cl(pl_avg(c)), 0.8f)));
            }
            o[x] = (uint16_t)cs_16(cs_dot(c, x, y, 0.05f));
        }
        if (!(y & 7))
            pl_poll();
    }
    for (i = 0; i < 240u * CS_SH; i++)
        cs_px[i] = 0;
    for (i = 0; i < 150u; i++) {                                     /* small flowers in the grass */
        float v = cs_rnd(i * 3u + 1u);
        x = (int32_t)(cs_rnd(i * 3u) * 240.0f);
        y = (int32_t)(112.0f + 3.0f * pl_s((float)x / 33.0f) + 2.0f * pl_s((float)x / 14.0f + 1.0f) + v * v * 46.0f);
        if (!(temple && y < 134 && x > 30 && x < 212)) {
            uint16_t *o = cs_keep(y) + x;
            pl_c c = pl_add(cs_un(cs_565(*o)), cs_hash(i) % 3u == 0u ? PLC(130, 60, 90) : cs_hash(i) % 3u == 1u ? PLC(130, 115, 50) : PLC(110, 110, 120), 0.45f);
            *o = (uint16_t)cs_16(cs_to((pl_c){pl_cl(c.r), pl_cl(c.g), pl_cl(c.b)}));
        }
    }
}
PL_SUM int32_t cs_wy(int32_t j) { return (int32_t)cs_vy + (cs_vz ? (j - cs_dy) / cs_vz : (int32_t)((float)j * cs_vs)); }
PL_IN uint32_t cs_wx(int32_t x) { return !cs_vz ? (uint32_t)(cs_vx + (float)x * cs_vs) : cs_vz == 1 ? (uint32_t)x + (uint32_t)(int32_t)cs_vx : (uint32_t)(int32_t)cs_vx + (uint32_t)x / (uint32_t)cs_vz; }
CS_QK void cs_wide_strip(void)                                   /* lays the kept view down, as the view (cs_vx, cs_vy, cs_vz) sees it */
{
    int32_t j, x;
    for (j = cs_y0; j < cs_y0 + CS_SH && j < cs_h; j++) {
        int32_t v = cs_wy(j);
        uint32_t *p = cs_px + (j - cs_y0) * 240;
        const uint16_t *k;
        if (j < cs_dy || v < 0 || v >= 194)
            continue;
        k = cs_keep(v);
        for (x = 0; x < 240; x++) {
            uint32_t c = k[cs_wx(x)];                                /* (cs_565, a dot's 16 bits as 24) */
            p[x] = ((c >> 11) * 1053u >> 7) << 16 | ((c >> 5 & 63u) * 1037u >> 8) << 8 | (c & 31u) * 1053u >> 7;
        }
    }
}
/* the stars that go out one by one at the end of scene 6 (in the view without the far hills they are drawn live); t: seconds into that, or below 0 */
CS_FN void cs_stars(float t)
{
    const uint8_t *st = CS_STARS;
    uint32_t i, n = st[0];
    for (i = 0; i < n; i++) {
        int32_t x = ((int32_t)st[2u + 2u * i] - (int32_t)cs_vx) * cs_vz, y = ((int32_t)st[3u + 2u * i] - (int32_t)cs_vy) * cs_vz;
        float f = t - 1.0f - 3.9f * pl_pow((float)i / (float)n, 0.8f);
        if (t < 0.0f)
            cs_rect(x, y, x + cs_vz - 1, y + cs_vz - 1, CSH(150, 170, 230), 256);
        else if (f < 0.3f) {                                         /* it flares once, then there is nothing there */
            cs_rect(x, y, x + 1, y + 1, f < 0.0f ? CSH(168, 186, 240) : CSH(255, 250, 226), 256);
            if (f >= 0.0f) {
                cs_rect(x - 1, y, x - 1, y, CSH(190, 196, 240), 256);
                cs_rect(x + 2, y + 1, x + 2, y + 1, CSH(190, 196, 240), 256);
                cs_rect(x, y - 1, x, y - 1, CSH(190, 196, 240), 256);
                cs_rect(x + 1, y + 2, x + 1, y + 2, CSH(190, 196, 240), 256);
            }
        }
    }
}
/* the hole: a flat circle cast on the ceiling of the sky, in square cells (disc). once a picture its cells are worked out; k how big; waves: scene 5's */
#define CS_NX 36
#define CS_NZ 32
PL_SUM float cs_h997(int32_t a, int32_t b)                        /* a cell's own number, 0..1, as in the scripts (out of line: felucca-bsp docs/CPU.md, 64-bit multiplies) */
{
    int32_t h = (int32_t)((((int64_t)a * 73856093) ^ ((int64_t)b * 19349663)) % 997);
    return (float)(h < 0 ? h + 997 : h) * (1.0f / 997.0f);
}
CS_FN void cs_hole_make(float t, float k, uint32_t waves)
{
    int32_t i, j;
    for (j = 0; j < CS_NZ; j++)
        for (i = 0; i < CS_NX; i++) {
            int32_t bx = i - CS_NX / 2, bz = j + 38;
            float h, px = ((float)bx + 0.5f) * 0.075f, pz = ((float)bz + 0.5f) * 0.075f - 4.1f, d = pl_sqrt(px * px + pz * pz), r, R = 0.72f * k, v, far, a;
            h = cs_h997(bx, bz);
            v = cs_dust(bx * 5 + 120, (bz * 21) % 194, cs_i);
            if (waves) {
                a = pl_atan2(pz, px);
                R *= 1.0f + 0.075f * pl_s(3.0f * a + t * 1.5f) + 0.05f * pl_s(5.0f * a - t * 2.1f + 63.0f);
                r = d + h * 0.11f;
            } else
                r = d + h * 0.13f + 0.02f * pl_s(t * 1.3f + h * 6.3f);
            far = pl_cl((pz + 0.72f) / 1.44f);
            if (r < R) {
                v = pl_pow(v, 1.5f);
                v = waves ? (18.0f + 120.0f * v) * (1.0f - 0.35f * far) * pl_max(0.25f, pl_min(1.3f, 0.72f + 0.5f * pl_s(d * 13.0f - t * 2.6f + 63.0f))) : (20.0f + 120.0f * v) * (1.0f - 0.35f * far);
                cs_l.disc[j][i] = (uint16_t)((uint32_t)(v < 0.0f ? 0.0f : v > 255.0f ? 255.0f : v) | 0x100u);
            } else
                cs_l.disc[j][i] = (uint16_t)(r < R + 0.11f ? 0x200u : 0u);
        }
}
PL_SUM uint32_t cs_zapped(uint32_t c)                             /* what is behind them, in the same flash (zapbg) */
{
    pl_c o = cs_un(c);
    float k = cs_zk;
    return k <= 0.02f ? c : cs_to((pl_c){o.r * (1.0f + 2.0f * k) + 0.29f * k, o.g * (1.0f + 0.7f * k) + 0.039f * k, o.b * (1.0f + 1.3f * k) + 0.227f * k});
}
CS_QK void cs_hole(void)
{
    int32_t j, x;
    uint32_t lit = cs_on == 7u && cs_zk > 0.02f;                     /* (the bolt that stops the second jam) */
    for (j = cs_y0; j < cs_y0 + CS_SH && j < cs_h; j++) {
        float Y = (float)cs_wy(j), e = 96.0f - Y, z;
        uint32_t *p = cs_px + (j - cs_y0) * 240;
        int32_t bz;
        if (j < cs_dy || Y >= 90.0f)
            continue;
        z = 300.0f / e;
        bz = (int32_t)(z * (1.0f / 0.075f)) - 38;
        if ((uint32_t)bz >= CS_NZ)
            continue;
        for (x = 0; x < 240; x++) {
            float X = ((float)cs_wx(x) - 120.0f) * 1.12f / e * (1.0f / 0.075f) + 18.0f;
            uint32_t c = X >= 0.0f && X < (float)CS_NX ? cs_l.disc[bz][(uint32_t)X] : 0u;
            if (c >> 8 == 1u)
                p[x] = lit ? cs_zapped(cs_gry(c & 255u)) : cs_gry(c & 255u);
            else if (c)
                p[x] = cs_mix_i(0, p[x], 141);
        }
    }
}
/* the temple coming up out of the ground (rise 0..1), with its picture shaking from side to side */
CS_FN void cs_wide_rise(float rise, int32_t sh)
{
    int32_t dy = cs_int((1.0f - rise) * 74.0f + 0.5f), j, x;
    cs_open_temple();
    for (j = cs_y0; j < cs_y0 + CS_SH; j++) {
        int32_t v = j - dy - 58;
        if (v < 0 || v >= CS_TH || j >= 134)
            continue;
        for (x = 0; x < CS_TW; x++) {
            uint32_t q = cs_temple[v * CS_TW + x];
            const uint8_t *e = cs_tem + 1u + 4u * q;
            if (q)
                cs_px[(j - cs_y0) * 240 + x + 24 + sh] = cs_dot(cs_shine(cs_un(cs_rgb3(e)), (float)((int32_t)e[3] - 63) * (1.0f / 63.0f), (float)(x + 24), (float)j, 1.15f, 1.15f), x, j, 0.05f);
        }
    }
}
PL_IN float cs_pill(float x, float z, float r)
{
    z = pl_abs(z) - 3.2f;
    return z <= 0.0f ? pl_abs(x) - r : pl_sqrt_i(x * x + z * z) - r;
}
/* the giant Key (thekey): an extruded pill seen from in front. li its light, press how far it is pushed down, yaw 0 end-on to 1 its side to us, up how far out of the ground, ox a shake; slots: which of the twelve are filled (bits) */
CS_QK void cs_key(float li, float press, float yaw, float up, float ox, uint32_t slots)
{
    static const float RD[8] = {0.999951f, 0.997476f, 0.990425f, 0.978166f, 0.960284f, 0.936464f, 0.906444f, 0.870000f};      /* how the edge of its top rounds off */
    float sink = (1.0f - up) * 1.5f + 0.22f * press, ca = fm_cosf(yaw * PL_PI * 0.5f), sa = fm_sinf(yaw * PL_PI * 0.5f), o = pl_min(1.0f, up * 4.0f), A = 2.752f * sa * 20.0f, yt, yb, hw, top;
    int32_t j, x, n;
    uint32_t still;
    ca = ca < 0.0001f ? 0.0f : ca;
    still = ca == 0.0f;                                              /* its side to us (all but the turn): each row's layers are the same from end to end, so most of the row is one sum */
    yt = 92.0f + 400.0f * (2.4f + sink) / (20.0f + 2.752f * ca);
    yb = 92.0f + 400.0f * (2.4f + sink) / (20.0f - 2.752f * ca);
    hw = (3.2f * sa + 1.06f) * 400.0f / (19.0f - 3.2f * ca) + 2.0f;
    top = 91.0f + 400.0f * (2.4f + sink) / (21.0f + 3.2f * ca);
    for (j = cs_y0; j < cs_y0 + CS_SH && j < cs_h; j++) {
        float Y = cs_vy + (float)((j - cs_dy) / cs_vz), iy, z0, lz[37], mk = 0.0f, me = 0.0f, ml = 1.0f, mx = -1.0f;
        pl_c mt = {0, 0, 0};
        uint8_t ln[37];
        uint32_t *p = cs_px + (j - cs_y0) * 240, shade, body, glow, nl = 0, i;
        if (j < cs_dy || Y < yt - 28.0f || Y >= 194.0f)
            continue;
        iy = 1.0f / pl_max(Y - 92.0f, 3.0f);
        z0 = 400.0f * 3.9f * iy;
        shade = Y > 95.0f && !(still && pl_abs(z0 - 20.0f) >= 7.0f);
        body = Y > top && Y > 95.0f;
        glow = li > 0.0f && Y < yb;
        for (n = 36; body && n >= 0; n--) {                          /* the layers this row can meet, from the top down */
            float H = 1.5f * (float)n * (1.0f / 36.0f) - sink, z = 400.0f * (3.9f - H) * iy, r = n > 28 ? RD[n - 29] : 1.0f, m;
            if (H < 0.0f)
                break;
            if (still) {
                m = pl_cl(0.5f - (pl_abs(z - 20.0f) - r) * 400.0f / z);
                if (m <= 0.0f)
                    continue;
                if (mx < 0.0f)
                    mx = 2.752f * 400.0f / z;                        /* (the nearest line of sight reaches the round ends first) */
                mx = pl_min(mx, 2.752f * 400.0f / z);
                if (ml > 0.02f) {
                    float f = (float)n * (1.0f / 36.0f), w = m * ml;
                    if (n < 36) {
                        mk += (0.40f + 0.30f * f) * w;
                        me += li * (0.10f + 0.55f * f * f * f) * w;
                    } else {
                        float sl = pl_abs(z - 20.0f), q = sl - r;
                        pl_c k = pl_mul_i(PLC_I(150, 150, 176), (0.74f + 0.16f * pl_cl(-q * 2.0f)) * (0.62f + 0.2f * li));
                        k = pl_add_i(k, PLC_I(255, 190, 96), li * 0.75f * pl_e_i(sl * (1.0f / 0.36f)));
                        k = pl_lerp_i(k, pl_lerp_i(PLC_I(6, 5, 10), PLC_I(255, 250, 228), li), pl_cl((0.17f - sl) * 280.0f / z + 0.5f));
                        mt = pl_mul_i(k, w);
                    }
                    ml *= 1.0f - m;
                }
            }
            lz[nl] = z;
            ln[nl++] = (uint8_t)n;
        }
        if (!shade && !nl && !glow)
            continue;
        for (x = 0; x < 240; x++) {
            int32_t wx = (int32_t)cs_wx(x);
            float XX = (float)wx - 120.0f - ox, X0 = XX * (1.0f / 400.0f), aX = pl_abs(XX), q, xx, w;
            uint32_t ch = 0;
            pl_c c;
            if (shade) {                                             /* its shadow on the grass, and its light on it */
                xx = X0 * z0;
                w = z0 - 20.0f;
                q = pl_max(cs_pill(xx * ca + w * sa, w * ca - xx * sa, 1.0f), 0.0f);
                if (q < 6.0f) {
                    c = pl_mul_i(cs_un(p[x]), 1.0f - 0.7f * o * pl_e_i(q * 5.0f));
                    if (li > 0.0f && q > 0.0f)
                        c = pl_add_i(c, PLC_I(255, 160, 80), pl_e_i(q * (1.0f / 1.1f)) * li * 0.55f);
                    ch = 1;
                }
            }
            if (!ch)
                c = cs_un(p[x]);
            if (body && aX < hw) {
                pl_c sum = {0, 0, 0}, hue;
                float left = 1.0f, nx = pl_max(-1.0f, pl_min(1.0f, XX * 0.025f));
                hue = pl_add_i(pl_add_i(PLC_I(150, 152, 164), PLC_I(60, 38, 10), pl_max(-nx, 0.0f)), PLC_I(0, 30, 46), pl_max(nx, 0.0f));
                if (aX < mx) {
                    sum = pl_add_i(pl_add_i(mt, hue, mk), PLC_I(255, 178, 84), me);
                    left = ml;
                } else
                    for (i = 0; i < nl && left > 0.02f; i++) {       /* what is above hides what is below */
                        float f, z = lz[i], m, x1, z1;
                        pl_c k;
                        n = ln[i];
                        f = (float)n * (1.0f / 36.0f);
                        xx = X0 * z;
                        w = z - 20.0f;
                        x1 = xx * ca + w * sa;
                        z1 = w * ca - xx * sa;
                        q = cs_pill(x1, z1, n > 28 ? RD[n - 29] : 1.0f);
                        m = pl_cl(0.5f - q * 400.0f / z);
                        if (m <= 0.0f)
                            continue;
                        if (n < 36)
                            k = pl_add_i(pl_mul_i(hue, 0.40f + 0.30f * f), PLC_I(255, 178, 84), li * (0.10f + 0.55f * f * f * f));
                        else {
                            float sl = pl_abs(x1), in = pl_abs(z1) < 2.752f ? 1.0f : 0.0f;
                            k = pl_mul_i(PLC_I(150, 150, 176), (0.74f + 0.16f * pl_cl(-q * 2.0f)) * (0.62f + 0.2f * li));
                            k = pl_add_i(k, PLC_I(255, 190, 96), li * 0.75f * pl_e_i(sl * (1.0f / 0.36f)) * pl_e_i(pl_max(pl_abs(z1) - 2.752f, 0.0f) * (1.0f / 0.35f)));
                            k = pl_lerp_i(k, pl_lerp_i(PLC_I(6, 5, 10), PLC_I(255, 250, 228), li), pl_cl((0.17f - sl) * 280.0f / z + 0.5f) * in);
                        }
                        sum = pl_add_i(sum, k, m * left);
                        left *= 1.0f - m;
                    }
                c = pl_add_i(sum, c, left);
                ch |= left < 1.0f;
                if (sa > 0.03f) {                                    /* the twelve slots, where each line of sight meets the long side */
                    float s = (20.0f * sa - 1.0f) / (X0 * ca + sa), u = -((s - 20.0f) * ca - X0 * s * sa), h = 3.9f - s * (Y - 92.0f) * (1.0f / 400.0f) + sink;
                    if (pl_abs(u) < 3.7f && h > sink && h < 1.455f)
                        for (n = h > 0.76f ? 7 : 0; n < (h < 0.72f ? 7 : 12); n++) {      /* (only the row of slots it is near) */
                            static const int8_t U[12] = {-6, -4, -2, 0, 2, 4, 6, -5, -3, 1, 3, 5};
                            float v = n < 7 ? 0.42f : 1.06f, du = u - 0.5f * (float)U[n], d = du * du + (h - v) * (h - v);
                            if (d < 0.33f * 0.33f)
                                c = h < v ? pl_add_i(PLC_I(186, 188, 198), PLC_I(60, 30, 0), li) : PLC_I(74, 72, 86);
                            if (d < 0.265f * 0.265f)
                                c = slots >> n & 1u ? PLC_I(255, 206, 84) : h > v - 0.02f ? PLC_I(30, 20, 30) : PLC_I(48, 34, 42);
                        }
                }
            }
            if (glow) {                                              /* its light, standing up out of the sliver */
                float g = pl_e_i(pl_max(aX - A, 0.0f) * (1.0f / 9.0f)) * pl_cl((Y - (yt - 28.0f)) * (1.0f / 34.0f)) * li * 0.42f;
                if (g > 0.003f) {
                    c = pl_add_i(c, PLC_I(255, 196, 116), g);
                    ch = 1;
                }
            }
            if (ch)
                p[x] = cs_dot(c, x, j, 0.05f);
        }
    }
}
/* clouds of dust (dust): lumps that thin out dot by dot. n puffs in all, spread from a to b seconds; spots {x, y, drift x 100, size x 100}; front: only the ones in front of things */
CS_FN void cs_puffs(float t, float a, float b, float rate, const int16_t (*spot)[4], uint32_t spots, uint32_t seed, uint32_t front)
{
    int32_t n, q, i, j, all = (int32_t)((b - a) * rate);
    for (n = 0; n < all; n++) {
        uint32_t s = seed * 7919u + (uint32_t)n * 31u;
        float tb = a + (float)n / rate + cs_rnd(s) * 0.1f, life = 1.1f + 0.9f * cs_rnd(s + 1u), u = (t - tb) / life, e, cx, cy, R, z, thin;
        const int16_t *p = spot[cs_hash(s + 2u) % spots];
        if (u <= 0.0f || u >= 1.0f || (p[1] >= 175) != (front != 0u))
            continue;
        z = (float)p[3] * 0.01f;
        e = 1.0f - (1.0f - u) * (1.0f - u);
        cx = (float)p[0] + (cs_rnd(s + 3u) + cs_rnd(s + 4u) - 1.0f) * 8.0f + (float)p[2] * 0.01f * (8.0f + 16.0f * cs_rnd(s + 5u)) * e;
        cy = (float)p[1] - (3.0f + 13.0f * cs_rnd(s + 6u)) * e;
        R = z * (6.0f + 10.0f * cs_rnd(s + 7u)) * (0.45f + 0.75f * e);
        thin = 0.78f * pl_pow(1.0f - u, 1.1f);
        for (q = 0; q < 4; q++) {
            float g = cs_rnd(s + 8u + (uint32_t)q) * 6.28f, lx = cx + pl_c0s(g) * R * 0.75f, ly = cy + pl_s(g) * R * 0.38f, lr = R * (0.5f + 0.4f * cs_rnd(s + 12u + (uint32_t)q));
            for (j = cs_y0; j < cs_y0 + CS_SH; j++) {
                uint32_t *o = cs_line(j);
                float dy = (float)j - ly;
                if (!o || pl_abs(dy) > lr)
                    continue;
                for (i = cs_int(lx - lr) < 0 ? 0 : cs_int(lx - lr); i <= (int32_t)(lx + lr) && i < 240; i++) {
                    float dd = pl_sqrt_i(((float)i - lx) * ((float)i - lx) + dy * dy) / lr;
                    if (dd < 1.0f && ((float)pl_bay[j & 7][i & 7] + 0.5f) * (1.0f / 64.0f) < thin * (1.5f - dd * 0.8f))
                        o[i] = cs_to(pl_add_i(PLC_I(74, 64, 66), pl_lerp_i(PLC_I(92, 72, 48), PLC_I(48, 74, 88), pl_cl((float)(i - 40) * (1.0f / 160.0f))), pl_cl(0.5f - 0.5f * dy / lr)));
                }
            }
        }
    }
}

/* ---- close, beside the Key: 120 x 97 dots, doubled (side) ---- */
typedef struct { int16_t x0, top, kb; float li; int16_t feet[8][3]; uint32_t nf; int32_t cam; uint32_t strip; } cs_sd;     /* x0: where the Key starts (200: it is not in the picture); feet: x, half width, row, of everyone's shadow; strip: the line-up's long view, cam dots along */
CS_FN cs_sd cs_side_new(int32_t x0, float li)
{
    cs_sd s = {0};
    s.x0 = (int16_t)x0;
    s.top = 52;
    s.kb = 78;
    s.li = li;
    return s;
}
PL_SUM void cs_foot(cs_sd *s, int32_t x, int32_t w, int32_t y) { if (s->nf < 8u) { s->feet[s->nf][0] = (int16_t)x; s->feet[s->nf][1] = (int16_t)w; s->feet[s->nf++][2] = (int16_t)y; } }
CS_QK void cs_side_row(const cs_sd *s, int32_t y, pl_c *o)       /* one of its 97 rows */
{
    float Y = (float)y, k = pl_cl(Y / 70.0f);
    int32_t x, i, x0 = s->x0, KB = s->kb, ky = s->top;
    pl_c sky = pl_lerp(PLC(11, 15, 40), PLC(30, 42, 86), k);
    if (y > 96)
        y = 96;
    for (x = 0; x < 120; x++) {
        int32_t wx = x + s->cam;
        pl_c c = sky;
        if (y >= 70) {                                               /* grass, with its blades */
            float hue = cs_cloud((float)(wx % 240), Y);
            uint32_t h;
            c = pl_mul_i(pl_lerp_i(PLC_I(20, 44, 56), PLC_I(30, 66, 60), hue), 1.05f - 0.35f * (Y - 70.0f) * (1.0f / 27.0f));
            h = cs_hash((uint32_t)(wx * 3 + 5) * 131u + (uint32_t)(y / 2) * 7u);
            if (h % 23u == 0u && y > 70)
                c = (h >> 8) % 3u == 0u ? PLC_I(48, 96, 78) : (h >> 8) % 3u == 1u ? PLC_I(40, 84, 74) : PLC_I(70, 112, 96);
            if (s->strip && (y == 94 || y == 95) && (wx * 7 + y * 3) % 23 > 2)
                c = PLC_I(128, 140, 184);                            /* the chalk line */
        } else if (y >= 67)
            c = PLC_I(46, 58, 108);                                  /* the temple's bottom step */
        else if (s->strip) {
            int32_t p = (wx + 6 + 520) % 52;
            if (p <= 13)
                c = pl_mul_i(PLC_I(38, 50, 100), 1.0f - pl_abs((float)p - 6.5f) * (0.9f / 13.0f));
        } else if ((x >= 3 && x <= 15) || (x >= 104 && x <= 116))
            c = pl_mul_i(PLC_I(38, 50, 100), 1.0f - pl_abs((float)x - (x < 60 ? 9.0f : 110.0f)) * (0.9f / 12.0f));
        o[x] = c;
    }
    if (x0 < 120) {
        int32_t R = pl_min(8.0f, (float)(KB - ky) * 0.6f), wall = y >= ky && y <= KB, ly = y - ky - R;
        float v = pl_cl((float)(y - ky) / (float)(KB - ky)), g = s->li * (0.08f + 0.5f * pl_e(pl_max((float)(y - ky), 0.0f) * 0.2f)), up = pl_max((float)(ky - y), 0.0f) * 0.8f;
        pl_c face = pl_lerp(PLC(198, 190, 196), PLC(92, 86, 116), v), at = PLC(150, 160, 190), lip;
        face = pl_add((pl_c){face.r * at.r, face.g * at.g, face.b * at.b}, PLC(255, 178, 84), g);
        lip = pl_lerp(face, s->li > 0.0f ? PLC(255, 232, 190) : PLC(150, 160, 200), 0.45f);
        for (x = 0; x < 120; x++) {
            int32_t lx = x - x0 - R, in = wall && x >= x0 && !(lx < 0 && ly < 0 && lx * lx + ly * ly > R * R);
            if (in) {
                o[x] = face;
                if (KB - ky >= 16)
                    for (i = 0; i < 12; i++) {
                        float cx = (float)((x0 < -14 ? -14 : x0) + 18) + 13.0f * (i < 7 ? (float)i : (float)(i - 7 + (i > 8)) + 0.5f), cy = (float)(ky + (i < 7 ? 19 : 8)), d = ((float)x - cx) * ((float)x - cx) + (Y - cy) * (Y - cy);
                        if (d < 4.2f * 4.2f)
                            o[x] = PLC_I(40, 28, 38);
                        else if (d < 5.2f * 5.2f)
                            o[x] = lip;
                    }
                if (y < ky + 2)
                    o[x] = pl_lerp_i(PLC_I(6, 5, 10), PLC_I(255, 244, 206), s->li);
            } else {
                if (y > KB && y <= KB + 3 && x >= x0 + 1)
                    o[x] = pl_mul_i(o[x], 0.45f);
                if (s->li > 0.0f) {
                    float dx = pl_max((float)(x0 + R + 2 - x), 0.0f);
                    o[x] = pl_add_i(o[x], PLC_I(255, 186, 106), pl_e_i(pl_sqrt_i(dx * dx + up * up) * (1.0f / 13.0f)) * s->li * 0.55f);
                }
            }
        }
    }
    for (i = 0; i < (int32_t)s->nf; i++) {
        float dy = (Y - (float)s->feet[i][2]) * (1.0f / 2.6f), w;
        if (dy * dy >= 1.0f)
            continue;
        w = (float)s->feet[i][1] * pl_sqrt(1.0f - dy * dy);
        for (x = 0; x < 120; x++)
            if (pl_abs((float)(x - s->feet[i][0])) < w)
                o[x] = pl_mul_i(o[x], 0.42f);
    }
}
/* the close view on the screen: z times its dots, seen from (vx, vy) in the enlarged picture */
CS_QK void cs_side(const cs_sd *s, int32_t z, int32_t vx, int32_t vy, uint32_t flip)
{
    int32_t j, x, was = -1;
    uint32_t bay = 0;
    uint32_t *col = cs_w.col2;
    for (j = cs_y0; j < cs_y0 + CS_SH && j < cs_h; j++) {
        uint32_t *p = cs_px + (j - cs_y0) * 240;
        int32_t v = (j - cs_dy + vy) / z;
        if (j < cs_dy)
            continue;
        if (v != was) {
            cs_side_row(s, v, cs_row);
            for (x = 0; x < 120; x++)
                col[x] = cs_zapped(cs_dot(cs_row[x], x, v, 0.04f));
            was = v;
        }
        (void)bay;
        for (x = 0; x < 240; x++) {
            int32_t u = (x + vx) / z;
            p[x] = col[flip ? 119 - u : u];
        }
    }
}
PL_SUM int32_t cs_slot_x(int32_t x0) { return 2 * ((x0 < -14 ? -14 : x0) + 18); }                    /* the first slot's middle, on the screen */
#define CS_SLOT_Y 142

/* ---- the rooms of scene 3: stored pictures; cold: in the Silence's light, or (0..1) on the way there ---- */
CS_FN void cs_room_strip(uint32_t n, uint32_t cold, float whole, int32_t z, int32_t vx, int32_t vy)
{
    uint32_t col[16], i;
    int32_t j, x;
    cs_room(n);
    for (i = 0; i < 16u; i++) {
        pl_c c = cs_un(cs_rgb3(cs_room_px + 3u * i));
        if (cold) {                                                  /* a gray world, under the cold lamp (room) */
            float l = c.r * 0.3f + c.g * 0.59f + c.b * 0.11f;
            c = (pl_c){l * 0.13f + 0.008f, l * 0.18f + 0.016f, l * 0.37f + 0.055f};
        } else if (whole > 0.0f)
            c = pl_lerp(c, pl_mul(cs_lamp(c), 0.8f), whole);
        col[i] = cs_to(c);
    }
    for (j = cs_y0; j < cs_y0 + CS_SH && j < cs_h; j++) {
        uint32_t *p = cs_px + (j - cs_y0) * 240;
        const uint8_t *r = cs_room_px + 48 + clamp((j + vy) / z, 0, 96) * 60;
        for (x = 0; x < 240; x++) {
            int32_t u = clamp((x + vx) / z, 0, 119);
            p[x] = col[u & 1 ? r[u >> 1] & 15u : r[u >> 1] >> 4];
        }
    }
}
PL_SUM uint32_t cs_tone(uint32_t v, uint32_t cold, float whole)   /* a live detail of a room, in the same light */
{
    pl_c c = cs_un(v);
    float l = c.r * 0.3f + c.g * 0.59f + c.b * 0.11f;
    if (cold)
        return cs_to((pl_c){l * 0.13f + 0.008f, l * 0.18f + 0.016f, l * 0.37f + 0.055f});
    return cs_to(pl_lerp(c, pl_mul(cs_lamp(c), 0.8f), whole));
}

/* ---- Van's room (frame5.py bg): z times its size from (x0, y0), dimmed toward the evening; clean: a plain wall behind Diggie; how: 1 gray and a little brighter (the skip), 2 the Silence's light, or whole's share of gray; the room's colour rows are unrolled as they are needed */
static int32_t cs_van_y;
CS_FN void cs_van_line(int32_t y, uint32_t clean)                /* a row of the room as colour numbers; the floor runs on below */
{
    int32_t x = 0, i;
    y = y > 143 ? 143 : y;
    if (cs_van_y == y + (clean ? 1000 : 0))
        return;
    cs_van_y = y + (clean ? 1000 : 0);
    for (i = EO_ROOM_ROW[y]; i < EO_ROOM_ROW[y + 1]; i += 2) {
        int32_t n = cs_van_rle[i + 1];
        while (n-- && x < 240)
            cs_van_row[x++] = cs_van_rle[i];
    }
    if (clean)
        for (x = 30; x < 149; x++)
            cs_van_row[x] = y < 78 ? 253u : y == 78 ? 253u : y <= 80 ? 254u : 255u;
}
CS_FN uint32_t cs_van_colour(uint32_t v, float dim)
{
    static const uint8_t AT[2][2] = {{148, 50}, {100, 110}};
    static uint32_t plain[2], from;
    uint32_t c;
    if (v >= 253u) {
        if (from != (uint32_t)(uintptr_t)eo_res_base) {              /* the wall's and the floor's own colours, looked up once */
            uint32_t i;
            for (i = 0; i < 2u; i++) {
                cs_van_line(AT[i][1], 0);
                plain[i] = cs_565(EO_ROOM_PAL[cs_van_row[AT[i][0]]]);
            }
            cs_van_y = -1;
            from = (uint32_t)(uintptr_t)eo_res_base;
        }
        c = v == 253u ? plain[0] : v == 254u ? CSH(26, 20, 24) : plain[1];
    } else
        c = v ? cs_565(EO_ROOM_PAL[v]) : 0u;
    return cs_mix(c, CSH(38, 26, 52), dim);
}
CS_FN void cs_van_room(int32_t z, int32_t x0, int32_t y0, float dim, uint32_t clean, uint32_t cold, float gray)
{
    uint32_t col[19], i;
    int32_t j, x;
    for (i = 0; i < 19u; i++) {
        uint32_t c = cs_van_colour(i < 16u ? i : 237u + i, dim);
        if (cold)
            c = cs_tone(c, 1, 0.0f);
        else if (gray > 0.0f) {
            float l = cs_lum(cs_un(c));
            c = cs_tone(c, 0, gray);
            (void)l;
        }
        col[i] = c;
    }
    for (j = cs_y0; j < cs_y0 + CS_SH && j < cs_h; j++) {
        uint32_t *p = cs_px + (j - cs_y0) * 240;
        cs_van_line(y0 + j / z, clean);
        for (x = 0; x < 240; x++) {
            uint32_t v = cs_van_row[clamp(x0 + x / z, 0, 239)];
            p[x] = col[v < 16u ? v : v - 237u];
        }
    }
}

/* ---- the beach (silence.py, crab6.py): coloured before the Silence; after it gray, with the hole where the sun was ---- */
#define CS_HX 172
#define CS_HY 66
CS_FN void cs_beach(float t, uint32_t after, float eat, float vx, float vy, float z, uint32_t whole)      /* after: 0 a day like any other, 1 gray; eat: how much of the sun the hole has eaten (0 none); the view: the picture point at the screen's corner, and how much larger */
{
    int32_t j, x, f = (int32_t)(2.0f * pl_s(t * 1.1f));
    float w = t * 11.0f, iz = 1.0f / z, R = 38.0f * eat + (eat >= 1.0f ? 0.0f : -13.0f * (1.0f - eat));
    for (j = cs_y0; j < cs_y0 + CS_SH && j < cs_h; j++) {
        int32_t y = cs_int(vy + ((float)j + (z > 1.0f ? 0.5f : 0.0f)) * iz);
        uint32_t *p = cs_px + (j - cs_y0) * 240;
        y = y < 0 ? -1 - y : y > 193 ? 387 - y : y;
        for (x = 0; x < 240; x++) {
            int32_t X = cs_int(vx + ((float)x + (z > 1.0f ? 0.5f : 0.0f)) * iz), k;
            uint32_t c, sun = 0;
            X = X < 0 ? -1 - X : X > 239 ? 479 - X : X;
            c = y < 34 ? CSH(120, 190, 230) : y < 58 ? CSH(150, 205, 235) : y < 78 ? CSH(176, 218, 238) : CSH(40, 120, 170);
            if (y < 78 && (X - CS_HX) * (X - CS_HX) + (y - (CS_HY - 2)) * (y - (CS_HY - 2)) <= 17 * 17 + 8) {
                c = CSH(255, 225, 120);
                sun = 1;
            }
            if (y >= 78 && y < 108)
                for (k = 0; k < 3; k++) {                            /* the waves' lit lines */
                    static const int16_t V[3][4] = {{83, 0, 100, 12}, {91, 10, 50, 10}, {99, 4, 80, 14}};
                    if (y >= V[k][0] && y <= V[k][0] + 1) {
                        int32_t q = (X - V[k][1] + (int32_t)(w * (float)V[k][2] * 0.01f) + 2400) % 24;
                        if (q <= V[k][3])
                            c = k == 1 ? CSH(90, 160, 200) : CSH(120, 190, 220);
                    }
                }
            if (y >= 106)
                c = y <= 111 + f ? CSH(240, 240, 230) : CSH(214, 190, 140);
            if (y > 111 + f) {
                static const uint8_t P[7][2] = {{20, 186}, {74, 178}, {150, 152}, {206, 170}, {228, 142}, {122, 186}, {186, 188}};
                for (k = 0; k < 7; k++)
                    if (X >= P[k][0] && X <= P[k][0] + 3 && y >= P[k][1] && y <= P[k][1] + 1)
                        c = CSH(180, 155, 110);
            }
            if (after) {
                pl_c o = cs_un(c);
                float l = pl_cl((cs_lum(o) - 0.502f) * 1.15f + 0.463f);
                c = sun && eat < 1.0f ? CSH(206, 214, 236) : cs_to((pl_c){l * 0.13f + 0.008f, l * 0.18f + 0.016f, l * 0.37f + 0.055f});
                if (whole)
                    c = cs_to((pl_c){l, l, l});
                if (eat > 0.0f && !whole) {                          /* the hole: the picture is missing in blocks of four */
                    int32_t bx = X / 4, by = y / 4;
                    float h = cs_h997(bx, by), dx = (float)(bx * 4 + 2 - CS_HX) * (1.0f / 1.15f), dy = (float)(by * 4 + 2 - CS_HY);
                    if (pl_sqrt_i(dx * dx + dy * dy) + h * 13.0f + 1.5f * pl_s_i(t * 1.3f + h * 6.3f) < R) {
                        float v = cs_dust(X, y, cs_i);
                        uint32_t g = (uint32_t)(26.0f + 150.0f * v * pl_sqrt_i(v));
                        c = cs_gry(g > 255u ? 255u : g);
                    }
                }
            }
            p[x] = c;
        }
    }
}
/* static rising over everything (static in board.py) */
CS_FN void cs_static(float s)
{
    int32_t j, x;
    uint32_t a = (uint32_t)((1.0f - s * 0.55f) * 256.0f);
    for (j = cs_y0; j < cs_y0 + CS_SH && j < cs_h; j++)
        for (x = 0; x < 240; x++) {
            uint32_t *p = &cs_px[(j - cs_y0) * 240 + x], g = (uint32_t)(cs_dust(x, j, cs_i) * 230.0f * s), c = cs_mix_i(0, *p, a), r = (c >> 16) + g, gg = (c >> 8 & 255u) + g, b = (c & 255u) + g;
            *p = (r > 255u ? 255u : r) << 16 | (gg > 255u ? 255u : gg) << 8 | (b > 255u ? 255u : b);
        }
}
/* the whole strip toward the Silence's light (whole in night5.py) */
CS_FN void cs_gray(float k)
{
    int32_t i;
    uint32_t was = ~0u, now = 0;
    for (i = 0; i < 240 * CS_SH; i++) {
        if (cs_px[i] != was) {                                       /* (most dots are the colour of the one before) */
            pl_c c = cs_un(was = cs_px[i]);
            now = cs_to(pl_lerp(c, pl_mul(cs_lamp(c), 0.8f), k));
        }
        cs_px[i] = now;
    }
}

/* ---- rain (scene5_v8.py): the far drops behind everyone, the near ones in front, never over the words ---- */
static float cs_still;                                            /* from this second on it hangs in the air (0: it falls) */
CS_FN void cs_rain(uint32_t near, int32_t off, float cam, float zk)     /* off: how far down the camera has gone; cam: how far along; zk: the flash on it */
{
    uint32_t n = near ? 24u : 72u, i, c = cs_mix(CSH(150, 176, 236), CSH(255, 214, 248), zk), a = (uint32_t)((near ? 104.0f : 74.0f) * (1.0f + 0.5f * zk)) + 1u;
    int32_t l = near ? 22 : 9, w = near ? 2 : 1, j, k;
    float T = cs_still > 0.0f && cs_T > cs_still ? cs_still : cs_T, slide = cam * (near ? 2.4f : 1.6f);
    for (i = 0; i < n; i++) {
        uint32_t s = i * 5u + (near ? 700u : 0u);
        float y = cs_rnd(s) * 460.0f + (near ? 470.0f + 90.0f * cs_rnd(s + 1u) : 300.0f + 60.0f * cs_rnd(s + 1u)) * T - (float)off, x;
        y -= fm_floorf(y * (1.0f / 460.0f)) * 460.0f;
        y -= 30.0f;
        if (y >= (float)(cs_y0 + CS_SH) || y + (float)l < (float)cs_y0)
            continue;
        x = (float)(cs_hash(s + 2u) % 150u * 2u) - y * 0.16f - slide;
        x -= fm_floorf(x * (1.0f / 264.0f)) * 264.0f;
        x -= 12.0f;
        for (j = 0; j <= l; j++) {
            int32_t yy = (int32_t)y + j;
            uint32_t *p = cs_line(yy);
            if (p && yy < 194)
                for (k = 0; k < w; k++) {
                    int32_t xx = cs_int(x - 0.16f * (float)j) + k;
                    if ((uint32_t)xx < 240u)
                        p[xx] = cs_mix_i(p[xx], c, a);
                }
        }
    }
}
CS_FN void cs_splash(int32_t y0, int32_t y1, uint32_t n, int32_t z)      /* little crowns where it lands on the grass */
{
    uint32_t i, s = (cs_i / 2u) * 977u;
    for (i = 0; i < n; i++) {
        int32_t x = (2 + (int32_t)(cs_hash(s + 2u * i) % 234u)) / z * z, y = (y0 + (int32_t)(cs_hash(s + 2u * i + 1u) % (uint32_t)(y1 - y0))) / z * z;
        cs_rect(x - z, y - z, x - 1, y - 1, CSH(120, 150, 206), 256);
        cs_rect(x + z, y - z, x + 2 * z - 1, y - 1, CSH(120, 150, 206), 256);
        cs_rect(x, y, x + z - 1, y + z - 1, CSH(120, 150, 206), 256);
    }
}
CS_FN void cs_wet(const cs_sp *s)                                /* and on whoever stands in it */
{
    uint32_t i;
    const uint8_t *b = cs_bbox(s);
    int32_t w = s->kind == CS_COAT ? 48 : b[2] - b[0], x0 = s->kind == CS_COAT ? 0 : b[0];
    for (i = 0; i < 4u; i++) {
        int32_t c = x0 + 3 + (int32_t)(cs_hash((cs_i / 2u) * 991u + i) % (uint32_t)(w - 6)), y, x;
        for (y = 0; y < 64 && cs_src(s, c, y) == CS_CLEAR; y++)
            ;
        if (y == 64)
            continue;
        x = s->x + (s->flip ? 95 - c : c) * s->z;
        y = s->y + y * s->z;
        cs_rect(x - 2, y - 4, x - 1, y - 3, CSH(190, 208, 250), 256);
        cs_rect(x + 2, y - 4, x + 3, y - 3, CSH(190, 208, 250), 256);
        cs_rect(x, y - 2, x + 1, y - 1, CSH(190, 208, 250), 256);
    }
}
/* a stage light from above: a pale cone with a hard edge, and the pool it makes (spot in scene6_v8.py) */
CS_FN void cs_spot(float x0, float x1, float w, float yb, float k, float h, float top)
{
    int32_t j, x;
    for (j = cs_y0; j < cs_y0 + CS_SH && j < cs_h; j++) {
        uint32_t *p = cs_px + (j - cs_y0) * 240;
        float y = (float)j, u = pl_cl(y / yb), c = x0 + (x1 - x0) * u, hw = top + (w - top) * u, dy = (y - yb) / h;
        for (x = 0; x < 240; x++) {
            float g = y <= yb && pl_abs((float)x - c) < hw ? (0.16f + 0.10f * u) * k : 0.0f, q = ((float)x - x1) / w;
            if (q * q + dy * dy < 1.0f)
                g = pl_max(g, 0.34f * k);
            if (g > 0.0f) {
                pl_c o = cs_un(p[x]);
                p[x] = cs_to((pl_c){o.r + (1.0f - o.r * 0.4f) * g, o.g + (0.941f - o.g * 0.4f) * g, o.b + (0.784f - o.b * 0.4f) * g});
            }
        }
    }
}
CS_FN void cs_coin_at(float x, float y, float r, float turn, float glow)      /* Van's medallion; turn 0: face on */
{
    float c = fm_cosf(turn), w = pl_max(0.12f, pl_abs(c)), rx = pl_max(1.0f, (float)(int32_t)(r * w));
    int32_t i, j, n = (int32_t)(r * 1.6f), hh = n * 40 / 52, ww = (int32_t)((float)n * w);
    if (glow > 0.0f)
        cs_glow(x, y, r * 2.4f, glow, CSH(255, 190, 84));
    cs_oval(x, y, rx, r, CSH(255, 238, 160), 256);
    cs_oval(x, y, rx - 1.0f, r - 1.0f, c > 0.0f ? CSH(242, 192, 72) : CSH(206, 150, 48), 256);
    if (c > 0.0f && w > 0.35f && r > 5.0f)
        for (j = 0; j < hh; j++)
            for (i = 0; i < ww; i++) {
                uint32_t v = cs_coin[(j * 15 / hh) * 20 + i * 20 / ww];
                if (v)
                    cs_rect((int32_t)x - ww / 2 + i, (int32_t)y - hh / 2 + 1 + j, (int32_t)x - ww / 2 + i, (int32_t)y - hh / 2 + 1 + j, v == 2u ? CSH(110, 64, 12) : CSH(168, 108, 30), 256);
            }
}
PL_SUM float cs_spark(float f)                                    /* how bright a flash is, f seconds after it strikes: a stab, a flicker, a slow fade */
{
    return f < 0.0f ? 0.0f : f < 0.07f ? 1.0f : f < 0.14f ? 0.25f : f < 0.22f ? 0.9f : pl_max(0.0f, 0.6f * pl_e((f - 0.22f) * 4.5f) - 0.02f);
}
PL_ONCE void cs_path(float x0, float y0, float x1, float y1, int32_t n, float jit, uint32_t seed, int16_t (*o)[2])
{
    int32_t q;
    for (q = 0; q <= n; q++) {
        float u = (float)q / (float)n;
        o[q][0] = (int16_t)((int32_t)(x0 + (x1 - x0) * u + (q && q < n ? (cs_rnd(seed + (uint32_t)q) * 2.0f - 1.0f) * jit : 0.0f)) / 2 * 2);
        o[q][1] = (int16_t)((int32_t)(y0 + (y1 - y0) * u) / 2 * 2);
    }
}
/* lightning that is wrong: the bolt is black, a crack in the sky, and the light comes off its edges in magenta (bolt). step 0: the sky's flash; 1: the bolt */
CS_FN void cs_bolt(float f, float x0, float y0, float x1, float y1, uint32_t seed, uint32_t step)
{
    float k = cs_spark(f), fa = 1.0f - pl_ease((f - 0.3f) / 0.3f);
    int16_t m[10][2], a[2][7][2];
    int32_t q, e, i;
    if (f < 0.0f || f > 1.6f)
        return;
    if (!step) {
        uint32_t s = (uint32_t)(k * 0.62f * 256.0f);
        for (i = 0; i < 240 * CS_SH; i++) {
            uint32_t c = cs_px[i];
            cs_px[i] = cs_on == 7u ? (cs_mix_i(c, 0xFF0000u, s) & 0xFF0000u) | (cs_mix_i(c, 0xFF00u, s * 96u >> 8) & 0xFF00u) | (cs_mix_i(c, 0xFFu, s * 214u >> 8) & 0xFFu) : cs_mix_i(c, CSH(255, 164, 235), s);      /* (scene 7: what is bright stays bright) */
        }
        cs_glow(x0, y0, 40.0f, k * 0.35f, CSH(255, 70, 200));
        return;
    }
    if (f >= 0.6f)
        return;
    seed = seed * 131u + (f > 0.1f ? 17u : 0u);
    cs_path(x0, y0, x1, y1, 9, 13.0f, seed, m);
    cs_path((float)m[3][0], (float)m[3][1], (float)m[3][0] - 38.0f, (float)m[3][1] + 34.0f, 4, 6.0f, seed + 20u, a[0]);
    cs_path((float)m[5][0], (float)m[5][1], (float)m[5][0] + 34.0f, (float)m[5][1] + 30.0f, 4, 6.0f, seed + 30u, a[1]);
    for (e = 0; e < 7; e++) {                                        /* its glow, wide to narrow, then pink, near white, and black in the middle */
        static const uint8_t W[7] = {26, 20, 14, 10, 6, 3, 0}, A[7] = {28, 40, 56, 76, 230, 245, 255};
        uint32_t c = e < 5 ? CSH(255, 58, 196) : e == 5 ? CSH(255, 206, 244) : CSH(4, 0, 10), al = (uint32_t)((float)(A[e] + 1) * fa);
        for (q = 0; q < 9; q++)
            cs_seg(m[q][0], m[q][1], m[q + 1][0], m[q + 1][1], 6 + W[e], c, al);
        for (q = 0; q < 4; q++)
            for (i = 0; i < 2; i++)
                cs_seg(a[i][q][0], a[i][q][1], a[i][q + 1][0], a[i][q + 1][1], 2 + W[e], c, al);
    }
}

/* ---- the big lettering ---- */
/* a gold line lit by the prologue's lighthouse light: the beam, centred at x, passes once (beacon in scene4_v11.py). cy: the letters' middle; n: which of the two kept halos */
CS_FN void cs_beacon(const char *s, float k, float x, int32_t cy, uint32_t n, uint32_t pale)
{
    const uint8_t *f = cs_face(3);
    int32_t tx = 120 - cs_cw(f, s) / 16, ty = cy - 8, i, j, x8 = 0;
    uint8_t (*h)[60] = cs_l.halo[n];
    if (k <= 0.0f)
        return;
    if (cs_l.of[n] != s) {                                           /* the letters' light, once: near them and far from them, by 4 x 4 dots */
        float (*a)[60] = cs_w.ha, *b = cs_w.hb;
        static const float SG[2] = {0.75f, 2.25f}, G[2] = {0.85f, 1.5f};
        uint32_t p, q, w;
        const char *c;
        cs_l.of[n] = s;
        for (p = 0; p < 2u; p++) {
            float g[7], sum = 0.0f;
            int32_t xx = 0, u, v;
            for (j = 0; j < 22; j++)
                for (i = 0; i < 60; i++)
                    a[j][i] = 0.0f;
            for (c = s; *c; c++) {
                const uint8_t *l = cs_glyph(f, *c), *d = f + 578u + (l[4] | (uint32_t)l[5] << 8);
                w = l[2];
                for (q = 0; q < l[3] * w; q++) {
                    uint32_t e = q & 1u ? d[q >> 1] & 15u : d[q >> 1] >> 4;
                    u = tx + (xx >> 3) + (l[1] & 15) - 8 + (int32_t)(q % w);
                    v = ty + (l[1] >> 4) + (int32_t)(q / w) - (cy - 44);
                    if ((uint32_t)u < 240u && (uint32_t)v < 88u)
                        a[v / 4][u / 4] += (float)e * (1.0f / 240.0f);
                }
                xx += l[0];
            }
            for (i = 0; i < 7; i++) {
                g[i] = fm_expf(-0.5f * (float)(i * i) / (SG[p] * SG[p]));
                sum += i ? 2.0f * g[i] : g[i];
            }
            for (j = 0; j < 22; j++) {
                for (i = 0; i < 60; i++)
                    for (b[i] = 0.0f, u = -6; u <= 6; u++)
                        b[i] += (uint32_t)(i + u) < 60u ? a[j][i + u] * g[u < 0 ? -u : u] / sum : 0.0f;
                for (i = 0; i < 60; i++)
                    a[j][i] = b[i];
            }
            for (i = 0; i < 60; i++)
                for (j = 0; j < 22; j++) {
                    float t = 0.0f;
                    for (u = -6; u <= 6; u++)
                        t += (uint32_t)(j + u) < 22u ? a[j + u][i] * g[u < 0 ? -u : u] / sum : 0.0f;
                    t = t * G[p] * 200.0f + (p ? (float)h[j][i] : 0.0f);
                    h[j][i] = (uint8_t)(t > 255.0f ? 255.0f : t);
                }
        }
    }
    for (j = cs_y0; j < cs_y0 + CS_SH; j++) {
        uint32_t *p = cs_px + (j - cs_y0) * 240;
        float v = (float)(j - (cy - 44)) * 0.25f - 0.5f;
        int32_t b = (int32_t)v;
        if (v <= 0.0f || b >= 21)
            continue;
        v -= (float)b;
        for (i = 2; i < 238; i++) {
            float u = (float)i * 0.25f - 0.5f, g, d;
            int32_t a = (int32_t)u;
            u -= (float)a;
            g = pl_mix(pl_mix(h[b][a], h[b][a + 1], u), pl_mix(h[b + 1][a], h[b + 1][a + 1], u), v) * (1.0f / 200.0f);
            if (g < 0.01f)
                continue;
            d = ((float)i - x - (float)(j - cy + 5) * 0.25f) * (1.0f / 27.0f);
            g *= (0.05f + 1.15f * pl_e_i(d * d)) * k;
            {
                pl_c o = cs_un(p[i]);
                p[i] = cs_dot((pl_c){o.r + g * (1.0f - 0.6f * o.r), o.g + 0.769f * g * (1.0f - 0.6f * o.g), o.b + 0.431f * g * (1.0f - 0.6f * o.b)}, i, j, 0.04f);
            }
        }
    }
    for (; *s; s++) {                                                /* the letters: gold (or the prologue's white), near white where the light is */
        float d;
        i = tx + (x8 >> 3);
        d = ((float)i + 5.0f - x) * (1.0f / 27.0f);
        cs_letter(f, *s, i, ty, cs_mix(pale ? CSH(206, 198, 188) : CSH(250, 196, 80), CSH(255, 253, 240), 1.05f * pl_e(d * d)), (uint32_t)(k * 256.0f));
        x8 += cs_glyph(f, *s)[0];
    }
}
CS_FN void cs_stamp(const felucca_font_t *f, const char *s, int32_t x, int32_t y, uint32_t c)      /* lettering with a black edge (f 0: the big face) */
{
    const uint8_t *g = cs_face(3);
    int32_t a, b, n;
    for (n = 0; n < 9; n++) {
        static const int8_t D[9][2] = {{-2, -2}, {0, -2}, {2, -2}, {-2, 0}, {2, 0}, {-2, 2}, {0, 2}, {2, 2}, {0, 0}};
        uint32_t col = n < 8 ? 0u : c;
        a = x + D[n][0];
        b = y + D[n][1];
        if (f)
            cs_text(f, s, a, b, col, 256);
        else {
            const char *q;
            int32_t x8 = 0;
            for (q = s; *q; q++) {
                cs_letter(g, *q, a + (x8 >> 3), b, col, 256);
                x8 += cs_glyph(g, *q)[0];
            }
        }
    }
}
/* his ransom note (ransom in react8.py): each word knocked up or down, popping in out of order; ^words^ big and yellow */
CS_FN uint32_t cs_word(const char **s, uint32_t *big, char *w)   /* the next word; 1 plain, 2 big, 0 no more */
{
    uint32_t n = 0, r;
    while (**s == ' ')
        ++*s;
    if (**s == '^') {
        *big = 1;
        ++*s;
    }
    r = 1u + *big;
    while (**s && **s != ' ') {
        if (**s == '^')
            *big = 0;
        else if (n < 22u)
            w[n++] = **s;
        ++*s;
    }
    w[n] = 0;
    return n ? r : 0u;
}
CS_FN void cs_ransom(const char *s, float t)
{
    uint32_t big = 0, r, n = 0, st = 1, k = 0, shown = (uint32_t)(t / 0.07f) + 1u, lines = 1, ln, pass;
    int32_t x = 0, lw[6] = {0}, y, l;
    const char *q;
    char w[24];
    for (q = s; (r = cs_word(&q, &big, w)) != 0u; n++) {
        l = (r == 2u ? text_w(&FONT_L, w) : cs_cw(cs_face(3), w) / 8) + 7;
        if (x && x + l > 228) {
            lw[lines - 1u] = x;
            lines++;
            x = 0;
        }
        x += l;
    }
    lw[lines - 1u] = x;
    while (n > 1u && (st == 1u || n % st == 0u))                     /* a step that visits every word once, out of order */
        st = st == 1u ? 7u : st + 2u;
    for (pass = 0; pass < 1u; pass++) {
        big = 0;
        x = 0;
        ln = 0;
        y = 232 - 34 * (int32_t)(lines - 1u);
        for (q = s; (r = cs_word(&q, &big, w)) != 0u; k++) {
            uint32_t h = (k + 1u) * 2654435761u;
            l = (r == 2u ? text_w(&FONT_L, w) : cs_cw(cs_face(3), w) / 8) + 7;
            if (x && x + l > 228) {
                ln++;
                x = 0;
                y += 34;
            }
            if ((k * st + 3u) % n < shown)
                cs_stamp(r == 2u ? &FONT_L : 0, w, (240 - lw[ln] + 7) / 2 + x + (int32_t)((h >> 21) % 5u) - 2, y + (int32_t)((h >> 13) % 11u) - 8 - (r == 2u ? 26 : 13), r == 2u ? CSH(255, 210, 80) : CSH(255, 255, 255));
            x += l;
        }
    }
}
/* his smash zoom (smash): his face going red, speed lines, the screen shaking */
CS_FN void cs_smash(float t, const char *s, float k0)
{
    uint32_t now = (uint32_t)((t + k0) * 1000.0f), i;
    float h = 0.62f * pl_min(1.0f, t * 2.0f);
    int32_t sx = (int32_t)(now * 37u % 9u) - 4, sy = (int32_t)(now * 53u % 7u) - 3, zin = t < 0.12f ? (int32_t)((0.12f - t) * 1000.0f) / 6 : 0, cut = -1, m = 0;
    char a[42], *b = 0;
    cs_sp r = cs_new(CS_CAST, 3u * 2u + 1u);
    cs_fill(CSH((uint32_t)(60.0f + 85.0f * h), 10, 12));
    for (i = 0; i < 12u; i++) {
        int32_t x = (int32_t)((i * 97u + now / 3u) % 240u);
        cs_rect(x, 0, x + 1, 239, CSH(110, 20, 20), 256);
    }
    r.z = 3;
    r.x = (int16_t)(-42 + sx - zin * 3);
    r.y = (int16_t)(30 + sy - zin);
    r.fx = CSX_RED;
    r.k = h;
    cs_draw(&r);
    for (; *s; s++)
        if (*s != '^' && m < 41)
            a[m++] = *s;
    a[m] = 0;
    if (text_w(&FONT_L, a) > 232) {
        for (i = 0; a[i]; i++)
            if (a[i] == ' ' && (cut < 0 || pl_abs((float)((int32_t)i * 2 - m)) < pl_abs((float)(cut * 2 - m))))
                cut = (int32_t)i;
        if (cut > 0) {
            a[cut] = 0;
            b = a + cut + 1;
            cs_stamp(&FONT_L, b, (240 - text_w(&FONT_L, b)) / 2 + sx, 204 + sy, CSH(255, 230, 90));
        }
    }
    m = text_w(&FONT_L, a);
    cs_track = m > 232 ? 1 + (m > 248) : 0;                                              /* a hair less between the letters of the longest */
    if (cs_track)
        m -= cs_track * (int32_t)eo_strlen(a);
    cs_stamp(&FONT_L, a, (240 - m) / 2 + sx, (b ? 170 : 204) + sy, CSH(255, 230, 90));
    cs_track = 0;
}
