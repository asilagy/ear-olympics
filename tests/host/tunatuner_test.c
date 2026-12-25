/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 asilagy */
/* Tuna Tuner's rounds, natively: every level, many seeds. cc -std=c99 -Wall -Wextra -Werror */
#include <stdio.h>
#include "../../app/eo_tunatuner.h"

static int fails;
#define CHECK(c, ...) do { if (!(c)) { printf("FAIL " __VA_ARGS__); printf("\n"); fails++; } } while (0)

int main(void)
{
    uint32_t level, seed, k;
    for (level = 1; level <= TT_LEVELS; level++) {
        const tt_level_t *lv = tt_level(level);
        uint32_t last = 0xFFu, sharp = 0, flat = 0, ivseen = 0, rootseen = 0, n = 0;
        CHECK(lv->lines >= 1 && lv->lines <= TT_LINES, "level %u: lines", level);
        CHECK(lv->off_lo > lv->tol, "level %u: a line could start in tune", level);
        CHECK(lv->off_lo <= lv->off_hi && lv->off_hi <= 100, "level %u: start range", level);
        CHECK(lv->tol >= 5 && lv->tol <= 20, "level %u: tolerance", level);
        CHECK(lv->rounds >= 3 && lv->rounds <= 8, "level %u: rounds", level);
        CHECK(lv->lines == 1 ? lv->niv >= 1 && lv->niv <= TT_LINES : lv->niv == lv->lines, "level %u: intervals", level);
        for (seed = 1; seed <= 3000; seed++) {
            uint32_t rng = seed * 2654435761u + level;
            tt_round_t r;
            int16_t c[TT_LINES] = {0, 0, 0, 0};
            tt_generate(level, &rng, last, &r);
            n++;
            CHECK(r.root >= TT_ROOT_LO && r.root <= TT_ROOT_HI, "level %u seed %u: root %u", level, seed, r.root);
            CHECK(r.root != last, "level %u seed %u: the same root twice running", level, seed);
            last = r.root;
            rootseen |= 1u << (r.root - TT_ROOT_LO);
            CHECK(r.lines == lv->lines, "level %u seed %u: lines", level, seed);
            for (k = 0; k < r.lines; k++) {
                int32_t a = r.start[k] < 0 ? -r.start[k] : r.start[k], j, ok = 0;
                for (j = 0; j < lv->niv; j++)
                    ok |= r.iv[k] == lv->iv[j];
                CHECK(ok, "level %u seed %u: line %u interval %d not in the level", level, seed, k, r.iv[k]);
                CHECK(lv->lines == 1 || r.iv[k] == lv->iv[k], "level %u seed %u: line %u out of order", level, seed, k);
                CHECK(a >= lv->off_lo && a <= lv->off_hi, "level %u seed %u: line %u starts %d cents out", level, seed, k, r.start[k]);
                CHECK(53 + r.root + r.iv[k] <= 86, "level %u seed %u: line %u too high for the speaker's comfort", level, seed, k);   /* (D6 at most) */
                if (r.start[k] > 0) sharp++; else flat++;
                if (r.iv[k] >= 0 && r.iv[k] < 32) ivseen |= 1u << r.iv[k];
                c[k] = r.start[k];
            }
            CHECK(tt_in_tune(level, &r, c) == 0, "level %u seed %u: in tune before a turn", level, seed);
            for (k = 0; k < r.lines; k++)
                c[k] = (int16_t)(k & 1u ? lv->tol : -lv->tol);   /* at the window's edges: in */
            CHECK(tt_in_tune(level, &r, c) == (1u << r.lines) - 1u, "level %u seed %u: the window's edge is in", level, seed);
            c[r.lines - 1u] = (int16_t)(lv->tol + 1);
            CHECK(!(tt_in_tune(level, &r, c) & (1u << (r.lines - 1u))), "level %u seed %u: past the window is out", level, seed);
        }
        CHECK(sharp > n / 4u && flat > n / 4u, "level %u: sharp %u, flat %u", level, sharp, flat);
        CHECK(rootseen == 0xFFu, "level %u: every root C4 to G4 comes up", level);
        for (k = 0; k < lv->niv; k++)
            CHECK(ivseen & (1u << lv->iv[k]), "level %u: interval %d never comes up", level, lv->iv[k]);
    }
    /* the knob: slow is fine, fast is coarse, and both ways the same */
    CHECK(tt_step(1, 500) == 1 && tt_step(-1, 500) == -1, "a slow click is one cent");
    CHECK(tt_step(1, 80) == 3 && tt_step(2, 500) == 6, "a quick click is three cents");
    CHECK(tt_step(1, 20) == 6 && tt_step(-3, 500) == -18, "a spin is six cents a click");
    CHECK(tt_clamp_off(500) == TT_MAX_OFF && tt_clamp_off(-500) == -TT_MAX_OFF && tt_clamp_off(37) == 37, "the knob stops");
    CHECK(tt_beat_harm(0) == 1 && tt_beat_harm(12) == 1 && tt_beat_harm(7) == 2 && tt_beat_harm(5) == 3 && tt_beat_harm(19) == 1, "where the partials meet");
    /* the last level slips, the first ones show the beat, and nothing else does */
    for (level = 1; level <= TT_LEVELS; level++) {
        CHECK(!tt_level(level)->drift == (level != TT_LEVELS), "level %u: only the last level slips", level);
        CHECK(!tt_level(level)->wobble == (level > 3u), "level %u: only levels 1 to 3 show the beat", level);
    }
    printf(fails ? "%d FAILED\n" : "tunatuner: all ok\n", fails);
    return fails != 0;
}
