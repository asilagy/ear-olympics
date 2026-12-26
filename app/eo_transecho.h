/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 asilagy */
/* Transpose Echo: the yodeling goat. The far peak echoes every yodel back a fourth higher, and he trains to beat the
 * echo to it: he yodels a phrase over its root, the root jumps up a fourth ("HUP!"), and he sings the phrase again from
 * there himself. He never makes it: on one note he strains and holds it (right or, mostly, wrong) and you spot him, by
 * playing what that note should be. Later he cramps earlier and you finish the rep: the last two or three notes, then the
 * whole echo. From level 6 he "confuses the muscles" now and then with another interval (up a step, a third, a fifth,
 * down a step, down a fourth). Untimed. The levels, the phrase and the note he gets wrong. Pure C
 * (tests/host/transecho_test.c builds it natively). */
#pragma once
#include "eo_music.h"

#define TE_LEVELS 10u
#define TE_NMAX 7u                       /* the longest phrase (6, and a note for the weight he adds on a streak) */
#define TE_KEY_LO 7u                     /* C4: the speaker is small, so no root goes below it (key 0 is F3) */
#define TE_KEY_HI 26u                    /* the top key */

typedef struct {
    uint8_t n_lo, n_hi;                  /* the phrase's notes */
    uint8_t degs;                        /* the major scale's degrees it may use, from the root: 3 (do re mi), 5 (to sol), 6 (la), 8 (to the octave) */
    uint8_t leaps;                       /* leaps (a fourth or more) allowed in a phrase; each is followed by a step back */
    uint8_t take;                        /* the notes you play: 1 (spot him on one note), 2 or 3 (finish the rep), 0 (the whole echo) */
    uint8_t anywhere;                    /* take 1: the note he strains on may be any but the first (0: always the last) */
    uint8_t lit;                         /* his notes light their keys as he sings them */
    uint8_t confuse;                     /* muscle confusion: about one round in this many has another interval (0 never, 1 every round) */
    uint8_t subtle;                      /* how he gets it wrong: 0 big mistakes only (the old key, a step over), 1 a half step too, 2 a scale step too */
    uint8_t rounds;                      /* rounds right to pass the level */
} te_level_t;

/* One new thing per level (defaults to confirm: every number is a first guess). */
static const te_level_t TE_LV[TE_LEVELS] = {
    /* 1*/ {3, 3, 3, 0, 1, 0, 1, 0, 0, 5},   /* do re mi; spot him on the last note; his notes light up */
    /* 2*/ {3, 3, 5, 0, 1, 0, 0, 0, 0, 5},   /* up to sol, no lights */
    /* 3*/ {4, 4, 5, 0, 1, 1, 0, 0, 1, 6},   /* longer; he may strain on any note but the first; half-step mistakes */
    /* 4*/ {4, 4, 5, 0, 2, 0, 0, 0, 1, 6},   /* he cramps: finish the last two notes */
    /* 5*/ {4, 5, 6, 1, 2, 0, 0, 0, 2, 6},   /* la, and a leap */
    /* 6*/ {4, 5, 6, 1, 2, 0, 0, 3, 2, 6},   /* muscle confusion: another interval, about one round in three */
    /* 7*/ {3, 4, 6, 0, 0, 0, 0, 0, 2, 6},   /* a full cramp: the whole echo, short */
    /* 8*/ {4, 5, 8, 1, 0, 0, 0, 0, 2, 6},   /* the whole octave, longer */
    /* 9*/ {5, 5, 8, 1, 0, 0, 0, 3, 2, 6},   /* the whole echo, with muscle confusion */
    /*10*/ {5, 6, 8, 2, 0, 0, 0, 1, 2, 6},   /* every round another interval; two leaps */
};

static inline const te_level_t *te_level(uint32_t level)   /* from 1 */
{
    return &TE_LV[(level < 1u ? 1u : level > TE_LEVELS ? TE_LEVELS : level) - 1u];
}

static const int8_t TE_DEG[8] = {0, 2, 4, 5, 7, 9, 11, 12};   /* the major scale, half steps above the root */
#define TE_FOURTH 5
static const int8_t TE_CONF[5] = {2, 4, 7, -2, -5};          /* muscle confusion: up a step, up a third, up a fifth, down a step, down a fourth */
enum { TE_WK_NONE, TE_WK_HABIT, TE_WK_OVER, TE_WK_SHORT, TE_WK_SCALE };   /* how he got the note wrong (none: he got it right) */

typedef struct {
    uint8_t n;                           /* notes */
    uint8_t deg[TE_NMAX];                /* each note's scale degree (an index into TE_DEG) */
    uint8_t home;                        /* the root's key for his first yodel */
    int8_t iv;                           /* half steps to the root of the echo (5: a fourth up) */
    uint8_t at;                          /* the note he strains on: you play from here to the end */
    uint8_t strain;                      /* the key he holds there */
    uint8_t wrong;                       /* how it is wrong (TE_WK_NONE: it is right) */
} te_round_t;

static inline uint32_t te_home_key(const te_round_t *r, uint32_t i) { return (uint32_t)((int32_t)r->home + TE_DEG[r->deg[i]]); }
static inline uint32_t te_echo_key(const te_round_t *r, uint32_t i) { return (uint32_t)((int32_t)r->home + r->iv + TE_DEG[r->deg[i]]); }
static inline uint32_t te_echo_root(const te_round_t *r) { return (uint32_t)((int32_t)r->home + r->iv); }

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
    c = (int32_t)te_home_key(r, r->at);  /* habit: where it was before the root moved */
    if (c >= 0 && c <= (int32_t)TE_KEY_HI && (uint32_t)c != right)
        pick[n] = (uint32_t)c, kinds[n++] = TE_WK_HABIT;
    c = (int32_t)right + 2;              /* extra reps: a whole step over */
    if (c <= (int32_t)TE_KEY_HI)
        pick[n] = (uint32_t)c, kinds[n++] = TE_WK_OVER;
    if (lv->subtle >= 1u && right >= 1u)  /* a shortcut: a half step under */
        pick[n] = right - 1u, kinds[n++] = TE_WK_SHORT;
    if (lv->subtle >= 2u) {              /* the next degree of the scale, up or down (the right key, a scale step off) */
        int32_t dg = (int32_t)r->deg[r->at] + ((eo_rng(rng) & 1u) ? 1 : -1);
        if (dg < 0)
            dg = 1;
        if (dg > 7)
            dg = 6;
        c = (int32_t)te_echo_root(r) + TE_DEG[dg];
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

/* A round. extra: notes added for his streak (the weight); trust: he gets the note right; confuse: 1 = another interval
 * this round. Never the same first root twice running. */
static void te_generate(uint32_t level, uint32_t *rng, uint32_t last_home, uint32_t extra, uint32_t trust, uint32_t confuse, te_round_t *r)
{
    const te_level_t *lv = te_level(level);
    uint32_t n = lv->n_lo + (lv->n_hi > lv->n_lo ? eo_rng(rng) % (uint32_t)(lv->n_hi - lv->n_lo + 1u) : 0u) + extra, i, top = 0, tries;
    int32_t lo, hi, h;
    if (n > TE_NMAX)
        n = TE_NMAX;
    r->iv = confuse ? TE_CONF[eo_rng(rng) % 5u] : TE_FOURTH;
    te_phrase(lv, n, rng, r);
    for (i = 0; i < n; i++)
        if ((uint32_t)TE_DEG[r->deg[i]] > top)
            top = (uint32_t)TE_DEG[r->deg[i]];
    lo = (int32_t)TE_KEY_LO + (r->iv < 0 ? -r->iv : 0);   /* both roots at C4 or above; every note at the top key or below */
    hi = (int32_t)TE_KEY_HI - (int32_t)top - (r->iv > 0 ? r->iv : 0);
    if (hi > (int32_t)TE_KEY_LO + 7)     /* (and the first root no higher than G4: the yodel sits in the middle of the keys) */
        hi = (int32_t)TE_KEY_LO + 7;
    if (hi < lo)
        hi = lo;
    for (tries = 0; tries < 8u; tries++) {
        h = lo + (int32_t)(eo_rng(rng) % (uint32_t)(hi - lo + 1));
        if ((uint32_t)h != last_home || hi == lo)
            break;
    }
    r->home = (uint8_t)h;
    if (lv->take == 0u || lv->take >= n)
        r->at = 0;
    else if (lv->take >= 2u)
        r->at = (uint8_t)(n - lv->take);
    else
        r->at = (uint8_t)(lv->anywhere ? 1u + eo_rng(rng) % (n - 1u) : n - 1u);
    if (trust) {
        r->strain = (uint8_t)te_echo_key(r, r->at);
        r->wrong = TE_WK_NONE;
    } else
        r->strain = (uint8_t)te_wrong_key(lv, r, rng, &r->wrong);
}
