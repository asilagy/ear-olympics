/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 asilagy */
/* Wrong Note: the hedgehog inspector. A melody plays, then plays again with something changed, and you say where on the
 * numbered keys. A short melody has a number for each note; a long one is split into bars ("line items") with a number for
 * each bar. What can change: a note, two notes, two notes traded, one note's timing, or nothing at all. On levels 10 and 11
 * the root moves between the two plays, so a note can sound different and still be right: a note is only wrong relative to
 * the root. The levels, the tunes and the puzzle generator. Pure C (tests/host/wrongnote_test.c builds it natively). */
#pragma once
#include "eo_music.h"

#define WN_LEVELS 12u
#define WN_TUNE_LEN 8u
#define WN_MAX_BOX 8u                    /* numbered boxes: a note each, or a bar each */
#define WN_MAX_BARS 8u
#define WN_MAX_LEN 40u                   /* notes in the longest melody: 8 bars of up to 5 */
#define WN_BAR 8u                        /* a bar: 4 beats of 2 ticks (a tick is an eighth note) */
#define WN_KEY_MAX 26                    /* the keyboard's top key (key 0 is F3) */
#define WN_ROOT_LO 7                     /* C4 to G4: the roots (as Copycat's chosen root) */
#define WN_ROOT_HI 14
#define WN_OFF_LO (-5)                   /* a melody stays within a fifth below the root and an octave above */
#define WN_OFF_HI 12

enum {                                   /* what changes */
    WN_CH_NOTE,                          /* a note is another note: how far, see WN_ARC */
    WN_CH_SWAP,                          /* two notes trade places */
    WN_CH_TIME                           /* a note comes early or late */
};

typedef struct {
    uint8_t bars;                        /* his own melody, this many bars (0: a familiar tune) */
    uint8_t change;                      /* WN_CH_* */
    uint8_t wrong;                       /* how many boxes are wrong */
    uint8_t clear;                       /* sometimes nothing is wrong: ALL CLEAR */
    uint8_t shift;                       /* the root moves between the two plays */
    uint8_t rounds;                      /* rounds found first try to pass the level */
} wn_level_t;

/* One new thing per level (owner, 24 and 25 Dec). Up to 2 bars the boxes are notes; 4 and 8 bars, they are bars. */
static const wn_level_t WN_LV[WN_LEVELS] = {
    /* 1*/ {0, WN_CH_NOTE, 1, 0, 0, 5},  /* a tune you know, one wrong note */
    /* 2*/ {2, WN_CH_NOTE, 1, 0, 0, 6},   /* his own melody, uneven rhythm */
    /* 3*/ {2, WN_CH_NOTE, 2, 0, 0, 6},   /* two wrong notes */
    /* 4*/ {2, WN_CH_SWAP, 2, 0, 0, 6},  /* two notes traded places */
    /* 5*/ {4, WN_CH_NOTE, 1, 0, 0, 5},   /* a long melody: which bar? */
    /* 6*/ {4, WN_CH_NOTE, 1, 1, 0, 6},   /* sometimes nothing is wrong */
    /* 7*/ {2, WN_CH_TIME, 1, 0, 0, 6},  /* the timing is wrong, not the note */
    /* 8*/ {8, WN_CH_NOTE, 1, 0, 0, 4},   /* 8 bars, about 30 notes */
    /* 9*/ {8, WN_CH_NOTE, 2, 0, 0, 4},   /* 8 bars, two of them wrong */
    /*10*/ {0, WN_CH_NOTE, 1, 0, 1, 6},   /* the root moves */
    /*11*/ {4, WN_CH_NOTE, 1, 0, 1, 5},   /* the root moves on a long melody */
    /*12*/ {0, WN_CH_NOTE, 1, 0, 0, 8},   /* the final inspection: each round is one of the levels in WN_MIX */
};

/* A level has its ups and downs (owner, 25 Dec: flat gets boring; a game has easy and hard moments). What each round's wrong note
 * does, in order: it warms up, climbs, peaks in the last round but one or before, and lets you breathe.
 *   OUT    it slips a semitone out of the key: the easiest, you hear it even in a tune you don't know (one in three leaps instead)
 *   LEAP   it leaps a third to a fifth, and stays in the key
 *   STEP   it moves one step, and stays in the key: fine in a short tune you can sing. In a long one it is a hard round: he says so
 *          first, and the wrong bar is one that comes back, so the melody itself gives it away
 * Two trading places: OUT and LEAP a third or more apart, STEP next to each other. With two wrong notes only the first one is so;
 * the other leaps. */
enum { WN_OUT, WN_LEAP, WN_STEP };
static const uint8_t WN_ARC[WN_LEVELS][8] = {
    /* 1*/ {WN_LEAP, WN_OUT, WN_LEAP, WN_STEP, WN_LEAP},
    /* 2*/ {WN_LEAP, WN_OUT, WN_STEP, WN_LEAP, WN_STEP, WN_LEAP},
    /* 3*/ {WN_OUT, WN_LEAP, WN_STEP, WN_LEAP, WN_STEP, WN_OUT},
    /* 4*/ {WN_LEAP, WN_LEAP, WN_STEP, WN_LEAP, WN_STEP, WN_LEAP},
    /* 5*/ {WN_OUT, WN_LEAP, WN_LEAP, WN_STEP, WN_OUT},
    /* 6*/ {WN_LEAP, WN_OUT, WN_LEAP, WN_STEP, WN_LEAP, WN_LEAP},
    /* 7*/ {WN_LEAP, WN_LEAP, WN_LEAP, WN_LEAP, WN_LEAP, WN_LEAP},   /* (the timing: no notes change) */
    /* 8*/ {WN_OUT, WN_LEAP, WN_STEP, WN_LEAP},
    /* 9*/ {WN_OUT, WN_LEAP, WN_STEP, WN_LEAP},
    /*10*/ {WN_LEAP, WN_OUT, WN_STEP, WN_LEAP, WN_STEP, WN_LEAP},
    /*11*/ {WN_OUT, WN_LEAP, WN_LEAP, WN_STEP, WN_LEAP},
    /*12*/ {WN_LEAP, WN_STEP, WN_OUT, WN_LEAP, WN_STEP, WN_LEAP, WN_STEP, WN_LEAP},
};
static const uint8_t WN_MIX[7] = {3, 4, 6, 7, 9, 10, 11};

static inline const wn_level_t *wn_level(uint32_t level)   /* 1-based, clamped */
{
    return &WN_LV[level < 1u ? 0u : level > WN_LEVELS ? WN_LEVELS - 1u : level - 1u];
}

/* The tunes: the opening phrase of each, as semitones from the root, and each note's length in beats. All are
 * traditional or published before 1929. */
typedef struct { const char *name; uint8_t n; int8_t off[WN_TUNE_LEN]; uint8_t dur[WN_TUNE_LEN]; } wn_tune_t;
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

/* the white keys that stand for boxes 1 to 8, C4 to C5, and D5: ALL CLEAR is always the key after the last box */
static const uint8_t WN_POS_KEY[WN_MAX_BOX + 1u] = {7, 9, 11, 12, 14, 16, 18, 19, 21};

static inline int wn_in_scale(int32_t off)   /* in the major scale of the root? */
{
    int32_t pc = ((off % 12) + 12) % 12;
    return pc == 0 || pc == 2 || pc == 4 || pc == 5 || pc == 7 || pc == 9 || pc == 11;
}
static inline int32_t wn_abs(int32_t a) { return a < 0 ? -a : a; }

typedef struct {
    uint8_t n;                           /* notes in the melody */
    uint8_t nbox;                        /* numbered boxes: its notes, or its bars */
    uint8_t bybar;                       /* the boxes are bars */
    uint8_t row;                         /* the level whose rule this round plays (level 12 mixes them) */
    int8_t a[WN_MAX_LEN], b[WN_MAX_LEN]; /* the melody and its second play, semitones from the root of each */
    uint8_t at[WN_MAX_LEN], dur[WN_MAX_LEN];   /* each note's start and length, in ticks */
    uint8_t bad;                         /* the boxes that are wrong, a bit each (0: all clear) */
    uint8_t tk;                          /* the note whose timing changes */
    int8_t td;                           /* and how: 1 late, -1 early, 0 not at all (in ticks) */
    uint8_t root1, root2;                /* the keys of the two plays' roots (the same unless the level shifts) */
    uint8_t tune;                        /* which tune (0xFF: one of his own). This, row and dry carry over to the next puzzle */
    uint8_t open;                        /* how his melody opens (WN_OPEN, from 1; 0: none yet) */
    uint8_t round, miss;                 /* set before a puzzle is made: how many rounds of the level are found, and misses in a row (two or more: it gets a step easier) */
    uint8_t kind, hard;                  /* this round's wrong note (WN_OUT, ...); and it is a hard one: a step in a long melody */
    uint8_t dry;                         /* rounds since the last ALL CLEAR */
} wn_puzzle_t;

/* His own melodies are put together from written bars, never from random notes (owner, 25 Dec: "unmusical, nothing to latch on
 * to"). Each bar is one idea: a rhythm and a shape you can sing, with notes of the chord on the strong beats. Lengths are in
 * ticks (8 to a bar; WN_R: its first tick is a rest), notes in steps of the major scale (0 is do, 7 the do above). */
#define WN_R 0x80u
typedef struct { uint8_t len[5]; int8_t deg[5]; } wn_idea_t;    /* (a length of 0: no more notes) */
#define WN_OPENS 16u
static const wn_idea_t WN_OPEN[WN_OPENS] = {      /* a: how it opens */
    {{3, 1, 2, 2, 0}, {0, 0, 1, 2, 0}},      {{3, 1, 2, 2, 0}, {4, 4, 3, 2, 0}},
    {{2, 1, 1, 2, 2}, {0, 1, 2, 4, 2}},      {{2, 1, 1, 4, 0}, {4, 3, 2, 4, 0}},
    {{3, 3, 2, 0, 0}, {0, 2, 4, 0, 0}},      {{3, 3, 2, 0, 0}, {7, 5, 4, 0, 0}},
    {{1, 1, 2, 4, 0}, {0, 1, 2, 4, 0}},      {{4, 1, 1, 2, 0}, {4, 5, 4, 2, 0}},
    {{2, 2, 1, 1, 2}, {0, 4, 4, 3, 2}},      {{4, 2, 2, 0, 0}, {0, 4, 3, 0, 0}},
    {{1, 1, 1, 1, 4}, {0, 1, 2, 3, 4}},      {{1, 1, 1, 1, 4}, {4, 3, 2, 1, 0}},
    {{2, WN_R | 2, 2, 2, 0}, {4, 4, 5, 4, 0}}, {{1, 2, 1, 2, 2}, {2, 3, 4, 2, 0}},
    {{3, 1, 4, 0, 0}, {0, 2, 4, 0, 0}},      {{2, 2, 2, 2, 0}, {0, 2, 4, 5, 0}},
};
#define WN_ANSWERS 11u
static const struct { uint8_t len[4]; int8_t half[4], home[4]; } WN_ANSWER[WN_ANSWERS] = {   /* b stops halfway, on re or sol; c starts the same, and comes home to do */
    {{2, 2, 4, 0}, {2, 0, 1, 0}, {2, 1, 0, 0}},  {{3, 1, 4, 0}, {2, 2, 1, 0}, {2, 1, 0, 0}},
    {{2, 1, 1, 4}, {4, 3, 2, 1}, {4, 2, 1, 0}},  {{2, 1, 1, 4}, {5, 5, 5, 4}, {5, 5, 6, 7}},
    {{2, 2, 4, 0}, {3, 2, 1, 0}, {3, 1, 0, 0}},  {{1, 1, 2, 4}, {3, 4, 2, 1}, {3, 2, 1, 0}},
    {{2, 2, 4, 0}, {1, 2, 4, 0}, {1, -1, 0, 0}}, {{2, 2, 4, 0}, {0, 2, 1, 0}, {0, -1, 0, 0}},
    {{3, 1, 4, 0}, {4, 5, 4, 0}, {4, 6, 7, 0}},  {{3, 1, 4, 0}, {5, 3, 4, 0}, {5, 6, 7, 0}},
    {{1, 1, 2, 4}, {2, 3, 2, 1}, {2, 3, 1, 0}},
};
#define WN_MIDS 10u
static const struct { wn_idea_t d; int8_t seq; } WN_MID[WN_MIDS] = {   /* d: something else, higher up; then the same again, a step lower or higher */
    {{{3, 1, 2, 2, 0}, {5, 5, 4, 3, 0}}, -1}, {{{2, 1, 1, 4, 0}, {5, 6, 5, 4, 0}}, -1},
    {{{2, 2, 4, 0, 0}, {5, 7, 5, 0, 0}}, -1}, {{{1, 1, 2, 4, 0}, {3, 4, 5, 3, 0}}, 1},
    {{{3, 3, 2, 0, 0}, {7, 5, 3, 0, 0}}, -1}, {{{4, 2, 2, 0, 0}, {5, 4, 3, 0, 0}}, -1},
    {{{1, 1, 1, 1, 4}, {5, 4, 3, 4, 5}}, -1}, {{{2, 2, 2, 2, 0}, {3, 5, 4, 3, 0}}, -1},
    {{{2, 1, 1, 2, 2}, {7, 7, 6, 5, 4}}, -1}, {{{3, 1, 4, 0, 0}, {3, 3, 5, 0, 0}}, 1},
};

static inline int32_t wn_deg_off(int32_t d)  /* a scale degree (0 the root) to semitones */
{
    static const int8_t S[7] = {0, 2, 4, 5, 7, 9, 11};
    int32_t o = 0;
    while (d < 0) { d += 7; o -= 12; }
    while (d >= 7) { d -= 7; o += 12; }
    return o + S[d];
}
/* Put a melody together. A long one says its ideas again, as a song does, so eight bars are only four ideas:
 *   2 bars: a b, or a c    4 bars: a b, a c    8 bars: a b, a c, d d', a c */
static inline void wn_bar(wn_puzzle_t *p, uint32_t bar, const uint8_t *len, const int8_t *deg, uint32_t max, int32_t up)
{
    uint32_t k, t = bar * WN_BAR;
    for (k = 0; k < max && len[k]; k++) {
        p->at[p->n] = (uint8_t)(len[k] & WN_R ? t + 1u : t);   /* (a rest of one tick) */
        p->dur[p->n] = len[k] & WN_R ? 1u : len[k];
        p->a[p->n++] = (int8_t)wn_deg_off(deg[k] + up);
        t += len[k] & 0x7Fu;
    }
}
static inline uint32_t wn_count_len(const uint8_t *len, uint32_t max)
{
    uint32_t n = 0;
    while (n < max && len[n])
        n++;
    return n;
}
static inline void wn_gen(uint32_t bars, uint32_t *rng, wn_puzzle_t *p)
{
    const wn_idea_t *a;
    uint32_t o, w, m = eo_rng(rng) % WN_MIDS, na;
    do {                                 /* (not the opening of the one before) */
        o = eo_rng(rng) % WN_OPENS;
    } while (o + 1u == p->open);
    p->open = (uint8_t)(o + 1u);
    a = &WN_OPEN[o];
    na = wn_count_len(a->len, 5u);
    do {                                 /* an answer that goes on from it: a third away at the most, and a number for each note in a short one */
        w = eo_rng(rng) % WN_ANSWERS;
    } while (wn_abs(WN_ANSWER[w].half[0] - a->deg[na - 1u]) > 2 || (bars <= 2u && na + wn_count_len(WN_ANSWER[w].len, 4u) > WN_MAX_BOX));
    p->n = 0;
    wn_bar(p, 0, a->len, a->deg, 5u, 0);
    wn_bar(p, 1, WN_ANSWER[w].len, bars > 2u || (eo_rng(rng) & 1u) ? WN_ANSWER[w].half : WN_ANSWER[w].home, 4u, 0);
    if (bars <= 2u) {
        int32_t lo = 99, hi = -99;
        for (m = 0; m < p->n; m++) {
            lo = p->a[m] < lo ? p->a[m] : lo;
            hi = p->a[m] > hi ? p->a[m] : hi;
        }
        if (hi - lo < 4) {               /* it hardly moves (sol and la only): come home instead */
            p->n = (uint8_t)na;
            wn_bar(p, 1, WN_ANSWER[w].len, WN_ANSWER[w].home, 4u, 0);
        }
        return;
    }
    wn_bar(p, 2, a->len, a->deg, 5u, 0);
    wn_bar(p, 3, WN_ANSWER[w].len, WN_ANSWER[w].home, 4u, 0);
    if (bars <= 4u)
        return;
    wn_bar(p, 4, WN_MID[m].d.len, WN_MID[m].d.deg, 5u, 0);
    wn_bar(p, 5, WN_MID[m].d.len, WN_MID[m].d.deg, 5u, WN_MID[m].seq);
    wn_bar(p, 6, a->len, a->deg, 5u, 0);
    wn_bar(p, 7, WN_ANSWER[w].len, WN_ANSWER[w].home, 4u, 0);
}

static inline int wn_change_ok(uint32_t kind, int32_t was, int32_t now, uint32_t len)   /* may this note (len: its length) become that one? */
{
    int32_t d = wn_abs(now - was);
    if (now == was || now < WN_OFF_LO || now > WN_OFF_HI)
        return 0;
    if (kind == WN_LEAP)
        return wn_in_scale(now) && d >= 3 && d <= 7;
    return len >= 2u && (kind == WN_STEP ? wn_in_scale(now) && d <= 2 : !wn_in_scale(now) && d == 1);   /* (never on a short note, in passing) */
}

static inline uint32_t wn_box(const wn_puzzle_t *p, uint32_t i)   /* the box a note is in */
{
    return p->bybar ? p->at[i] / WN_BAR : i;
}

static inline int wn_twice(uint32_t bars, uint32_t b)   /* does this bar of a long melody come more than once, note for note? (see wn_gen) */
{
    return bars == 4u ? b == 0u || b == 2u : b == 0u || b == 2u || b == 3u || b >= 6u;
}

/* Build a puzzle for a level: the melody, the change, the roots. p carries over from the puzzle before (start it with tune
 * 0xFF and the rest 0), so the same tune or the same mixed rule never comes twice running. */
static inline void wn_generate(uint32_t level, uint32_t root, uint32_t *rng, wn_puzzle_t *p)
{
    const wn_level_t *lv;
    uint32_t i, left, tries, change, kind, last = level >= WN_LEVELS;
    if (last) {            /* the final inspection: one level's rule at a time */
        uint32_t m = WN_MIX[eo_rng(rng) % sizeof WN_MIX];
        while (m == p->row)
            m = WN_MIX[eo_rng(rng) % sizeof WN_MIX];
        level = m;
    }
    lv = wn_level(level);
    p->row = (uint8_t)level;
    change = lv->change;
    kind = WN_ARC[last ? WN_LEVELS - 1u : level - 1u][p->round & 7u];
    if (p->miss >= 2u && kind != WN_OUT)
        kind--;
    if (change == WN_CH_NOTE && kind == WN_OUT && eo_rng(rng) % 3u == 0u)
        kind = WN_LEAP;
    p->kind = (uint8_t)kind;
    p->hard = 0;
    if (root < (uint32_t)WN_ROOT_LO || root > (uint32_t)WN_ROOT_HI)
        root = (uint32_t)WN_ROOT_LO;
    p->root1 = p->root2 = (uint8_t)root;
    if (!lv->bars) {
        uint32_t t = eo_rng(rng) % WN_TUNES, at = 0;
        if (t == p->tune)
            t = (t + 1u + eo_rng(rng) % (WN_TUNES - 1u)) % WN_TUNES;
        p->tune = (uint8_t)t;
        p->n = WN_TUNE[t].n;
        for (i = 0; i < p->n; i++) {
            p->a[i] = WN_TUNE[t].off[i];
            p->dur[i] = (uint8_t)(WN_TUNE[t].dur[i] * 2u);
            p->at[i] = (uint8_t)at;
            at += p->dur[i];
        }
    } else {
        p->tune = 0xFFu;
        wn_gen(lv->bars, rng, p);
    }
    p->bybar = lv->bars > 2u;
    p->nbox = p->bybar ? lv->bars : p->n;
    if (lv->shift) {                     /* the second play's root: 2 to 5 semitones away, still C4 to G4 */
        int32_t r2;
        do {
            int32_t d = 2 + (int32_t)(eo_rng(rng) % 4u);
            r2 = (int32_t)root + ((eo_rng(rng) & 1u) ? d : -d);
        } while (r2 < WN_ROOT_LO || r2 > WN_ROOT_HI);
        p->root2 = (uint8_t)r2;
    }
    for (i = 0; i < p->n; i++)
        p->b[i] = p->a[i];
    p->bad = 0;
    p->td = 0;
    p->tk = 0;
    if (lv->clear) {                     /* nothing wrong, about one time in three; never more than three rounds without */
        if (p->dry >= 3u || eo_rng(rng) % 4u == 0u) {
            p->dry = 0;
            return;
        }
        p->dry++;
    }
    p->hard = change == WN_CH_NOTE && kind == WN_STEP && p->bybar;
    left = lv->wrong;
    for (tries = 0; left && tries < 20000u; tries++) {   /* (every melody has an answer: see the test) */
        uint32_t k = eo_rng(rng) % p->n, x = wn_box(p, k);
        int32_t was = p->a[k], now = was + (int32_t)(eo_rng(rng) % 19u) - 9;
        if (p->bad >> x & 1u)
            continue;
        if (change == WN_CH_TIME) {  /* late: it starts a tick after its place; early: a tick before, into the end of the note before it */
            int32_t late = (int32_t)(eo_rng(rng) & 1u);
            if (!k || (late ? p->dur[k] < 2u : (uint32_t)p->at[k - 1u] + 2u > p->at[k]))
                continue;
            p->tk = (uint8_t)k;
            p->td = late ? 1 : -1;
        } else if (change == WN_CH_SWAP) {
            uint32_t j = eo_rng(rng) % p->n;
            int32_t far = wn_abs(p->a[j] - was);
            if (!far || (kind == WN_STEP ? far > 2 : far < 3))
                continue;
            p->b[k] = p->a[j];
            p->b[j] = (int8_t)was;
            p->bad |= (uint8_t)(1u << j);
            left--;
        } else {
            if (!wn_change_ok(left == lv->wrong ? kind : (uint32_t)WN_LEAP, was, now, p->dur[k]) || (p->hard && left == lv->wrong && !wn_twice(p->nbox, x)))
                continue;
            p->b[k] = (int8_t)now;
        }
        p->bad |= (uint8_t)(1u << x);
        left--;
    }
}

/* the key, the start and the length (in ticks) of note i in play 1 (the original) or play 2 (the changed one, on its own root) */
static inline uint32_t wn_key(const wn_puzzle_t *p, uint32_t play, uint32_t i)
{
    return (uint32_t)(play == 2u ? (int32_t)p->root2 + p->b[i] : (int32_t)p->root1 + p->a[i]);
}
static inline uint32_t wn_at(const wn_puzzle_t *p, uint32_t play, uint32_t i)
{
    return (uint32_t)((int32_t)p->at[i] + (play == 2u && p->td && i == p->tk ? p->td : 0));
}
static inline uint32_t wn_len(const wn_puzzle_t *p, uint32_t play, uint32_t i)
{
    uint32_t end = (uint32_t)p->at[i] + p->dur[i];
    if (play == 2u && p->td && i + 1u == p->tk && end > wn_at(p, 2u, i + 1u))
        end = wn_at(p, 2u, i + 1u);      /* the next one comes early: this one is cut short */
    return end - wn_at(p, play, i);
}

/* Evaluate: the box of the key you pressed (nbox: ALL CLEAR, on a level that has it; -1: not an answer key) */
static inline int wn_box_of_key(const wn_puzzle_t *p, uint32_t key)
{
    uint32_t i, n = p->nbox + (wn_level(p->row)->clear ? 1u : 0u);
    for (i = 0; i < n && i <= WN_MAX_BOX; i++)
        if (WN_POS_KEY[i] == key)
            return (int)i;
    return -1;
}
static inline uint32_t wn_box_keys(uint32_t boxes)   /* the keys of a set of boxes */
{
    uint32_t i, m = 0;
    for (i = 0; i <= WN_MAX_BOX; i++)
        if (boxes >> i & 1u)
            m |= 1u << WN_POS_KEY[i];
    return m;
}
static inline uint32_t wn_answer_keys(const wn_puzzle_t *p)
{
    return wn_box_keys((1u << (p->nbox + (wn_level(p->row)->clear ? 1u : 0u))) - 1u);
}

/* ---- the chords under a melody (from level 5): one a bar, picked to fit the right version, and the same under both plays, so the
 * only thing that changes is still the wrong note. A chord is a degree of the major scale, 0 to 6. */
#define WN_CHORD_LV 5u                   /* the first level with chords */
static inline uint32_t wn_chord_ok(uint32_t level, uint32_t d)   /* may this level use the chord on degree d? I, IV, V and vi, then ii as well */
{
    return d == 0u || d == 3u || d == 4u || d == 5u || (d == 1u && level >= 7u);
}
static inline uint32_t wn_in_chord(int32_t off, uint32_t d)      /* is a note of the scale in the triad on degree d? */
{
    uint32_t k;
    for (k = 0; k < 6u; k += 2u)
        if ((off - wn_deg_off((int32_t)(d + k)) + 48) % 12 == 0)
            return 1;
    return 0;
}
static inline uint32_t wn_harmony(const wn_puzzle_t *p, uint32_t level, uint8_t *ch)   /* the chord of each bar: -> how many bars */
{
    static const int8_t PRIOR[6] = {3, 1, 0, 2, 2, 1};   /* (the plainer the chord, the more likely) */
    uint32_t end = p->n ? (uint32_t)p->at[p->n - 1u] + p->dur[p->n - 1u] : 0u, bars = (end + WN_BAR - 1u) / WN_BAR, b, d, i;
    if (bars > WN_MAX_BARS)
        bars = WN_MAX_BARS;
    for (b = 0; b < bars; b++) {
        int32_t best = -1000;
        for (d = 0; d < 6u; d++) {
            int32_t sc = PRIOR[d];
            if (!wn_chord_ok(level, d))
                continue;
            for (i = 0; i < p->n; i++) {
                uint32_t t = p->at[i];
                int32_t w = p->dur[i] * 2 + (t % 4u == 0u ? 3 : 0);   /* long notes and the ones on the strong beats count most */
                if (t / WN_BAR == b)
                    sc += wn_in_chord(p->a[i], d) ? w : -w;
            }
            if (b + 1u == bars && d == 0u)
                sc += 14;                /* home at the end, if the melody allows it */
            if (b && ch[b - 1u] == d)
                sc -= b & 1u ? 3 : 1;    /* and it likes to move */
            if (sc > best) {
                best = sc;
                ch[b] = (uint8_t)d;
            }
        }
    }
    return bars;
}
static inline void wn_voicing(uint32_t level, uint32_t d, int32_t root, int32_t *out)   /* the pad's four notes (MIDI, -1: none), close together under the melody, root the key's: triads, then sevenths, then ninths without the root (the bass has it) */
{
    uint32_t k, from = level >= 10u ? 1u : 0u, n = level >= 8u ? 4u : 3u;
    for (k = 0; k < 4u; k++) {
        int32_t m = -1;
        if (k < n) {
            m = root + wn_deg_off((int32_t)(d + 2u * (k + from)));
            while (m > 61)
                m -= 12;
            while (m < 50)
                m += 12;
        }
        out[k] = m;
    }
}
