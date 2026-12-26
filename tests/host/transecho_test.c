/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 asilagy */
/* Transpose Echo's rounds, natively: every level, many seeds. cc -std=c99 -Wall -Wextra -Werror */
#include <stdio.h>
#include "../../app/eo_transecho.h"

static int fails;
#define CHECK(c, ...) do { if (!(c)) { printf("FAIL " __VA_ARGS__); printf("\n"); fails++; } } while (0)

int main(void)
{
    uint32_t level, seed, i;
    for (level = 1; level <= TE_LEVELS; level++) {
        const te_level_t *lv = te_level(level);
        uint32_t last = 0xFFu, kinds = 0, ats = 0, ivs = 0, homes = 0, confused = 0, n_rounds = 0, same_home = 0;
        CHECK(lv->n_lo >= 3 && lv->n_lo <= lv->n_hi && lv->n_hi <= 6, "level %u: phrase length", level);
        CHECK(lv->degs == 3 || lv->degs == 5 || lv->degs == 6 || lv->degs == 8, "level %u: degrees", level);
        CHECK(lv->take <= 3, "level %u: take", level);
        CHECK(lv->rounds >= 4 && lv->rounds <= 8, "level %u: rounds", level);
        for (seed = 1; seed <= 4000; seed++) {
            uint32_t rng = seed * 2654435761u + level, extra = seed % 7u == 0u ? 1u : 0u, trust = seed % 5u == 0u, conf = lv->confuse && seed % lv->confuse == 0u;
            uint32_t leaps = 0, right;
            te_round_t r;
            te_generate(level, &rng, last, extra, trust, conf, &r);
            n_rounds++;
            same_home += r.home == last;
            last = r.home;
            homes |= 1u << (r.home - TE_KEY_LO);
            CHECK(r.n >= lv->n_lo && r.n <= lv->n_hi + extra && r.n <= TE_NMAX, "level %u seed %u: %u notes", level, seed, r.n);
            CHECK(r.home >= TE_KEY_LO && te_echo_root(&r) >= TE_KEY_LO, "level %u seed %u: a root below C4", level, seed);
            CHECK(r.iv == TE_FOURTH || conf, "level %u seed %u: interval %d without confusion", level, seed, r.iv);
            if (r.iv != TE_FOURTH)
                confused++;
            ivs |= 1u << (r.iv + 8);
            for (i = 0; i < r.n; i++) {
                CHECK(r.deg[i] < lv->degs, "level %u seed %u: degree %u", level, seed, r.deg[i]);
                CHECK(te_home_key(&r, i) <= TE_KEY_HI && te_echo_key(&r, i) <= TE_KEY_HI, "level %u seed %u: note %u off the keys", level, seed, i);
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
            if (lv->take == 0u)
                CHECK(r.at == 0u, "level %u seed %u: the whole echo starts at 0", level, seed);
            else if (lv->take >= 2u)
                CHECK(r.at == r.n - lv->take, "level %u seed %u: finish the last %u", level, seed, lv->take);
            else if (!lv->anywhere)
                CHECK(r.at == r.n - 1u, "level %u seed %u: the last note", level, seed);
            else
                CHECK(r.at >= 1u && r.at < r.n, "level %u seed %u: strain at %u", level, seed, r.at);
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
        CHECK(kinds & (1u << TE_WK_HABIT), "level %u: never the old key", level);
        CHECK(!lv->subtle || (kinds & (1u << TE_WK_SHORT)), "level %u: never a half step under", level);
        CHECK(lv->subtle < 2u || (kinds & (1u << TE_WK_SCALE)), "level %u: never a scale step", level);
        CHECK(!lv->confuse || confused > n_rounds / 20u, "level %u: confusion too rare (%u)", level, confused);
        CHECK(homes & (homes - 1u), "level %u: always the same root", level);
        CHECK(same_home < n_rounds / 4u, "level %u: the same root twice running too often (%u)", level, same_home);
        CHECK(!lv->anywhere || (ats & 0x6u) == 0x6u, "level %u: the strained note never moves", level);
        printf("level %2u: notes %u-%u, take %u, roots %03x, intervals %05x, confused %u of %u\n", level, lv->n_lo, lv->n_hi, lv->take, homes, ivs, confused, n_rounds);
    }
    if (fails)
        printf("%d checks failed\n", fails);
    else
        printf("all ok\n");
    return fails ? 1 : 0;
}
