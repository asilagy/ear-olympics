/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 asilagy */
/* Transpose Echo: the yodeling goat. He yodels a short melody; then you are given the note it starts on, somewhere else,
 * and you play the whole melody back from there: the same shape, a new starting pitch. The start note moves a step away
 * at first, then a third or a fourth, then a fourth or a fifth, then anywhere (a half step to a fifth, up or down). Now
 * and then (from level 3) he tries the echo himself first, strains on one note, and you spot him by playing what that
 * note should be. Untimed. The levels, the melody, the start note and the note he gets wrong. Pure C
 * (tests/host/transecho_test.c builds it natively). */
#pragma once
#include "eo_music.h"

#define TE_LEVELS 10u
#define TE_NMAX 7u                       /* the longest melody (6, and a note for the weight he adds on a streak) */
#define TE_KEY_LO 7u                     /* C4: the speaker is small, so no note goes below it (key 0 is F3) */
#define TE_KEY_HI 26u                    /* the top key */

enum { TE_IV_STEP, TE_IV_NEAR, TE_IV_WIDE, TE_IV_ANY };   /* how far the start note moves */

typedef struct {
    uint8_t n_lo, n_hi;                  /* the melody's notes */
    uint8_t degs;                        /* the major scale's degrees it may use, from its root: 3 (do re mi), 5 (to sol), 6 (la), 8 (to the octave) */
    uint8_t leaps;                       /* leaps (a fourth or more) allowed in a melody; each is followed by a step back */
    uint8_t ivs;                         /* how far the start note moves (TE_IV_*) */
    uint8_t lit;                         /* his notes light their keys as he yodels them */
    uint8_t spot;                        /* he tries it first and you spot him: about one round in this many (0 never) */
    uint8_t subtle;                      /* how he gets it wrong when he tries: 0 big mistakes only (the old pitch, a step over), 1 a half step too, 2 a scale step too */
    uint8_t rounds;                      /* rounds right to pass the level */
} te_level_t;

/* One new thing per level (defaults to confirm: every number is a first guess). */
static const te_level_t TE_LV[TE_LEVELS] = {
    /* 1*/ {3, 3, 3, 0, TE_IV_STEP, 1, 0, 0, 5},   /* do re mi; it starts a step up or down; his notes light up */
    /* 2*/ {3, 3, 5, 0, TE_IV_NEAR, 0, 0, 0, 5},   /* up to sol; it starts a third or a fourth away; no lights */
    /* 3*/ {4, 4, 5, 0, TE_IV_WIDE, 0, 4, 1, 6},   /* longer; a fourth or a fifth away; now and then he tries it first */
    /* 4*/ {4, 4, 5, 0, TE_IV_ANY, 0, 4, 1, 6},    /* it starts anywhere, a half step to a fifth, up or down */
    /* 5*/ {4, 5, 6, 1, TE_IV_ANY, 0, 4, 2, 6},    /* la, and a leap */
    /* 6*/ {5, 5, 6, 1, TE_IV_ANY, 0, 4, 2, 6},    /* five notes */
    /* 7*/ {5, 5, 8, 1, TE_IV_ANY, 0, 4, 2, 6},    /* the whole octave */
    /* 8*/ {5, 6, 8, 1, TE_IV_ANY, 0, 5, 2, 6},    /* longer */
    /* 9*/ {6, 6, 8, 2, TE_IV_ANY, 0, 5, 2, 6},    /* six notes, two leaps */
    /*10*/ {6, 6, 8, 2, TE_IV_ANY, 0, 3, 2, 6},    /* the boss: six notes, two leaps, and he tries it more often */
};

static inline const te_level_t *te_level(uint32_t level)   /* from 1 */
{
    return &TE_LV[(level < 1u ? 1u : level > TE_LEVELS ? TE_LEVELS : level) - 1u];
}

static const int8_t TE_DEG[8] = {0, 2, 4, 5, 7, 9, 11, 12};   /* the major scale, half steps above the root */
static const int8_t TE_IVS_STEP[2] = {2, -2};
static const int8_t TE_IVS_NEAR[4] = {3, 4, -3, -4};
static const int8_t TE_IVS_WIDE[4] = {5, 7, -5, -7};
static const int8_t TE_IVS_ANY[14] = {1, 2, 3, 4, 5, 6, 7, -1, -2, -3, -4, -5, -6, -7};
enum { TE_WK_NONE, TE_WK_HABIT, TE_WK_OVER, TE_WK_SHORT, TE_WK_SCALE };   /* how he got the note wrong (none: he got it right) */

typedef struct {
    uint8_t n;                           /* notes */
    uint8_t deg[TE_NMAX];                /* each note's scale degree (an index into TE_DEG) */
    int8_t home;                         /* the key of the melody's root as he yodels it (it may sit below the keys he uses, or below key 0) */
    int8_t iv;                           /* half steps from his melody to yours (the start note's move) */
    uint8_t spot;                        /* 1: he tries it first and strains on note at */
    uint8_t at;                          /* (spot) the note he strains on */
    uint8_t strain;                      /* (spot) the key he holds there */
    uint8_t wrong;                       /* (spot) how it is wrong (TE_WK_NONE: it is right) */
} te_round_t;

static inline uint32_t te_home_key(const te_round_t *r, uint32_t i) { return (uint32_t)((int32_t)r->home + TE_DEG[r->deg[i]]); }
static inline uint32_t te_echo_key(const te_round_t *r, uint32_t i) { return (uint32_t)((int32_t)r->home + r->iv + TE_DEG[r->deg[i]]); }
static inline uint32_t te_start_key(const te_round_t *r) { return te_echo_key(r, 0); }

static void te_phrase(const te_level_t *lv, uint32_t n, uint32_t *rng, te_round_t *r)   /* the scale degrees: steps, a few thirds, the leaps the level allows */
{
    uint32_t i, leaps = 0, tries;
    int32_t d = (int32_t)(eo_rng(rng) % lv->degs), last_leap = 0;
    r->n = (uint8_t)n;
    r->deg[0] = (uint8_t)d;
    for (i = 1; i < n; i++) {
        int32_t nd = d;
        for (tries = 0; tries < 40u; tries++) {
            uint32_t roll = eo_rng(rng) % 10u;
            int32_t mv;
            if (last_leap)               /* a leap is answered by a step back toward where it came from */
                mv = last_leap > 0 ? -1 : 1;
            else if (leaps < lv->leaps && roll == 0u && lv->degs >= 6u)
                mv = (int32_t)(3u + eo_rng(rng) % 2u);   /* a fourth or a fifth in scale steps */
            else if (roll < 3u && lv->degs >= 5u)
                mv = 2;                  /* a third */
            else
                mv = 1;                  /* a step */
            if (!last_leap && (eo_rng(rng) & 1u))
                mv = -mv;
            nd = d + mv;
            if (nd >= 0 && nd < (int32_t)lv->degs)
                break;
            if (last_leap) {             /* (no room to step back: a step the other way) */
                nd = d - mv;
                if (nd >= 0 && nd < (int32_t)lv->degs)
                    break;
            }
        }
        if (nd < 0 || nd >= (int32_t)lv->degs)
            nd = d > 0 ? d - 1 : d + 1;
        if (nd - d >= 3 || d - nd >= 3) {
            leaps++;
            last_leap = nd > d ? 1 : -1;
        } else
            last_leap = 0;
        d = nd;
        r->deg[i] = (uint8_t)d;
    }
}

static uint32_t te_wrong_key(const te_level_t *lv, const te_round_t *r, uint32_t *rng, uint8_t *kind)   /* the key he strains on, wrong, and how */
{
    uint32_t right = te_echo_key(r, r->at), pick[4], kinds[4], n = 0, i;
    int32_t c;
    c = (int32_t)te_home_key(r, r->at);  /* habit: where it was in his own melody */
    if (c >= 0 && c <= (int32_t)TE_KEY_HI && (uint32_t)c != right)
        pick[n] = (uint32_t)c, kinds[n++] = TE_WK_HABIT;
    c = (int32_t)right + 2;              /* extra reps: a whole step over */
    if (c <= (int32_t)TE_KEY_HI)
        pick[n] = (uint32_t)c, kinds[n++] = TE_WK_OVER;
    if (lv->subtle >= 1u && right >= 1u)  /* a shortcut: a half step under */
        pick[n] = right - 1u, kinds[n++] = TE_WK_SHORT;
    if (lv->subtle >= 2u) {              /* the next degree of the scale, up or down (the right shape, a rung off) */
        int32_t dg = (int32_t)r->deg[r->at] + ((eo_rng(rng) & 1u) ? 1 : -1);
        if (dg < 0)
            dg = 1;
        if (dg > 7)
            dg = 6;
        c = (int32_t)r->home + r->iv + TE_DEG[dg];
        if (c >= 0 && c <= (int32_t)TE_KEY_HI && (uint32_t)c != right)
            pick[n] = (uint32_t)c, kinds[n++] = TE_WK_SCALE;
    }
    if (!n) {
        *kind = TE_WK_SHORT;
        return right - 1u;
    }
    i = eo_rng(rng) % n;
    *kind = (uint8_t)kinds[i];
    return pick[i];
}

static int32_t te_pick_iv(const te_level_t *lv, uint32_t *rng)
{
    switch (lv->ivs) {
    case TE_IV_STEP: return TE_IVS_STEP[eo_rng(rng) % 2u];
    case TE_IV_NEAR: return TE_IVS_NEAR[eo_rng(rng) % 4u];
    case TE_IV_WIDE: return TE_IVS_WIDE[eo_rng(rng) % 4u];
    }
    return TE_IVS_ANY[eo_rng(rng) % 14u];
}

/* A round. extra: notes added for his streak (the weight); spot: he tries it first; trust: (spot) he gets the note
 * right. Every note of both melodies on the keys, C4 up; never the same start note twice running. */
static void te_generate(uint32_t level, uint32_t *rng, uint32_t last_start, uint32_t extra, uint32_t spot, uint32_t trust, te_round_t *r)
{
    const te_level_t *lv = te_level(level);
    uint32_t n = lv->n_lo + (lv->n_hi > lv->n_lo ? eo_rng(rng) % (uint32_t)(lv->n_hi - lv->n_lo + 1u) : 0u) + extra, i, tries;
    int32_t lo, hi, h, top = 0, bot = 12;
    if (n > TE_NMAX)
        n = TE_NMAX;
    r->iv = (int8_t)te_pick_iv(lv, rng);
    te_phrase(lv, n, rng, r);
    for (i = 0; i < n; i++) {
        if (TE_DEG[r->deg[i]] > top)
            top = TE_DEG[r->deg[i]];
        if (TE_DEG[r->deg[i]] < bot)
            bot = TE_DEG[r->deg[i]];
    }
    lo = (int32_t)TE_KEY_LO - bot + (r->iv < 0 ? -r->iv : 0);   /* the lowest note of either melody at C4 or above */
    hi = (int32_t)TE_KEY_HI - top - (r->iv > 0 ? r->iv : 0);     /* the highest at the top key or below */
    if (hi > lo + 6)                     /* (and his melody low in the range: the middle of the keys) */
        hi = lo + 6;
    if (hi < lo)
        hi = lo;
    h = lo;
    for (tries = 0; tries < 8u; tries++) {
        h = lo + (int32_t)(eo_rng(rng) % (uint32_t)(hi - lo + 1));
        if ((uint32_t)(h + r->iv + TE_DEG[r->deg[0]]) != last_start || hi == lo)
            break;
    }
    r->home = (int8_t)h;
    r->spot = (uint8_t)(spot && n >= 2u);
    r->at = 0;
    r->strain = 0;
    r->wrong = TE_WK_NONE;
    if (r->spot) {
        r->at = (uint8_t)(1u + eo_rng(rng) % (n - 1u));   /* never the first note: you were given that one */
        if (trust)
            r->strain = (uint8_t)te_echo_key(r, r->at);
        else
            r->strain = (uint8_t)te_wrong_key(lv, r, rng, &r->wrong);
    }
}
