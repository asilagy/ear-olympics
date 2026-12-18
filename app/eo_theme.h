/* SPDX-License-Identifier: MPL-2.0 */
/* Copyright (C) 2026 asilagy */
/* The intro theme, played from notes (app/eo_theme_data.h, made by app/gen_theme.py) instead of a recording.

   Four parts: a bright saw lead, short brass stabs (up to three notes at once), a low saw bass and a small kit (kick, snare, closed
   and open hat, crash). Each pitched note is a band-limited saw (polyBLEP), with an optional square and an optional second saw a few
   cents off, through a two-pole low-pass whose cutoff starts high and settles (the "bright then rounder" of a synth stab). The kit is
   a swept sine kick, a tone-and-noise snare and high-passed noise for the cymbals. The settings were tuned against the original
   recording (the V3 preview) with tools/theme_render.c and tools/theme_tune.py: the same notes, the same balance over time.

   No libc and no tables to fill in: exp, tan and 2^x are short approximations, good to well under a cent and a percent where it
   counts. The filters and the bends move every TH_CTL samples; everything else is per sample. eo_theme_next() returns one dry
   sample at 44.1 kHz and hands back what goes into the reverb (the game's own small reverb: no second one in RAM).

   Like the V3 preview, the music fades out from 8.20 s to 8.50 s, after the last chord has rung. eo_theme_halt() releases every
   note and centres the bends (the caller fades the output out over a few ms, as it did for the recording). */
#ifndef EO_THEME_H
#define EO_THEME_H
#include "eo_theme_data.h"

#define TH_SR 44100.0f
#define TH_CTL 32u                               /* the filters, bends and levels move every 32 samples (0.73 ms; 16 before 0.55.270) */
#define TH_GATE 0.002f                           /* a drum stops being worked out once it is 54 dB down (it was 80: a snare's noise ran
                                                    1.4 s after each hit, the crash 4 s, all of it far under the mix) */
#define TH_PV 12u                                /* pitched voices: 2 lead (a tail can ring under the next note), 6 brass, 4 bass
                                                    (the 16ths and their octave layer, each with a release still ringing) */
#define TH_SS 4u                                 /* a supersaw: up to 4 more saws around the first */
#define TH_DDEC 6u                               /* the bass delay keeps one sample in 6 (7,350 a second): its repeats are dark anyway */
#define TH_DN 2400u                              /* its longest time: 2,400 of those, 0.327 s (4.8 KB) */
#define TH_LDEC 3u                               /* the lead's delay keeps one sample in 3 (14,700 a second) */
#define TH_LDN 1600u                             /* its longest time: 0.109 s (3.2 KB) */
#define TH_MS(ms) ((uint32_t)(ms) * 441u / 10u)  /* ms to samples */
#define TH_FADE0 TH_MS(8200u)
#define TH_FADE1 TH_MS(8500u)

typedef struct {
    float att, sus, dec, rel;        /* attack (s), sustain level, decay to it (time constant, s), release (s, a straight line) */
    float fc, fenv, fdec, q;         /* cutoff (Hz), how far above it a note starts (x fc), how fast it settles (s), resonance */
    float gain, sq, det, track;      /* level; square mixed in; a second saw this many cents up (0: none); cutoff follows the key */
    float send;                      /* into the reverb */
    float hp;                        /* a gentle high-pass on the part (Hz; 0: none): less fundamental, more of the harmonics */
    float pw, pwm, pwr;              /* the pulse (sq): its width (0.5 square), how far a slow LFO moves it, the LFO's rate (Hz) */
    float detl;                      /* the second saw's level (the first saw is 1: one oscillator leads, the other colours) */
    float fatt, fvel;                /* the filter's bloom: how long it takes to open (s; 0: open at once), and how much velocity
                                        scales how far it opens (0: not at all, 1: fully) */
    float pe, ped, pvel;             /* the pitch settling: each note starts this many cents off (- below: a scoop up; + above: a fall
                                        down), settles with this time constant (s); how much velocity scales it (harder, wider) */
    float ssn, ssd, ssl;             /* a supersaw: how many more saws (0 to 4), spread out to this many cents, at this level each */
    float vib, vrate, vdel;          /* vibrato: depth (cents, 0: none), rate (Hz), and how long a note waits before it fades in (s) */
} th_part_t;

typedef struct {                     /* the bass's own effects: a delay and a sidechain duck */
    float dtime, dfb, dmix, dlp;     /* delay time (s), feedback, level of the repeats, their darkening (0..1, per kept sample) */
    float sck, scb, satt, srel;      /* how far a kick and a brass stab duck the bass (0..1), how fast it ducks and comes back (s) */
    float dlo, dhi;                  /* how much of a bass note goes into the delay: below G3, and from G3 up (the octave leaps) */
} th_bfx_t;

typedef struct {                     /* the lead's own colour and echo */
    float nfm, nlp;                  /* noise FM: how far filtered noise moves its pitch (a fraction: 0.003 is about 5 cents), how
                                        smooth that noise is (0..1, per sample) */
    float drive, crunch;             /* a soft clip: how hard it is driven, how much of it is mixed in (0: none) */
    float ltime, lfb, lmix, llp;     /* its delay: time (s), feedback, level of the repeats (0: off), their darkening */
} th_lfx_t;

typedef struct {                     /* the brass's chorus, after the Juno-60's: two short delays swept by one slow triangle in opposite
                                        directions (its left and right, summed here: the speaker is mono), darkened like its bucket brigade */
    float rate, cms, dms, mix, lp;   /* LFO (Hz), centre delay and sweep (ms), level of the swept copies (0: off), their low-pass (0..1) */
    float taps, rate2, dms2;         /* how many taps (2: the Juno; 3: an ensemble, spread a third of the LFO apart), and a faster
                                        shimmer on top: its rate (Hz) and sweep (ms) */
} th_cho_t;

typedef struct {
    float kf0, kf1, kfd, kdec, kclick, kgain;        /* kick: pitch from kf0 to kf1 Hz (at kfd per s), decay per s, click, level */
    float sf, sdec_t, stone, snf, snq, sdec_n, sgain; /* snare: tone Hz and decay, tone level, noise band centre and Q, its decay, level */
    float hf, hdec, hgain, odec, ogain;              /* hats: high-pass Hz, closed decay and level, open decay and level */
    float cf, cdec, cgain;                           /* crash: high-pass Hz, decay, level */
    float send;
    float tf0, tf1, tfd, tdec, tratio, tindex, tidec, tgain;   /* tom (key 45): a sine falling from tf0 to tf1 Hz (tfd per s),
                                        decay per s, phase-modulated by a sine at tratio x its pitch, index tindex fading at tidec per s, level */
    float clp0, clp1, clpd, cmet;    /* crash: a low-pass that closes as it rings, from clp0 to clp1 Hz at clpd per s (clpd 0: none);
                                        and a metallic tone under the noise (six detuned squares, the drum machines' cymbal), at this level */
} th_kit_t;

#define BRASS_GAIN 0.182f                /* (0.55.268: the chorus's level matched, then 3 dB down, as the owner asked) */
#define TOM_GAIN 1.0f
#define BASS_GAIN 0.880f                  /* (0.55.266: 2.5 dB up for the pulse; the held notes are turned down in the table) */
#ifdef EO_THEME_TUNE
#define TH_CONST                         /* tools/theme_render.c sets them from the command line */
#else
#define TH_CONST const
#endif

/* tuned against the V3 preview with tools/theme_tune.py (spectral match 3.26 dB, part balance 0.68 dB: docs/THEME.md) */
static TH_CONST th_part_t th_part[3] = {
    /*         att, sus, dec, rel, fc, fenv, fdec, q, gain, sq, det, track, send, hp, pw, pwm, pwr, detl, fatt, fvel, pe, ped, pvel */
    /* lead (0.55.269, the owner's pick, "M3"): the saw with a square under it (hollow: weak even harmonics, as the original's),
       a second saw 9 cents up at 0.8 (the original's slow beating), then noise FM, crunch and a 100 ms delay (th_lfx below) */
    /* lead  */ {0.003f, 1.334f, 0.37f, 0.03f, 6750.0f, 0.675f, 0.189f, 0.8392f, 0.4955f, 1.0f, 9.0f, 0.0f, 0.03496f, 0.0f,
                 0.5f, 0.0f, 0.0f, 0.8f, 0.0f, 0.0f, 0.0f, 0.02f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f},
    /* brass (0.55.264, by ear from the sound brief, not by the tuner): a saw leads, a pulse under it gives the fundamental and
       moves slowly (each voice at its own point of the LFO), a second saw 7 cents up at a third of the level; the filter starts at
       1.8 kHz, blooms to about 5 times that in 12 ms (more on a harder hit), and settles back over 150 ms; 10 ms attack, sustain
       75%, 60 ms release; each note scoops up 30 cents (up to 45 when hit hard) and lands in about 60 ms. Cutoff tracking is
       half the key, so high chords stay round */
    /* brass */ {0.010f, 0.75f, 0.18f, 0.06f, 1800.0f, 4.0f, 0.15f, 1.3f, BRASS_GAIN, 0.6f, 0.0f, 0.5f, 0.2832f, 100.0f,
                 0.5f, 0.2f, 1.7f, 0.35f, 0.012f, 0.6f, -30.0f, 0.02f, 0.5f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f},
    /* bass (0.55.265, by ear from the owner's description of the original): a short, punchy supersaw, five saws spread over 24
       cents; a pluck: the filter starts near 4.2 kHz and closes to 600 Hz in about 60 ms (tracking half the key), the level drops
       to 55% as fast; 2 ms attack, 25 ms release. Velocity (the accents) opens the filter further. Through its own delay and duck */
    /* bass  */ {0.002f, 0.55f, 0.06f, 0.025f, 600.0f, 6.0f, 0.06f, 1.6f, BASS_GAIN, 0.0f, 0.0f, 0.5f, 0.028f, 60.0f,
                 0.5f, 0.0f, 0.0f, 1.0f, 0.0f, 0.7f, 0.0f, 0.02f, 0.0f, 2.0f, 24.0f, 0.6f, 0.0f, 0.0f, 0.0f},
};
static TH_CONST th_kit_t th_kit = {230.0f, 80.84f, 70.53f, 10.7f, 0.15f, 0.8554f,
                                   295.2f, 17.01f, 0.5792f, 2030.0f, 0.705f, 6.614f, 1.581f,
                                   7000.0f, 25.54f, 0.1587f, 5.663f, 0.09699f,
                                   5000.0f, 2.3f, 0.422f, 0.1049f,
                                   /* tom: D4 falling to G2, a 0.35 s decay, an FM bite that fades in about 80 ms */
                                   294.0f, 98.0f, 6.0f, 2.9f, 1.5f, 2.5f, 12.0f, TOM_GAIN,
                                   /* crash (0.55.267, the owner's pick of three): a 1 s tail, from 5 kHz up, a metallic tone under the
                                      noise, and a low-pass closing from 12 to 2.5 kHz as it rings (its decay, high-pass and level above) */
                                   12000.0f, 2500.0f, 4.0f, 1.0f};
/* the bass's delay: a dotted eighth (3 sixteenths, 0.3114 s), three or four repeats, each darker; the octave leaps (G3 and up) go
   in fully and echo clearly, the deep notes only 40% (0.55.266); the duck: a kick takes the bass
   down by half (-6 dB), a brass stab by 30%, in 4 ms, and it swells back over about 120 ms: the bass breathes around the hits */
static TH_CONST th_bfx_t th_bfx = {0.31142f, 0.30f, 0.55f, 0.35f, 0.50f, 0.30f, 0.004f, 0.12f, 0.4f, 1.0f};
/* the brass's chorus (0.55.268, the owner's pick): the Juno's, pushed wide: chorus II's rate (0.86 Hz), centre 4.5 ms, swept 2.8 ms
   each way, the swept copies louder than the dry. (The owner also liked a six-saw unison and a three-tap ensemble on top of it:
   brass.ssn=4 ssd=28 ssl=0.6, cho.taps=3 rate2=6 dms2=0.35; left out for now because they cost up to 30 more oscillators) */
static TH_CONST th_cho_t th_cho = {0.86f, 4.5f, 2.8f, 1.4f, 0.55f, 2.0f, 0.0f, 0.0f};
/* the lead's colour (0.55.269): noise FM moving its pitch about 7 cents rms, smoothed to about 1 kHz (breath and grit); a soft
   clip driven 4x, 80% of it mixed in (crunch); a 100 ms delay, feedback 0.3, its repeats at 0.35 */
static TH_CONST th_lfx_t th_lfx = {0.025f, 0.15f, 4.0f, 0.8f, 0.1f, 0.3f, 0.35f, 0.5f};
static TH_CONST float th_out = 0.5083f;     /* the whole theme's level: the recording's loudness (SMP_GAIN is applied on top, as before) */
static TH_CONST float th_lim = 0.55f;    /* a peak limiter: no sample above this (-5.2 dBFS; it lets go over about 80 ms). When the hits
                                            land together (a stab, the snare, the kick and the bass) the peaks would reach -1.7 dBFS */

typedef struct {
    float ph, ph2, inc, inc2;            /* the saws' phases and steps (before the bend) */
    float a, ar, d, md, sus, r, rr;      /* attack ramp, decay to sustain, release */
    float fe, mfe, fcn;                  /* the filter envelope (and its step per TH_CTL samples), this note's cutoff */
    float ic1, ic2, a1, a2, a3, k;       /* the low-pass (a two-pole state-variable filter) */
    float lev;                           /* velocity x the part's level */
    float fa, mfa, vf;                   /* the filter's bloom (1 falling to 0: the filter opens as it falls), its step, the velocity's share */
    float pc, mpe, pm;                   /* the pitch settling: cents off now, the step it shrinks by, as a frequency ratio */
    float pwv;                           /* the pulse's width now */
    float sph[TH_SS], sr[TH_SS];         /* the supersaw's other saws: phases, and pitch against the first */
    float ds;                            /* how much of it goes into the bass delay */
    uint8_t ns;                          /* its supersaw's other saws (the part's, or none for the bass's quiet octave layer) */
    float va;                            /* its age (s), for the vibrato */
    float nz;                            /* the lead's noise FM, smoothed */
    uint32_t left;                       /* samples until the release starts */
    uint8_t on, part;
} th_voice_t;

typedef struct {                         /* one kit sound: its envelope and its filter */
    float e, m, v, e2, m2, ph, f, mf;
    float ic1, ic2, a1, a2, a3, k;
    float ph2;                           /* (the tom's modulator) */
    float lf, mlf, jc1, jc2, b1, b2, b3, bk;   /* (the crash's closing low-pass: its envelope, step, state and coefficients) */
} th_drum_t;

typedef struct {                         /* reading the packed notes (eo_th_s) in playing order */
    uint32_t pos, last;                  /* where in eo_th_s, the last note's time */
    uint8_t have;                        /* a note is waiting */
    uint16_t tt, tl;                     /* the waiting note: its time, length, key and velocity (part bits on top) */
    uint8_t tk, tv;
} th_it_t;

typedef struct {                         /* one note, as th_it_next gives it */
    uint32_t t, len, key, vel, part;
} th_n_t;

typedef struct {
    th_voice_t v[TH_PV];
    th_drum_t kick, snare, hat, ohat, crash, tom;
    float bm[3], vol[4];                 /* bend (as a frequency ratio) and level of each part, this TH_CTL block */
    float hpa[3], hpx[3], hpy[3];        /* each part's high-pass: its coefficient, last input and output */
    float lg;                            /* the limiter's gain */
    uint32_t n, ni, bi[3], vi[4], rng;   /* samples since the start, notes started, where each curve is */
    th_it_t it;                          /* the notes still to come */
    th_n_t nx;                           /* the next one (nxh: there is one) */
    uint8_t nxh;
    uint32_t steals;                     /* notes that had to take a voice still sounding (the host test wants none) */
    int16_t dbuf[TH_DN];                 /* the bass delay's line (x 8192), at one sample in TH_DDEC */
    uint32_t di, dn, dc;                 /* where in it, its length now, samples gathered for the next kept one */
    float dacc, dy0, dy1, dlpy;          /* their sum, the last two repeats read (to join them smoothly), the darkened feedback */
    float dk, dkt;                       /* the duck: how far down the bass is now, and where it is heading */
    int16_t lbuf[TH_LDN];                /* the lead's delay line (x 8192), one sample in TH_LDEC */
    uint32_t li, ln, lc;
    float lacc, ly0, ly1, llpy;
    float mph[6];                        /* the crash's metallic squares */
    float cbuf[512], cph, cph2, clp;     /* the chorus: its line (11.6 ms), the LFOs' phases, the darkened copies */
    float cd[3], cdd[3];                 /* each tap's delay (samples) and its step per sample (the sweep is worked out every TH_CTL) */
    uint32_t ci;
    float vs[4];                         /* each part's level, glided (about 8 ms), so the drawn swells move without steps */
    uint8_t run, halt;
} eo_theme_t;

static const uint16_t *const th_bt[3] = {eo_th_bt0, eo_th_bt1, eo_th_bt2};
static const int16_t *const th_bv[3] = {eo_th_bv0, eo_th_bv1, eo_th_bv2};
static const uint16_t th_bn[3] = {EO_TH_BN0, EO_TH_BN1, EO_TH_BN2};
static const uint16_t *const th_vt[4] = {eo_th_vt0, eo_th_vt1, eo_th_vt2, eo_th_vt3};
static const uint8_t *const th_vv[4] = {eo_th_vv0, eo_th_vv1, eo_th_vv2, eo_th_vv3};
static const uint16_t th_vn[4] = {EO_TH_VN0, EO_TH_VN1, EO_TH_VN2, EO_TH_VN3};

static float th_mul(float rate)          /* exp(-rate / SR): a decay's step per sample (rate per second); x is tiny, so 1/(1+x+x^2/2) */
{
    float x = rate / TH_SR;
    return 1.0f / (1.0f + x + 0.5f * x * x);
}

static float th_exp2(float x)            /* 2^x, to about 1e-7 */
{
    int32_t i = (int32_t)x;
    float f, p;
    if ((float)i > x)
        i--;
    f = x - (float)i;
    p = 1.0f + f * (0.6931472f + f * (0.2402265f + f * (0.0555041f + f * 0.0096181f)));
    while (i > 0) {
        p *= 2.0f;
        i--;
    }
    while (i < 0) {
        p *= 0.5f;
        i++;
    }
    return p;
}

static inline __attribute__((always_inline)) float th_sin(float x)             /* sin(2 pi x) for x in 0..1: a parabola, refined (about 0.1% off) */
{
    float u = 2.0f * x - 1.0f, y = 4.0f * u * (1.0f - (u < 0.0f ? -u : u));
    y = 0.225f * (y * (y < 0.0f ? -y : y) - y) + y;
    return -y;
}

static void th_svf_set(float fc, float q, float *a1, float *a2, float *a3, float *k)   /* a two-pole filter's coefficients */
{
    float y, g;
    if (fc < 20.0f)
        fc = 20.0f;
    if (fc > 0.24f * TH_SR)
        fc = 0.24f * TH_SR;
    y = 3.14159265f * fc / TH_SR;
    g = y * (15.0f - y * y) / (15.0f - 6.0f * y * y);   /* tan(y), within 0.1% up to a quarter of the sample rate */
    *k = 1.0f / q;
    *a1 = 1.0f / (1.0f + g * (g + *k));
    *a2 = g * *a1;
    *a3 = g * *a2;
}

/* one sample through the filter; mode 0 low-pass, 1 band-pass, 2 high-pass */
static inline __attribute__((always_inline)) float th_svf(float x, float *ic1, float *ic2, float a1, float a2, float a3, float k, uint32_t mode)
{
    float v3 = x - *ic2, v1 = a1 * *ic1 + a2 * v3, v2 = *ic2 + a2 * *ic1 + a3 * v3;
    *ic1 = 2.0f * v1 - *ic1;
    *ic2 = 2.0f * v2 - *ic2;
    return mode == 0u ? v2 : mode == 1u ? v1 : x - k * v1 - v2;
}

static inline __attribute__((always_inline)) float th_blep(float t, float dt)  /* the band-limiting fix-up near a saw's jump */
{
    if (t < dt) {
        t /= dt;
        return t + t - t * t - 1.0f;
    }
    if (t > 1.0f - dt) {
        t = (t - 1.0f) / dt;
        return t * t + t + t + 1.0f;
    }
    return 0.0f;
}

static inline __attribute__((always_inline)) float th_noise(eo_theme_t *th)
{
    uint32_t s = th->rng;
    s ^= s << 13;
    s ^= s >> 17;
    s ^= s << 5;
    th->rng = s;
    return (float)(int32_t)s * (1.0f / 2147483648.0f);
}

static uint32_t th_num(th_it_t *it)     /* a packed number: one byte, or 255 then two (little-endian) */
{
    uint32_t v = eo_th_s[it->pos++];
    if (v == 255u) {
        v = (uint32_t)eo_th_s[it->pos] | ((uint32_t)eo_th_s[it->pos + 1u] << 8);
        it->pos += 2u;
    }
    return v;
}

static void th_it_table(th_it_t *it)     /* read the next table note, if any */
{
    it->have = 0;
    if (it->pos >= EO_TH_BYTES)
        return;
    it->last += th_num(it);
    it->tt = (uint16_t)it->last;
    it->tk = eo_th_s[it->pos++];
    it->tv = eo_th_s[it->pos++];
    it->tl = (it->tk >> 7) && (it->tv >> 7) ? 0u : (uint16_t)th_num(it);   /* (a drum hit, part 3, has no length) */
    it->have = 1;
}

static void th_it_start(th_it_t *it)
{
    it->pos = 0;
    it->last = 0;
    th_it_table(it);
}

/* the next note in playing order; 0 when there are no more */
static uint32_t th_it_next(th_it_t *it, th_n_t *n)
{
    if (!it->have)
        return 0;
    n->t = it->tt;
    n->len = it->tl;
    n->key = it->tk & 127u;
    n->vel = it->tv & 127u;
    n->part = ((uint32_t)(it->tk >> 7) << 1) | (uint32_t)(it->tv >> 7);
    th_it_table(it);
    return 1;
}

static void eo_theme_start(eo_theme_t *th)
{
    uint8_t *p = (uint8_t *)th;
    uint32_t i;
    for (i = 0; i < sizeof *th; i++)
        p[i] = 0;
    th->rng = 22222u;
    th->lg = 1.0f;
    th_it_start(&th->it);
    th->nxh = (uint8_t)th_it_next(&th->it, &th->nx);
    th->dn = (uint32_t)(th_bfx.dtime * (TH_SR / (float)TH_DDEC) + 0.5f);
    if (th->dn < 1u)
        th->dn = 1u;
    if (th->dn > TH_DN)
        th->dn = TH_DN;
    th->ln = (uint32_t)(th_lfx.ltime * (TH_SR / (float)TH_LDEC) + 0.5f);
    if (th->ln < 1u)
        th->ln = 1u;
    if (th->ln > TH_LDN)
        th->ln = TH_LDN;
    for (i = 0; i < 3u; i++) {
        th->bm[i] = 1.0f;
        th->hpa[i] = 1.0f / (1.0f + 6.2831853f * th_part[i].hp / TH_SR);
    }
    th->run = 1;
}

static void eo_theme_halt(eo_theme_t *th)   /* an early stop: every note goes into its release, the bends go back to the middle */
{
    uint32_t i;
    th->halt = 1;
    for (i = 0; i < TH_PV; i++)
        th->v[i].left = 0;
    for (i = 0; i < 3u; i++)
        th->bm[i] = 1.0f;
}

static inline __attribute__((always_inline)) float th_cents(float c)           /* a few cents as a frequency ratio: 2^(c/1200), to 0.01 cent for |c| under 60 */
{
    float x = c * (0.6931472f / 1200.0f);
    return 1.0f + x * (1.0f + 0.5f * x);
}

static void th_note(eo_theme_t *th, uint32_t part, uint32_t key, uint32_t vel, uint32_t len)
{
    static const uint8_t lo[3] = {0, 2, 8}, hi[3] = {2, 8, 12};
    const th_part_t *P = &th_part[part];
    th_voice_t *v = 0;
    uint32_t i;
    float quiet = 9.0f;
    for (i = lo[part]; i < hi[part]; i++) {   /* a free voice; else the quietest one in its release; else the first */
        th_voice_t *w = &th->v[i];
        if (!w->on) {
            v = w;
            break;
        }
        if (!w->left && w->r < quiet) {
            quiet = w->r;
            v = w;
        }
    }
    if (!v)
        v = &th->v[lo[part]];
    if (v->on)
        th->steals++;
    v->part = (uint8_t)part;
    v->inc = 440.0f * th_exp2(((float)key - 69.0f) / 12.0f) / TH_SR;
    v->inc2 = v->inc * th_exp2(P->det / 1200.0f);
    v->ph = 0.0f;
    v->ph2 = 0.37f;
    v->a = P->att > 0.0f ? 0.0f : 1.0f;
    v->ar = P->att > 0.0f ? 1.0f / (P->att * TH_SR) : 1.0f;
    v->d = 1.0f;
    v->md = th_mul(1.0f / P->dec);
    v->sus = P->sus;
    v->r = 1.0f;
    v->rr = 1.0f / (P->rel * TH_SR);
    v->fe = 1.0f;
    v->mfe = th_mul((float)TH_CTL / P->fdec);
    v->fa = P->fatt > 0.0f ? 1.0f : 0.0f;    /* (no bloom: the filter starts wide open, as before) */
    v->mfa = P->fatt > 0.0f ? th_mul((float)TH_CTL / P->fatt) : 1.0f;
    v->vf = 1.0f - P->fvel + P->fvel * (float)vel / 127.0f;
    v->fcn = P->fc * th_exp2(((float)key - 60.0f) / 12.0f * P->track);
    v->ic1 = v->ic2 = 0.0f;
    th_svf_set(v->fcn * (1.0f + P->fenv * v->vf * (1.0f - v->fa)), P->q, &v->a1, &v->a2, &v->a3, &v->k);
    v->pc = P->pe * (1.0f + P->pvel * (float)vel / 127.0f);   /* every note, chord or not, gets its own scoop */
    v->mpe = th_mul((float)TH_CTL / P->ped);
    v->pm = th_cents(v->pc);
    v->pwv = P->pw;
    v->va = 0.0f;
    v->ns = (uint8_t)(part == 2u && vel < 60u ? 0u : (uint32_t)P->ssn);   /* (the octave layer is quiet: one saw is enough) */
    v->ds = part == 2u ? (key >= 55u ? th_bfx.dhi : th_bfx.dlo) : 0.0f;
    {   /* the supersaw's other saws: two further out, two closer in, not quite symmetric (so they never beat in step) */
        static const float off[TH_SS] = {-1.0f, 1.0f, -0.45f, 0.55f}, ph0[TH_SS] = {0.13f, 0.61f, 0.37f, 0.89f};
        for (i = 0; i < TH_SS; i++) {
            v->sr[i] = th_cents(P->ssd * off[i]);
            v->sph[i] = ph0[i];
        }
    }
    if (part == 1u && th->dkt < th_bfx.scb)   /* a brass stab ducks the bass */
        th->dkt = th_bfx.scb;
    v->lev = (float)vel / 127.0f * P->gain;
    v->left = TH_MS(len);
    v->on = 1;
}

static void th_drum(eo_theme_t *th, uint32_t key, uint32_t vel)
{
    const th_kit_t *K = &th_kit;
    float g = (float)vel / 127.0f;
    th_drum_t *d;
    if (key == 36u) {
        if (th->dkt < th_bfx.sck)        /* the kick ducks the bass */
            th->dkt = th_bfx.sck;
        d = &th->kick;
        d->v = g * K->kgain;
        d->e = 1.0f;
        d->m = th_mul(K->kdec);
        d->e2 = K->kclick;
        d->m2 = th_mul(600.0f);
        d->f = 1.0f;                     /* the pitch sweep's envelope */
        d->mf = th_mul(K->kfd);
        d->ph = 0.0f;
    } else if (key == 38u) {
        d = &th->snare;
        d->v = g * K->sgain;
        d->e = K->stone;                 /* the tone */
        d->m = th_mul(K->sdec_t);
        d->e2 = 1.0f;                    /* the noise */
        d->m2 = th_mul(K->sdec_n);
        d->ph = 0.0f;
        th_svf_set(K->snf, K->snq, &d->a1, &d->a2, &d->a3, &d->k);
    } else if (key == 42u || key == 44u) {
        d = &th->hat;
        d->v = g * K->hgain;
        d->e = 1.0f;
        d->m = th_mul(K->hdec);
        th_svf_set(K->hf, 0.707f, &d->a1, &d->a2, &d->a3, &d->k);
        th->ohat.m = th_mul(400.0f);     /* a closed hat chokes the open one (as on a real kit, and in General MIDI) */
    } else if (key == 46u) {
        d = &th->ohat;
        d->v = g * K->ogain;
        d->e = 1.0f;
        d->m = th_mul(K->odec);
        th_svf_set(K->hf, 0.707f, &d->a1, &d->a2, &d->a3, &d->k);
    } else if (key == 45u) {             /* the tom: the opening, where the slide was */
        d = &th->tom;
        d->v = g * K->tgain;
        d->e = 1.0f;
        d->m = th_mul(K->tdec);
        d->e2 = K->tindex * (1.0f / 6.2831853f);   /* the index in cycles */
        d->m2 = th_mul(K->tidec);
        d->f = 1.0f;
        d->mf = th_mul(K->tfd);
        d->ph = 0.0f;
        d->ph2 = 0.0f;
    } else if (key == 49u) {
        d = &th->crash;
        d->v = g * K->cgain;
        d->e = 1.0f;
        d->m = th_mul(K->cdec);
        th_svf_set(K->cf, 0.707f, &d->a1, &d->a2, &d->a3, &d->k);
        d->lf = 1.0f;
        d->mlf = th_mul((float)TH_CTL * K->clpd);
        th_svf_set(K->clp0, 0.707f, &d->b1, &d->b2, &d->b3, &d->bk);
    }
}

static void th_control(eo_theme_t *th)   /* every TH_CTL samples: the curves, then each voice's cutoff */
{
    float tms = (float)th->n * (1.0f / 44.1f);
    uint32_t p, i;
    for (p = 0; p < 4u; p++) {           /* the levels: a step curve, squared like a mixer's fader */
        float x;
        while (th->vi[p] + 1u < th_vn[p] && (float)th_vt[p][th->vi[p] + 1u] <= tms)
            th->vi[p]++;
        x = (float)th_vv[p][th->vi[p]] / 127.0f;
        th->vol[p] = x * x;
    }
    for (p = 0; p < 3u && !th->halt; p++) {   /* the bends: a straight line between points (after a halt they stay in the middle) */
        const uint16_t *t = th_bt[p];
        const int16_t *b = th_bv[p];
        uint32_t j;
        float c;
        while (th->bi[p] + 1u < th_bn[p] && (float)t[th->bi[p] + 1u] <= tms)
            th->bi[p]++;
        j = th->bi[p];
        c = (float)b[j];
        if (j + 1u < th_bn[p] && t[j + 1u] > t[j])
            c += (float)(b[j + 1u] - b[j]) * (tms - (float)t[j]) / (float)(t[j + 1u] - t[j]);
        th->bm[p] = th_exp2(c / 1200.0f);
    }
    if (th_cho.mix > 0.0f) {             /* the chorus's sweep, for the end of this block: the taps glide there sample by sample */
        const th_cho_t *C = &th_cho;
        uint32_t k, nt = C->taps > 2.5f ? 3u : 2u;
        th->cph += C->rate * ((float)TH_CTL / TH_SR);
        if (th->cph >= 1.0f)
            th->cph -= 1.0f;
        th->cph2 += C->rate2 * ((float)TH_CTL / TH_SR);
        if (th->cph2 >= 1.0f)
            th->cph2 -= 1.0f;
        for (k = 0; k < nt; k++) {       /* each tap at its own point of the LFOs (2: opposite, as the Juno's left and right) */
            float o = (float)k / (float)nt, p = th->cph + o, d;
            if (p >= 1.0f)
                p -= 1.0f;
            d = C->cms + (4.0f * (p < 0.5f ? p : 1.0f - p) - 1.0f) * C->dms;
            if (C->dms2 > 0.0f) {
                float p2 = th->cph2 + o;
                if (p2 >= 1.0f)
                    p2 -= 1.0f;
                d += th_sin(p2) * C->dms2;
            }
            d *= TH_SR / 1000.0f;
            if (th->n == 0u)
                th->cd[k] = d;
            th->cdd[k] = (d - th->cd[k]) * (1.0f / (float)TH_CTL);
        }
    }
    if (th->crash.e > TH_GATE && th_kit.clpd > 0.0f) {   /* the crash's low-pass closes as it rings */
        th_drum_t *d = &th->crash;
        th_svf_set(th_kit.clp1 + (th_kit.clp0 - th_kit.clp1) * d->lf, 0.707f, &d->b1, &d->b2, &d->b3, &d->bk);
        d->lf *= d->mlf;
    }
    for (i = 0; i < TH_PV; i++) {
        th_voice_t *v = &th->v[i];
        if (v->on) {
            const th_part_t *P = &th_part[v->part];
            th_svf_set(v->fcn * (1.0f + P->fenv * v->vf * v->fe * (1.0f - v->fa)), P->q, &v->a1, &v->a2, &v->a3, &v->k);
            v->fe *= v->mfe;             /* (the bloom: fa falls from 1, opening the filter, while fe slowly closes it again) */
            v->fa *= v->mfa;
            v->va += (float)TH_CTL / TH_SR;
            if (v->pc != 0.0f || P->vib > 0.0f) {   /* the pitch settling onto the note, and the vibrato */
                float c = 0.0f;
                v->pc *= v->mpe;
                if (v->pc < 0.05f && v->pc > -0.05f)
                    v->pc = 0.0f;
                if (P->vib > 0.0f && v->va > P->vdel) {
                    float g = (v->va - P->vdel) * (1.0f / 0.15f), ph = v->va * P->vrate;   /* (fades in over 0.15 s) */
                    ph -= (float)(int32_t)ph;
                    c = P->vib * (g > 1.0f ? 1.0f : g) * th_sin(ph);
                }
                v->pm = th_cents(v->pc + c);
            }
            if (P->pwm > 0.0f) {         /* the pulse's width: one slow LFO for the part, each voice at its own point of it,
                                            so the stabs never sound quite the same twice */
                float lp = tms * 0.001f * P->pwr + 0.29f * (float)i;
                lp -= (float)(int32_t)lp;
                v->pwv = P->pw + P->pwm * th_sin(lp);
            }
        }
    }
}

/* one sample (44.1 kHz); *send gets what goes into the reverb. When the theme is over, run is 0 and it returns 0 */
static float eo_theme_next(eo_theme_t *th, float *send)
{
    const th_kit_t *K = &th_kit;
    float part[4] = {0.0f, 0.0f, 0.0f, 0.0f}, out = 0.0f, rs = 0.0f, fade = 1.0f, din = 0.0f;
    uint32_t i;
    *send = 0.0f;
    if (!th->run)
        return 0.0f;
    if (th->n >= TH_FADE1) {
        th->run = 0;
        return 0.0f;
    }
    while (!th->halt && th->nxh && TH_MS(th->nx.t) <= th->n) {   /* the notes that start now */
        if (th->nx.part == 3u)
            th_drum(th, th->nx.key, th->nx.vel);
        else
            th_note(th, th->nx.part, th->nx.key, th->nx.vel, th->nx.len);
        th->ni++;
        th->nxh = (uint8_t)th_it_next(&th->it, &th->nx);
    }
    if ((th->n % TH_CTL) == 0u)
        th_control(th);
    for (i = 0; i < TH_PV; i++) {
        th_voice_t *v = &th->v[i];
        const th_part_t *P;
        float dt, x, env, jf;
        if (!v->on)
            continue;
        P = &th_part[v->part];
        if (v->part == 0u && th_lfx.nfm > 0.0f) {   /* the lead's noise FM: a little smoothed noise on its pitch */
            v->nz += th_lfx.nlp * (th_noise(th) - v->nz);
            jf = 1.0f + th_lfx.nfm * v->nz;
        } else {
            jf = 1.0f;
        }
        dt = v->inc * th->bm[v->part] * v->pm * jf;
        v->ph += dt;
        if (v->ph >= 1.0f)
            v->ph -= 1.0f;
        x = 2.0f * v->ph - 1.0f - th_blep(v->ph, dt);
        if (P->sq > 0.0f) {              /* a pulse: a saw minus the same saw part of a cycle on */
            float h = v->ph + v->pwv;      /* (width pwv: a square at 0.5) */
            if (h >= 1.0f)
                h -= 1.0f;
            x += P->sq * (x - (2.0f * h - 1.0f - th_blep(h, dt)));
        }
        if (P->det > 0.0f) {             /* the second saw, a few cents up */
            float dt2 = v->inc2 * th->bm[v->part] * v->pm * jf;
            v->ph2 += dt2;
            if (v->ph2 >= 1.0f)
                v->ph2 -= 1.0f;
            x += P->detl * (2.0f * v->ph2 - 1.0f - th_blep(v->ph2, dt2));
        }
        if (v->ns) {                     /* the supersaw's other saws */
            uint32_t k, ns = v->ns;
            for (k = 0; k < ns && k < TH_SS; k++) {
                float d2 = dt * v->sr[k];
                v->sph[k] += d2;
                if (v->sph[k] >= 1.0f)
                    v->sph[k] -= 1.0f;
                x += P->ssl * (2.0f * v->sph[k] - 1.0f - th_blep(v->sph[k], d2));
            }
        }
        x = th_svf(x, &v->ic1, &v->ic2, v->a1, v->a2, v->a3, v->k, 0u);
        if (v->a < 1.0f) {
            v->a += v->ar;
            if (v->a > 1.0f)
                v->a = 1.0f;
        }
        env = v->a * (v->sus + (1.0f - v->sus) * v->d);
        v->d *= v->md;
        if (v->left) {
            v->left--;
        } else {
            v->r -= v->rr;
            if (v->r <= 0.0f) {
                v->on = 0;
                continue;
            }
            env *= v->r;
        }
        x *= env * v->lev;
        part[v->part] += x;
        din += x * v->ds;
    }
    {   /* the kit */
        th_drum_t *d = &th->kick;
        float dr = 0.0f;
        if (d->e > TH_GATE) {
            float f = K->kf1 + (K->kf0 - K->kf1) * d->f;
            d->f *= d->mf;
            d->ph += f / TH_SR;
            if (d->ph >= 1.0f)
                d->ph -= 1.0f;
            dr += (th_sin(d->ph) * d->e + d->e2 * th_noise(th)) * d->v;
            d->e *= d->m;
            d->e2 *= d->m2;
        }
        d = &th->snare;
        if (d->e2 > TH_GATE) {
            float nz = th_svf(th_noise(th), &d->ic1, &d->ic2, d->a1, d->a2, d->a3, d->k, 1u);
            d->ph += K->sf / TH_SR;
            if (d->ph >= 1.0f)
                d->ph -= 1.0f;
            dr += (th_sin(d->ph) * d->e + nz * d->e2) * d->v;
            d->e *= d->m;
            d->e2 *= d->m2;
        }
        d = &th->hat;
        if (d->e > TH_GATE) {
            dr += th_svf(th_noise(th), &d->ic1, &d->ic2, d->a1, d->a2, d->a3, d->k, 2u) * d->e * d->v;
            d->e *= d->m;
        }
        d = &th->ohat;
        if (d->e > TH_GATE) {
            dr += th_svf(th_noise(th), &d->ic1, &d->ic2, d->a1, d->a2, d->a3, d->k, 2u) * d->e * d->v;
            d->e *= d->m;
        }
        d = &th->tom;
        if (d->e > TH_GATE) {            /* the tom: two sines, the second bending the first's phase (FM), both falling in pitch */
            float f = K->tf1 + (K->tf0 - K->tf1) * d->f, y;
            d->f *= d->mf;
            d->ph2 += f * K->tratio / TH_SR;
            if (d->ph2 >= 1.0f)
                d->ph2 -= 1.0f;
            d->ph += f / TH_SR;
            if (d->ph >= 1.0f)
                d->ph -= 1.0f;
            y = d->ph + d->e2 * th_sin(d->ph2);
            y -= (float)(int32_t)y;
            if (y < 0.0f)
                y += 1.0f;
            dr += th_sin(y) * d->e * d->v;
            d->e *= d->m;
            d->e2 *= d->m2;
        }
        d = &th->crash;
        if (d->e > TH_GATE) {
            float c = th_noise(th);
            if (K->cmet > 0.0f) {        /* three squares at a cymbal's odd ratios (the 808's), summed under the noise */
                static const float mf[3] = {205.3f / TH_SR, 369.6f / TH_SR, 540.0f / TH_SR};   /* (three of the 808's six, 0.55.270) */
                float m = 0.0f;
                uint32_t q;
                for (q = 0; q < 3u; q++) {
                    th->mph[q] += mf[q];
                    if (th->mph[q] >= 1.0f)
                        th->mph[q] -= 1.0f;
                    m += th->mph[q] < 0.5f ? 1.0f : -1.0f;
                }
                c += K->cmet * m * (1.0f / 3.0f);
            }
            c = th_svf(c, &d->ic1, &d->ic2, d->a1, d->a2, d->a3, d->k, 2u);
            if (K->clpd > 0.0f)
                c = th_svf(c, &d->jc1, &d->jc2, d->b1, d->b2, d->b3, d->bk, 0u);
            dr += c * d->e * d->v;
            d->e *= d->m;
        }
        part[3] = dr;
    }
    for (i = 0; i < 3u; i++) {
        if (th_part[i].hp > 0.0f) {      /* (a one-pole high-pass) */
            float y = th->hpa[i] * (th->hpy[i] + part[i] - th->hpx[i]);
            th->hpx[i] = part[i];
            th->hpy[i] = y;
            part[i] = y;
        }
    }
    if (th_lfx.crunch > 0.0f) {          /* the lead's crunch: a soft clip (symmetric: it adds odd harmonics only, so it stays hollow) */
        float c = part[0] * th_lfx.drive;
        part[0] += th_lfx.crunch * (c / (1.0f + (c < 0.0f ? -c : c)) / th_lfx.drive - part[0]);
    }
    if (th_lfx.lmix > 0.0f) {            /* the lead's delay */
        const th_lfx_t *L = &th_lfx;
        float y;
        th->lacc += part[0];
        if (++th->lc >= TH_LDEC) {
            float in = th->lacc * (1.0f / (float)TH_LDEC), w;
            th->lacc = 0.0f;
            th->lc = 0;
            th->ly0 = th->ly1;
            th->ly1 = (float)th->lbuf[th->li] * (1.0f / 8192.0f);
            th->llpy += L->llp * (th->ly1 - th->llpy);
            w = (in + L->lfb * th->llpy) * 8192.0f;
            th->lbuf[th->li] = (int16_t)(w > 32767.0f ? 32767.0f : w < -32768.0f ? -32768.0f : w);
            if (++th->li >= th->ln)
                th->li = 0;
        }
        y = th->ly0 + (th->ly1 - th->ly0) * (float)th->lc * (1.0f / (float)TH_LDEC);
        part[0] += L->lmix * y;
    }
    if (th_cho.mix > 0.0f) {             /* the brass's chorus */
        const th_cho_t *C = &th_cho;
        float w = 0.0f;
        uint32_t k, nt = C->taps > 2.5f ? 3u : 2u;
        th->cbuf[th->ci] = part[1];
        for (k = 0; k < nt; k++) {       /* the taps: each delay glides to where th_control put it */
            float d = th->cd[k] += th->cdd[k], f;
            int32_t j = (int32_t)d;
            f = d - (float)j;
            j = (int32_t)th->ci - j;
            w += th->cbuf[(uint32_t)j & 511u] * (1.0f - f) + th->cbuf[(uint32_t)(j - 1) & 511u] * f;
        }
        th->ci = (th->ci + 1u) & 511u;
        th->clp += C->lp * (w / (float)nt - th->clp);
        part[1] += C->mix * th->clp;
    }
    {   /* the bass's delay, then the duck over both */
        const th_bfx_t *X = &th_bfx;
        float y;
        th->dacc += din;
        if (++th->dc >= TH_DDEC) {       /* a kept sample: read the repeat, write the input plus the darkened repeat */
            float in = th->dacc * (1.0f / (float)TH_DDEC), w;
            th->dacc = 0.0f;
            th->dc = 0;
            th->dy0 = th->dy1;
            th->dy1 = (float)th->dbuf[th->di] * (1.0f / 8192.0f);
            th->dlpy += X->dlp * (th->dy1 - th->dlpy);
            w = (in + X->dfb * th->dlpy) * 8192.0f;
            th->dbuf[th->di] = (int16_t)(w > 32767.0f ? 32767.0f : w < -32768.0f ? -32768.0f : w);
            if (++th->di >= th->dn)
                th->di = 0;
        }
        y = th->dy0 + (th->dy1 - th->dy0) * (float)th->dc * (1.0f / (float)TH_DDEC);
        th->dk += (th->dkt - th->dk) * (1.0f / (X->satt * TH_SR));
        th->dkt *= th->dk >= th->dkt - 0.01f ? th_mul(1.0f / X->srel) : 1.0f;   /* (it lets go once it is down) */
        part[2] = (part[2] + X->dmix * y) * (1.0f - th->dk);
    }
    for (i = 0; i < 4u; i++) {
        float s;
        th->vs[i] += (th->vol[i] - th->vs[i]) * (th->n < TH_CTL ? 1.0f : (1.0f / (0.008f * TH_SR)));
        s = part[i] * th->vs[i];
        out += s;
        rs += s * (i < 3u ? th_part[i].send : K->send);
    }
    if (th->n >= TH_FADE0)
        fade = 1.0f - (float)(th->n - TH_FADE0) / (float)(TH_FADE1 - TH_FADE0);
    th->n++;
    out *= th_out;
    {   /* the limiter: a peak over th_lim turns the gain down at once (so that peak is exactly th_lim), then it comes back up */
        float a = out < 0.0f ? -out : out;
        if (a * th->lg > th_lim)
            th->lg = th_lim / a;
        else
            th->lg += (1.0f - th->lg) * (1.0f / (0.08f * TH_SR));
    }
    *send = rs * th_out * th->lg * fade;
    return out * th->lg * fade;
}
#endif
