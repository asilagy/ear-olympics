/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 asilagy */
/* Chord Detective's cases, lineups and voicings, natively: every level, many seeds. cc -std=c99 -Wall -Wextra -Werror */
#include <stdio.h>
#include <string.h>
#include "../../app/eo_chorddet.h"

static int fails;
#define CHECK(c, ...) do { if (!(c)) { printf("FAIL " __VA_ARGS__); printf("\n"); fails++; } } while (0)

int main(void)
{
    uint32_t level, seed, i, j;
    char a[40], b[40];
    for (i = 0; i < CR_N; i++)           /* every role has a name and a numeral */
        CHECK(CD_ROLE[i].name[0] && CD_ROLE[i].num[0], "role %u: names", i);
    for (i = 0; i < CD_CASES; i++) {
        const cd_case_t *k = &CD_CASE[i];
        CHECK(k->title[0], "case %u: a title", i);
    }
    for (i = 0; i < CD_NPROG; i++) {     /* a progression is 3 to 5 chords, its numerals fit a mugshot, and no two are the same */
        CHECK(cd_prog_len(i) >= 3u, "progression %u: length", i);
        CHECK(cd_numerals(i, a, sizeof a) <= 20u, "progression %u: numerals too long (%s)", i, a);
        for (j = i + 1u; j < CD_NPROG; j++) {
            cd_numerals(j, b, sizeof b);
            CHECK(strcmp(a, b) != 0, "progressions %u and %u are the same (%s)", i, j, a);
        }
    }
    cd_numerals(6, a, sizeof a);
    CHECK(!strcmp(a, "I V vi IV"), "the pop anthem reads %s", a);
    for (level = 1; level <= CD_LEVELS; level++) {
        const cd_level_t *lv = cd_level(level);
        uint32_t seen[64] = {0}, cases[CD_CASES] = {0}, homes = 0, lastp = 0xFFu, lastc = 0xFFu, pos[CD_MAX_OPT] = {0}, samelen = 0, kinds[3] = {0, 0, 0}, his_right = 0, his_n = 0;
        CHECK(lv->nopt >= 2u && lv->nopt <= CD_MAX_OPT && lv->nopt <= lv->count, "level %u: suspects", level);
        CHECK(lv->rounds >= 3u && lv->rounds <= 8u, "level %u: rounds", level);
        CHECK(lv->first + lv->count <= CD_NPROG, "level %u: progressions", level);
        for (seed = 1; seed <= 2000u; seed++) {
            uint32_t rng = seed * 7919u + level, k, kind, t;
            cd_puzzle_t p;
            int32_t prev[3] = {-1, -1, -1}, v[3], bass;
            cd_generate(level, &rng, lastp, lastc, &p);
            CHECK(p.prog != lastp, "level %u seed %u: the same progression twice", level, seed);
            CHECK(level == CD_LEVELS || p.cs != lastc, "level %u seed %u: the same case twice", level, seed);
            CHECK(level == CD_LEVELS ? p.cs == CD_CASE_SYNTH : p.cs != CD_CASE_SYNTH, "level %u seed %u: case %u", level, seed, p.cs);
            CHECK(p.prog >= lv->first && p.prog < lv->first + lv->count, "level %u: progression %u", level, p.prog);
            CHECK(p.nopt == lv->nopt && p.ans < p.nopt && p.opt[p.ans] == p.prog, "level %u seed %u: the culprit is not in the lineup", level, seed);
            for (k = 0; k < p.nopt; k++) {   /* every suspect is one of the level's, and no two are the same */
                CHECK(p.opt[k] >= lv->first && p.opt[k] < lv->first + lv->count, "level %u seed %u: suspect %u", level, seed, k);
                for (j = k + 1u; j < p.nopt; j++)
                    CHECK(p.opt[k] != p.opt[j], "level %u seed %u: two suspects the same", level, seed);
                samelen += cd_prog_len(p.opt[k]) == p.n;
            }
            pos[p.ans]++;
            seen[p.prog]++;
            cases[p.cs]++;
            kind = cd_kind(level, seed % 7u, &rng);
            kinds[kind]++;
            CHECK(kind != CDK_PLANTED || level >= 3u, "level %u: a planted light too early", level);
            t = cd_trick(&p, kind, &rng);
            CHECK(t < p.nopt, "level %u: trick %u", level, t);
            if (kind == CDK_PLANTED)
                CHECK(t != p.ans, "level %u seed %u: the planted light points at the culprit", level, seed);
            if (kind == CDK_HIS) {
                his_n++;
                his_right += t == p.ans;
            }
            if (lv->shift) {
                CHECK(p.home != 0 && p.home >= -5 && p.home <= 6, "level %u seed %u: home %d", level, seed, p.home);
                homes |= 1u << (p.home + 5);
            } else
                CHECK(p.home == 0, "level %u seed %u: home moved", level, seed);
            for (i = 0; i < p.n; i++) {  /* the voicing: the chord's notes, in range, close, near the chord before */
                int32_t root = CD_C4 + p.home + CD_ROLE[p.r[i]].root, kk, has3 = 0;
                cd_voicing(p.home, p.r[i], prev, v, &bass);
                CHECK(v[0] >= 55 && v[2] <= 76 && v[0] < v[1] && v[1] < v[2] && v[2] - v[0] <= 9, "level %u seed %u chord %u: voicing", level, seed, i);
                CHECK(bass >= 36 && bass < 48 && ((bass - root) % 12 + 12) % 12 == 0, "level %u seed %u: bass %d", level, seed, bass);
                for (kk = 0; kk < 3; kk++) {
                    int32_t d = ((v[kk] - root) % 12 + 12) % 12, third = CD_ROLE[p.r[i]].q == CQ_MAJ ? 4 : 3;
                    CHECK(d == 0 || d == third || d == 7, "level %u seed %u chord %u: a note not in the chord", level, seed, i);
                    has3 |= d == third;
                }
                CHECK(has3, "level %u seed %u chord %u: no third", level, seed, i);
                if (prev[0] >= 0)
                    for (kk = 0; kk < 3; kk++)
                        CHECK(v[kk] - prev[kk] <= 7 && prev[kk] - v[kk] <= 7, "level %u seed %u chord %u: a leap", level, seed, i);
                for (kk = 0; kk < 3; kk++)
                    prev[kk] = v[kk];
            }
            lastp = p.prog;
            lastc = p.cs;
        }
        for (i = lv->first; i < lv->first + lv->count; i++)
            CHECK(seen[i] > 0u, "level %u: progression %u never comes", level, i);
        for (i = 0; i < lv->nopt; i++)
            CHECK(pos[i] > 2000u / lv->nopt / 2u, "level %u: the culprit is rarely in place %u", level, i);
        CHECK(samelen * 10u > 2000u * lv->nopt * 7u, "level %u: suspects too often differ in length (%u)", level, samelen);
        if (level < CD_LEVELS)
            for (i = 0; i + 1u < CD_CASES; i++)
                CHECK(cases[i] > 0u, "level %u: case %u never comes", level, i);
        if (lv->shift)
            CHECK(homes == (0xFFFu & ~(1u << 5)), "level %u: not every home comes (%x)", level, homes);
        CHECK(kinds[CDK_HIS] > 0u && kinds[CDK_NORMAL] > 0u && (level < 3u || kinds[CDK_PLANTED] > 0u), "level %u: kinds", level);
        CHECK(his_right * 5u > his_n && his_right * 2u < his_n, "level %u: he is right %u of %u times", level, his_right, his_n);
    }
    if (fails)
        printf("%d failures\n", fails);
    else
        printf("chorddet: all ok\n");
    return fails != 0;
}
