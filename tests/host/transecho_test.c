/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 asilagy */
/* Transpose Echo's rounds, natively: every level, many seeds. cc -std=c99 -Wall -Wextra -Werror */
#include <stdio.h>
#include "../../app/eo_transecho.h"

static int fails;
#define CHECK(c, ...) do { if (!(c)) { printf("FAIL " __VA_ARGS__); printf("\n"); fails++; } } while (0)

static int iv_ok(uint32_t set, int32_t iv)
{
    int32_t a = iv < 0 ? -iv : iv;
    switch (set) {
    case TE_IV_STEP: return a == 2;
    case TE_IV_NEAR: return a == 3 || a == 4;
    case TE_IV_WIDE: return a == 5 || a == 7;
    }
    return a >= 1 && a <= 7;
}

int main(void)
{
    uint32_t level, seed, i;
    for (level = 1; level <= TE_LEVELS; level++) {
        const te_level_t *lv = te_level(level);
        uint32_t last = 0xFFu, kinds = 0, ats = 0, starts = 0, ivs = 0, n_rounds = 0, same = 0;
        CHECK(lv->n_lo >= 3 && lv->n_lo <= lv->n_hi && lv->n_hi <= 6, "level %u: melody length", level);
        CHECK(lv->degs == 3 || lv->degs == 5 || lv->degs == 6 || lv->degs == 8, "level %u: degrees", level);
        CHECK(lv->rounds >= 4 && lv->rounds <= 8, "level %u: rounds", level);
        for (seed = 1; seed <= 4000; seed++) {
            uint32_t rng = seed * 2654435761u + level, extra = seed % 7u == 0u ? 1u : 0u, spot = seed % 3u == 0u, trust = seed % 5u == 0u;
            uint32_t leaps = 0, right, st;
            te_round_t r;
            te_generate(level, &rng, last, extra, spot, trust, &r);
            n_rounds++;
            st = te_start_key(&r);
            same += st == last;
            last = st;
            starts |= 1u << (st - TE_KEY_LO);
            ivs |= 1u << (r.iv + 8);
            CHECK(r.n >= lv->n_lo && r.n <= lv->n_hi + extra && r.n <= TE_NMAX, "level %u seed %u: %u notes", level, seed, r.n);
            CHECK(r.iv != 0 && iv_ok(lv->ivs, r.iv), "level %u seed %u: the start note moved %d", level, seed, r.iv);
            for (i = 0; i < r.n; i++) {
                CHECK(r.deg[i] < lv->degs, "level %u seed %u: degree %u", level, seed, r.deg[i]);
                CHECK(te_home_key(&r, i) >= TE_KEY_LO && te_home_key(&r, i) <= TE_KEY_HI, "level %u seed %u: his note %u off the keys", level, seed, i);
                CHECK(te_echo_key(&r, i) >= TE_KEY_LO && te_echo_key(&r, i) <= TE_KEY_HI, "level %u seed %u: your note %u off the keys", level, seed, i);
                CHECK((int32_t)te_echo_key(&r, i) - (int32_t)te_home_key(&r, i) == r.iv, "level %u seed %u: not the same shape", level, seed);
                if (i) {
                    int32_t mv = (int32_t)r.deg[i] - (int32_t)r.deg[i - 1];
                    CHECK(mv != 0, "level %u seed %u: a repeated note", level, seed);
                    if (mv >= 3 || mv <= -3) {
                        leaps++;
                        if (i + 1u < r.n) {
                            int32_t back = (int32_t)r.deg[i + 1u] - (int32_t)r.deg[i];
                            CHECK((mv > 0 && back < 0 && back >= -2) || (mv < 0 && back > 0 && back <= 2), "level %u seed %u: a leap not answered by a step back", level, seed);
                        }
                    }
                }
            }
            CHECK(leaps <= lv->leaps, "level %u seed %u: %u leaps", level, seed, leaps);
            CHECK(r.spot == (spot ? 1u : 0u), "level %u seed %u: spot", level, seed);
            if (!r.spot)
                continue;
            CHECK(r.at >= 1u && r.at < r.n, "level %u seed %u: he strains on note %u (never the given first)", level, seed, r.at);
            ats |= 1u << r.at;
            right = te_echo_key(&r, r.at);
            if (trust)
                CHECK(r.strain == right && r.wrong == TE_WK_NONE, "level %u seed %u: a trust round he got wrong", level, seed);
            else {
                CHECK(r.strain != right && r.wrong != TE_WK_NONE, "level %u seed %u: a wrong round he got right", level, seed);
                CHECK(r.strain <= TE_KEY_HI, "level %u seed %u: the strained key off the keys", level, seed);
                CHECK(lv->subtle >= 1u || (r.wrong != TE_WK_SHORT && r.wrong != TE_WK_SCALE), "level %u seed %u: a subtle mistake too early", level, seed);
                CHECK(lv->subtle >= 2u || r.wrong != TE_WK_SCALE, "level %u seed %u: a scale-step mistake too early", level, seed);
                kinds |= 1u << r.wrong;
            }
        }
        CHECK(kinds & (1u << TE_WK_HABIT), "level %u: never his own pitch", level);
        CHECK(kinds & (1u << TE_WK_OVER), "level %u: never a step over", level);
        CHECK(!lv->subtle || (kinds & (1u << TE_WK_SHORT)), "level %u: never a half step under", level);
        CHECK(lv->subtle < 2u || (kinds & (1u << TE_WK_SCALE)), "level %u: never a scale step", level);
        CHECK(starts & (starts - 1u), "level %u: always the same start note", level);
        CHECK(same < n_rounds / 6u, "level %u: the same start note twice running too often (%u)", level, same);
        CHECK(lv->n_hi < 3u || (ats & 0x6u) == 0x6u, "level %u: the strained note never moves", level);
        printf("level %2u: notes %u-%u, moves %05x, start keys %05x\n", level, lv->n_lo, lv->n_hi, ivs, starts);
    }
    if (fails)
        printf("%d checks failed\n", fails);
    else
        printf("all ok\n");
    return fails ? 1 : 0;
}
