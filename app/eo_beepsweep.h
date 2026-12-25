/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 asilagy */
/* Beep Sweep: the crab beachcomber's game. The detector sounds the treasure tone (the reference), then sweeps the beach: a
 * stream of beeps goes by, and the treasure tone comes back once among them. Dig (any key) while it sounds. Pitch memory and
 * pitch detection, and the one game where pressing at the right moment is the mechanic. The stream is one of three kinds: a
 * simple melody of beeps, a pitch bend (one tone that glides and crosses the treasure tone once), or a sample-and-hold run
 * (fast random steps). On the "good energy" levels one decoy is the treasure tone 32 cents off (the gap between 432 and 440
 * Hz), and his detector pings at it. The levels and the sweep generator; pure C (tests/host/beepsweep_test.c builds it). */
#pragma once
#include "eo_music.h"

#define BS_LEVELS 8u
#define BS_MAX 20u                       /* steps in a sweep at most (the sequencer holds 24 notes) */
#define BS_REF_LO 7                      /* the treasure tone: C4 to C5 (key 0 is F3) */
#define BS_REF_HI 19
#define BS_KEY_LO 3                      /* every beep stays on the keyboard, and not too low for the speaker */
#define BS_KEY_HI 26
#define BS_NEAR_CENTS 32                 /* the good-energy spot: 432 Hz against 440 Hz is about 32 cents */
#define BS_HIT_CENTS 30                  /* a glide counts as the treasure tone within this many cents of it */
#define BS_EARLY_MS 80u                  /* a dig sooner than this after the treasure tone starts was a guess (it counts for the beep before) */
#define BS_GRACE_MS 450u                 /* and a dig this long after it stops still counts (the reaction) */

enum { BS_MEL, BS_BEND, BS_SH };         /* a melody of beeps, a pitch bend, a sample-and-hold run */

typedef struct {
    uint8_t kind;                        /* BS_MEL, BS_BEND or BS_SH (level 8: 0xFF, any of them) */
    uint8_t n;                           /* beeps (BS_MEL, BS_SH) */
    uint8_t mind;                        /* a decoy is at least this many semitones from the treasure tone */
    uint8_t near;                        /* a decoy 32 cents off the treasure tone (1: the detector pings at it; 2: no ping) */
    uint8_t late;                        /* the treasure tone comes back in the second half */
    uint16_t step;                       /* ms a beep (BS_MEL, BS_SH), or cents a second (BS_BEND) */
    uint8_t turn;                        /* BS_BEND: how close a near turn comes, in tens of cents */
    uint8_t rounds;                      /* sweeps found to pass the level */
} bs_level_t;

#define BS_ANY 0xFFu
/* One new thing per level. Fields: kind, n, mind, near, late, step, turn, rounds. */
static const bs_level_t BS_LV[BS_LEVELS] = {
    /* 1*/ {BS_MEL, 5, 5, 0, 0, 700, 0, 5},     /* low tide: five slow beeps, the decoys far away */
    /* 2*/ {BS_MEL, 6, 3, 0, 0, 650, 0, 6},     /* the decoys come closer */
    /* 3*/ {BS_MEL, 7, 1, 0, 0, 560, 0, 6},     /* a semitone away: the neighbours */
    /* 4*/ {BS_MEL, 7, 2, 1, 0, 600, 0, 6},     /* good energy: one decoy is 32 cents off, and the detector pings at it */
    /* 5*/ {BS_BEND, 0, 0, 0, 0, 260, 15, 6},   /* the bend: one tone glides, turns back once, and crosses the treasure tone once */
    /* 6*/ {BS_SH, 16, 1, 0, 0, 240, 0, 6},     /* sample and hold: fast random steps */
    /* 7*/ {BS_MEL, 10, 1, 2, 1, 440, 0, 6},    /* a longer sweep, the treasure late, and an off spot with no ping */
    /* 8*/ {BS_ANY, 18, 1, 2, 1, 180, 8, 8},    /* the whole beach: any kind, faster, closer */
};

static inline const bs_level_t *bs_level(uint32_t level)   /* 1-based, clamped */
{
    return &BS_LV[level < 1u ? 0u : level > BS_LEVELS ? BS_LEVELS - 1u : level - 1u];
}

/* A sweep: steps in time order. A beep is a key and its detune; a glide segment is the treasure key with a start and an end
 * detune (cents), played legato into the next. The treasure is step `hit`; hit_a..hit_b is when a dig finds it (ms from the
 * sweep's start, the reaction included). `near` is the good-energy step (0xFF: none). */
typedef struct {
    uint8_t kind, n, ref, hit, near;
    uint8_t key[BS_MAX];
    int16_t c0[BS_MAX], c1[BS_MAX];      /* cents at the start and the end of the step */
    uint16_t at[BS_MAX], len[BS_MAX];    /* ms from the sweep's start; how long it sounds */
    uint16_t hit_a, hit_b, end;          /* the dig window, and when the sweep is over */
    uint8_t hunch;                       /* his hunch: the step where he shouts THIS ONE (always wrong), 0xFF none (bs_add_hunch) */
    uint16_t hunch_a, hunch_b;           /* when he shouts, and until when a dig counts as trusting him (ms into the sweep) */
} bs_sweep_t;

static inline int32_t bs_iabs(int32_t a) { return a < 0 ? -a : a; }

static inline uint32_t bs_decoy(uint32_t ref, uint32_t mind, uint32_t *rng)   /* a key within a fifth of ref, at least mind away */
{
    for (;;) {
        int32_t d = (int32_t)(eo_rng(rng) % 15u) - 7, k = (int32_t)ref + d;
        if (bs_iabs(d) >= (int32_t)(mind ? mind : 1u) && k >= BS_KEY_LO && k <= BS_KEY_HI)
            return (uint32_t)k;
    }
}

static inline void bs_window(bs_sweep_t *s)   /* a beep's dig window: from just after it starts to a reaction after it stops */
{
    s->hit_a = (uint16_t)(s->at[s->hit] + BS_EARLY_MS);
    s->hit_b = (uint16_t)(s->at[s->hit] + s->len[s->hit] + BS_GRACE_MS);
}

static inline void bs_gen_beeps(const bs_level_t *lv, uint32_t kind, bs_sweep_t *s, uint32_t *rng)
{
    uint32_t i, n = lv->n, lo, step = lv->step, gate = kind == BS_SH ? 100u : 65u;
    if (kind == BS_MEL && n > 12u)       /* (the last level's melody: fewer, quicker beeps) */
        n = 12u;
    if (kind == BS_MEL && step < 300u)
        step = 300u;
    s->n = (uint8_t)n;
    lo = kind == BS_SH ? 3u : lv->late ? n / 2u : 1u;   /* never first: there must be something to hear it among */
    s->hit = (uint8_t)(lo + eo_rng(rng) % (n - (kind == BS_SH ? 2u : 0u) - lo));
    for (i = 0; i < n; i++) {
        uint32_t k = i == s->hit ? s->ref : bs_decoy(s->ref, lv->mind, rng);
        if (i && k == s->key[i - 1u] && i != s->hit && i - 1u != s->hit)
            k = bs_decoy(s->ref, lv->mind, rng);   /* (a repeat now and then is fine; two in a row, less often) */
        s->key[i] = (uint8_t)k;
        s->c0[i] = s->c1[i] = 0;
        s->at[i] = (uint16_t)(i * step);
        s->len[i] = (uint16_t)(step * gate / 100u);
    }
    s->near = 0xFFu;
    bs_window(s);
    if (lv->near) {                      /* the good-energy spot: a decoy becomes the treasure tone, 32 cents off, well before the */
        uint32_t j;                      /* treasure or well after its window (a dig on it must never count as a find) */
        do
            j = eo_rng(rng) % n;
        while (!(j + 1u < s->hit || (j > s->hit && s->at[j] > s->hit_b)));
        s->near = (uint8_t)j;
        s->key[j] = s->ref;
        s->c0[j] = s->c1[j] = (int16_t)((eo_rng(rng) & 1u) ? BS_NEAR_CENTS : -BS_NEAR_CENTS);
    }
    s->end = (uint16_t)(s->at[n - 1u] + step + BS_GRACE_MS);
}

/* The bend: a path through points (cents from the treasure tone) that crosses it exactly once and, once, turns back near it
 * without crossing. Either the near turn comes first, or the crossing does. */
static inline void bs_gen_bend(const bs_level_t *lv, bs_sweep_t *s, uint32_t *rng)
{
    int32_t pt[5], side = (eo_rng(rng) & 1u) ? 1 : -1, turn = (int32_t)lv->turn * 10, i, t = 0, rate = lv->step ? lv->step : 260;
    int32_t tn = turn + (int32_t)(eo_rng(rng) % 6u) * 10;   /* the near turn: turn to turn + 50 cents short */
    if (rate < 260)
        rate = 260 + (int32_t)(eo_rng(rng) % 3u) * 60;      /* (the last level: the glide is quicker) */
    pt[0] = side * (400 + (int32_t)(eo_rng(rng) % 4u) * 100);
    if (eo_rng(rng) & 1u) {              /* the near turn first */
        pt[1] = side * tn;
        pt[2] = side * (300 + (int32_t)(eo_rng(rng) % 3u) * 100);
        pt[3] = -side * (300 + (int32_t)(eo_rng(rng) % 4u) * 100);   /* the crossing */
        s->hit = 2;
        s->n = 3;
    } else {
        pt[1] = -side * (300 + (int32_t)(eo_rng(rng) % 3u) * 100);   /* the crossing */
        pt[2] = -side * tn;
        pt[3] = -side * (400 + (int32_t)(eo_rng(rng) % 3u) * 100);
        s->hit = 0;
        s->n = 3;
    }
    for (i = 0; i < 3; i++) {
        int32_t d = bs_iabs(pt[i + 1] - pt[i]), len = d * 1000 / rate;
        s->key[i] = s->ref;
        s->c0[i] = (int16_t)pt[i];
        s->c1[i] = (int16_t)pt[i + 1];
        s->at[i] = (uint16_t)t;
        s->len[i] = (uint16_t)len;
        t += len;
    }
    {                                    /* the window: when the crossing passes within BS_HIT_CENTS, then the reaction */
        int32_t a = s->c0[s->hit], b = s->c1[s->hit], L = s->len[s->hit], ta, tb;
        ta = (int32_t)s->at[s->hit] + L * (bs_iabs(a) - BS_HIT_CENTS) / bs_iabs(b - a);
        tb = (int32_t)s->at[s->hit] + L * (bs_iabs(a) + BS_HIT_CENTS) / bs_iabs(b - a);
        s->hit_a = (uint16_t)ta;
        s->hit_b = (uint16_t)(tb + (int32_t)BS_GRACE_MS);
    }
    s->near = 0xFFu;
    s->end = (uint16_t)(t + (int32_t)BS_GRACE_MS);
}

/* a sweep for a level (ref 0xFF: a treasure tone of its own choosing, C4 to C5) */
static inline void bs_generate(uint32_t level, uint32_t ref, uint32_t *rng, bs_sweep_t *s)
{
    const bs_level_t *lv = bs_level(level);
    uint32_t kind = lv->kind;
    if (ref < (uint32_t)BS_REF_LO || ref > (uint32_t)BS_REF_HI)
        ref = (uint32_t)BS_REF_LO + eo_rng(rng) % (uint32_t)(BS_REF_HI - BS_REF_LO + 1);
    if (kind == BS_ANY)
        kind = eo_rng(rng) % 3u;
    s->kind = (uint8_t)kind;
    s->ref = (uint8_t)ref;
    s->hunch = 0xFFu;
    s->hunch_a = s->hunch_b = 0;
    if (kind == BS_BEND)
        bs_gen_bend(lv, s, rng);
    else
        bs_gen_beeps(lv, kind, s, rng);
}

/* a dig at t ms into the sweep: 1 it found the treasure; 0 it did not */
static inline int bs_dig_ok(const bs_sweep_t *s, uint32_t t)
{
    return t >= s->hit_a && t <= s->hit_b;
}

/* the step sounding at t (-1: none) */
static inline int32_t bs_step_at(const bs_sweep_t *s, uint32_t t)
{
    uint32_t i;
    for (i = 0; i < s->n; i++)
        if (t >= s->at[i] && t < (uint32_t)s->at[i] + s->len[i])
            return (int32_t)i;
    return -1;
}

/* the step a wrong dig was most likely meant for: the last one that started at least BS_EARLY_MS before it */
static inline int32_t bs_dug_step(const bs_sweep_t *s, uint32_t t)
{
    int32_t i, best = -1;
    for (i = 0; i < (int32_t)s->n; i++)
        if ((uint32_t)s->at[i] + BS_EARLY_MS <= t)
            best = i;
    return best;
}

/* His hunch: the crab is sure, out loud, and wrong. A decoy where he shouts THIS ONE (on a bend: the near turn, where the tone
 * comes close and turns back). Never the treasure, never the good-energy spot or beside either, and never close enough in time
 * that a dig on his hunch could count as a find. Before the treasure if it can be (a tease), else well after its window. */
static inline int bs_overlap(uint32_t a0, uint32_t a1, uint32_t b0, uint32_t b1) { return a0 <= b1 && b0 <= a1; }
static inline void bs_add_hunch(bs_sweep_t *s, uint32_t *rng)
{
    uint32_t c[BS_MAX], nc = 0, j, pass;
    s->hunch = 0xFFu;
    if (s->kind == BS_BEND) {
        uint32_t p = s->hit == 2u ? 1u : 2u, t = s->at[p], a = t > 350u ? t - 350u : 0u, b = t + 650u;
        if (!bs_overlap(a, b, s->hit_a, s->hit_b)) {
            s->hunch = (uint8_t)p;
            s->hunch_a = (uint16_t)a;
            s->hunch_b = (uint16_t)b;
        }
        return;
    }
    for (pass = 0; pass < 2u && !nc; pass++)
        for (j = 0; j < s->n; j++) {
            uint32_t a = s->at[j], b = a + s->len[j] + BS_GRACE_MS;
            if (j == s->hit || j == s->near || j + 1u == s->near || j + 1u == s->hit || s->hit + 1u == j || (pass == 0u && j > s->hit))
                continue;
            if (bs_overlap(a, b, s->hit_a, s->hit_b))
                continue;
            c[nc++] = j;
        }
    if (!nc)
        return;
    j = c[eo_rng(rng) % nc];
    s->hunch = (uint8_t)j;
    s->hunch_a = s->at[j];
    s->hunch_b = (uint16_t)(s->at[j] + s->len[j] + BS_GRACE_MS);
}
