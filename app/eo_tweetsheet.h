/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 asilagy */
/* Tweet Sheet: the birds' game (THE ENSEMBLE). Sight reading: notes sit on the telephone wires, which are a treble staff,
 * and you play them left to right. Untimed. The levels, the key signatures and the phrase generator. Pure C
 * (tests/host/tweetsheet_test.c builds it natively). Everything is placed on staff steps: step 0 is C4 (the ledger line
 * under the wires), step 2 E4 (the bottom wire), step 10 F5 (the top wire), step 11 G5 (the space above it). A key's
 * signature turns a step into its pitch, so every phrase is spelled in its key and starts from its root (tonic). */
#pragma once
#include "eo_music.h"

#define TS_LEVELS 10u
#define TS_MAX_LEN 8u
#define TS_STEP_MAX 11                   /* G5: the space above the top wire (the keyboard's top key) */
#define TS_KEY_C4 7                      /* the keyboard's key for C4 (key 0 is F3) */

enum { TS_K_C, TS_K_G, TS_K_F, TS_K_D, TS_KEYS, TS_K_MIX = TS_KEYS };   /* the keys used; TS_K_MIX: one of them, each phrase */
static const uint8_t TS_TONIC[TS_KEYS] = {0, 4, 3, 1};               /* the tonic's step: C4, G4, F4, D4 */
static const int8_t TS_SIG[TS_KEYS][7] = {                           /* each letter's alteration, C D E F G A B */
    {0, 0, 0, 0, 0, 0, 0},
    {0, 0, 0, 1, 0, 0, 0},               /* G: F# */
    {0, 0, 0, 0, 0, 0, -1},              /* F: Bb */
    {1, 0, 0, 1, 0, 0, 0},               /* D: F# C# */
};
static const char *const TS_KEY_NAME[TS_KEYS] = {"C", "G", "F", "D"};

typedef struct {
    uint8_t key;                         /* TS_K_* */
    uint8_t lo, hi;                      /* the steps the phrase may use */
    uint8_t len;                         /* notes in a phrase */
    uint8_t move;                        /* the largest move between notes, in steps (1 steps, 2 thirds, 4 up to a fifth) */
    uint8_t start;                       /* 0: the phrase starts on the root; 1: on a note of the root's chord */
    uint8_t must;                        /* a step the phrase reaches at least once (0: none): the new notes of the level */
    uint8_t letter;                      /* a letter (1 C .. 7 B) the phrase holds at least once (0: none): the key's new sharp or flat */
    uint8_t sag;                         /* the wire: 0 straight, 1 sagging, 2 swinging in the wind */
    uint8_t rounds;                      /* phrases read clean (no miss) to pass the level */
} ts_level_t;

/* One new thing per level (DRAFT defaults). Fields: key, lo, hi, len, move, start, must, letter, sag, rounds. */
static const ts_level_t TS_LV[TS_LEVELS] = {
    /* 1*/ {TS_K_C, 0, 2, 3, 1, 0, 0, 0, 0, 4},     /* C D E: middle C on its ledger line and the bottom wire */
    /* 2*/ {TS_K_C, 0, 4, 4, 1, 0, 4, 0, 0, 5},     /* up to G4, steps */
    /* 3*/ {TS_K_C, 0, 4, 5, 2, 1, 0, 0, 0, 5},     /* thirds: skip a wire */
    /* 4*/ {TS_K_C, 0, 4, 5, 2, 1, 0, 0, 1, 5},     /* the wire sags: read the wires, not the screen */
    /* 5*/ {TS_K_C, 0, 7, 5, 2, 1, 5, 0, 0, 5},     /* A4 B4 C5: up to the middle of the wires */
    /* 6*/ {TS_K_C, 0, 7, 6, 4, 1, 0, 0, 0, 5},     /* leaps, up to a fifth */
    /* 7*/ {TS_K_C, 0, 11, 6, 2, 1, 8, 0, 0, 6},    /* the top of the wires: D5 to G5 */
    /* 8*/ {TS_K_G, 0, 11, 6, 2, 0, 0, 4, 0, 6},    /* key of G: every F is F# */
    /* 9*/ {TS_K_F, 0, 11, 6, 4, 0, 0, 7, 0, 6},    /* key of F: every B is Bb */
    /*10*/ {TS_K_MIX, 0, 11, 7, 4, 1, 0, 0, 2, 6},  /* any of the four keys, the wire swings */
};

static inline const ts_level_t *ts_level(uint32_t level)   /* 1-based, clamped */
{
    return &TS_LV[level < 1u ? 0u : level > TS_LEVELS ? TS_LEVELS - 1u : level - 1u];
}

static inline int32_t ts_step_semis(uint32_t key, int32_t step)   /* a step in a key: semitones above C4 */
{
    static const int8_t NAT[7] = {0, 2, 4, 5, 7, 9, 11};
    int32_t l = ((step % 7) + 7) % 7, o = (step - l) / 7;
    return o * 12 + NAT[l] + TS_SIG[key < TS_KEYS ? key : 0u][l];
}
static inline uint32_t ts_step_key(uint32_t key, int32_t step)   /* ... the keyboard's key */
{
    return (uint32_t)(TS_KEY_C4 + ts_step_semis(key, step));
}

typedef struct {
    uint8_t n;                           /* notes */
    uint8_t key;                         /* TS_K_C .. TS_K_D (never MIX) */
    int8_t step[TS_MAX_LEN];             /* each note's staff step */
    uint8_t bird[TS_MAX_LEN];            /* which bird each note is (0 the dog, 1 the fish, 2 the horse): its colour and voice */
} ts_phrase_t;

static inline int ts_chord_tone(uint32_t key, int32_t step)   /* on the root's chord (1, 3 or 5)? */
{
    int32_t d = (((step - (int32_t)TS_TONIC[key]) % 7) + 7) % 7;
    return d == 0 || d == 2 || d == 4;
}

/* a phrase for the level: a walk over the steps, never a repeated note, the moves no larger than the level's; it starts
 * on the root (or a note of its chord) and ends on its chord. A few tries until it holds the level's new note or letter. */
static inline void ts_generate(uint32_t level, uint32_t *rng, uint32_t last_key, ts_phrase_t *p)
{
    const ts_level_t *lv = ts_level(level);
    uint32_t key = lv->key, tries, i;
    if (key == TS_K_MIX) {               /* a different key from the last phrase's */
        key = eo_rng(rng) % TS_KEYS;
        if (key == last_key)
            key = (key + 1u) % TS_KEYS;
    }
    p->key = (uint8_t)key;
    p->n = lv->len > TS_MAX_LEN ? TS_MAX_LEN : lv->len;
    for (tries = 0; tries < 40u; tries++) {
        int32_t s, opts[6], no = 0, k, ok_must = !lv->must, ok_let = !lv->letter;
        for (k = 0; k < 12; k++) {       /* the starts: the root, or the notes of its chord, within the range */
            int32_t st = (int32_t)TS_TONIC[key] + (k / 3) * 7 + (k % 3) * 2 - 7;
            if (st < (int32_t)lv->lo || st > (int32_t)lv->hi || (!lv->start && (k % 3)) || no >= 6)
                continue;
            opts[no++] = st;
        }
        if (!no)
            opts[no++] = (int32_t)TS_TONIC[key];
        s = opts[!lv->start ? 0 : eo_rng(rng) % (uint32_t)no];
        for (i = 0; i < p->n; i++) {
            if (i) {
                int32_t mv, tgt;
                uint32_t r = eo_rng(rng) % 10u;
                mv = lv->move >= 4u ? (r < 4u ? 1 : r < 7u ? 2 : r < 9u ? 3 : 4) : lv->move >= 2u ? (r < 6u ? 1 : 2) : 1;
                if (eo_rng(rng) & 1u)
                    mv = -mv;
                tgt = s + mv;
                if (tgt < (int32_t)lv->lo || tgt > (int32_t)lv->hi)
                    tgt = s - mv;        /* bounce off the end of the range */
                if (i == p->n - 1u && !ts_chord_tone(key, tgt)) {   /* end on the root's chord: the nearest such note within a move */
                    int32_t d, m = (int32_t)lv->move + 1;   /* (one more than a move, if need be: from the top of a range the chord can be a fourth away) */
                    for (d = 1; d <= m; d++) {
                        int32_t a = s + ((eo_rng(rng) & 1u) ? d : -d), b = 2 * s - a;
                        if (a >= (int32_t)lv->lo && a <= (int32_t)lv->hi && ts_chord_tone(key, a)) { tgt = a; break; }
                        if (b >= (int32_t)lv->lo && b <= (int32_t)lv->hi && ts_chord_tone(key, b)) { tgt = b; break; }
                    }
                }
                s = tgt;
            }
            p->step[i] = (int8_t)s;
            p->bird[i] = (uint8_t)(eo_rng(rng) % 3u);
            if (lv->must && s >= (int32_t)lv->must)
                ok_must = 1;
            if (lv->letter && ((s % 7) + 7) % 7 == (int32_t)lv->letter - 1)
                ok_let = 1;
        }
        if (ok_must && ok_let)
            break;
    }
    for (i = 1; i < p->n; i++)           /* never three of the same bird in a row: the voices take turns */
        if (i >= 2u && p->bird[i] == p->bird[i - 1u] && p->bird[i] == p->bird[i - 2u])
            p->bird[i] = (uint8_t)((p->bird[i] + 1u) % 3u);
}

/* the wire's sag at x (0..239), in pixels down: none at the poles, `amt` in the middle */
static inline int32_t ts_sag_at(int32_t x, int32_t amt)
{
    int32_t u = x - 120;
    if (u < -120)
        u = -120;
    if (u > 120)
        u = 120;
    return amt * (14400 - u * u) / 14400;
}
