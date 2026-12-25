/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 asilagy */
/* Tuna Tuner: the bear fisherman. A root sounds, then his fishing line sounds out of tune with it; you turn a knob until
 * it is in tune (the same note as the root, or an octave, a fifth or a fourth above it) and press PLAY to lock it in.
 * Later levels pluck the line instead of holding it, give him two, three and four lines (knobs 1 to 4), and on the last
 * level the lines slip flat by themselves while you tune: he has to hold them. Untimed. Everything is in cents (a
 * hundredth of a half step) against the equal-tempered target. The levels and the round maker. Pure C
 * (tests/host/tunatuner_test.c builds it natively). */
#pragma once
#include "eo_music.h"

#define TT_LEVELS 10u
#define TT_LINES 4u                      /* knobs 1 to 4 */
#define TT_ROOT_LO 7u                    /* C4 to G4 (key 0 is F3): the speaker is small, so the root stays at C4 up */
#define TT_ROOT_HI 14u
#define TT_MAX_OFF 200                   /* a line can be turned this far out either way (cents), then it stops */

typedef struct {
    uint8_t lines;                       /* 1 to 4: one knob each */
    uint8_t pluck;                       /* 0: the root and the line are held (you hear them beat); 1: plucked, they ring and die away */
    uint8_t wobble;                      /* the lines on the screen shake at the beat you hear (the first levels only) */
    uint8_t drift;                       /* the lines slip flat by themselves: cents per 10 seconds (0: they stay put) */
    uint8_t tol;                         /* cents either side of the target that count as in tune */
    uint8_t off_lo, off_hi;              /* how far out each line starts (cents, sharp or flat) */
    uint8_t rounds;                      /* rounds locked in right to pass the level */
    uint8_t niv;                         /* one line: its interval is one of iv[0 .. niv-1]; more lines: line k is iv[k] */
    int8_t iv[TT_LINES];                 /* half steps above the root */
} tt_level_t;

/* One new thing per level. Fields: lines, pluck, wobble, drift, tol, off_lo, off_hi, rounds, niv, iv. (Defaults to
 * confirm: every number is a first guess.) */
static const tt_level_t TT_LV[TT_LEVELS] = {
    /* 1*/ {1, 0, 1, 0, 15, 35, 60, 3, 1, {0, 0, 0, 0}},      /* the same note as the root, held; the line shakes at the beat */
    /* 2*/ {1, 0, 1, 0, 10, 20, 45, 4, 1, {0, 0, 0, 0}},      /* closer */
    /* 3*/ {1, 0, 1, 0, 12, 30, 55, 4, 1, {12, 0, 0, 0}},     /* an octave above */
    /* 4*/ {1, 0, 0, 0, 10, 25, 50, 4, 1, {7, 0, 0, 0}},      /* a fifth above, and the line no longer shows the beat */
    /* 5*/ {1, 1, 0, 0, 10, 25, 50, 4, 1, {0, 0, 0, 0}},      /* plucked: it rings and dies away */
    /* 6*/ {1, 1, 0, 0, 10, 25, 50, 4, 3, {5, 7, 12, 0}},     /* plucked: a fourth, a fifth or an octave */
    /* 7*/ {2, 0, 0, 0, 10, 25, 50, 4, 2, {0, 7, 0, 0}},      /* two lines, knobs 1 and 2 */
    /* 8*/ {3, 1, 0, 0, 10, 20, 45, 4, 3, {0, 7, 12, 0}},     /* three lines, plucked */
    /* 9*/ {4, 1, 0, 0, 8, 20, 45, 4, 4, {0, 7, 12, 19}},     /* four lines */
    /*10*/ {3, 0, 0, 25, 8, 15, 35, 4, 3, {0, 7, 12, 0}},     /* the lines slip flat by themselves: hold them */
};

static inline const tt_level_t *tt_level(uint32_t level)   /* from 1 */
{
    return &TT_LV[(level < 1u ? 1u : level > TT_LEVELS ? TT_LEVELS : level) - 1u];
}

typedef struct {
    uint8_t root;                        /* the root's key (TT_ROOT_LO .. TT_ROOT_HI) */
    uint8_t lines;
    int8_t iv[TT_LINES];                 /* each line's target: half steps above the root */
    int16_t start[TT_LINES];             /* and where it starts: cents from its target */
} tt_round_t;

static void tt_generate(uint32_t level, uint32_t *rng, uint32_t last_root, tt_round_t *r)   /* a round; never the same root twice running */
{
    const tt_level_t *lv = tt_level(level);
    uint32_t k, span = (uint32_t)(lv->off_hi - lv->off_lo) + 1u;
    do
        r->root = (uint8_t)(TT_ROOT_LO + eo_rng(rng) % (TT_ROOT_HI - TT_ROOT_LO + 1u));
    while (r->root == last_root);
    r->lines = lv->lines;
    for (k = 0; k < TT_LINES; k++) {
        r->iv[k] = 0;
        r->start[k] = 0;
    }
    if (lv->lines == 1u)
        r->iv[0] = lv->iv[eo_rng(rng) % lv->niv];
    else
        for (k = 0; k < lv->lines; k++)
            r->iv[k] = lv->iv[k];
    for (k = 0; k < lv->lines; k++) {
        int32_t c = (int32_t)(lv->off_lo + eo_rng(rng) % span);
        if (eo_rng(rng) & 1u)            /* (on drifting levels flat is where they go anyway: half start sharp) */
            c = -c;
        r->start[k] = (int16_t)c;
    }
}

static inline uint32_t tt_in_tune(uint32_t level, const tt_round_t *r, const int16_t *cents)   /* the lines that are in tune, a bit each */
{
    uint32_t k, m = 0;
    int32_t t = tt_level(level)->tol;
    for (k = 0; k < r->lines; k++)
        if (cents[k] >= -t && cents[k] <= t)
            m |= 1u << k;
    return m;
}

static inline int32_t tt_step(int32_t clicks, uint32_t ms_since_last)   /* a knob turn -> cents: slow clicks are fine (1 cent), a fast spin is coarse */
{
    int32_t a = clicks < 0 ? -clicks : clicks, per = ms_since_last < 45u || a >= 3 ? 6 : ms_since_last < 120u || a == 2 ? 3 : 1;
    return clicks * per;
}

static inline int32_t tt_clamp_off(int32_t c)
{
    return c > TT_MAX_OFF ? TT_MAX_OFF : c < -TT_MAX_OFF ? -TT_MAX_OFF : c;
}

/* where two notes' partials meet (for the shaking lines): the line's harmonic h over the root's harmonic, the lowest
 * pair that coincides for each interval in TT_LV. The beat is h times the line's distance from its target, in Hz. */
static inline uint32_t tt_beat_harm(int32_t iv)
{
    return iv == 7 ? 2u : iv == 5 ? 3u : 1u;   /* a fifth: the line's 2nd against the root's 3rd; a fourth: 3rd against 4th; unison, octaves and the twelfth (19): its 1st */
}
