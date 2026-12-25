/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 asilagy */
/* Chord Detective: the raccoon's game. A progression of chords plays, and you pin each chord onto his red-string board
 * in order, on the key of its card. The chords are roles, not numbers: home is the alibi, the five is the motive (the
 * tension), the four is the getaway, minor chords are secrets. Each round is a case file that reskins the main roles
 * (in the orange juice case the five is the factory). From level 6 the home key moves, but the cards stay on their keys:
 * a role is a role in any key. The levels, the progressions, the cases, the voicings and the puzzle maker. Pure C
 * (tests/host/chorddet_test.c builds it natively). */
#pragma once
#include "eo_music.h"

#define CD_LEVELS 8u
#define CD_MAX_LEN 5u
#define CD_HOME_KEY 7u                   /* C4: a card's key is its chord's root counted from home, as if home were C */

/* the roles: a chord's root above home (semitones) and its quality */
enum { CR_I, CR_ii, CR_IV, CR_V, CR_vi, CR_i, CR_iv, CR_bVI, CR_bVII, CR_II, CR_III, CR_N };
enum { CQ_MAJ, CQ_MIN };
enum { CF_HOME, CF_GETAWAY, CF_MOTIVE, CF_OTHER };       /* the three roles a case reskins (the major or the minor one) */
typedef struct { uint8_t root, q, fn; const char *name; } cd_role_t;
static const cd_role_t CD_ROLE[CR_N] = {
    {0, CQ_MAJ, CF_HOME, "HOME"},            /* the alibi */
    {2, CQ_MIN, CF_OTHER, "LOOKOUT"},        /* sets up the motive */
    {5, CQ_MAJ, CF_GETAWAY, "GETAWAY"},
    {7, CQ_MAJ, CF_MOTIVE, "MOTIVE"},        /* the tension */
    {9, CQ_MIN, CF_OTHER, "SECRET"},         /* a minor chord: a secret */
    {0, CQ_MIN, CF_HOME, "HIDEOUT"},         /* home, in a minor key */
    {5, CQ_MIN, CF_GETAWAY, "COVER-UP"},
    {8, CQ_MAJ, CF_OTHER, "STASH"},
    {10, CQ_MAJ, CF_OTHER, "BACK DOOR"},
    {2, CQ_MAJ, CF_OTHER, "SNITCH"},         /* the five of the five: it tips off the motive */
    {4, CQ_MAJ, CF_OTHER, "MOLE"},           /* the five of the secret */
};
static inline uint32_t cd_role_key(uint32_t r) { return CD_HOME_KEY + CD_ROLE[r].root; }

typedef struct {
    uint8_t cards[6];                    /* the roles you choose between (0xFF ends the list); no two share a key */
    uint8_t shift;                       /* home moves from round to round */
    uint8_t reveal;                      /* the first chord is pinned for you */
    uint8_t rounds;                      /* cases solved first try to pass the level */
    uint8_t first, count;                /* the level's progressions: CD_PROG[first .. first + count - 1] */
} cd_level_t;

/* the progressions, as roles; 0xFF ends a short one */
#define X 0xFFu
static const uint8_t CD_PROG[][CD_MAX_LEN] = {
    /* level 1: home, getaway, motive */
    {CR_I, CR_IV, CR_V, X, X}, {CR_I, CR_V, CR_I, X, X}, {CR_I, CR_IV, CR_V, CR_I, X}, {CR_I, CR_V, CR_IV, CR_I, X},
    {CR_I, CR_IV, CR_I, CR_V, X}, {CR_I, CR_V, CR_I, CR_IV, X},
    /* 2: and the secret */
    {CR_I, CR_V, CR_vi, CR_IV, X}, {CR_I, CR_vi, CR_IV, CR_V, X}, {CR_I, CR_IV, CR_vi, CR_V, X}, {CR_vi, CR_IV, CR_I, CR_V, X},
    {CR_I, CR_vi, CR_V, CR_I, X},
    /* 3: and the lookout (the two-five-one family) */
    {CR_ii, CR_V, CR_I, X, X}, {CR_I, CR_ii, CR_V, CR_I, X}, {CR_I, CR_vi, CR_ii, CR_V, X}, {CR_ii, CR_V, CR_I, CR_vi, X},
    {CR_I, CR_IV, CR_ii, CR_V, X}, {CR_vi, CR_ii, CR_V, CR_I, X},
    /* 4 and 7: a minor key */
    {CR_i, CR_iv, CR_V, CR_i, X}, {CR_i, CR_bVI, CR_bVII, CR_i, X}, {CR_i, CR_bVII, CR_bVI, CR_V, X}, {CR_i, CR_bVI, CR_iv, CR_V, X},
    {CR_i, CR_iv, CR_bVII, CR_i, X}, {CR_i, CR_V, CR_i, CR_iv, X}, {CR_i, CR_bVII, CR_bVI, CR_bVII, CR_i},
    {CR_i, CR_iv, CR_bVI, CR_V, CR_i},
    /* 5 and 8: the tip-offs (secondary dominants) */
    {CR_I, CR_II, CR_V, CR_I, X}, {CR_I, CR_III, CR_vi, CR_IV, X}, {CR_I, CR_vi, CR_II, CR_V, X}, {CR_I, CR_IV, CR_II, CR_V, X},
    {CR_I, CR_III, CR_vi, CR_II, CR_V}, {CR_I, CR_II, CR_IV, CR_V, CR_I},
};
#undef X
#define CD_NPROG (sizeof CD_PROG / sizeof CD_PROG[0])

/* Fields: cards, shift, reveal, rounds, first, count. One new thing per level. */
static const cd_level_t CD_LV[CD_LEVELS] = {
    /*1*/ {{CR_I, CR_IV, CR_V, 0xFF}, 0, 1, 4, 0, 6},                            /* home, getaway, motive */
    /*2*/ {{CR_I, CR_IV, CR_V, CR_vi, 0xFF}, 0, 1, 5, 6, 5},                     /* the secret (a minor chord) */
    /*3*/ {{CR_I, CR_ii, CR_IV, CR_V, CR_vi, 0xFF}, 0, 0, 5, 11, 6},             /* the lookout; nothing pinned for you now */
    /*4*/ {{CR_i, CR_iv, CR_V, CR_bVI, CR_bVII, 0xFF}, 0, 0, 5, 17, 6},          /* a minor key: the hideout */
    /*5*/ {{CR_I, CR_II, CR_III, CR_IV, CR_V, CR_vi}, 0, 0, 5, 25, 6},           /* the tip-offs */
    /*6*/ {{CR_I, CR_ii, CR_IV, CR_V, CR_vi, 0xFF}, 1, 0, 5, 6, 11},             /* home moves: levels 2 and 3 in any key */
    /*7*/ {{CR_i, CR_iv, CR_V, CR_bVI, CR_bVII, 0xFF}, 1, 0, 5, 17, 8},          /* the minor key, in any key */
    /*8*/ {{CR_I, CR_II, CR_III, CR_IV, CR_V, CR_vi}, 1, 0, 6, 25, 6},           /* the synthesizer case */
};
static inline const cd_level_t *cd_level(uint32_t level)   /* 1-based, clamped */
{
    return &CD_LV[level < 1u ? 0u : level > CD_LEVELS ? CD_LEVELS - 1u : level - 1u];
}
static inline uint32_t cd_ncards(const cd_level_t *lv)
{
    uint32_t n = 0;
    while (n < 6u && lv->cards[n] != 0xFFu)
        n++;
    return n;
}
static inline int cd_card_of_key(const cd_level_t *lv, uint32_t key)   /* the role whose card is on this key, or -1 */
{
    uint32_t i, n = cd_ncards(lv);
    for (i = 0; i < n; i++)
        if (cd_role_key(lv->cards[i]) == key)
            return lv->cards[i];
    return -1;
}

/* the cases: each reskins home, the getaway and the motive, and has its absurd photo (where a wrong string goes) */
typedef struct { const char *title, *home, *getaway, *motive, *photo; } cd_case_t;
#define CD_CASES 8u
#define CD_CASE_SYNTH 7u                 /* the last one: the last level's case */
static const cd_case_t CD_CASE[CD_CASES] = {
    {"THE ORANGE JUICE CASE", "THE CARTON", "THE TRUCK", "THE FACTORY", "A JUICE BOX"},
    {"THE RED LIGHT CASE", "THE CORNER", "THE ALLEY", "THE LIGHTS", "A PIGEON"},
    {"THE ELEVATOR CASE", "THE LOBBY", "THE STAIRS", "FLOOR 13", "A BREATH MINT"},
    {"THE SOCK CASE", "THE DRAWER", "THE DRYER", "THE LINT TRAP", "ONE SOCK"},
    {"THE TWELVE NOTES CASE", "MONTH ONE", "THE CALENDAR", "THE COMMITTEE", "A WALL CLOCK"},
    {"THE FM-2 CASE", "THE FM-1", "THE BOX", "THE FM-2", "THE MANUAL"},
    {"THE BIG MAJOR CASE", "BIG MAJOR", "THE SMILE", "THE LABEL", "A SMILEY FACE"},
    {"THE SYNTHESIZER CASE", "THE KEYS", "THE SPEAKER", "THE CODE", "A RACCOON"},
};
static inline const char *cd_card_name(uint32_t c, uint32_t role)   /* a role's card, as this case calls it */
{
    const cd_case_t *k = &CD_CASE[c < CD_CASES ? c : 0u];
    switch (CD_ROLE[role].fn) {
    case CF_HOME: return k->home;
    case CF_GETAWAY: return k->getaway;
    case CF_MOTIVE: return k->motive;
    default: return CD_ROLE[role].name;
    }
}

typedef struct {
    uint8_t n;                           /* chords */
    uint8_t r[CD_MAX_LEN];               /* each chord's role */
    uint8_t prog;                        /* which progression (CD_PROG) */
    uint8_t cs;                          /* which case */
    int8_t home;                         /* home's MIDI note, as an offset from C4 (0 unless the level moves it) */
} cd_puzzle_t;

#define CD_C4 60
/* the chord's notes: three voices in a close voicing near middle C, each as near the chord before as it can be (voice
 * leading), and the root low as a bass. prev[0] < 0: the first chord, from a voicing around C4. */
static inline void cd_voicing(int32_t home, uint32_t role, const int32_t *prev, int32_t *out, int32_t *bass)
{
    const cd_role_t *ro = &CD_ROLE[role < CR_N ? role : 0u];
    int32_t pc[3], best = 1 << 30, inv, oct, k;
    int32_t root = CD_C4 + home + (int32_t)ro->root;
    pc[0] = 0;
    pc[1] = ro->q == CQ_MAJ ? 4 : 3;
    pc[2] = 7;
    for (oct = -1; oct <= 1; oct++)
        for (inv = 0; inv < 3; inv++) {   /* root position, first and second inversion, an octave up or down */
            int32_t v[3], cost = 0;
            for (k = 0; k < 3; k++) {
                int32_t j = (k + inv) % 3;
                v[k] = root + 12 * oct + pc[j] + (k + inv >= 3 ? 12 : 0);
            }
            if (v[0] < 55 || v[2] > 76)   /* G3 to E5: in the speaker's comfortable middle */
                continue;
            for (k = 0; k < 3; k++) {
                int32_t ref = prev && prev[0] >= 0 ? prev[k] : CD_C4 + 4 + 3 * (k - 1);   /* around E4 for the first */
                int32_t d = v[k] - ref;
                cost += d < 0 ? -d : d;
            }
            if (cost < best) {
                best = cost;
                for (k = 0; k < 3; k++)
                    out[k] = v[k];
            }
        }
    k = root;
    while (k >= 48)                      /* the bass: the root, in the octave below C3 */
        k -= 12;
    while (k < 36)
        k += 12;
    *bass = k;
}

/* a case file: a progression of the level (not the one played last), its case (not the one before), and home */
static inline void cd_generate(uint32_t level, uint32_t *rng, uint32_t last_prog, uint32_t last_case, cd_puzzle_t *p)
{
    const cd_level_t *lv = cd_level(level);
    uint32_t pi = lv->first + eo_rng(rng) % lv->count, i;
    if (pi == last_prog && lv->count > 1u)
        pi = lv->first + (pi - lv->first + 1u) % lv->count;
    p->prog = (uint8_t)pi;
    p->n = 0;
    for (i = 0; i < CD_MAX_LEN && CD_PROG[pi][i] != 0xFFu; i++)
        p->r[p->n++] = CD_PROG[pi][i];
    if (level >= CD_LEVELS)
        p->cs = CD_CASE_SYNTH;
    else {
        p->cs = (uint8_t)(eo_rng(rng) % (CD_CASES - 1u));   /* (the synthesizer case is kept for the last level) */
        if (p->cs == last_case)
            p->cs = (uint8_t)((p->cs + 1u) % (CD_CASES - 1u));
    }
    p->home = 0;
    if (lv->shift) {                     /* home moves: F3 to F#4, never C two cases running */
        int32_t h = (int32_t)(eo_rng(rng) % 12u) - 5;
        p->home = (int8_t)(h == 0 ? 2 : h);
    }
}
