/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 asilagy */
/* Chord Detective's puzzles and voicings, natively: every level, many seeds. cc -std=c99 -Wall -Wextra -Werror */
#include <stdio.h>
#include "../../app/eo_chorddet.h"

static int fails;
#define CHECK(c, ...) do { if (!(c)) { printf("FAIL " __VA_ARGS__); printf("\n"); fails++; } } while (0)

static int on_level(const cd_level_t *lv, uint32_t role)
{
    uint32_t i, n = cd_ncards(lv);
    for (i = 0; i < n; i++)
        if (lv->cards[i] == role)
            return 1;
    return 0;
}

int main(void)
{
    uint32_t level, seed, i, j;
    for (i = 0; i < CR_N; i++) {         /* every card's key is on the keyboard, between C4 and B4 */
        CHECK(cd_role_key(i) >= 7u && cd_role_key(i) <= 18u, "role %u: key %u", i, cd_role_key(i));
        CHECK(CD_ROLE[i].name && CD_ROLE[i].name[0], "role %u: a name", i);
    }
    for (i = 0; i < CD_CASES; i++) {     /* every case names its three cards and its photo, short enough for a card */
        const cd_case_t *k = &CD_CASE[i];
        CHECK(k->title[0] && k->home[0] && k->getaway[0] && k->motive[0] && k->photo[0], "case %u: names", i);
    }
    for (i = 0; i < CD_NPROG; i++) {     /* a progression is 3 to 5 chords */
        uint32_t n = 0;
        while (n < CD_MAX_LEN && CD_PROG[i][n] != 0xFFu)
            n++;
        CHECK(n >= 3u, "progression %u: length %u", i, n);
    }
    for (level = 1; level <= CD_LEVELS; level++) {
        const cd_level_t *lv = cd_level(level);
        uint32_t n = cd_ncards(lv), seen[64] = {0}, cases[CD_CASES] = {0}, shifted = 0, homes = 0, lastp = 0xFFu, lastc = 0xFFu;
        CHECK(n >= 3u && n <= 6u, "level %u: cards", level);
        CHECK(lv->rounds >= 3u && lv->rounds <= 8u, "level %u: rounds", level);
        CHECK(lv->first + lv->count <= CD_NPROG, "level %u: progressions", level);
        for (i = 0; i < n; i++)          /* no two cards share a key */
            for (j = i + 1u; j < n; j++)
                CHECK(cd_role_key(lv->cards[i]) != cd_role_key(lv->cards[j]), "level %u: cards %u and %u share a key", level, i, j);
        for (i = lv->first; i < lv->first + lv->count; i++)   /* every chord of the level's progressions has its card */
            for (j = 0; j < CD_MAX_LEN && CD_PROG[i][j] != 0xFFu; j++)
                CHECK(on_level(lv, CD_PROG[i][j]), "level %u: progression %u chord %u has no card", level, i, j);
        for (seed = 1; seed <= 2000u; seed++) {
            uint32_t rng = seed * 7919u + level;
            cd_puzzle_t p;
            int32_t prev[3] = {-1, -1, -1}, v[3], bass;
            cd_generate(level, &rng, lastp, lastc, &p);
            CHECK(p.prog != lastp || lv->count == 1u, "level %u seed %u: the same progression twice", level, seed);
            CHECK(level == CD_LEVELS || p.cs != lastc, "level %u seed %u: the same case twice", level, seed);
            CHECK(level == CD_LEVELS ? p.cs == CD_CASE_SYNTH : p.cs != CD_CASE_SYNTH, "level %u seed %u: case %u", level, seed, p.cs);
            CHECK(p.n >= 3u && p.n <= CD_MAX_LEN, "level %u seed %u: length", level, seed);
            CHECK(p.prog >= lv->first && p.prog < lv->first + lv->count, "level %u: progression %u", level, p.prog);
            seen[p.prog]++;
            cases[p.cs]++;
            if (lv->shift) {
                CHECK(p.home != 0 && p.home >= -5 && p.home <= 6, "level %u seed %u: home %d", level, seed, p.home);
                shifted++;
                homes |= 1u << (p.home + 5);
            } else
                CHECK(p.home == 0, "level %u seed %u: home moved", level, seed);
            for (i = 0; i < p.n; i++) {  /* the voicing: the chord's notes, in range, close, near the chord before */
                int32_t root = CD_C4 + p.home + CD_ROLE[p.r[i]].root, k, has3 = 0;
                cd_voicing(p.home, p.r[i], prev, v, &bass);
                CHECK(v[0] >= 55 && v[2] <= 76 && v[0] < v[1] && v[1] < v[2] && v[2] - v[0] <= 9, "level %u seed %u chord %u: voicing %d %d %d", level, seed, i, v[0], v[1], v[2]);
                CHECK(bass >= 36 && bass < 48 && ((bass - root) % 12 + 12) % 12 == 0, "level %u seed %u: bass %d", level, seed, bass);
                for (k = 0; k < 3; k++) {
                    int32_t d = ((v[k] - root) % 12 + 12) % 12, third = CD_ROLE[p.r[i]].q == CQ_MAJ ? 4 : 3;
                    CHECK(d == 0 || d == third || d == 7, "level %u seed %u chord %u: note %d is not in the chord", level, seed, i, v[k]);
                    has3 |= d == third;
                }
                CHECK(has3, "level %u seed %u chord %u: no third", level, seed, i);
                if (prev[0] >= 0)        /* voice leading: no voice jumps more than a fifth */
                    for (k = 0; k < 3; k++)
                        CHECK(v[k] - prev[k] <= 7 && prev[k] - v[k] <= 7, "level %u seed %u chord %u: a leap in voice %d", level, seed, i, k);
                for (k = 0; k < 3; k++)
                    prev[k] = v[k];
            }
            lastp = p.prog;
            lastc = p.cs;
        }
        for (i = lv->first; i < lv->first + lv->count; i++)
            CHECK(seen[i] > 0u, "level %u: progression %u never comes", level, i);
        if (level < CD_LEVELS)
            for (i = 0; i + 1u < CD_CASES; i++)
                CHECK(cases[i] > 0u, "level %u: case %u never comes", level, i);
        if (lv->shift)
            CHECK(homes == (0xFFFu & ~(1u << 5)), "level %u: not every home comes (%x)", level, homes);
        (void)shifted;
    }
    for (i = 0; i < CR_N; i++) {         /* a case's names: the main three reskinned, the rest the role's own */
        const char *nm = cd_card_name(0, i);
        CHECK(nm && nm[0], "role %u: card name", i);
    }
    if (fails)
        printf("%d failures\n", fails);
    else
        printf("chorddet: all ok\n");
    return fails != 0;
}
