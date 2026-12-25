/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 asilagy */
/* Wrong Note's sounds: the office beat (a thump on the desk, a stapler, a typewriter, shuffled paper, a round bass on the
 * root and the carriage-return bell) and the melody's own instrument, an electric piano whose notes ring into each other.
 * Included into app.c with the other voices, before the render. The 1 kHz tick counts the hits up (wn_beat_tick in
 * eo_wn_game.h); the render hears each new count. DRAFT: every number is a first guess, to be judged by ear. */
enum { WS_THUMP, WS_STAPLE, WS_TYPE, WS_PAPER, WS_BASS, WS_BELL, WS_HITS };
static volatile uint32_t wns_hit[WS_HITS];           /* counts the hits of each */
static volatile float wns_vel[WS_HITS];              /* and how hard the last one was */
static volatile int32_t wns_root = 60;               /* the root (a MIDI note): the bass and the bell are tuned to it */
static volatile uint32_t wns_mel_n;                  /* counts the melody's notes */
static volatile int32_t wns_mel = 60;                /* the last one, a MIDI note */
static volatile uint8_t wns_gate;                    /* it is still held */
static volatile uint8_t wns_on;                      /* 1: any of this can sound (the render does nothing for it otherwise) */

static volatile uint8_t wnb_on;                      /* the beat runs (the clock is wn_beat_tick's) */

static float wns_noise(uint32_t *s)
{
    *s ^= *s << 13;
    *s ^= *s >> 17;
    *s ^= *s << 5;
    return (float)(int32_t)(*s >> 8) / 8388608.0f - 1.0f;
}
static inline float wns_step(float *ph, float inc)   /* a phase moved on: 0..1 */
{
    float p = *ph + inc;
    p -= (float)(int32_t)p;
    *ph = p;
    return p;
}

#define WNS_POLY 4u
static float __attribute__((noinline)) wns_next(float *send)   /* one sample: the beat and the melody; what goes to the reverb in *send */
{
    static PLAT_POOL uint32_t seen[WS_HITS], mseen, rr, st_age;
    static uint32_t nz = 0x5EED0FF1u;
    static PLAT_POOL float th_e, th_f, th_ph, th_c, st_e, st_r, st_p1, st_p2, st_lp, ty_e, ty_r, ty_ph, ty_inc, ty_lp, pa_e, pa_t, pa_lp, pa_hp, ba_e, ba_a, ba_ph, ba_inc, ba_lp, be_e, be_e2, be_p1, be_p2, be_inc, trem;
    static PLAT_POOL float m_ph[WNS_POLY], m_p2[WNS_POLY], m_p3[WNS_POLY], m_inc[WNS_POLY], m_e[WNS_POLY], m_b[WNS_POLY], m_a[WNS_POLY];
    float o = 0.0f, m = 0.0f, n = wns_noise(&nz), x;
    uint32_t k;
    for (k = 0; k < WS_HITS; k++) {
        float v = wns_vel[k];
        if (seen[k] == wns_hit[k])
            continue;
        seen[k] = wns_hit[k];
        switch (k) {
        case WS_THUMP: th_e = v; th_f = 1.0f; th_c = v; th_ph = 0.0f; break;
        case WS_STAPLE: st_e = v * 0.6f; st_r = v * 0.5f; st_age = 1; break;
        case WS_TYPE: ty_e = v; ty_r = v; ty_ph = 0.0f; ty_inc = (2300.0f + 500.0f * n) / 44100.0f; break;   /* (every key a little different) */
        case WS_PAPER: pa_t = v; break;
        case WS_BASS: {
            int32_t b = wns_root;
            while (b > 50)
                b -= 12;                             /* from D3 down: low, but a small speaker still plays its harmonics */
            ba_inc = eo_note_inc0(b);
            ba_e = v;
            ba_a = 0.0f;
            break;
        }
        default: {
            int32_t b = wns_root;
            while (b < 84)
                b += 12;
            be_inc = eo_note_inc0(b);
            be_e = v;
            be_e2 = v;
            break;
        }
        }
    }
    if (th_e > 0.0005f) {                            /* a knuckle on the desk: a falling thump and a little wood */
        th_f *= 0.99905f;
        x = eo_lookup(eo_wt_sn, wns_step(&th_ph, (74.0f + 170.0f * th_f * th_f) / 44100.0f));
        x = x * (1.8f - 1.1f * x * x);               /* (its harmonics carry it on a small speaker) */
        th_e *= 0.99976f;
        th_c *= 0.9945f;
        o += x * th_e * 0.75f + n * th_c * 0.34f;
    }
    if (st_e > 0.0005f || st_age) {                  /* the stapler: down, and 40 ms later the spring back up */
        if (st_age && ++st_age == 1764u) {
            st_e = st_e + 0.75f;
            st_r = 0.55f;
            st_age = 0;
        }
        st_e *= 0.99885f;
        st_r *= 0.99870f;
        st_lp += 0.42f * (n - st_lp);
        o += st_lp * st_e * 1.05f + (eo_lookup(eo_wt_sn, wns_step(&st_p1, 1870.0f / 44100.0f)) + 0.6f * eo_lookup(eo_wt_sn, wns_step(&st_p2, 2960.0f / 44100.0f))) * st_r * 0.24f;
    }
    if (ty_e > 0.0005f || ty_r > 0.0005f) {          /* a typewriter key */
        ty_e *= 0.9955f;
        ty_r *= 0.9968f;
        ty_lp += 0.5f * (n - ty_lp);
        o += (n - ty_lp) * ty_e * 0.55f + eo_lookup(eo_wt_sn, wns_step(&ty_ph, ty_inc)) * ty_r * 0.20f;
    }
    if (pa_t > 0.0005f || pa_e > 0.0005f) {          /* paper: it swells and is gone */
        pa_e += (pa_t - pa_e) * 0.0022f;
        pa_t *= 0.99945f;
        pa_lp += 0.38f * (n - pa_lp);
        pa_hp += 0.10f * (pa_lp - pa_hp);
        o += (pa_lp - pa_hp) * pa_e * 1.25f;
    }
    if (ba_e > 0.0005f) {
        ba_a += (1.0f - ba_a) * 0.006f;
        ba_e *= 0.99992f;
        ba_lp += (0.05f + 0.12f * ba_e) * (eo_lookup(eo_wt, wns_step(&ba_ph, ba_inc)) - ba_lp);
        o += ba_lp * ba_e * ba_a * 0.85f;
    }
    x = 0.0f;
    if (be_e > 0.0005f) {                            /* the end of a line: the typewriter's bell */
        be_e *= 0.99991f;
        be_e2 *= 0.9997f;
        x = eo_lookup(eo_wt_sn, wns_step(&be_p1, be_inc)) * be_e * 0.20f + eo_lookup(eo_wt_sn, wns_step(&be_p2, be_inc * 2.76f)) * be_e2 * 0.09f;
        o += x;
    }
    if (mseen != wns_mel_n) {                        /* a melody note, on the next of four voices: the last one is damped, not cut */
        mseen = wns_mel_n;
        rr = (rr + 1u) % WNS_POLY;
        m_inc[rr] = eo_note_inc0(wns_mel);
        m_e[rr] = m_b[rr] = 1.0f;
        m_a[rr] = 0.0f;
        m_ph[rr] = m_p2[rr] = m_p3[rr] = 0.0f;
    }
    wns_step(&trem, 5.2f / 44100.0f);
    for (k = 0; k < WNS_POLY; k++) {                 /* an electric piano: a soft bark at the front, two tones a hair apart, a tine on top */
        float md, p;
        if (m_e[k] < 0.0005f)
            continue;
        md = eo_lookup(eo_wt_sn, wns_step(&m_ph[k], m_inc[k]));
        p = m_ph[k] + (0.06f + 0.24f * m_b[k]) * md + 1.0f;
        p -= (float)(int32_t)p;
        m_a[k] += (1.0f - m_a[k]) * 0.012f;
        m_e[k] *= k == rr && wns_gate ? 0.999975f : 0.99982f;
        m_b[k] *= 0.99986f;
        m += (0.62f * eo_lookup(eo_wt_sn, p) + 0.40f * eo_lookup(eo_wt, wns_step(&m_p2[k], m_inc[k] * 1.0025f)) + 0.14f * m_b[k] * m_b[k] * eo_lookup(eo_wt_sn, wns_step(&m_p3[k], m_inc[k] * 7.01f))) * m_e[k] * m_a[k];
    }
    m *= 0.94f + 0.06f * eo_lookup(eo_wt_sn, trem);
    *send = m * 0.16f + x * 0.5f;
    return m * 0.80f + o;
}
