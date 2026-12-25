/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 asilagy */
/* Chord Detective: the raccoon's game. A case file plays: home, then a chord progression. A lineup of suspects stands on
 * his board, each a progression named in Roman numerals (I vi IV V), each on its own key. Pick the one that played. The
 * numerals are the lesson; the roles (home is the alibi, the five the motive, minor chords are secrets) are the flavour.
 * Each round is a case file. From level 6 home moves, and the numerals stay the same: a progression is a progression in
 * any key. The levels, the progressions, the cases, the voicings and the case maker. Pure C (tests/host/chorddet_test.c
 * builds it natively). */
#pragma once
#include "eo_music.h"

#define CD_LEVELS 8u
#define CD_MAX_LEN 5u
#define CD_HOME_KEY 7u                   /* C4: a card's key is its chord's root counted from home, as if home were C */

/* the roles: a chord's root above home (semitones) and its quality */
enum { CR_I, CR_ii, CR_IV, CR_V, CR_vi, CR_i, CR_iv, CR_bVI, CR_bVII, CR_II, CR_III, CR_N };
enum { CQ_MAJ, CQ_MIN };
enum { CF_HOME, CF_GETAWAY, CF_MOTIVE, CF_OTHER };       /* the three roles a case reskins (the major or the minor one) */
typedef struct { uint8_t root, q, fn; const char *name, *num; } cd_role_t;
static const cd_role_t CD_ROLE[CR_N] = {
    {0, CQ_MAJ, CF_HOME, "HOME", "I"},            /* the alibi */
    {2, CQ_MIN, CF_OTHER, "LOOKOUT", "ii"},        /* sets up the motive */
    {5, CQ_MAJ, CF_GETAWAY, "GETAWAY", "IV"},
    {7, CQ_MAJ, CF_MOTIVE, "MOTIVE", "V"},        /* the tension */
    {9, CQ_MIN, CF_OTHER, "SECRET", "vi"},         /* a minor chord: a secret */
    {0, CQ_MIN, CF_HOME, "HIDEOUT", "i"},         /* home, in a minor key */
    {5, CQ_MIN, CF_GETAWAY, "COVER-UP", "iv"},
    {8, CQ_MAJ, CF_OTHER, "STASH", "bVI"},
    {10, CQ_MAJ, CF_OTHER, "BACK DOOR", "bVII"},
    {2, CQ_MAJ, CF_OTHER, "SNITCH", "II"},         /* the five of the five: it tips off the motive */
    {4, CQ_MAJ, CF_OTHER, "MOLE", "III"},           /* the five of the secret */
};
static inline uint32_t cd_role_key(uint32_t r) { return CD_HOME_KEY + CD_ROLE[r].root; }

typedef struct {
    uint8_t nopt;                        /* suspects in the lineup (2 to 4) */
    uint8_t shift;                       /* home moves from round to round */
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

/* Fields: nopt, shift, rounds, first, count. One new thing per level. */
static const cd_level_t CD_LV[CD_LEVELS] = {
    /*1*/ {2, 0, 4, 0, 6},                /* two suspects: the three main chords (I, IV, V) */
    /*2*/ {3, 0, 5, 0, 11},               /* three suspects, and the minor six (vi): the pop progressions */
    /*3*/ {3, 0, 5, 6, 11},               /* and the two (ii): the two-five-one family */
    /*4*/ {3, 0, 5, 17, 8},               /* a minor key */
    /*5*/ {3, 0, 5, 25, 6},               /* the tip-offs (secondary dominants: II, III) */
    /*6*/ {4, 1, 5, 0, 17},               /* four suspects, and home moves */
    /*7*/ {4, 1, 5, 17, 8},               /* the minor key, in any key */
    /*8*/ {4, 1, 6, 6, 25},               /* everything: the synthesizer case */
};
static inline const cd_level_t *cd_level(uint32_t level)   /* 1-based, clamped */
{
    return &CD_LV[level < 1u ? 0u : level > CD_LEVELS ? CD_LEVELS - 1u : level - 1u];
}
static inline uint32_t cd_prog_len(uint32_t pi)
{
    uint32_t n = 0;
    while (n < CD_MAX_LEN && CD_PROG[pi][n] != 0xFFu)
        n++;
    return n;
}
static inline uint32_t cd_numerals(uint32_t pi, char *out, uint32_t cap)   /* "I vi IV V" -> its length */
{
    uint32_t i, n = 0, len = cd_prog_len(pi);
    for (i = 0; i < len; i++) {
        const char *t = CD_ROLE[CD_PROG[pi][i]].num;
        if (i && n + 1u < cap)
            out[n++] = ' ';
        while (*t && n + 1u < cap)
            out[n++] = *t++;
    }
    out[n] = 0;
    return n;
}
/* the famous ones get a nickname on their mugshot (0: none) */
static inline const char *cd_nick(uint32_t pi)
{
    switch (pi) {
    case 0: return "THE THREE-CHORD";
    case 2: return "THE CLASSIC";
    case 6: return "THE POP ANTHEM";
    case 7: return "THE DOO-WOP";
    case 9: return "THE SAD POP";
    case 11: return "THE JAZZ ONE";
    case 13: return "THE TURNAROUND";
    case 18: return "THE EPIC";
    case 19: return "THE FLAMENCO";
    case 26: return "THE TEARJERKER";
    default: return 0;
    }
}

/* the fun rounds */
enum { CDK_NORMAL, CDK_HIS, CDK_PLANTED };   /* a case you solve; one he solves first (often wrong: you overrule him); a light planted to fool you */
static inline uint32_t cd_kind(uint32_t level, uint32_t case_no, uint32_t *rng)   /* case_no counts this visit's cases from 0 */
{
    if (case_no % 3u == 2u)              /* every third case he jumps in with his own theory */
        return CDK_HIS;
    if (level >= 3u && eo_rng(rng) % 4u == 0u)
        return CDK_PLANTED;
    return CDK_NORMAL;
}

/* the cases: a title each (his opener and verdict are in eo_cd_game.h) */
typedef struct { const char *title; } cd_case_t;
#define CD_CASES 8u
#define CD_CASE_SYNTH 7u                 /* the last one: the last level's case */
static const cd_case_t CD_CASE[CD_CASES] = {
    {"THE ORANGE JUICE CASE"}, {"THE RED LIGHT CASE"}, {"THE ELEVATOR CASE"}, {"THE SOCK CASE"},
    {"THE TWELVE NOTES CASE"}, {"THE FM-2 CASE"}, {"THE BIG MAJOR CASE"}, {"THE SYNTHESIZER CASE"},
};

#define CD_MAX_OPT 4u
typedef struct {
    uint8_t n;                           /* chords */
    uint8_t opt[CD_MAX_OPT], nopt, ans;  /* the lineup: each suspect's progression (CD_PROG), how many, and which is the culprit */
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
    p->nopt = lv->nopt;                  /* the lineup: the culprit in a random place, the others from the level's own, all different */
    p->ans = (uint8_t)(eo_rng(rng) % lv->nopt);
    for (i = 0; i < lv->nopt; i++) {
        uint32_t c, k, tries = 0;
        if (i == p->ans) {
            p->opt[i] = (uint8_t)pi;
            continue;
        }
        for (;;) {
            int dup = 0;
            c = lv->first + eo_rng(rng) % lv->count;
            for (k = 0; k < i; k++)
                dup |= p->opt[k] == c && k != p->ans;
            dup |= c == pi;
            if (!dup && (cd_prog_len(c) == p->n || tries > 20u))
                break;                   /* (the same length if it can: then length alone gives nothing away) */
            tries++;
        }
        p->opt[i] = (uint8_t)c;
    }
    p->home = 0;
    if (lv->shift) {                     /* home moves: F3 to F#4, never C two cases running */
        int32_t h = (int32_t)(eo_rng(rng) % 12u) - 5;
        p->home = (int8_t)(h == 0 ? 2 : h);
    }
}

/* the suspect he accuses (his theory: wrong two times in three) or the one a planted light points at (always wrong) */
static inline uint32_t cd_trick(const cd_puzzle_t *p, uint32_t kind, uint32_t *rng)
{
    uint32_t w = (p->ans + 1u + eo_rng(rng) % (p->nopt - 1u)) % p->nopt;   /* a wrong one, at random */
    if (kind == CDK_HIS && eo_rng(rng) % 3u == 0u)
        return p->ans;                   /* (sometimes he is right, so you have to listen, not just disagree) */
    return w;
}
