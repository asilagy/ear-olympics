/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 asilagy */
/* The cutscenes' sound (eo_cs.h), played live by the prologue's synth (eo_prologue_sound.h): its voices, its struck things, its noise and its
 * hall. The notes are the locked scores' own, taken out by tools/gen_cutscene_notes.py, which describes how they are packed (EO_CS_NOTES);
 * what each instrument is made of is the scores' own recipe, shortened to a few tones each. Loudness is in the scores' own numbers. */
#pragma once

enum { CSI_STR, CSI_CHO, CSI_FLU, CSI_HARP, CSI_TUB, CSI_BELL, CSI_PING, CSI_DIE, CSI_RPLK, CSI_RBEL, CSI_KEYS, CSI_BASS, CSI_PLUCK, CSI_PZ, CSI_WPLK, CSI_BOX, CSI_RAD,
       CSI_RADB, CSI_RIDE, CSI_BACK, CSI_TALK, CSI_YELL, CSI_BUBL, CSI_BUBH, CSI_BEEP, CSI_PLOP, CSI_WOOF, CSI_SERVO, CSI_FAR, CSI_WHIS, CSI_BLUB, CSI_TOOT, CSI_VAN,
       CSI_TONE, CSI_SING, CSI_SINK, CSI_RISE, CSI_SUN, CSI_RING, CSI_YOD, CSI_SYL, CSI_MOOG, CSI_SAG, CSI_STRAIN, CSI_THUMP, CSI_TICK, CSI_BOOM, CSI_DOOR, CSI_TAP,
       CSI_SWISH, CSI_STIR, CSI_SCRATCH, CSI_NOISE, CSI_SEA, CSI_RUMBLE, CSI_RAIN, CSI_BREATH, CSI_WHOOSH, CSI_GULP, CSI_HISS, CSI_ROLL, CSI_CRACK, CSI_HUM, CSI_TUNE,
       CSI_TPT, CSI_CUT, CSI_BEND, CSI_DULL, CSI_N };
/* what an instrument reads after its number: 1 loudness, 2 pitch, 4 length, 8 the rest */
static const uint8_t CS_READS[CSI_N] = {15, 15, 7, 3, 3, 3, 3, 3, 3, 7, 7, 7, 7, 3, 3, 7, 7, 7, 3, 3, 3, 7, 3, 3, 3, 3, 3, 7, 3, 7, 3, 7, 15, 7, 7, 7, 7, 15, 7, 7, 15, 7, 15, 7, 1, 1, 1, 1, 1, 5, 5, 1, 5, 15, 15, 13, 5, 5, 5, 1, 13, 1, 5, 12, 15, 8, 12, 4};      /* (INST in tools/gen_cutscene_notes.py) */
static const float CS_LOUD[6] = {1.6f, 1.65f, 1.9f, 1.45f, 1.9f, 1.35f};   /* each scene as loud as its video */
enum { CSW_TALK = PLT_C0, CSW_RPLK, CSW_YELL, CSW_SAW, CSW_N };
_Static_assert(CSW_N <= PLT_N, "the cutscenes' waves take the place of the prologue's chord");

/* plucked and struck tones: up to four of (wave, ratio in 1/100, loudness in 1/100, how fast it dies in 1/10 a second) */
typedef struct { uint8_t w, g; uint16_t r, d; } cs_part;
typedef struct { uint8_t n, at, len, wet; cs_part p[4]; } cs_recipe;     /* at: 1/1000 s; len: 1/20 s, 0: the note's own and it is let go over 0.2 s; wet: 1/100 */
static const cs_recipe CS_REC[17] = {
    {2, 4, 54, 70, {{PLT_SIN, 100, 100, 22}, {PLT_HARP, 100, 100, 39}}},                                                       /* harp */
    {4, 5, 44, 75, {{PLT_SIN, 100, 100, 19}, {PLT_SIN, 45, 200, 28}, {PLT_SIN, 30, 276, 40}, {PLT_SIN, 12, 540, 70}}},         /* Simone's bell */
    {3, 6, 80, 110, {{PLT_SIN, 100, 100, 11}, {PLT_SIN, 35, 276, 32}, {PLT_SIN, 18, 540, 70}}},                                /* a bell for each light */
    {2, 3, 3, 25, {{PLT_SIN, 100, 100, 340}, {PLT_SIN, 30, 200, 340}}},                                                        /* a line of chat */
    {1, 3, 24, 110, {{PLT_SIN, 100, 100, 50}}},                                                                                /* a star */
    {1, 4, 32, 55, {{CSW_RPLK, 100, 100, 26}}},                                                                                /* the rainbow's climb */
    {4, 4, 0, 55, {{PLT_SIN, 60, 100, 9}, {PLT_SIN, 45, 250, 20}, {PLT_SIN, 45, 450, 22}, {PLT_SIN, 20, 800, 35}}},            /* and its bells */
    {4, 12, 0, 40, {{PLT_SIN, 100, 100, 4}, {PLT_SIN, 20, 200, 20}, {PLT_SIN, 6, 300, 34}, {PLT_SIN, 4, 600, 160}}},           /* electric piano */
    {4, 10, 0, 15, {{PLT_SIN, 100, 100, 10}, {PLT_SIN, 50, 200, 17}, {PLT_SIN, 24, 300, 28}, {PLT_SIN, 10, 400, 45}}},         /* upright bass */
    {4, 8, 0, 15, {{PLT_SIN, 100, 100, 22}, {PLT_SIN, 55, 200, 30}, {PLT_SIN, 28, 300, 45}, {PLT_SIN, 12, 400, 60}}},          /* the march's bass */
    {3, 6, 10, 20, {{PLT_SIN, 100, 100, 50}, {PLT_SIN, 55, 200, 70}, {PLT_SIN, 28, 300, 90}}},                                 /* a finger on a string */
    {3, 6, 32, 35, {{PLT_SIN, 100, 100, 19}, {PLT_SIN, 50, 200, 39}, {PLT_SIN, 20, 300, 59}}},                                 /* the lullaby's low notes */
    {4, 2, 0, 45, {{PLT_SIN, 100, 100, 26}, {PLT_SIN, 22, 200, 45}, {PLT_SIN, 10, 400, 90}, {PLT_SIN, 5, 627, 220}}},          /* a music box */
    {2, 1, 0, 5, {{PLT_SIN, 100, 100, 40}, {PLT_SIN, 30, 200, 40}}},                                                           /* Van's radio */
    {2, 1, 0, 5, {{PLT_SIN, 100, 100, 66}, {PLT_SIN, 30, 200, 66}}},
    {4, 1, 24, 35, {{PLT_SIN, 20, 100, 22}, {PLT_SIN, 22, 143, 28}, {PLT_SIN, 24, 168, 34}, {PLT_SIN, 26, 219, 40}}},        /* a soft ride cymbal */
    {2, 20, 22, 60, {{PLT_SIN, 100, 100, 36}, {PLT_HARP, 100, 100, 46}}}};                                                     /* a plucked note backwards */
/* short sounds that swell and go: wave, how far the pitch travels (1/100), length (1/100 s, 0: its own), the window's power (3: struck, and dying away), wet (1/100) */
typedef struct { uint8_t w; int8_t up; uint8_t len, pw, wet; } cs_chirp;
static const cs_chirp CS_CHIRP[12] = {{CSW_TALK, 12, 10, 2, 15}, {CSW_YELL, 35, 0, 0, 15}, {PLT_SIN, 45, 14, 1, 35}, {PLT_SIN, 90, 7, 1, 35}, {PLT_SIN, 0, 16, 2, 25},
                                                            {PLT_SIN, 110, 16, 2, 40}, {CSW_YELL, -46, 42, 0, 20}, {CSW_TALK, 0, 0, 1, 40}, {PLT_SIN, 12, 10, 2, 200},
                                                            {CSW_TALK, 0, 0, 0, 50}, {PLT_SIN, 62, 25, 3, 40}, {CSW_RPLK, 0, 0, 0, 40}};      /* the last three: scene 7's birds */

PL_SUM float cs_end(void);                                            /* (eo_cs_play.h) */
typedef struct { float t0, len, g, hz, st[3]; uint8_t inst, x; } cs_noise;
#define CS_NN 10
static struct {
    cs_noise n[CS_NN];
    float hum, hum1, humt, bend0, bendl, dull0, dulll, lp[2], grit[3], hall, echo, th[4], ths[4], fl[4], thk, thf, crack, born;       /* the Key's hum: now, where to, how long; the record's speed; the wall; thunder */
    float ta, tl, thz, tcent, te, tg, tb, tair, tleft, frm[4], frl;     /* the trumpet: this note's start and length ...; Meow's mouth */
    uint32_t tph, hp[6], ev, end, now, pit;
    float sem, sem1, fif, fif1, semt, mg[4], mgf, mge, mga, mgt;      /* the hum's notes: how far down, how much of the Sols, where to, how long; the snail's filter, pitch, and envelopes */
    uint8_t tx, txn, up, bend, dull, cut;
    uint8_t vx[PL_NVOICE];
} cs_s PLAT_POOL;
#define CS_DT ((float)PL_B / PL_SR)

PL_ONCE void cs_sound_waves(void)                                           /* (after pl_sound_tables: these take the place of the prologue's chord) */
{
    static const float T[3] = {1, 0.35f, 0.12f};
    float a[16];
    uint32_t h;
    pl_wave(CSW_TALK, T, 3);
    for (h = 1; h <= 6u; h++)
        a[h - 1u] = pl_pow(0.6f, (float)h);
    pl_wave(CSW_RPLK, a, 6);
    for (h = 1; h <= 10u; h++) {
        float q = ((float)h * 300.0f - 1250.0f) * (1.0f / 520.0f);
        a[h - 1u] = 0.30f * pl_pow((float)h, -0.75f) * (1.0f + 1.1f * fm_expf(-q * q));
    }
    pl_wave(CSW_YELL, a, 10);
    for (h = 1; h <= 16u; h++)
        a[h - 1u] = 0.6366f / (float)h;
    pl_wave(CSW_SAW, a, 16);
}
PL_SUM float cs_gain(uint32_t b) { return b ? fm_exp2f((float)b * (1.0f / 16.0f) - 15.0f) : 0.0f; }
PL_SUM float cs_nib(uint32_t n) { return 0.02f * fm_exp2f(0.546f * (float)n); }
PL_SUM float cs_win(float x) { return x <= 0.0f || x >= 1.0f ? 0.0f : pl_s(PL_PI * x); }
PL_ONCE void cs_silence(void)
{
    uint32_t i, j;
    for (i = 0; i < PL_NVOICE; i++)
        pl_vo[i].t0 = -1.0f;
    for (i = 0; i < 8u; i++)
        for (j = 0; j < 3u; j++)
            pl_hits[i].a[j] = pl_hits[i].n = 0.0f;
    for (i = 0; i < CS_NN; i++)
        cs_s.n[i].t0 = -1.0f;
    cs_s.te = cs_s.ta = cs_s.tair = cs_s.hum = cs_s.hum1 = cs_s.crack = 0.0f;
    for (i = 0; i < 4u; i++)
        cs_s.th[i] = cs_s.ths[i] = 0.0f;
}
PL_ONCE void cs_no_echo(void)
{
    uint32_t i, j;
    for (j = 0; j < 6u; j++) {
        for (i = 0; i < RV_N; i++)
            PL_LINE(j)[i] = 0.0f;
        pl_dlz[j] = 0.0f;
    }
    pl_hz = 0.0f;
}
PL_ONCE void cs_hit(float f0, float f1, float f2, float dec, float g, float noise)      /* the prologue's struck tones, never on top of one that still sounds */
{
    uint32_t i, b = 0;
    for (i = 1; i < 8u; i++)
        if (pl_hits[i].a[0] + pl_hits[i].n < pl_hits[b].a[0] + pl_hits[b].n)
            b = i;
    pl_hi = b;
    pl_strike(f0, f1, f2, dec, g, noise);
}
/* one event */
PL_ONCE void cs_start(uint32_t k, float t0, float g, float hz, float len, uint32_t x)
{
    uint32_t i, b = 0;
    float best = 1e9f, T = pl_time();
    if (k <= CSI_STRAIN) {
        pl_voice *v;
        for (i = 0; i < PL_NVOICE; i++) {                            /* a free voice, else the quietest */
            float e = pl_vo[i].t0 < 0.0f ? -1.0f : pl_vo[i].e + (T - pl_vo[i].t0 < 0.15f ? 1.0f : 0.0f);
            if (e < best) {
                best = e;
                b = i;
            }
        }
        v = &pl_vo[b];
        v->t0 = t0;
        v->inst = k;
        v->len = len;
        v->hz = hz;
        v->g = g * 0.85f;
        v->e = 0.0f;
        v->p[0] = v->p[1] = 0;
        if (k <= CSI_CHO) {
            v->p[0] = cs_hash(cs_s.now + b) << 8;
            v->p[1] = v->p[0] + 0x28000000u;                         /* (nearly together: a low one must not begin by cancelling itself) */
        }
        cs_s.vx[b] = (uint8_t)x;
        if (k == CSI_SING || k == CSI_MOOG)                           /* he has one mouth: a new note takes over from the last */
            for (i = 0; i < PL_NVOICE; i++)
                if (i != b && pl_vo[i].t0 >= 0.0f && pl_vo[i].inst == k) {
                    v->p[0] = pl_vo[i].p[0];
                    pl_vo[i].t0 = -1.0f;
                }
    } else if (k >= CSI_TAP && k <= CSI_HISS) {
        cs_noise *n;
        for (i = 0; i < CS_NN; i++) {
            float e = cs_s.n[i].t0 < 0.0f ? -1.0f : cs_s.n[i].t0 + cs_s.n[i].len - T;      /* the one nearest its end */
            if (e < best) {
                best = e;
                b = i;
            }
        }
        n = &cs_s.n[b];
        n->t0 = t0;
        n->len = k == CSI_TAP ? 0.11f : k == CSI_SCRATCH ? 0.08f : k == CSI_HISS ? 1.25f : len;
        n->g = g * 0.6f;                                              /* (0.85 for the middle, 0.707: this noise is all under 11 kHz) */
        n->hz = hz;
        n->inst = (uint8_t)k;
        n->x = (uint8_t)x;
        n->st[0] = n->st[1] = n->st[2] = 0.0f;
        if (k == CSI_TAP)
            cs_hit(185, 0, 0, 45, 0.42f * g, 0);
    } else
        switch (k) {
        case CSI_THUMP: cs_hit(58, 88, 0, 11, 0.8f * g, 0.02f); break;
        case CSI_TICK: cs_hit(170, 0, 0, 55, 0.85f * g, 0.9f); break;
        case CSI_BOOM: cs_hit(36, 72, 108, 2.4f, 0.85f * g, 0); break;
        case CSI_DOOR: cs_hit(38, 76, 114, 2.2f, 0.85f * g, 0); break;
        case CSI_ROLL: {                                             /* one roll of thunder: the higher the band, the sooner it dies, and the less of it comes from far off */
            static const float B[4] = {1.5f, 0.80f, 0.70f, 0.60f}, F[4] = {0.05f, 0.9f, 2.4f, 5.0f}, W[4] = {0.02f, 0.16f, 0.42f, 1.2f};
            float far = (float)(x >> 4) * (1.0f / 15.0f), w = (float)(x & 15u) * 0.4f;
            for (i = 0; i < 4u; i++)
                cs_s.ths[i] += g * B[i] * fm_expf(-far * F[i] - w * W[i]);
            cs_s.thk = len;
            cs_s.thf = x & 15u ? 0.05f + 0.15f * far : 0.012f + 0.22f * far;
            break;
        }
        case CSI_CRACK: cs_s.crack = g; cs_s.born = t0; break;
        case CSI_HUM: cs_s.hum1 = g; cs_s.humt = len; break;
        case CSI_TUNE: cs_s.sem1 = (float)(x >> 1); cs_s.fif1 = (float)(x & 1u); cs_s.semt = len; break;
        case CSI_TPT:
            cs_s.ta = t0;
            cs_s.tl = len;
            if (!cs_s.txn || cs_s.te < 0.001f)
                cs_s.tph = 0;
            cs_s.thz = hz;
            cs_s.tg = g * 0.85f;
            cs_s.tx = (uint8_t)x;
            cs_s.tb = cs_s.te;                                        /* what the note before leaves to a slur */
            break;
        case CSI_CUT:
            if (x == 2u) {
                for (i = 0; i < PL_NVOICE; i++)
                    if (pl_vo[i].t0 >= 0.0f)
                        pl_vo[i].t0 = -1.0f;
                cs_s.bend = 0;
            } else if (x == 1u) {
                cs_s.cut = 1;
                cs_silence();
                cs_no_echo();
                cs_s.dull = 0;
            } else {
                cs_s.cut = 1;
                cs_silence();
                cs_s.echo = 0.99f;
            }
            break;
        case CSI_BEND: cs_s.bend = 1; cs_s.up = (uint8_t)x; cs_s.bend0 = t0; cs_s.bendl = len; break;
        case CSI_DULL: cs_s.dull = 1; cs_s.dull0 = t0; cs_s.dulll = len; break;
        default: break;
        }
}
#define cs_nt ((uint8_t *)(void *)eo_ks)                          /* this scene's notes, unpacked where Pitch Please keeps its guitar's strings */
PL_ONCE void cs_events(float T, uint32_t jump)                        /* what begins by now; after a jump: only what still sounds */
{
    const uint8_t *N = cs_nt, *b;
    while (cs_s.ev < cs_s.end) {
        uint32_t k, r, p, x = 0;
        float g = 0.0f, hz = 0.0f, len = 0.0f, t0;
        b = N + cs_s.ev;
        if (b[0] == 255u) {
            cs_s.now += 254u;
            cs_s.ev++;
            continue;
        }
        t0 = (float)(cs_s.now + b[0]) * 0.01f;
        if (t0 > T)
            break;
        cs_s.now += b[0];
        k = b[1];
        b += 2;
        r = k < CSI_N ? CS_READS[k] : 0u;
        if (r & 1u)
            g = cs_gain(*b++);
        if (r & 2u) {
            p = *b++;
            hz = (float)(N[cs_s.pit + 2u * p] | (uint32_t)N[cs_s.pit + 2u * p + 1u] << 8) * (1.0f / 16.0f);
        }
        if (r & 4u) {
            p = *b++;
            if (p & 128u)
                p = (p & 127u) << 8 | *b++;
            len = (float)p * 0.01f;
        }
        if (r & 8u)
            x = *b++;
        cs_s.ev = (uint32_t)(b - N);
        if (jump) {
            if (k == CSI_HUM)
                cs_s.hum = g;
            if (k == CSI_TUNE) {
                cs_s.sem = cs_s.sem1 = (float)(x >> 1);
                cs_s.fif = cs_s.fif1 = (float)(x & 1u);
            }
            if (k == CSI_CUT && x != 2u) {
                cs_silence();
                cs_s.dull = 0;
                continue;
            }
            if (t0 + len < T && k != CSI_DULL && k != CSI_CUT)
                continue;
            if (len < 0.8f && k != CSI_DULL && k != CSI_CUT)
                continue;
        }
        cs_start(k, t0, g, hz, len, x);
    }
}
PL_ONCE void cs_sound_at(float t)                                     /* silence, and this scene's score from this second on */
{
    const uint8_t *N = EO_CS_NOTES;
    uint32_t i, k = cs_on - 2u;
    uint8_t *z = (uint8_t *)(void *)&cs_s;
    cs_hush();
    pl_sound_at(t);
    cs_sound_waves();
    for (i = 0; i < sizeof cs_s; i++)
        z[i] = 0;
    cs_silence();
    cs_s.hall = 1.0f;
    cs_s.echo = 1.0f;
    cs_s.fif = cs_s.fif1 = 1.0f;
    i = N[4u * k] | (uint32_t)N[4u * k + 1u] << 8;
    cs_s.end = eo_inflate(N + i, (N[4u * k + 4u] | (uint32_t)N[4u * k + 5u] << 8) - i, cs_nt, sizeof eo_ks);
    cs_s.pit = 1;
    i = cs_nt[0];
    cs_s.ev = cs_s.pit + 2u * (i ? i : 256u);
    cs_events(t, 1);
}

/* ---- one block ---- */
PL_ONCE void cs_fm(uint32_t *p, float f, float idx0, float e, float de)      /* Van's own voice: one tone shaken by another 2.41 times as fast */
{
    uint32_t i, a = p[0], b = p[1], ia = PL_INC(f), ib = PL_INC(f * 2.41f);
    float d = idx0 * (683565275.6f / 8192.0f);
    for (i = 0; i < PL_B; i++) {
        uint32_t q = a + (uint32_t)(int32_t)((float)pl_wt[PLT_SIN][b >> 24] * d);
        pl_tmp[i] += (float)pl_wt[PLT_SIN][q >> 24] * (1.0f / 8192.0f) * e;
        e += de;
        a += ia;
        b += ib;
    }
    p[0] = a;
    p[1] = b;
}
PL_ONCE void cs_meow(pl_voice *v, float u)                            /* Meow's singing (V_MEOW in app.c): a saw through two resonances, from "ee" to "ow" */
{
    float k = pl_min(1.0f, u / 0.42f), sw = pl_s(PL_PI * k), f1 = 6.2831853f / PL_SR * (400.0f + 500.0f * sw), f2 = 6.2831853f / PL_SR * (2200.0f - 1300.0f * k);
    float *s = cs_s.frm, lv = cs_s.frl, to = u < v->len ? 1.0f : 0.0f, r = to > 0.0f ? 0.0014f : 0.0005f, g = v->g * (0.7f + 0.3f * sw) * 1.4f;
    uint32_t i;
    v->p[0] = PL_OSC(pl_tmp, pl_wt[CSW_SAW], v->p[0], PL_INC(v->hz * (1.0f + 0.006f * sw) * (1.0f + 0.011f * pl_cl((u - 0.3f) * 2.0f) * pl_s(34.56f * u))), 1.0f, 0.0f);
    for (i = 0; i < PL_B; i++) {
        float x = pl_tmp[i];
        s[0] += f1 * (x - s[1] - 0.25f * s[0]);
        s[1] += f1 * s[0];
        s[2] += f2 * (x - s[3] - 0.25f * s[2]);
        s[3] += f2 * s[2];
        lv += (to - lv) * r;
        pl_tmp[i] = (s[0] + 0.8f * s[2]) * lv * g;
    }
    cs_s.frl = lv;
    v->e = lv * v->g;
}
PL_SUM float cs_tanh(float x) { x = pl_max(-3.0f, pl_min(3.0f, x)); return x * (27.0f + x * x) / (27.0f + 9.0f * x * x); }      /* tanh */
PL_ONCE void cs_moog(pl_voice *v, float u)                            /* the snail (moog in score7_v8.py): saw and square through a sticky filter that snaps open on every syllable; the pitch slides from one to the next */
{
    float *s = cs_s.mg, e = cs_s.mga, to = u - CS_DT < v->len ? 1.0f : 0.0f, r = to > 0.0f ? 0.008f : 0.0032f, k;
    uint32_t i, j, inc, a = v->p[0];
    if (cs_s.mgt != v->t0) {                                         /* a new syllable */
        if (v->t0 - cs_s.mgt > 1.0f || cs_s.mgf <= 0.0f)
            cs_s.mgf = v->hz;
        cs_s.mgt = v->t0;
        cs_s.mge = 1.0f;
    }
    cs_s.mgf += (v->hz - cs_s.mgf) * 0.0625f;
    cs_s.mge *= 0.9779f;
    k = 1.0f - pl_e((180.0f + 2600.0f * cs_s.mge) * (6.2831853f / 44100.0f));
    inc = PL_INC(cs_s.mgf);
    for (i = 0; i < PL_B; i++) {
        float x = (float)(int32_t)(a ^ 0x80000000u) * (0.7f / 2147483648.0f) + (a >> 31 ? -0.35f : 0.35f);
        a += inc;
        e += (to - e) * r;
        for (j = 0; j < 2u; j++) {
            s[0] += k * (cs_tanh(x - 3.3f * s[3]) - s[0]);
            s[1] += k * (s[0] - s[1]);
            s[2] += k * (s[1] - s[2]);
            s[3] += k * (s[2] - s[3]);
        }
        pl_tmp[i] = cs_tanh(s[3] * e * 1.8f) * (1.0f / 1.8f) * v->g;
    }
    v->p[0] = a;
    cs_s.mga = e;
    v->e = v->g;
}
PL_ONCE void cs_voices(float T, float sp)                             /* sp: how fast the record turns */
{
    static const float VSW[5] = {0.55f, -0.35f, 0.3f, -0.5f, 0.75f}, VDRY[8] = {0, 0.04f, 0.08f, 0.16f, 0.3f, 0.5f, 0.75f, 1.1f};
    uint32_t i, j;
    for (i = 0; i < PL_NVOICE; i++) {
        pl_voice *v = &pl_vo[i];
        uint32_t k = v->inst, x = cs_s.vx[i];
        float u, e, w = 1.0f, wet = 0.6f, was, dry = 1.0f, k1 = 1.0f / (float)PL_B;
        if (v->t0 < 0.0f)
            continue;
        u = T + CS_DT - v->t0;
        was = pl_max(0.0f, u - CS_DT);
        pl_clr();
        if (k <= CSI_FLU) {
            float at = k == CSI_FLU ? 0.16f : cs_nib(x >> 4), rel = k == CSI_FLU ? 0.5f : cs_nib(x & 15u);
            if (u >= v->len + rel) {
                v->t0 = -1.0f;
                continue;
            }
            e = pl_ease(u / at) * pl_ease((v->len + rel - u) / rel) * v->g;
            if (k == CSI_STR) {                                      /* two bows a hair apart */
                v->p[0] = PL_OSC(pl_tmp, pl_wt[PLT_STR], v->p[0], PL_INC(v->hz * sp * 0.9992f), v->e * 1.4f, (e - v->e) * 1.4f * k1);
                v->p[1] = PL_OSC(pl_tmp, pl_wt[PLT_STR], v->p[1], PL_INC(v->hz * sp * 1.0014f), v->e * 0.9f, (e - v->e) * 0.9f * k1);
            } else {
                float vib = k == CSI_FLU ? 0.0045f * pl_s(31.416f * u) * pl_cl((u - 0.5f) / 0.6f) : 0.004f * pl_s(28.9f * u);
                v->p[0] = PL_OSC(pl_tmp, pl_wt[k == CSI_FLU ? PLT_FLU : PLT_CHO], v->p[0], PL_INC(v->hz * sp * (1.0f + vib)), v->e, (e - v->e) * k1);
                wet = 0.8f;
            }
            v->e = e;
        } else if (k <= CSI_BACK) {
            const cs_recipe *r = &CS_REC[k - CSI_HARP];
            float rel = k == CSI_KEYS ? 0.9f : k == CSI_RAD || k == CSI_RADB ? 0.004f : r->len ? 0.2f : 0.22f, end = r->len ? (float)r->len * 0.05f : v->len + (k == CSI_BOX || k == CSI_RBEL ? 0.0f : rel);
            float a0, a1, tu = u, tw = was;
            uint32_t inc = PL_INC(v->hz * sp);
            if (u >= end + CS_DT) {
                v->t0 = -1.0f;
                continue;
            }
            if (end < 0.5f)
                rel = pl_min(rel, 0.03f);
            a0 = pl_cl(was * 1000.0f / (float)r->at) * pl_ease((end - was) / rel) * v->g;
            a1 = pl_cl(u * 1000.0f / (float)r->at) * pl_ease((end - u) / rel) * v->g;
            if (k == CSI_BACK) {
                tu = pl_max(0.0f, 1.1f - u);
                tw = pl_max(0.0f, 1.1f - was);
                a0 = pl_cl((1.1f - was) * 250.0f) * pl_cl(was * 50.0f) * v->g;
                a1 = pl_cl((1.1f - u) * 250.0f) * pl_cl(u * 50.0f) * v->g;
            }
            w = 0.0f;
            for (j = 0; j < r->n; j++) {
                const cs_part *q = &r->p[j];
                float d = (float)q->d * 0.1f + (k == CSI_KEYS ? v->hz * (1.0f / 2200.0f) : 0.0f), g0 = a0 * (float)q->g * 0.01f * fm_expf(-tw * d), g1 = a1 * (float)q->g * 0.01f * fm_expf(-tu * d);
                uint32_t m = q->r;
                if (g0 + g1 > 0.0001f && v->hz * (float)m < 1000000.0f)
                    PL_OSC(pl_tmp, pl_wt[q->w], v->p[0] / 100u * m + v->p[0] % 100u * m / 100u + v->p[1] * m * 42949673u, inc / 100u * m, g0, (g1 - g0) * k1);
                w = pl_max(w, g1);
            }
            {                                                        /* p[1] counts the turns, for the tones that are not whole multiples */
                uint32_t was_p = v->p[0], step = inc / 100u * 100u * PL_B;
                v->p[0] += step;
                v->p[1] += v->p[0] < was_p;
                if (v->p[1] >= 100u)
                    v->p[1] -= 100u;
            }
            if (w < 0.0001f && u > 0.1f && k != CSI_BACK) {
                v->t0 = -1.0f;
                continue;
            }
            v->e = w;
            wet = (float)r->wet * 0.01f;
        } else if (k <= CSI_VAN) {                                   /* voices, blips and beeps */
            float len = v->len, up, f;
            const cs_chirp *c = &CS_CHIRP[k == CSI_VAN ? 0u : k - CSI_TALK];
            if (k != CSI_VAN && c->len)
                len = (float)c->len * 0.01f;
            if (was >= len) {
                v->t0 = -1.0f;
                continue;
            }
            w = was / len;
            f = pl_min(1.0f, u / len);
            if (k == CSI_VAN) {
                float s0 = cs_win(w), s1 = cs_win(f);
                cs_fm(v->p, v->hz * (1.0f + VSW[(x & 7u) % 5u] * w), (1.3f + 1.2f * w) * (float)(x >> 3 & 3u) * (1.0f / 3.0f), s0 * s0 * v->g, (s1 * s1 - s0 * s0) * v->g * k1);
                dry = VDRY[x >> 5];
                wet = 1.0f;
                if (cs_on == 7u) {                                   /* (right beside us) */
                    dry = 1.0f;
                    wet = 0.087f;
                }
            } else {
                float s0, s1;
                up = (float)c->up * 0.01f;
                if (c->pw == 0u) {
                    s0 = pl_cl(w * 10.0f) * pl_ease((1.0f - w) / (k == CSI_WOOF ? 0.6f : 0.35f)) * (k == CSI_WOOF ? 1.0f : 0.85f);
                    s1 = pl_cl(f * 10.0f) * pl_ease((1.0f - f) / (k == CSI_WOOF ? 0.6f : 0.35f)) * (k == CSI_WOOF ? 1.0f : 0.85f);
                } else if (c->pw == 3u) {
                    s0 = pl_cl(was * 250.0f) * pl_e(was * 14.0f);
                    s1 = pl_cl(u * 250.0f) * pl_e(u * 14.0f) * pl_cl((len - u) * 50.0f);
                } else {
                    s0 = cs_win(w);
                    s1 = cs_win(f);
                    if (c->pw == 2u) {
                        s0 *= s0;
                        s1 *= s1;
                    }
                }
                if (k == CSI_SERVO)
                    up = 0.27f * cs_win(w) / pl_max(w, 0.01f);
                v->p[0] = PL_OSC(pl_tmp, pl_wt[c->w], v->p[0], PL_INC(v->hz * sp * (1.0f + up * w)), s0 * v->g, (s1 - s0) * v->g * k1);
                wet = (float)c->wet * 0.01f;
                if (k == CSI_FAR)
                    dry = 0.8f;
            }
            v->e = v->g;
        } else {                                                     /* long tones that move */
            float f = v->hz, len = v->len, at = 0.6f, rel = 1.6f, z = u / len;
            if (u >= len + (k == CSI_SING ? 0.10f : k == CSI_MOOG ? 0.35f : 0.0f)) {
                v->t0 = -1.0f;
                continue;
            }
            if (k == CSI_SING) {
                cs_meow(v, u);
                pl_mixin(pl_tmp, 1.0f, 0.45f);
                continue;
            }
            if (k == CSI_MOOG) {
                cs_moog(v, u);
                pl_mixin(pl_tmp, 1.0f, 0.2f);
                continue;
            }
            wet = 0.5f;
            j = PLT_STR;
            w = 1.0f;
            if (k == CSI_TONE) {
                at = 0.01f;
                rel = 0.004f;
                j = PLT_SIN;
                wet = 0.2f;
            } else if (k == CSI_SINK)
                f *= fm_exp2f(-pl_ease(z));
            else if (k == CSI_RISE) {
                float c = pl_pow(pl_cl((z - 0.06f) / 0.94f), 2.5f);
                f *= fm_exp2f(2.0f * c);
                w = 0.35f + 0.65f * c;
                at = 0.8f;
                rel = 0.01f;
                wet = 0.3f;
            } else if (k == CSI_SUN) {
                float c = pl_cl((u - (float)x * 0.02f) / (len - (float)x * 0.02f));
                f *= fm_exp2f(-2.2f * pl_pow(c, 2.2f)) * (1.0f + 0.004f * pl_s(31.416f * u) * (1.0f + 6.0f * c));
                w = 0.35f + 0.65f * pl_cl(c * 3.0f);
                j = PLT_FLU;
                at = 0.5f;
                rel = 0.03f;
                wet = 0.7f;
            } else if (k == CSI_RING) {                              /* the ringing in the ears before a bolt: it swells, then stops dead */
                f *= 2.0f;                                           /* (too high for the notes' 16 bits) */
                w = pl_pow(z, 2.2f);
                at = 0.01f;
                rel = 0.004f;
                j = PLT_SIN;
                wet = 0.15f;
            } else if (k == CSI_YOD) {                               /* the goat yodels: every note flips up an octave and back; his low half is thin */
                float q;
                f *= (1.0f + pl_cl(0.5f + 3.0f * pl_s(9.42478f * z))) * (1.0f + 0.01f * pl_s(44.0f * u));
                q = f * f * (1.0f / (520.0f * 520.0f));
                q *= q;
                w = pl_sqrt(q / (1.0f + q));
                at = 0.02f;
                rel = 0.03f;
                j = CSW_TALK;
                wet = 0.3f;
            } else if (k == CSI_SYL) {                               /* one held syllable. x: 0 flat; 1 scooped up from below, whined, wobbling, curled down; 2 clipped and dropped; 3 stressed */
                if (x == 1u)
                    f *= fm_exp2f((-3.0f + 9.0f * pl_ease(z / 0.22f) + 0.5f * pl_s(44.0f * u) * pl_ease((z - 0.25f) * 5.0f) - 2.5f * pl_ease((z - 0.78f) / 0.22f)) * (1.0f / 12.0f));
                else if (x == 2u)
                    f *= fm_exp2f((2.0f - 3.0f * pl_ease(z / 0.6f) - 2.0f * pl_ease((z - 0.7f) / 0.3f)) * (1.0f / 12.0f));
                else if (x == 3u)
                    f *= 1.0f + 0.08f * pl_ease(z * 5.0f) - 0.07f * pl_ease((z - 0.55f) / 0.45f);
                at = 0.04f;
                rel = 0.08f;
                j = x == 1u || x == 2u ? CSW_YELL : CSW_TALK;
                wet = 0.15f;
            } else if (k == CSI_SAG) {                               /* a struck note that sags. x: how far, in 1/10 of a semitone */
                f *= fm_exp2f((float)x * (-1.0f / 120.0f) * pl_ease(u / 1.8f));
                w = pl_e(u * (x > 20u ? 1.1f : 2.0f));
                at = 0.005f;
                rel = 0.1f;
                j = PLT_SIN;
                wet = 0.3f;
            } else {                                                 /* the goat strains */
                f = 70.0f + 60.0f * z * z + 4.0f * pl_s(106.8f * u);
                j = PLT_SAW;
                at = 0.2f;
                rel = 0.03f;
                w = 0.4f + 0.6f * z;
                wet = 0.25f;
            }
            e = pl_cl(u / at) * pl_ease((len - u) / rel) * w * v->g;
            v->p[0] = PL_OSC(pl_tmp, pl_wt[j], v->p[0], PL_INC(f), v->e, (e - v->e) * k1);
            v->e = e;
        }
        pl_mixin(pl_tmp, dry, wet);
    }
}
PL_ONCE void cs_key_hum(float T)                                          /* the Key's own voice: Do and Sol, low, breathing slowly, as bright as its light */
{
    static const float H[6][2] = {{108, 1}, {108.32f, 0.5f}, {162, 0.55f}, {216.2f, 0.35f}, {324, 0.16f}, {432.9f, 0.10f}};
    float to = cs_s.hum1, was = cs_s.hum, b = (0.85f + 0.15f * pl_s(2.827f * T)) * 0.85f, k;
    uint32_t i;
    if (cs_s.humt > CS_DT) {
        to = was + (to - was) * CS_DT / cs_s.humt;
        cs_s.humt -= CS_DT;
    }
    cs_s.hum = to;
    if (cs_s.semt > CS_DT) {
        cs_s.sem += (cs_s.sem1 - cs_s.sem) * CS_DT / cs_s.semt;
        cs_s.fif += (cs_s.fif1 - cs_s.fif) * CS_DT / cs_s.semt;
        cs_s.semt -= CS_DT;
    }
    if (was + to < 0.0001f)
        return;
    pl_clr();
    k = cs_s.sem > 0.0f ? fm_exp2f(cs_s.sem * (-1.0f / 12.0f)) : 1.0f;
    for (i = 0; i < 6u; i++) {
        float h = H[i][1] * (i == 2u || i == 4u ? cs_s.fif : 1.0f);
        cs_s.hp[i] = PL_OSC(pl_tmp, pl_wt[PLT_SIN], cs_s.hp[i], PL_INC(H[i][0] * k), was * b * h, (to - was) * b * h * (1.0f / (float)PL_B));
    }
    pl_mixin(pl_tmp, 1.0f, 0.5f);
}
/* a trumpet with a harmon mute, far off: a puff of air, then the lip finds the note from below; a valve between slurred notes; and most of the
 * feeling in how it lets go (cue5_v9.py: mute_trumpet) */
PL_ONCE void cs_trumpet(float T)
{
    static const float TAIL[6] = {0.50f, 0.62f, 0.85f, 0.16f, 0.80f, 0.85f}, FALL[6] = {-24, -260, -70, -35, -24, -70}, UP[4] = {0.055f, 0.09f, 0.035f, 0.02f}, LO[4] = {0, 0, 0.12f, 0.72f}, AIR[4] = {0.55f, 0.40f, 0.35f, 0};
    uint32_t how = cs_s.tx & 3u, end = cs_s.tx >> 2 & 7u, joined = cs_s.tx & 32u, h;
    float u = T + CS_DT - cs_s.ta, l = cs_s.tl, tail = TAIL[end % 6u], cent, e, up, z = joined ? 0.0f : pl_cl((u - l + 0.45f * tail) / tail), old, air, br, f, g0, g1;
    if (cs_s.ta <= 0.0f || (u > l + 1.2f && cs_s.te < 0.0002f))
        return;
    cent = how == 0u ? -120.0f * pl_e(u / 0.055f) * pl_c0s(22.6f * pl_min(u, 0.12f)) : how == 1u ? -125.0f * (1.0f - pl_ease(u / 0.26f)) - 30.0f * pl_e(u / 0.03f) : how == 2u ? -32.0f * pl_e(u / 0.028f) : -10.0f * pl_e(u / 0.025f);
    old = pl_max(u - 0.55f * l, 0.0f);
    if (end >= 4u)
        cent += 9.0f * pl_ease(old * 2.0f) * pl_s(32.0f * old);
    if (!joined)
        cent += FALL[end % 6u] * pl_pow(z, 1.7f);
    up = pl_ease(u / UP[how]);
    e = cs_s.tg * (0.86f + 0.14f * pl_ease(u / (0.3f * pl_max(l, 0.3f)))) * (1.0f - pl_min(0.5f, 0.27f * pl_max(0.0f, l - 0.4f)) * pl_ease((u - 0.3f * l) / (0.8f * l)));
    e *= LO[how] + (1.0f - LO[how]) * up;
    if (z > 0.0f) {
        e *= pl_pow(1.0f - pl_ease(z), 1.35f);
        if (end == 2u || end == 5u)
            e *= 1.0f - 0.45f * pl_ease(z * 1.6f) * (0.5f + 0.5f * pl_s(6.2831853f * (6.5f * u + 0.5f * u * u)));
    }
    g0 = cs_s.te;
    g1 = g0 + (e - g0) * 0.35f;                                       /* (4 ms) */
    cs_s.te = g1;
    cs_s.tleft += (g1 - cs_s.tleft) * 0.09f;                          /* the overtones follow the loudness, a moment behind */
    br = pl_max(0.02f, pl_min(1.1f, cs_s.tleft * (1.0f / (0.135f * 0.30f * 0.85f)) * (1.0f + 0.22f * pl_e(u * 20.0f))));
    f = cs_s.thz * fm_exp2f((cent + 4.0f * pl_s(5.0f * T) + 3.0f * pl_s(9.7f * T)) * (1.0f / 1200.0f));
    pl_clr();
    for (h = 1; h <= 9u; h++) {
        float q = f * (float)h, a = (q - 1500.0f) * (1.0f / 380.0f), b = (q - 2500.0f) * (1.0f / 480.0f), k;
        if (q > 5000.0f)
            break;
        k = (0.13f + 0.9f / (1.0f + a * a) + 0.85f / (1.0f + b * b)) * pl_pow((float)h, -0.3f) * pl_pow(br, 0.21f * (float)(h - 1u)) * 0.62f;
        k /= 1.0f + (q * (1.0f / 2900.0f)) * (q * (1.0f / 2900.0f));
        (void)PL_OSC(pl_tmp, pl_wt[PLT_SIN], cs_s.tph * h + h * h * 109051904u, PL_INC(f) * h, g0 * k, (g1 - g0) * k * (1.0f / (float)PL_B));
    }
    cs_s.tph += PL_INC(f) * PL_B;
    air = 0.019f * g1 + cs_s.tg * (0.050f * AIR[how] * pl_e(u / 0.03f) * pl_ease(u * 50.0f));
    if (!joined) {
        old = (u - l - 0.12f * tail) / (0.30f * tail);
        air += cs_s.tg * 0.034f * fm_expf(-old * old);
    }
    pl_band(cs_s.n[CS_NN - 1u].st, 1300.0f, 3800.0f, air * 1.4f, air * 1.4f);
    pl_mixin(pl_tmp, 1.0f, 1.25f / 0.30f);
}
PL_ONCE void cs_noises(float T)
{
    uint32_t i;
    for (i = 0; i < CS_NN - 1u; i++) {
        cs_noise *n = &cs_s.n[i];
        float u, z, g, lo = 30.0f, hi = 1000.0f, wet = 0.1f, l = n->len, s;
        if (n->t0 < 0.0f)
            continue;
        u = T - n->t0;
        if (u >= l) {
            n->t0 = -1.0f;
            continue;
        }
        u = pl_max(u, 0.0f);
        z = u / l;
        g = n->g;
        s = cs_win(z);
        pl_clr();
        switch (n->inst) {
        case CSI_TAP: lo = 900; hi = 6000; g *= pl_cl((u + 0.0015f) * 333.0f) * pl_e(u * 38.0f); wet = 0.25f; break;
        case CSI_SWISH: lo = 1600; hi = 5200; g *= s * pl_sqrt(s); wet = 0.3f; break;
        case CSI_STIR: s = pl_c0s(6.2831853f * u); lo = 1500; hi = 4600; g *= (0.55f + 0.45f * s * s) * pl_ease(u * 2.0f) * pl_ease((l - u) / 1.2f); wet = 0.2f; break;
        case CSI_SCRATCH: lo = 2600; hi = 10000; g *= s * s * 1.5f; break;
        case CSI_NOISE: hi = 1700; s = pl_cl(z * 1.25f); g *= s * pl_sqrt(s) * pl_cl((l - u) * 250.0f); wet = 0; break;
        case CSI_SEA: lo = 20; hi = n->hz * 1.25f; g *= (0.6f + 0.4f * pl_s(1.7f * u - 1.2f)) * pl_cl(u / cs_nib(n->x >> 4)) * pl_cl((l - u) / cs_nib(n->x & 15u)); break;
        case CSI_RUMBLE:                                             /* the earth moving: a low roar, and stone grinding on it in jerks */
            g *= pl_ease(u * 4.0f) * pl_ease((l - u) / 0.3f);
            s = cs_rnd((uint32_t)(T * 14.0f));
            pl_band(n->st, 20.0f, n->hz * 1.3f, g * 2.6f, g * 2.6f);
            {
                float k = g * 1.5f * (float)n->x * 0.05f * s * s;
                pl_band(cs_s.grit, 300.0f, 900.0f, k, k);
            }
            pl_mixin(pl_tmp, 1.0f, 0.35f);
            continue;
        case CSI_RAIN:
            g *= pl_cl(u / cs_nib(n->x >> 4)) * pl_cl((l - u) / cs_nib(n->x & 15u)) * (0.88f + 0.12f * pl_s(0.86f * u));
            lo = 500; hi = 6500; g *= 0.75f; wet = 0.08f;
            if (pl_rand() < 16.0f * CS_DT) {                         /* single drops on stone */
                s = pl_rand();
                cs_hit(900.0f + 1900.0f * pl_rand(), 0, 0, 120.0f + 100.0f * pl_rand(), s * s * 3.0f * g, 0);
            }
            break;
        case CSI_BREATH: hi = 500.0f + 1000.0f * s; g *= pl_pow(s, 1.6f) * (1.8f - 0.8f * z); wet = 0.5f; break;
        case CSI_WHOOSH: s = pl_abs(pl_c0s(u * 4.4f)); s = s * s * s; s *= s; lo = 300; hi = 500.0f + 1900.0f * s; g *= s * pl_ease(u / 0.6f) * pl_ease((l - u) * 2.0f); wet = 0.3f; break;
        case CSI_GULP: hi = 500.0f + 2100.0f * z; g *= pl_pow(z, 2.6f) * pl_cl((l - u) * 80.0f); wet = 0.35f; break;
        default: lo = 2600.0f - 700.0f * z; hi = 6500.0f - 1500.0f * z; g *= 1.7f * pl_cl(u / 0.035f) * (0.62f + 0.38f * pl_e(u * 9.0f)) * pl_ease((1.25f - u) / 0.75f); wet = 0.12f; break;      /* Meow hisses */
        }
        pl_band(n->st, lo, hi, g, g);
        pl_mixin(pl_tmp, 1.0f, wet);
    }
}
PL_ONCE void cs_thunder(float T)                                      /* torn noise in four bands, crumbling; near, a crack in front of it: many tiny snaps */
{
    static const float LO[4] = {35, 200, 450, 1500}, HI[4] = {240, 520, 1100, 6000}, RATE[4] = {1.2f, 2.6f, 4.2f, 9.0f}, FL[4] = {0.10f, 0.16f, 0.25f, 0.4f};
    static float st[4][3] PLAT_POOL;
    float any = cs_s.crack, k;
    uint32_t i, j;
    for (i = 0; i < 4u; i++)
        any += cs_s.th[i] + cs_s.ths[i];
    if (any < 0.0004f)
        return;
    pl_clr();
    for (i = 0; i < 4u; i++) {
        float d = cs_s.ths[i], m = pl_min(1.0f, CS_DT / pl_max(0.006f, cs_s.thf)), was = cs_s.th[i];
        cs_s.ths[i] -= d * m;
        cs_s.th[i] = (was + d * m) * fm_expf(-CS_DT * RATE[i] * 0.95f / pl_max(0.2f, cs_s.thk));
        cs_s.fl[i] += (pl_abs(pl_ns[i * 7u]) * 2.0f - cs_s.fl[i]) * FL[i];
        k = 0.35f + 0.65f * cs_s.fl[i];
        pl_band(st[i], LO[i], HI[i], was * k * 0.95f, cs_s.th[i] * k * 0.95f);
    }
    if (cs_s.crack > 0.0f) {
        float u = T - cs_s.born, a = (u - 0.10f) / 0.03f, b = (u - 0.27f) / 0.05f, d = 0.10f * fm_expf(-u * 7.0f) + 0.06f * fm_expf(-a * a) + 0.04f * fm_expf(-b * b);
        k = cs_s.crack * fm_expf(-u * 3.0f) * 1.6f;
        for (j = 0; j < PL_B; j++)
            if (pl_rand() < d)
                pl_tmp[j] += (pl_rand() - 0.5f) * 2.0f * k;
        if (u > 0.75f)
            cs_s.crack = 0.0f;
    }
    pl_mixin(pl_tmp, 1.0f, 0.55f);
}
PL_SUM float cs_speed(float T)                                        /* the record: 1, but while it runs down or picks up */
{
    float u;
    if (!cs_s.bend)
        return 1.0f;
    u = (T - cs_s.bend0) / cs_s.bendl;
    if (cs_s.up)
        return pl_min(1.0f, 0.25f + 0.75f * u);
    return pl_max(0.0f, 1.0f - u);
}
CS_FN void cs_make(void)
{
    float T = pl_time(), pk = 0.0f, g, dg, k, end = cs_end(), fade = pl_cl((end - T) * 2.0f), last[2];
    uint32_t i, r = pl_rnd;
    for (i = 0; i < PL_B; i++) {
        r ^= r << 13;
        r ^= r >> 17;
        r ^= r << 5;
        pl_ns[i] = (float)(int32_t)r * (1.732f / 2147483648.0f);
        pl_mx[i] = pl_sd[i] = 0.0f;
    }
    pl_rnd = r;
    cs_events(T, 0);
    cs_voices(T, cs_speed(T));
    cs_trumpet(T);
    cs_key_hum(T);
    if (cs_s.dull) {                                                 /* a wall closes between her and the hiss */
        k = pl_ease((T - cs_s.dull0) / cs_s.dulll);
        for (i = 0; i < PL_B; i++) {
            cs_s.lp[0] += (pl_mx[i] - cs_s.lp[0]) * 0.0714f;
            cs_s.lp[1] += (pl_sd[i] - cs_s.lp[1]) * 0.0714f;
            pl_mx[i] += (1.15f * cs_s.lp[0] - pl_mx[i]) * k;
            pl_sd[i] += (1.15f * cs_s.lp[1] - pl_sd[i]) * k;
        }
    }
    cs_noises(T);
    cs_thunder(T);
    pl_struck();
    if (cs_s.echo < 1.0f) {                                          /* after the last cut the echo dies fast */
        cs_s.hall *= cs_s.echo;
        if (cs_s.hall < 0.01f) {
            cs_no_echo();
            cs_s.hall = cs_s.echo = 1.0f;
        }
    }
    last[0] = pl_o[0][0] = pl_o[0][PL_B];
    last[1] = pl_o[1][0] = pl_o[1][PL_B];
    pl_hallk = PL_HALL * cs_s.hall;
    PLAT_FAR(pl_hall)(pl_o[0] + 1, pl_o[1] + 1);
    pl_hallk = PL_HALL;
    k = CS_LOUD[cs_on - 2u];
    for (i = 1; i <= PL_B; i++)
        pk = pl_max(pk, pl_max(pl_abs(pl_o[0][i]), pl_abs(pl_o[1][i])));
    pk *= k;
    g = pk > 0.84f ? 0.84f / pk : 1.0f;                              /* loud peaks are turned down as a whole, never bent */
    g = g < pl_lg ? g : pl_min(g, pl_lg + (1.0f - pl_lg) * 0.004f + 0.00001f);
    dg = (g - pl_lg) * (1.0f / 8.0f);
    for (i = 1; i <= PL_B; i++) {
        float m = (i < 8u ? pl_lg + dg * (float)i : g) * k * fade;
        pl_o[0][i] *= m;
        pl_o[1][i] *= m;
    }
    if (cs_s.cut) {                                                /* a cut: from where the sound stood to nothing in a millisecond, no click */
        for (i = 1; i <= PL_B; i++) {
            pl_o[0][i] += last[0] * (1.0f - (float)i * (1.0f / (float)PL_B));
            pl_o[1][i] += last[1] * (1.0f - (float)i * (1.0f / (float)PL_B));
        }
        cs_s.cut = 0;
    }
    pl_lg = g;
    pl_n++;
}
