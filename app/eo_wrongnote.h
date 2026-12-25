/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 asilagy */
/* Wrong Note: the hedgehog inspector. A melody plays, then plays again with one note changed, and you say which position
 * changed on the numbered keys; on the later levels you then play the note it became. On the last levels the root moves
 * between the two plays, so a note can sound different and still be right: a note is only wrong relative to the root.
 * The levels, the tunes and the puzzle generator. Pure C (tests/host/wrongnote_test.c builds it natively). */
#pragma once
#include "eo_music.h"

#define WN_LEVELS 12u
#define WN_MAX_LEN 8u
#define WN_KEY_MAX 26                    /* the keyboard's top key (key 0 is F3) */
#define WN_ROOT_LO 7                     /* C4 to G4: the roots (as Copycat's chosen root) */
#define WN_ROOT_HI 14
#define WN_OFF_LO (-5)                   /* a melody stays within a fifth below the root and an octave above */
#define WN_OFF_HI 12

enum { WN_SRC_TUNE, WN_SRC_GEN };                        /* a familiar public-domain tune, or one of his own */
enum { WN_CH_LEAP, WN_CH_STEP, WN_CH_CHROMA, WN_CH_ANY }; /* what the changed note does */

typedef struct {
    uint8_t src;                         /* WN_SRC_* */
    uint8_t len_lo, len_hi;              /* a generated melody's length (a tune has its own) */
    uint8_t change;                      /* WN_CH_* */
    uint8_t late;                        /* the change is in the second half of the melody */
    uint8_t name;                        /* after the position: play the note it became */
    uint8_t shift;                       /* the root moves between the two plays */
    uint8_t rounds;                      /* rounds found first try to pass the level */
} wn_level_t;

/* One new thing per level. Fields: src, len_lo, len_hi, change, late, name, shift, rounds. */
static const wn_level_t WN_LV[WN_LEVELS] = {
    /* 1*/ {WN_SRC_TUNE, 0, 0, WN_CH_LEAP, 0, 0, 0, 5},      /* a tune you know, one note jumps far away */
    /* 2*/ {WN_SRC_TUNE, 0, 0, WN_CH_STEP, 0, 0, 0, 6},      /* a tune, one note moves a step */
    /* 3*/ {WN_SRC_TUNE, 0, 0, WN_CH_CHROMA, 0, 0, 0, 6},    /* a tune, one note leaves the key */
    /* 4*/ {WN_SRC_GEN, 5, 5, WN_CH_LEAP, 0, 0, 0, 6},       /* his own melodies now */
    /* 5*/ {WN_SRC_GEN, 5, 6, WN_CH_STEP, 0, 0, 0, 6},
    /* 6*/ {WN_SRC_GEN, 6, 7, WN_CH_CHROMA, 1, 0, 0, 6},     /* the change comes late */
    /* 7*/ {WN_SRC_TUNE, 0, 0, WN_CH_LEAP, 0, 1, 0, 6},      /* name it: play the note it became */
    /* 8*/ {WN_SRC_GEN, 5, 6, WN_CH_STEP, 0, 1, 0, 6},
    /* 9*/ {WN_SRC_GEN, 7, 8, WN_CH_ANY, 1, 1, 0, 8},
    /*10*/ {WN_SRC_TUNE, 0, 0, WN_CH_STEP, 0, 0, 1, 6},      /* the root moves between the plays */
    /*11*/ {WN_SRC_GEN, 6, 7, WN_CH_STEP, 0, 0, 1, 6},
    /*12*/ {WN_SRC_GEN, 7, 8, WN_CH_ANY, 1, 1, 1, 8},       /* the inspection */
};

static inline const wn_level_t *wn_level(uint32_t level)   /* 1-based, clamped */
{
    return &WN_LV[level < 1u ? 0u : level > WN_LEVELS ? WN_LEVELS - 1u : level - 1u];
}

/* The tunes: the opening phrase of each, as semitones from the root, and each note's length in beats. All are
 * traditional or published before 1929. */
typedef struct { const char *name; uint8_t n; int8_t off[WN_MAX_LEN]; uint8_t dur[WN_MAX_LEN]; } wn_tune_t;
#define WN_TUNES 10u
static const wn_tune_t WN_TUNE[WN_TUNES] = {
    {"TWINKLE TWINKLE", 7, {0, 0, 7, 7, 9, 9, 7}, {1, 1, 1, 1, 1, 1, 2}},
    {"MARY HAD A LITTLE LAMB", 7, {4, 2, 0, 2, 4, 4, 4}, {1, 1, 1, 1, 1, 1, 2}},
    {"ODE TO JOY", 8, {4, 4, 5, 7, 7, 5, 4, 2}, {1, 1, 1, 1, 1, 1, 1, 1}},
    {"FRERE JACQUES", 8, {0, 2, 4, 0, 0, 2, 4, 0}, {1, 1, 1, 1, 1, 1, 1, 1}},
    {"HOT CROSS BUNS", 6, {4, 2, 0, 4, 2, 0}, {1, 1, 2, 1, 1, 2}},
    {"LONDON BRIDGE", 7, {7, 9, 7, 5, 4, 5, 7}, {1, 1, 1, 1, 1, 1, 2}},
    {"ROW YOUR BOAT", 5, {0, 0, 0, 2, 4}, {2, 2, 1, 1, 2}},
    {"YANKEE DOODLE", 8, {0, 0, 2, 4, 0, 4, 2, -5}, {1, 1, 1, 1, 1, 1, 1, 1}},
    {"JINGLE BELLS", 7, {4, 4, 4, 4, 4, 4, 4}, {1, 1, 2, 1, 1, 2, 2}},
    {"AU CLAIR DE LA LUNE", 6, {0, 0, 0, 2, 4, 2}, {1, 1, 1, 1, 2, 2}},
};

/* the white keys that stand for positions 1 to 8: C4 D4 E4 F4 G4 A4 B4 C5 */
static const uint8_t WN_POS_KEY[WN_MAX_LEN] = {7, 9, 11, 12, 14, 16, 18, 19};

static inline int wn_in_scale(int32_t off)   /* in the major scale of the root? */
{
    int32_t pc = ((off % 12) + 12) % 12;
    return pc == 0 || pc == 2 || pc == 4 || pc == 5 || pc == 7 || pc == 9 || pc == 11;
}
static inline int32_t wn_abs(int32_t a) { return a < 0 ? -a : a; }

typedef struct {
    uint8_t n;                           /* notes in the melody */
    int8_t a[WN_MAX_LEN];                /* the melody, semitones from the first root */
    uint8_t dur[WN_MAX_LEN];             /* each note's length in beats (1 or 2) */
    uint8_t pos;                         /* the changed position, 0-based */
    int8_t was, now;                     /* the note at pos before and after, semitones from the root of its play */
    uint8_t root1, root2;                /* the keys of the two plays' roots (the same unless the level shifts) */
    uint8_t tune;                        /* which tune (0xFF: one of his own) */
} wn_puzzle_t;

/* His own melodies: dull on purpose. Steps in the major scale, now and then a third, starting on a chord tone and
 * ending on one. Degrees index the scale below; -2..9 is a fifth below the root to the third above the octave. */
static inline int32_t wn_deg_off(int32_t d)  /* a scale degree (0 the root) to semitones */
{
    static const int8_t S[7] = {0, 2, 4, 5, 7, 9, 11};
    int32_t o = 0;
    while (d < 0) { d += 7; o -= 12; }
    while (d >= 7) { d -= 7; o += 12; }
    return o + S[d];
}
static inline void wn_gen(uint32_t len, uint32_t *rng, int8_t *out)
{
    static const int8_t START[3] = {0, 2, 4};          /* do, mi, sol */
    int32_t d = START[eo_rng(rng) % 3u], i;
    for (i = 0; i < (int32_t)len; i++) {
        if (i) {
            uint32_t r = eo_rng(rng) % 10u;
            int32_t mv = r < 4u ? 1 : r < 8u ? -1 : r == 8u ? 2 : -2;   /* mostly steps, sometimes a third */
            if (d + mv < 0 || d + mv > 7)
                mv = -mv;
            d += mv;
            if (i == (int32_t)len - 1 && d % 7 != 0 && d % 7 != 2 && d % 7 != 4)   /* end on a chord tone */
                d += (d % 7 == 1 || d % 7 == 3 || d % 7 == 5) ? -1 : 1;
        }
        out[i] = (int8_t)wn_deg_off(d);
    }
}

static inline int wn_change_ok(uint32_t change, int32_t was, int32_t now)
{
    int32_t d = wn_abs(now - was);
    if (now == was || now < WN_OFF_LO || now > WN_OFF_HI)
        return 0;
    switch (change) {
    case WN_CH_LEAP: return wn_in_scale(now) && d >= 5 && d <= 9;
    case WN_CH_STEP: return wn_in_scale(now) && d <= 2;
    case WN_CH_CHROMA: return !wn_in_scale(now) && d == 1;
    default: return d <= 7 && (wn_in_scale(now) || d == 1);
    }
}

/* Build a puzzle for a level: the melody, the change, the roots. prev_tune avoids the same tune twice running. */
static inline void wn_generate(uint32_t level, uint32_t root, uint32_t *rng, uint32_t prev_tune, wn_puzzle_t *p)
{
    const wn_level_t *lv = wn_level(level);
    uint32_t i, lo, tries;
    if (root < (uint32_t)WN_ROOT_LO || root > (uint32_t)WN_ROOT_HI)
        root = (uint32_t)WN_ROOT_LO;
    p->root1 = p->root2 = (uint8_t)root;
    if (lv->src == WN_SRC_TUNE) {
        uint32_t t = eo_rng(rng) % WN_TUNES;
        if (t == prev_tune)
            t = (t + 1u + eo_rng(rng) % (WN_TUNES - 1u)) % WN_TUNES;
        p->tune = (uint8_t)t;
        p->n = WN_TUNE[t].n;
        for (i = 0; i < p->n; i++) {
            p->a[i] = WN_TUNE[t].off[i];
            p->dur[i] = WN_TUNE[t].dur[i];
        }
    } else {
        p->tune = 0xFFu;
        p->n = (uint8_t)(lv->len_lo + eo_rng(rng) % (uint32_t)(lv->len_hi - lv->len_lo + 1u));
        wn_gen(p->n, rng, p->a);
        for (i = 0; i < p->n; i++)
            p->dur[i] = (uint8_t)(i + 1u == p->n ? 2u : 1u);
    }
    if (lv->shift) {                     /* the second play's root: 2 to 5 semitones away, still C4 to G4 */
        int32_t r2;
        do {
            int32_t d = 2 + (int32_t)(eo_rng(rng) % 4u);
            r2 = (int32_t)root + ((eo_rng(rng) & 1u) ? d : -d);
        } while (r2 < WN_ROOT_LO || r2 > WN_ROOT_HI);
        p->root2 = (uint8_t)r2;
    }
    lo = lv->late ? (uint32_t)(p->n / 2u) : 0u;
    for (tries = 0;; tries++) {          /* a position and a new note the level allows (every melody has one: see the test) */
        uint32_t pos = lo + eo_rng(rng) % (uint32_t)(p->n - lo);
        int32_t was = p->a[pos], now = was + (int32_t)(eo_rng(rng) % 19u) - 9;
        if (wn_change_ok(lv->change, was, now) || tries > 4000u) {
            p->pos = (uint8_t)pos;
            p->was = (int8_t)was;
            p->now = (int8_t)now;
            return;
        }
    }
}

/* the key of note i in play 1 (the original) or play 2 (the changed one, on its own root) */
static inline uint32_t wn_key(const wn_puzzle_t *p, uint32_t play, uint32_t i)
{
    int32_t off = p->a[i];
    if (play == 2u && i == p->pos)
        off = p->now;
    return (uint32_t)((int32_t)(play == 2u ? p->root2 : p->root1) + off);
}

/* Evaluate: the position key you pressed (or -1 if it is not one), and the note you played */
static inline int wn_pos_of_key(uint32_t key, uint32_t n)
{
    uint32_t i;
    for (i = 0; i < n && i < WN_MAX_LEN; i++)
        if (WN_POS_KEY[i] == key)
            return (int)i;
    return -1;
}
static inline uint32_t wn_pos_mask(uint32_t n)
{
    uint32_t i, m = 0;
    for (i = 0; i < n && i < WN_MAX_LEN; i++)
        m |= 1u << WN_POS_KEY[i];
    return m;
}
