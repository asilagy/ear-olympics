/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 asilagy */
/* Scale Racer: the snail's game (THE SWIFT). Scale and mode recognition: hear a whole run over its root, name the road
 * it took. The scales, the levels and the round maker. Pure C (tests/host/scaleracer_test.c builds it natively). Every
 * note is in semitones above the round's root, and the root is one of C4 to G4, so a run (up to an octave above its root)
 * stays on the keyboard. Every scale is heard from its root, with the root held under it: modes only mean anything
 * against their home note. */
#pragma once
#include "eo_music.h"

#define SR_LEVELS 8u
#define SR_MAX_OPT 4u                    /* never more than four signs at the fork */
#define SR_MAX_NOTES 16u                 /* the longest run: up an octave and back (15 notes) */
#define SR_KEY_C4 7u                     /* the keyboard's key for C4 (key 0 is F3) */
#define SR_ROOTS 8u                      /* the root: C4 to G4 */

enum { SC_MAJ, SC_MIN, SC_MPENT, SC_NPENT, SC_HARM, SC_MEL, SC_DOR, SC_MIX, SC_PHR, SC_LYD, SC_LOC, SC_N };
/* each scale's notes in semitones above its root (melodic minor the same both ways, as in jazz) */
static const uint8_t SR_LEN[SC_N] = {7, 7, 5, 5, 7, 7, 7, 7, 7, 7, 7};
static const uint8_t SR_DEG[SC_N][7] = {
    {0, 2, 4, 5, 7, 9, 11},              /* major */
    {0, 2, 3, 5, 7, 8, 10},              /* natural minor */
    {0, 2, 4, 7, 9},                     /* major pentatonic */
    {0, 3, 5, 7, 10},                    /* minor pentatonic */
    {0, 2, 3, 5, 7, 8, 11},              /* harmonic minor */
    {0, 2, 3, 5, 7, 9, 11},              /* melodic minor */
    {0, 2, 3, 5, 7, 9, 10},              /* Dorian */
    {0, 2, 4, 5, 7, 9, 10},              /* Mixolydian */
    {0, 1, 3, 5, 7, 8, 10},              /* Phrygian */
    {0, 2, 4, 6, 7, 9, 11},              /* Lydian */
    {0, 1, 3, 5, 6, 8, 10},              /* Locrian */
};
/* the chord a scale lands on when he arrives: its first, third and fifth notes (the pentatonics: their own triads) */
static inline void sr_triad(uint32_t sc, uint8_t t[3])
{
    if (sc == SC_MPENT || sc == SC_NPENT) {
        t[0] = 0;
        t[1] = sc == SC_MPENT ? 4u : 3u;
        t[2] = 7;
        return;
    }
    t[0] = SR_DEG[sc][0];
    t[1] = SR_DEG[sc][2];
    t[2] = SR_DEG[sc][4];
}

enum { SRS_UP, SRS_UPREV, SRS_UPDOWN, SRS_LICK };   /* how the runs go: up; up (with backward surprises); up and back down; licks */
typedef struct {
    uint16_t pool;                       /* the scales on the level (a bit each) */
    uint16_t fresh;                      /* the ones it brings: half the rounds are one of these */
    uint8_t nopt;                        /* signs at the fork */
    uint8_t shape;                       /* SRS_UP .. SRS_LICK */
    uint8_t rounds;                      /* laps (right answers) to pass */
} sr_level_t;
#define SRB(s) (1u << (s))
#define SR_P1 (SRB(SC_MAJ) | SRB(SC_MIN))
#define SR_P3 (SR_P1 | SRB(SC_MPENT) | SRB(SC_NPENT))
#define SR_P4 (SR_P3 | SRB(SC_HARM) | SRB(SC_MEL))
#define SR_P5 (SR_P4 | SRB(SC_DOR) | SRB(SC_MIX))
#define SR_ALL ((1u << SC_N) - 1u)
/* one new thing per level (DRAFT defaults). Fields: pool, fresh, nopt, shape, rounds. */
static const sr_level_t SR_LV[SR_LEVELS] = {
    /* 1 */ {SR_P1, SR_P1, 2, SRS_UP, 5},                                         /* major or minor */
    /* 2 */ {SR_P1 | SRB(SC_MPENT), SRB(SC_MPENT), 3, SRS_UP, 5},                  /* the major pentatonic */
    /* 3 */ {SR_P3, SRB(SC_NPENT), 4, SRS_UP, 6},                                  /* the minor pentatonic */
    /* 4 */ {SR_P4, SRB(SC_HARM) | SRB(SC_MEL), 4, SRS_UPREV, 6},                 /* harmonic and melodic minor; backward runs begin */
    /* 5 */ {SR_P5, SRB(SC_DOR) | SRB(SC_MIX), 4, SRS_UPREV, 6},                  /* Dorian and Mixolydian */
    /* 6 */ {SR_ALL, SRB(SC_PHR) | SRB(SC_LYD) | SRB(SC_LOC), 4, SRS_UPREV, 6},   /* Phrygian, Lydian, Locrian */
    /* 7 */ {SR_ALL, 0, 4, SRS_UPDOWN, 6},                                         /* all of them, up and back down */
    /* 8 */ {SR_ALL, 0, 4, SRS_LICK, 6},                                           /* all of them, as licks */
};
static inline const sr_level_t *sr_level(uint32_t level)   /* 1-based, clamped */
{
    return &SR_LV[level < 1u ? 0u : level > SR_LEVELS ? SR_LEVELS - 1u : level - 1u];
}

typedef struct {
    uint8_t sc;                          /* the scale (SC_*) */
    uint8_t root;                        /* semitones above C4 (0 to 7) */
    uint8_t down;                        /* 1: the run goes backward (from the octave down to the root) */
    uint8_t nopt, ans;                   /* the signs, and which one is the road */
    uint8_t opt[SR_MAX_OPT];             /* each sign's scale, in the pool's order (the same scale is always further left) */
    uint8_t n;                           /* notes in the run */
    uint8_t note[SR_MAX_NOTES];          /* each note, semitones above the root (0 to 12) */
} sr_round_t;

static inline uint32_t sr_bits(uint32_t m)
{
    uint32_t n = 0;
    while (m) {
        n += m & 1u;
        m >>= 1;
    }
    return n;
}
static inline uint32_t sr_nth(uint32_t m, uint32_t k)   /* the k-th scale of a set (0-based) */
{
    uint32_t s;
    for (s = 0; s < SC_N; s++)
        if ((m >> s) & 1u) {
            if (!k)
                return s;
            k--;
        }
    return SC_MAJ;
}

/* the notes of a run in scale `sc`: shape SRS_UP (or a backward one), SRS_UPDOWN, SRS_LICK */
static inline void sr_notes(uint32_t sc, uint32_t shape, uint32_t down, uint32_t *rng, sr_round_t *r)
{
    uint32_t n = SR_LEN[sc], i, k = 0;
    uint8_t lad[8];                      /* the ladder: the scale and its octave */
    for (i = 0; i < n; i++)
        lad[i] = SR_DEG[sc][i];
    lad[n] = 12;
    if (shape == SRS_LICK) {              /* a lick: a little walk over the ladder, mostly steps, from the root, every note of the scale at least once, home at the end */
        uint32_t tries, len = n + 4u;
        for (tries = 0; tries < 80u; tries++) {
            uint32_t seen = 1u;
            int32_t pos = 0;
            r->note[0] = 0;
            for (i = 1; i < len; i++) {
                int32_t mv = (eo_rng(rng) % 5u == 0u) ? 2 : 1;
                if (eo_rng(rng) % 3u == 0u)
                    mv = -mv;
                if (pos + mv < 0 || pos + mv > (int32_t)n)
                    mv = -mv;
                if (i == len - 1u)       /* the last: the root or its octave, whichever is nearer */
                    mv = (pos * 2 >= (int32_t)n ? (int32_t)n : 0) - pos;
                pos += mv;
                if (pos < 0)
                    pos = 0;
                if (pos > (int32_t)n)
                    pos = (int32_t)n;
                r->note[i] = lad[pos];
                seen |= 1u << (pos == (int32_t)n ? 0 : pos);
            }
            if (seen == (1u << n) - 1u) {
                for (i = 1; i < len; i++)   /* (no note twice in a row: a step was clamped at an end) */
                    if (r->note[i] == r->note[i - 1u])
                        break;
                if (i == len)
                    break;
            }
        }
        r->n = (uint8_t)len;
        return;
    }
    if (down) {                          /* backward: the octave down to the root */
        for (i = 0; i <= n; i++)
            r->note[k++] = lad[n - i];
    } else {
        for (i = 0; i <= n; i++)
            r->note[k++] = lad[i];
        if (shape == SRS_UPDOWN)          /* and back down */
            for (i = 1; i <= n; i++)
                r->note[k++] = lad[n - i];
    }
    r->n = (uint8_t)k;
}

/* a round for the level: the scale (half the time one the level brings), a root, the signs (the road and others from the
 * level, in the pool's order), and the run. `last_sc`: the scale before, which is not the road twice in a row when there
 * is a choice. `down`: 1 to make it a backward run (the caller decides when the surprise comes). */
static inline void sr_make(uint32_t level, uint32_t *rng, uint32_t last_sc, uint32_t down, sr_round_t *r)
{
    const sr_level_t *lv = sr_level(level);
    uint32_t pool = lv->pool, from, sc, pick, nopt, i, k;
    from = (lv->fresh && (eo_rng(rng) & 1u)) ? lv->fresh : pool;
    sc = sr_nth(from, eo_rng(rng) % sr_bits(from));
    if (sc == last_sc && sr_bits(pool) > 2u) {   /* not the same road twice in a row (on a level of more than two) */
        uint32_t other = pool & ~(1u << sc);
        sc = sr_nth(other, eo_rng(rng) % sr_bits(other));
    }
    r->sc = (uint8_t)sc;
    r->root = (uint8_t)(eo_rng(rng) % SR_ROOTS);
    nopt = lv->nopt;
    if (nopt > sr_bits(pool))
        nopt = sr_bits(pool);
    if (nopt > SR_MAX_OPT)
        nopt = SR_MAX_OPT;
    pick = 1u << sc;                     /* the others: from the level's new scales first, then any */
    for (k = 0; sr_bits(pick) < nopt && k < 2u; k++) {
        uint32_t want = k == 0u ? (lv->fresh & ~pick) : (pool & ~pick), cap = k == 0u ? (nopt + 1u) / 2u + 1u : nopt;
        while (want && sr_bits(pick) < nopt && sr_bits(pick) < cap) {
            uint32_t s = sr_nth(want, eo_rng(rng) % sr_bits(want));
            pick |= 1u << s;
            want &= ~(1u << s);
        }
    }
    r->nopt = (uint8_t)nopt;
    for (i = 0, k = 0; k < SC_N && i < nopt; k++)
        if ((pick >> k) & 1u) {
            if (k == sc)
                r->ans = (uint8_t)i;
            r->opt[i++] = (uint8_t)k;
        }
    r->down = (uint8_t)(down && lv->shape == SRS_UPREV);
    sr_notes(sc, lv->shape, r->down, rng, r);
}
