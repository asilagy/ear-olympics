/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 asilagy */
/* The prologue's soundtrack (eo_prologue.h), played live: the film's own notes (EO_PL_NOTES, from score.py and mix.py) and, by
 * formula, what goes on between them. Everything is made at half the output rate, 32 samples at a time, dry in the middle, with a hall
 * whose two sides differ. The film's clock is this count of samples: the picture asks it where the story is. */
#pragma once

#define PL_SR 22050.0f
#define PL_B 32                          /* samples a block: 1.45 ms */
#define PL_NVOICE 26
#define PL_INC(hz) ((uint32_t)((hz) * 194783.6f))       /* a pitch as a step of the 32-bit phase */

#define pl_wt PL_LENT(int16_t, [PLT_N][257], PL_AT_WT)          /* the waves, one turn of each (8192 is 1) */
_Static_assert(PL_AT_END <= EO_TX_CAP, "the games' words' buffer holds what the prologue borrows (gen_text.py ROOM)");
typedef struct { float t0, len, g, e, hz; uint32_t p[2], inst; } pl_voice;
static pl_voice pl_vo[PL_NVOICE] PLAT_POOL;
typedef struct { uint32_t p[3], inc[3]; float a[3], d[3], n, w; } pl_hit;      /* something struck: three tones that die away, and a click */
static pl_hit pl_hits[8] PLAT_POOL;
static float pl_mx[PL_B] PLAT_POOL, pl_sd[PL_B] PLAT_POOL, pl_ns[PL_B] PLAT_POOL, pl_tmp[PL_B] PLAT_POOL, pl_o[2][PL_B + 1] PLAT_POOL;
static struct { float t, l, k; uint8_t moon; } pl_wh[48] PLAT_POOL;             /* the sun's and the moon's passes */
static uint32_t pl_nwh;
static float pl_wind;                    /* when they run together (in s) */
static volatile uint32_t pl_n, pl_run;   /* blocks played; 1: playing, 2: held */
static uint32_t pl_at, pl_half, pl_ev, pl_rnd, pl_hi, pl_dlp[6];
static uint32_t pl_tp[5], pl_cp[12], pl_vp[3], pl_kp[2], pl_wp, pl_talk[5][2];
static float pl_f[24], pl_lg, pl_hz, pl_dlz[6], pl_kd[2], pl_kq[2], pl_tk[5][4];
static const uint16_t PL_DL[6] = {905, 1513, 1599, 1775, 1851, 1977};
#define PL_HALL 1.6f                     /* how loud the hall is (set against the film's own) */
static float pl_hallk = PL_HALL;          /* (and in a cutscene, less when its echo is cut) */
#define PL_LINE(j) ((j) < 3u ? eo_rv[j] : eo_rv2[(j) - 3u])
_Static_assert(RV_N >= 1977u, "the hall's lines fit the two reverbs' memory");

PL_SUM float pl_time(void) { return (float)pl_n * ((float)PL_B / PL_SR); }     /* seconds into the film */

/* ---- leaves ---- */
static PLAT_RAM_CODE __attribute__((noinline)) uint32_t pl_osc(float *o, const int16_t *w, uint32_t p, uint32_t inc, float e, float de)
{
    uint32_t i;
    e *= 1.0f / 8192.0f / 4096.0f;
    de *= 1.0f / 8192.0f / 4096.0f;
    for (i = 0; i < PL_B; i++) {
        const int16_t *q = w + (p >> 24);
        o[i] += (float)(q[0] * 4096 + (q[1] - q[0]) * (int32_t)(p >> 12 & 0xFFFu)) * e;
        e += de;
        p += inc;
    }
    return p;
}
#define PL_OSC PLAT_FAR(pl_osc)          /* (it runs from RAM) */
PL_ONCE void pl_wave(uint32_t t, const float *a, uint32_t n)           /* a wave from its partials' strengths; the odd phases keep it from peaking */
{
    uint32_t i, h;
    for (i = 0; i < 257u; i++) {
        float v = 0.0f;
        for (h = 1; h <= n; h++)
            v += a[h - 1u] * pl_sn[(i * h + (t == PLT_FLU || t == PLT_CHO || t == PLT_SIN ? 0u : h * h * 37u)) & 255u];
        pl_wt[t][i] = (int16_t)(v * 8192.0f);
    }
}
PL_SUM float pl_interp(const float (*k)[2], uint32_t n, float x)      /* a line through points */
{
    uint32_t i;
    if (x <= k[0][0])
        return k[0][1];
    for (i = 1; i < n; i++)
        if (x < k[i][0])
            return pl_mix(k[i - 1u][1], k[i][1], (x - k[i - 1u][0]) / (k[i][0] - k[i - 1u][0]));
    return k[n - 1u][1];
}
PL_ONCE void pl_mixin(const float *o, float dry, float wet)
{
    uint32_t i;
    for (i = 0; i < PL_B; i++) {
        pl_mx[i] += o[i] * dry;
        pl_sd[i] += o[i] * wet;
    }
}
PL_ONCE void pl_clr(void) { uint32_t i; for (i = 0; i < PL_B; i++) pl_tmp[i] = 0.0f; }
/* noise between two pitches: st holds the filters (3 numbers) */
PL_ONCE void pl_band(float *st, float lo, float hi, float g0, float g1)
{
    float a = 1.0f - fm_expf(-6.2831853f * hi / PL_SR), b = 1.0f - fm_expf(-6.2831853f * lo / PL_SR), dg = (g1 - g0) * (1.0f / (float)PL_B);
    uint32_t i;
    for (i = 0; i < PL_B; i++) {
        st[0] += (pl_ns[i] - st[0]) * a;
        st[1] += (st[0] - st[1]) * a;
        st[2] += (st[1] - st[2]) * b;
        pl_tmp[i] += (st[1] - st[2]) * g0;
        g0 += dg;
    }
}
PL_ONCE void pl_strike(float f0, float f1, float f2, float dec, float g, float noise)
{
    pl_hit *h = &pl_hits[pl_hi++ & 7u];
    float f[3];
    uint32_t i;
    f[0] = f0;
    f[1] = f1;
    f[2] = f2;
    for (i = 0; i < 3u; i++) {
        h->p[i] = 0;
        h->inc[i] = PL_INC(f[i]);
        h->a[i] = f[i] > 0.0f ? g / (1.0f + 0.6f * (float)i) : 0.0f;
        h->d[i] = fm_expf(-dec * (1.0f + 0.4f * (float)i) * (float)PL_B / PL_SR);
    }
    h->n = noise * g;
    h->w = fm_expf(-220.0f * (float)PL_B / PL_SR);
}
PL_SUM uint32_t pl_beat(float t, float from, float to, float step)    /* does a beat of this step fall in this block? */
{
    float a = (t - from) / step, b = a + (float)PL_B / PL_SR / step;
    return t >= from - 0.002f && t < to && fm_floorf(b) > fm_floorf(a);
}

/* ---- getting ready ---- */
PL_ONCE void pl_sound_tables(void)
{
    static const float FL[3] = {1, 0.2f, 0.06f}, CH[4] = {1, 0.7f, 0.45f, 0.12f}, ONE[1] = {1}, F0[5] = {108, 216, 432, 562, 864};
    float a[8], s, day = 0.25f, k = 1.0f, was, t0;
    uint32_t i, h, b;
    pl_wave(PLT_SIN, ONE, 1);
    pl_wave(PLT_FLU, FL, 3);
    pl_wave(PLT_CHO, CH, 4);
    for (h = 1; h <= 8u; h++)
        a[h - 1u] = pl_pow((float)h, -1.7f);
    pl_wave(PLT_STR, a, 8);
    for (h = 1; h <= 6u; h++)
        a[h - 1u] = h == 1u ? 0.0f : pl_pow((float)h, -1.2f);
    pl_wave(PLT_HARP, a, 6);
    for (h = 1; h <= 8u; h++)
        a[h - 1u] = 1.0f / (float)h;
    pl_wave(PLT_SAW, a, 8);
    for (i = 0; i < 5u; i++)
        for (b = 0; b < 2u; b++) {
            for (h = 1; h <= 7u; h++) {
                float q = (float)h * F0[i] / 2600.0f;
                a[h - 1u] = fm_expf(-q * q) * pl_pow(b ? 1.1f : 0.55f, (float)(h - 1u)) * pl_pow((float)h, -1.15f);
            }
            pl_wave(PLT_C0 + 2u * i + b, a, 7);
        }
    /* when the sun, then the moon, then the sun passes overhead, each quicker than the last */
    pl_nwh = 0;
    t0 = -0.5f;
    was = -0.5f;
    for (s = 0.0f; s < PL_STOP && pl_nwh < 48u; s += 0.01f) {
        day = pl_days(s) * 2.0f;
        if (day >= k + 0.5f) {
            float l = s - was;
            if (l < 0.16f)
                break;
            t0 = pl_max(0.3f, l);
            pl_wh[pl_nwh].t = pl_max(0.0f, (was + s) * 0.5f - t0 * 0.5f);
            pl_wh[pl_nwh].l = t0;
            pl_wh[pl_nwh].k = l < 1.0f ? pl_mix(0.030f, 0.042f, (l - 0.16f) / 0.84f) : pl_mix(0.042f, 0.036f, pl_cl((l - 1.0f) / 3.0f));
            pl_wh[pl_nwh++].moon = (uint8_t)(~(uint32_t)k & 1u);
            was = s;
            k += 1.0f;
        }
    }
    pl_wind = was;
}
PL_ONCE void pl_sound_at(float t)                                     /* silence, and the score from this second on */
{
    uint32_t i, j;
    for (i = 0; i < PL_NVOICE; i++)
        pl_vo[i].t0 = -1.0f;
    for (i = 0; i < 8u; i++)
        for (j = 0; j < 3u; j++)
            pl_hits[i].a[j] = pl_hits[i].n = 0.0f;
    for (j = 0; j < 6u; j++) {
        for (i = 0; i < RV_N; i++)
            PL_LINE(j)[i] = 0.0f;
        pl_dlp[j] = 0;
        pl_dlz[j] = 0.0f;
    }
    for (i = 0; i < 24u; i++)
        pl_f[i] = 0.0f;
    pl_kd[0] = pl_kd[1] = 0.0f;
    pl_o[0][PL_B] = pl_o[1][PL_B] = 0.0f;
    pl_rnd = 0x9E3779B9u;
    pl_lg = 1.0f;
    pl_hz = 0.0f;
    pl_at = PL_B;
    pl_half = 0;
    pl_n = (uint32_t)(t * PL_SR / (float)PL_B);
    for (pl_ev = 0; pl_ev < EO_PL_NOTES_BYTES / 8u && (float)(EO_PL_NOTES[8u * pl_ev] | (uint32_t)EO_PL_NOTES[8u * pl_ev + 1u] << 8) * 0.01f < t; pl_ev++)
        ;
}

/* ---- one block ---- */
PL_ONCE void pl_score(float T)
{
    static const float AT[5] = {1.2f, 0.16f, 1.1f, 0.004f, 0.004f}, REL[5] = {2.2f, 0.5f, 1.6f, 0.2f, 0.2f}, AMP[5] = {0.028f * 1.225f, 0.085f, 0.034f, 0.075f, 1.0f};
    static const float WET[5] = {0.55f, 0.7f, 0.7f, 0.5f, 0.8f};
    uint32_t i, k;
    while (pl_ev < EO_PL_NOTES_BYTES / 8u) {
        const uint8_t *b = EO_PL_NOTES + 8u * pl_ev;
        float t0 = (float)(b[0] | (uint32_t)b[1] << 8) * 0.01f, best = 1e9f;
        pl_voice *v = &pl_vo[0];
        if (t0 > T)
            break;
        for (i = 0; i < PL_NVOICE; i++) {                            /* a free voice, else the quietest */
            float e = pl_vo[i].t0 < 0.0f ? -1.0f : pl_vo[i].e * pl_vo[i].g + (T - pl_vo[i].t0 < 0.3f ? 1.0f : 0.0f);
            if (e < best) {
                best = e;
                v = &pl_vo[i];
            }
        }
        v->t0 = t0;
        v->inst = b[3] >> 4;
        v->len = (float)(b[2] | (uint32_t)(b[3] & 3u) << 8) * 0.01f;
        v->hz = (float)(b[4] | (uint32_t)b[5] << 8) * 0.125f;
        v->g = (float)b[6] * (v->inst == 4u ? 0.001f : 0.01f) * AMP[v->inst] * 0.85f;
        v->e = 0.0f;
        v->p[0] = (uint32_t)pl_ev * 0x3C6EF372u;
        v->p[1] = v->inst >= 3u ? 0u : v->p[0] * 5u;
        if (v->inst >= 3u)
            v->p[0] = 0;
        pl_ev++;
    }
    for (i = 0; i < PL_NVOICE; i++) {
        pl_voice *v = &pl_vo[i];
        float u, e, at, rel, end, wet;
        if (v->t0 < 0.0f)
            continue;
        k = v->inst;
        u = T + (float)PL_B / PL_SR - v->t0;
        at = AT[k];
        rel = REL[k];
        wet = WET[k];
        if (k == 0u) {
            if (v->t0 < 16.0f)
                at = 4.2f;
            else if (v->t0 > PL_V)
                at = 1.8f;
            if (v->t0 < 27.0f || v->t0 > PL_V)
                wet = 0.95f;
        }
        end = k >= 3u ? v->len : v->len + rel;
        if (u >= end + 0.002f) {
            v->t0 = -1.0f;
            continue;
        }
        e = pl_ease(u / at) * pl_ease((end - u) / rel) * v->g;
        pl_clr();
        if (k == 0u) {                                               /* strings: two bows a hair apart */
            uint32_t inc = PL_INC(v->hz * 0.9985f), in2 = PL_INC(v->hz * 1.0013f);
            v->p[0] = PL_OSC(pl_tmp, pl_wt[PLT_STR], v->p[0], inc, v->e, (e - v->e) * (1.0f / (float)PL_B));
            v->p[1] = PL_OSC(pl_tmp, pl_wt[PLT_STR], v->p[1], in2, v->e, (e - v->e) * (1.0f / (float)PL_B));
        } else if (k < 3u) {                                         /* a flute, a voice: one line, with its vibrato */
            float vib = k == 1u ? 0.0045f * pl_s(31.416f * u) * pl_cl((u - 0.5f) / 0.6f) : 0.004f * pl_s(28.9f * u);
            v->p[0] = PL_OSC(pl_tmp, pl_wt[k == 1u ? PLT_FLU : PLT_CHO], v->p[0], PL_INC(v->hz * (1.0f + vib)), v->e, (e - v->e) * (1.0f / (float)PL_B));
        } else {                                                     /* plucked: the higher partials die first */
            float d = k == 3u ? pl_e(u * 2.2f) : pl_e(u * 3.0f), h = k == 3u ? pl_e(u * 3.9f) : 0.2f * d, was = u - (float)PL_B / PL_SR, d0, h0;
            uint32_t inc = PL_INC(v->hz);
            was = was < 0.0f ? 0.0f : was;
            d0 = v->e * (k == 3u ? pl_e(was * 2.2f) : pl_e(was * 3.0f));
            h0 = v->e * (k == 3u ? pl_e(was * 3.9f) : 0.2f * pl_e(was * 3.0f));
            PL_OSC(pl_tmp, pl_wt[PLT_SIN], v->p[0], inc, d0, (d * e - d0) * (1.0f / (float)PL_B));
            if (h0 + h * e > 0.0002f) {
                if (k == 3u)
                    PL_OSC(pl_tmp, pl_wt[PLT_HARP], v->p[0], inc, h0, (h * e - h0) * (1.0f / (float)PL_B));
                else
                    PL_OSC(pl_tmp, pl_wt[PLT_SIN], v->p[0] * 2u, inc * 2u, h0, (h * e - h0) * (1.0f / (float)PL_B));
            }
            v->p[0] += inc * PL_B;
        }
        v->e = e;
        pl_mixin(pl_tmp, 1.0f, wet);
    }
}
PL_SUM float pl_held(float T, float a, float e, float arr, float rest)       /* Do, Mi and Sol themselves: present when they arrive, then tucked under the music */
{
    float g;
    if (T <= a || T >= e)
        return 0.0f;
    g = T < a + 0.5f ? arr * (T - a) * 2.0f : T < a + 3.5f ? arr : T < a + 7.0f ? pl_mix(arr, rest, (T - a - 3.5f) / 3.5f) : T < e - 1.7f ? rest : rest * (e - T) / 1.7f;
    return g * (0.8f + 0.2f * pl_s(1.445f * T)) * (1.0f - 0.85f * pl_ease((T - 115.8f) * 2.0f) * (1.0f - pl_ease((T - 119.0f) / 0.6f))) * 0.9f * 0.85f;
}
PL_ONCE void pl_tones(float T)
{
    float up = 1.0f + 0.0f, dip, T1 = T + (float)PL_B / PL_SR;
    uint32_t i;
    if (T < 26.5f || T > 137.3f)
        return;
    if (T > 135.5f)
        up = fm_exp2f(pl_ease((T - 135.5f) / 1.3f));
    dip = 540.0f - 21.6f * pl_ease((T - 77.8f) * 2.0f) * (1.0f - pl_ease((T - 97.8f) / 0.6f)) - 21.6f * pl_ease((T - 112.6f) * 2.0f) * (1.0f - pl_ease((T - 114.4f) * 2.0f));
    pl_clr();
    for (i = 0; i < 5u; i++) {
        float hz = i == 0u ? 432.0f * up : i == 1u ? 216.0f : i == 2u ? dip * up : i == 3u ? 648.0f * up : 324.0f;
#define G(t) (i == 0u ? pl_held(t, 26.6f, 137.2f, 0.16f, 0.036f) : i == 1u ? pl_held(t, 26.6f, 137.0f, 0.085f, 0.03f) : i == 2u ? pl_held(t, 52.5f, 137.2f, 0.07f, 0.026f) : i == 3u ? pl_held(t, 102.4f, 137.2f, 0.06f, 0.024f) : pl_held(t, 102.4f, 137.0f, 0.04f, 0.018f))
        float g0 = G(T), g1 = G(T1);
#undef G
        if (g0 + g1 > 0.0f)
            pl_tp[i] = PL_OSC(pl_tmp, pl_wt[PLT_FLU], pl_tp[i], PL_INC(hz), g0 * 1.03f, (g1 - g0) * (1.03f / (float)PL_B));
    }
    pl_mixin(pl_tmp, 1.0f, 0.7f);
}
PL_ONCE void pl_nature(float T)                                       /* dust; the sky as it opens; rain */
{
    uint32_t i;
    float a;
    if (T < 10.4f) {
        a = 0.12f * 0.85f * 1.7f * pl_cl(T / 1.5f) * pl_cl((10.4f - T) * 50.0f);
        pl_clr();
        for (i = 0; i < PL_B; i++) {
            pl_f[0] += (pl_ns[i] - pl_f[0]) * 0.36f;
            pl_f[1] += (pl_f[0] - pl_f[1]) * 0.36f;
            pl_tmp[i] = pl_f[1] * a;
        }
        pl_mixin(pl_tmp, 1.0f, 0.0f);
    }
    if (T > 70.4f && T < 81.4f) {
        float u = T - 70.4f, e = pl_ease(u / 3.5f) * pl_ease((11.0f - u) / 3.0f) * 1.7f * 0.85f, e1 = pl_ease((u + 0.00145f) / 3.5f) * pl_ease((11.0f - u - 0.00145f) / 3.0f) * 1.7f * 0.85f;
        static const float P[3][2] = {{864, 0.028f}, {1080, 0.025f}, {1728, 0.012f}};
        pl_clr();
        for (i = 0; i < 3u; i++)
            pl_vp[i] = PL_OSC(pl_tmp, pl_wt[PLT_SIN], pl_vp[i], PL_INC(P[i][0] + 1.2f * pl_c0s(25.13f * u)), e * P[i][1], (e1 - e) * P[i][1] * (1.0f / (float)PL_B));
        pl_mixin(pl_tmp, 1.0f, 0.8f);
    }
    if (T > 76.8f && T < 96.8f) {
        static const float E[6][2] = {{0, 0}, {1.5f, 0.12f}, {6, 0.6f}, {12, 1}, {15, 0.8f}, {19.5f, 0}};
        a = pl_interp(E, 6, T - 76.8f) * 1.7f * 0.03f * 1.41f;
        pl_clr();
        pl_band(pl_f + 2, 900.0f, 6000.0f, a, a);
        pl_band(pl_f + 5, 200.0f, 700.0f, a, a);
        pl_mixin(pl_tmp, 1.0f, 0.15f);
        if ((float)(pl_rnd >> 16) * (1.0f / 65536.0f) < 24.0f * (float)PL_B / PL_SR && T < 95.0f)      /* single drops */
            pl_strike(1400.0f + (float)(pl_rnd & 4095u) * 0.68f, 0.0f, 0.0f, 110.0f, 0.028f * 1.7f * 0.85f * (float)(pl_rnd >> 8 & 255u) * (1.0f / 255.0f), 0.0f);
    }
}
PL_ONCE void pl_drone(float s, float T)                               /* what the three left behind: one unbroken sound until the world stops */
{
    static const float GK[10][2] = {{-11.6f, 0}, {-9.8f, 1}, {15, 1}, {17, 0.8f}, {20.4f, 0.95f}, {25, 1.15f}, {32.7f, 1.2f}, {33.5f, 0.6f}, {34.2f, 0.18f}, {35, 0}};
    static const float BK[4][2] = {{-12, 0.0f}, {-6, 0.45f}, {18, 0.45f}, {26, 1.0f}};
    static const float V[6] = {0.8f, 1, 0.9f, 0.95f, 0.8f, 0.22f};
    static const uint8_t W[6] = {0, 1, 2, 3, 3, 4};
    float ex, rt, g, g1, br, r[6];
    uint32_t i, j;
    if (s < -11.6f || s > 35.0f)
        return;
    ex = pl_exag(s);
    rt = 432.0f + 8.0f * pl_ease((s - 20.6f) / 4.6f);
    r[0] = 0.25f;
    r[1] = 0.5f;
    r[2] = 1.0f;
    r[3] = fm_exp2f((386.314f + 13.686f * ex) * (1.0f / 1200.0f));
    r[4] = fm_exp2f((701.955f - 1.955f * ex) * (1.0f / 1200.0f));
    r[5] = 2.0f;
    g = pl_interp(GK, 10, s) * 0.024f * 2.0f * 0.85f;
    g1 = pl_interp(GK, 10, s + 0.00145f) * 0.024f * 2.0f * 0.85f;
    br = pl_interp(BK, 4, s);
    pl_clr();
    for (i = 0; i < 12u; i++) {
        float k = V[i >> 1] * (0.94f + 0.06f * pl_s(T * (0.8f + 0.05f * (float)i) + (float)i));
        const int16_t *w = pl_wt[PLT_C0 + 2u * W[i >> 1]];
        uint32_t inc = PL_INC(rt * r[i >> 1] * (i & 1u ? 1.0012f : 0.9987f));
        for (j = 0; j < 2u; j++) {
            float b = k * (j ? br : 1.0f - br);
            if (b > 0.01f)
                (void)PL_OSC(pl_tmp, w + 257u * j, pl_cp[i], inc, g * b, (g1 - g) * b * (1.0f / (float)PL_B));
        }
        pl_cp[i] += inc * PL_B;
    }
    pl_mixin(pl_tmp, 1.0f, 0.6f);
    /* over the line that matters: one voice, then three that go out of tune as it forgets */
    if (s > 17.3f && s < 26.8f) {
        static const float O[5][3] = {{17.3f, 1.5f, 0.9f}, {18.9f, 1.5f, 0.9f}, {20.6f, 5.0f, 0.7f}, {20.6f, 5.0f, 0.9f}, {20.6f, 5.0f, 0.8f}};
        static const uint8_t Q[5] = {2, 3, 2, 3, 4};
        pl_clr();
        for (i = 0; i < 5u; i++) {
            float u = s - O[i][0], l = O[i][1] + 1.2f, e, e1;
            if (u < 0.0f || u >= l)
                continue;
            e = pl_ease(u * 2.0f) * pl_ease((l - u) / 1.2f);
            u += 0.00145f;
            e1 = pl_ease(u * 2.0f) * pl_ease((l - u) / 1.2f);
            j = i % 3u;
            pl_vp[j] = PL_OSC(pl_tmp, pl_wt[PLT_CHO], pl_vp[j], PL_INC(rt * r[Q[i]] + 1.175f * pl_c0s(29.5f * u) * pl_cl(u - 0.4f)), e * O[i][2] * 0.068f, (e1 - e) * O[i][2] * (0.068f / (float)PL_B));
        }
        pl_mixin(pl_tmp, 1.0f, 0.9f);
    }
}
PL_ONCE void pl_whoosh(float u, float lo, float hi, float g)          /* air moving past (u: 0..1): its pitch rises to the middle and falls away */
{
    float sn = pl_s(PL_PI * u), c = lo + (hi - lo) * sn * pl_sqrt(sn), f = 6.2831853f * c / PL_SR, a = g * sn * sn * pl_rsqrt(c * (1.0f / 11025.0f)) * 0.85f;
    uint32_t i;
    for (i = 0; i < PL_B; i++) {
        pl_f[8] += (pl_ns[i] - pl_f[8]) * f * 1.4f;                  /* (nothing hissing above it) */
        pl_f[9] += f * pl_f[10];
        pl_f[10] += f * (pl_f[8] * 1.25f - pl_f[9] - 0.7f * pl_f[10]);
        pl_tmp[i] += pl_f[10] * a;
    }
}
PL_ONCE void pl_air(float T, float s)
{
    uint32_t i;
    pl_clr();
    if (T > 114.9f && T < 118.5f)
        pl_whoosh((T - 114.9f) / 3.6f, 140.0f, 700.0f, 0.030f * 1.7f);       /* Sol sets, and comes back */
    else if (T >= 118.5f && T < 122.1f)
        pl_whoosh((T - 118.3f) / 3.8f, 140.0f, 800.0f, 0.034f * 1.7f);
    if (s > 0.0f && s < PL_STOP)
        for (i = 0; i < pl_nwh; i++)
            if (s >= pl_wh[i].t && s < pl_wh[i].t + pl_wh[i].l) {
                pl_whoosh((s - pl_wh[i].t) / pl_wh[i].l, pl_wh[i].moon ? 180.0f : 130.0f, pl_wh[i].moon ? 1300.0f : 800.0f, pl_wh[i].k * 1.7f);
                break;
            }
    if (s > pl_wind && s < PL_STOP) {                                /* too fast to tell apart: one long wind */
        float t = s - pl_wind, a = 0.026f * 1.7f * 1.2f * (0.7f + 0.3f * pl_s(6.2831853f * pl_frac(7.0f * t * (1.0f + t * 0.0625f)))) * pl_cl(t * 2.0f) * (1.0f + 0.2f * pl_cl(t * 0.08f)) * pl_cl((PL_STOP - s) * 16.0f);
        pl_band(pl_f + 11, 180.0f, 1100.0f, a, a);
    }
    if (s > 12.8f && s < 13.7f) {                                    /* the comet */
        float u = s - 12.8f, e = pl_s(PL_PI * u / 0.9f);
        e *= e * 0.03f * 1.7f;
        pl_wp = PL_OSC(pl_tmp, pl_wt[PLT_SIN], pl_wp, PL_INC(pl_mix(1500.0f, 240.0f, pl_cl(u * 1.25f))), e, 0.0f);
    }
    if (s > 13.6f && s < 16.6f) {
        float u = s - 13.6f;
        pl_wp = PL_OSC(pl_tmp, pl_wt[PLT_SIN], pl_wp, PL_INC(44.0f), 0.26f * 1.7f * 0.85f * pl_e(u * 2.4f) * pl_cl(u * 60.0f), 0.0f);
        pl_band(pl_f + 14, 40.0f, 500.0f, 0.10f * 1.7f * pl_e(u * 3.0f), 0.10f * 1.7f * pl_e(u * 3.0f));
    }
    pl_mixin(pl_tmp, 1.0f, 0.5f);
}
PL_SUM float pl_turns(float s) { return s < 4.0f ? s - 1.0f : 3.0f + (25.5f / 6.08677f) * (fm_expf((s - 4.0f) * (6.08677f / 25.5f)) - 1.0f); }     /* how many times the clock has ticked */
PL_ONCE void pl_clock(float s)
{
    static const float E[6][2] = {{16.8f, 1}, {17.4f, 0.45f}, {25, 0.45f}, {26, 1}, {33, 1}, {33.2f, 1}};
    float a, b, f, g;
    uint32_t i, j;
    if (s < 1.0f || s > PL_STOP + 0.05f)
        return;
    if (s < PL_STOP) {
        a = pl_turns(s);
        b = pl_turns(s + (float)PL_B / PL_SR);
        if (fm_floorf(b) > fm_floorf(a)) {
            j = (uint32_t)fm_floorf(b);
            f = s < 4.0f ? 1.0f : fm_expf((s - 4.0f) * (6.08677f / 25.5f));
            pl_kp[0] = 0;
            pl_kp[1] = j & 1u;
            pl_kd[1] = 0.13f * 1.1f * 0.85f * pl_pow(1.0f + f * 0.1f, -0.62f) * pl_interp(E, 6, s);
            pl_kd[0] = pl_max(0.0f, (fm_floorf(b) - a) / (b - a) * (float)PL_B);          /* it starts this far into the block */
            pl_kq[0] = fm_expf(-pl_max(170.0f, f * 5.0f) * (1.0f / PL_SR));
        }
    }
    if (pl_kd[1] <= 0.0002f)
        return;
    g = pl_kd[1];
    pl_clr();
    for (i = (uint32_t)pl_kd[0]; i < PL_B; i++) {
        uint32_t p = pl_kp[0]++;
        pl_tmp[i] = (float)(pl_wt[PLT_SIN][(p * (pl_kp[1] ? PL_INC(1900.0f) : PL_INC(1450.0f))) >> 24] * 5 + pl_wt[PLT_SIN][(p * PL_INC(3100.0f)) >> 24] * 2) * g * (0.2f / 8192.0f);
        g *= pl_kq[0];
    }
    pl_kd[0] = 0.0f;
    pl_kd[1] = g;
    pl_mixin(pl_tmp, 1.0f, 0.25f);
}
PL_SUM float pl_rand(void) { pl_rnd = pl_rnd * 1664525u + 1013904223u; return (float)(pl_rnd >> 8) * (1.0f / 16777216.0f); }
PL_ONCE void pl_people(float s)                                       /* after "forgot the sacred harmony": building, voices, traffic */
{
    static const float SW[4][2] = {{0, 0.15f}, {3, 0.7f}, {8.1f, 1.2f}, {8.2f, 0}}, TR[4][2] = {{0, 0}, {3.5f, 0.3f}, {8.1f, 1.4f}, {8.2f, 0}};
    static const float HO[4][3] = {{5.0f, 0.30f, 415}, {5.42f, 0.55f, 415}, {6.3f, 0.7f, 349}, {7.3f, 0.75f, 466}};
    float q = s - 25.0f, g = 2.0f * 0.85f, a;
    uint32_t i;
    if (q < 0.0f || q > 8.3f)
        return;
    if (q < 8.15f) {
        if (pl_beat(q, 0.0f, 3.4f, 0.42f)) pl_strike(310, 520, 840, 34, 0.055f * g, 0.3f);              /* mallets on wood */
        if (pl_beat(q, 1.0f, 6.2f, 0.55f)) pl_strike(1240, 2310, 3480, 15, 0.022f * g, 0.3f);           /* a hammer on iron */
        if (pl_beat(q, 1.25f, 5.2f, 0.31f)) pl_strike(1650, 2890, 4300, 20, 0.014f * g, 0.2f);
        if (pl_beat(q, 2.0f, 3.7f, 1.6f)) {                                                             /* a tower bell */
            pl_strike(196, 392, 466, 1.0f, 0.020f * g, 0.0f);
            pl_strike(784, 1074, 588, 2.6f, 0.010f * g, 0.0f);
        }
        if (pl_beat(q, 4.4f, 8.1f, 0.075f)) pl_strike(150, 410, 900, 70, 0.030f * g * pl_cl((q - 4.2f) / 1.2f), 0.9f);      /* a pneumatic drill */
        if (pl_beat(q, 4.6f, 7.3f, 1.3f)) pl_strike(58, 92, 0, 9, 0.13f * g, 0.5f);                      /* a pile driver */
    }
    pl_clr();
    for (i = 0; i < 4u; i++) {                                       /* a saw, there and back; car horns */
        a = q - 0.6f - 0.9f * (float)i;
        if (a > 0.0f && a < 0.62f) {
            float e = 0.045f * g * 1.2f * pl_s(PL_PI * a / 0.62f) * (pl_s(500.0f * a) > 0.0f ? 1.0f : 0.1f);
            pl_band(pl_f + 11 + 3, 1500.0f, 5200.0f, e, e);
        }
        a = q - HO[i][0];
        if (a > 0.0f && a < HO[i][1]) {
            float e = 0.012f * g * pl_cl(a * 50.0f) * pl_cl((HO[i][1] - a) * 20.0f);
            pl_tp[0] = PL_OSC(pl_tmp, pl_wt[PLT_SAW], pl_tp[0], PL_INC(HO[i][2]), e, 0.0f);
            pl_tp[1] = PL_OSC(pl_tmp, pl_wt[PLT_SAW], pl_tp[1], PL_INC(HO[i][2] * 1.26f), e, 0.0f);
        }
    }
    pl_mixin(pl_tmp, 1.0f, 0.4f);
    pl_clr();
    for (i = 0; i < 5u; i++) {                                       /* a crowd: people talking, no words */
        float *k = pl_tk[i], u;
        if (q >= k[0] || k[0] - q > 0.5f) {
            k[0] = q + 0.13f + 0.08f * pl_rand();
            k[1] = 95.0f + 28.0f * (float)i + 24.0f * pl_rand();
            k[2] = pl_rand() < 0.25f ? 0.0f : 1.0f;
            k[3] = q;
        }
        u = (q - k[3]) / (k[0] - k[3]);
        pl_talk[i][0] = PL_OSC(pl_tmp, pl_wt[PLT_SAW], pl_talk[i][0], PL_INC(k[1] * (1.0f - 0.08f * u)), 0.1f + k[2] * pl_s(PL_PI * u), 0.0f);
    }
    a = pl_interp(SW, 4, q) * 0.016f * 1.67f * g;
    for (i = 0; i < PL_B; i++) {                                     /* two of a mouth's own resonances */
        float x = pl_tmp[i];
        pl_f[17] += 0.157f * pl_f[18];
        pl_f[18] += 0.157f * (x - pl_f[17] - 0.6f * pl_f[18]);
        pl_f[19] += 0.44f * pl_f[20];
        pl_f[20] += 0.44f * (x - pl_f[19] - 0.7f * pl_f[20]);
        pl_tmp[i] = (pl_f[18] * 1.2f + pl_f[20] * 0.6f) * a;
    }
    a = pl_interp(TR, 4, q) * 0.075f * g * 1.41f;
    pl_band(pl_f + 21, 40.0f, 190.0f, a, a);                         /* traffic, far off */
    pl_mixin(pl_tmp, 1.0f, 0.3f);
}
PL_ONCE void pl_struck(void)
{
    uint32_t i, j;
    pl_clr();
    for (i = 0; i < 8u; i++) {
        pl_hit *h = &pl_hits[i];
        for (j = 0; j < 3u; j++)
            if (h->a[j] > 0.0002f) {
                float a = h->a[j] * h->d[j];
                h->p[j] = PL_OSC(pl_tmp, pl_wt[PLT_SIN], h->p[j], h->inc[j], h->a[j], (a - h->a[j]) * (1.0f / (float)PL_B));
                h->a[j] = a;
            }
        if (h->n > 0.0003f) {
            for (j = 0; j < PL_B; j++)
                pl_tmp[j] += pl_ns[j] * h->n * 0.7f;
            h->n *= h->w;
        }
    }
    pl_mixin(pl_tmp, 1.0f, 0.45f);
}
static PLAT_RAM_CODE __attribute__((noinline)) void pl_hall(float *l, float *r)      /* six echoes that feed each other; the high notes die away first */
{
    static const float G[6] = {0.9403f, 0.9022f, 0.8969f, 0.8863f, 0.8817f, 0.8742f};
    float *d[6], y[6];
    uint32_t i, j;
    for (j = 0; j < 6u; j++)
        d[j] = PL_LINE(j);
    for (i = 0; i < PL_B; i++) {
        float x, sum = 0.0f;
        pl_hz += (pl_sd[i] * 0.26f - pl_hz) * 0.35f;                 /* (the film's hall is dark) */
        x = pl_hz;
        for (j = 0; j < 6u; j++) {
            float v = d[j][pl_dlp[j]], z = pl_dlz[j];
            z += (v - z) * 0.35f + 1e-18f;
            pl_dlz[j] = z;
            y[j] = (z + (v - z) * 0.86f) * G[j];
            sum += y[j];
        }
        l[i] = pl_mx[i] + (y[0] - y[1] + y[2] + y[5]) * pl_hallk;
        r[i] = pl_mx[i] + (y[3] - y[4] + y[2] - y[5]) * pl_hallk;
        sum *= 1.0f / 3.0f;
        for (j = 0; j < 6u; j++) {
            d[j][pl_dlp[j]] = y[j] - sum + (j & 1u ? -x : x);
            if (++pl_dlp[j] >= PL_DL[j])
                pl_dlp[j] = 0;
        }
    }
}
PL_ONCE void pl_make(void)
{
    float T = pl_time(), s = T - PL_V, pk = 0.0f, g, dg, fade = pl_cl((PL_END - T) / 1.2f);
    uint32_t i, r = pl_rnd;
    for (i = 0; i < PL_B; i++) {
        r ^= r << 13;
        r ^= r >> 17;
        r ^= r << 5;
        pl_ns[i] = (float)(int32_t)r * (1.732f / 2147483648.0f);
        pl_mx[i] = pl_sd[i] = 0.0f;
    }
    pl_rnd = r;
    pl_score(T);
    pl_tones(T);
    pl_nature(T);
    pl_drone(s, T);
    pl_air(T, s);
    pl_clock(s);
    pl_people(s);
    pl_struck();
    pl_o[0][0] = pl_o[0][PL_B];
    pl_o[1][0] = pl_o[1][PL_B];
    PLAT_FAR(pl_hall)(pl_o[0] + 1, pl_o[1] + 1);
    for (i = 1; i <= PL_B; i++)
        pk = pl_max(pk, pl_max(pl_abs(pl_o[0][i]), pl_abs(pl_o[1][i])));
    pk *= 1.5f;
    g = pk > 0.80f ? 0.80f / pk : 1.0f;                              /* loud peaks are turned down as a whole, never bent */
    g = g < pl_lg ? g : pl_min(g, pl_lg + (1.0f - pl_lg) * 0.004f + 0.00001f);
    dg = (g - pl_lg) * (1.0f / 8.0f);
    for (i = 1; i <= PL_B; i++) {
        float k = (i < 8u ? pl_lg + dg * (float)i : g) * 1.5f * fade * pl_sqrt(fade);
        pl_o[0][i] *= k;
        pl_o[1][i] *= k;
    }
    pl_lg = g;
    pl_n++;
}
static uint32_t cs_on;                                               /* a cutscene plays, not the prologue: which (2 to 6; eo_cs_play.h) */
static void cs_make(void);                                           /* its block of sound (eo_cs_sound.h) */
/* A cutscene's sound is made ahead, on the second core: while a render's worth (APP_BLOCK, 4 blocks) plays, the next is made there, and the
 * first core draws. Without the second core it is made here, in the render, as it was. */
#define CS_QB (APP_BLOCK / 2u / PL_B)
static float cs_q[2][CS_QB * PL_B + 1u] PLAT_POOL;                    /* [0]: the last sample before it */
static volatile uint32_t cs_qs;                                      /* 1: the second core has a job, or has done it */
static uint32_t cs_qat = CS_QB * PL_B;
static void cs_ahead(uint32_t arg)
{
    uint32_t b, i;
    (void)arg;
    for (b = 0; b < CS_QB; b++) {
        cs_make();
        for (i = 1; i <= PL_B; i++) {
            cs_q[0][b * PL_B + i] = pl_o[0][i];
            cs_q[1][b * PL_B + i] = pl_o[1][i];
        }
    }
}
PL_ONCE void cs_hush(void)                                           /* (main loop, the sound held: pl_run 2) the second core is done with the scene, and what it made is dropped */
{
    uint32_t t = plat_ms();
    while (cs_qs && plat_cpu2_busy() && plat_ms() - t < 20u)
        ;
    cs_qs = 0;
    cs_qat = CS_QB * PL_B;
    cs_q[0][0] = cs_q[1][0] = 0.0f;
}
PL_ONCE void cs_render(int32_t *lr, uint32_t n, float gain)
{
    uint32_t i, c;
    for (i = 0; i < n; i++) {
        if (cs_qat >= CS_QB * PL_B) {
            if (!cs_qs || plat_cpu2_wait() != 0)
                cs_ahead(0);
            cs_qs = 0;
            cs_qat = 0;
        }
        for (c = 0; c < 2u; c++) {
            float a = cs_q[c][cs_qat], b = cs_q[c][cs_qat + 1u];
            lr[2u * i + c] = (int32_t)((pl_half ? b : (a + b) * 0.5f) * gain);
        }
        cs_qat += pl_half;
        pl_half ^= 1u;
    }
    if (cs_qat >= CS_QB * PL_B) {
        for (c = 0; c < 2u; c++)
            cs_q[c][0] = cs_q[c][CS_QB * PL_B];                      /* (before the job writes over it) */
        cs_qs = (uint32_t)plat_cpu2_run(cs_ahead, 0);
    }
}
PL_ONCE void pl_render(int32_t *lr, uint32_t n, uint32_t master_q12)  /* (from app_render) */
{
    float gain = (float)master_q12 * (8300000.0f / 4096.0f);
    uint32_t i;
    if (cs_on && pl_run == 1u && eo_res_ok()) {
        cs_render(lr, n, gain);
        return;
    }
    for (i = 0; i < n; i++) {
        uint32_t c;
        if (cs_on || pl_run != 1u || !eo_res_ok()) {                          /* (the score is in the region) */
            lr[2u * i] = lr[2u * i + 1u] = 0;
            continue;
        }
        if (pl_at >= PL_B) {
            pl_make();
            pl_at = 0;
        }
        for (c = 0; c < 2u; c++) {
            float a = pl_o[c][pl_at], b = pl_o[c][pl_at + 1u];
            lr[2u * i + c] = (int32_t)((pl_half ? b : (a + b) * 0.5f) * gain);
        }
        pl_at += pl_half;
        pl_half ^= 1u;
    }
}
