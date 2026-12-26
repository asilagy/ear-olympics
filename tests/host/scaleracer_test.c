/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 asilagy */
/* Scale Racer's rounds, natively: every level, many seeds. cc -std=c99 -Wall -Wextra -Werror */
#include <stdio.h>
#include "../../app/eo_scaleracer.h"

static int fails;
#define CHECK(c, ...) do { if (!(c)) { printf("FAIL " __VA_ARGS__); printf("\n"); fails++; } } while (0)

int main(void)
{
    uint32_t level, seed, s, i, j;
    for (s = 0; s < SC_N; s++) {          /* the scales: rising, inside the octave, from the root; no two alike */
        CHECK(SR_LEN[s] == 5u || SR_LEN[s] == 7u, "scale %u: length", s);
        CHECK(SR_DEG[s][0] == 0u, "scale %u: starts on the root", s);
        for (i = 1; i < SR_LEN[s]; i++)
            CHECK(SR_DEG[s][i] > SR_DEG[s][i - 1u] && SR_DEG[s][i] < 12u, "scale %u: note %u", s, i);
        for (j = 0; j < s; j++) {
            int same = SR_LEN[s] == SR_LEN[j];
            for (i = 0; same && i < SR_LEN[s]; i++)
                same = SR_DEG[s][i] == SR_DEG[j][i];
            CHECK(!same, "scales %u and %u are the same", s, j);
        }
        {
            uint8_t t[3];
            sr_triad(s, t);
            CHECK(t[0] == 0u && t[1] >= 3u && t[1] <= 4u && t[2] >= 6u && t[2] <= 8u, "scale %u: triad", s);
        }
    }
    for (level = 1; level <= SR_LEVELS; level++) {
        const sr_level_t *lv = sr_level(level);
        uint32_t seen = 0, fresh_n = 0, total = 0, down_n = 0, repeat = 0, last = 0xFFu;
        CHECK(lv->nopt >= 2u && lv->nopt <= SR_MAX_OPT, "level %u: signs", level);
        CHECK(lv->rounds >= 3u && lv->rounds <= 8u, "level %u: laps", level);
        CHECK((lv->fresh & ~lv->pool) == 0u, "level %u: new scales outside the pool", level);
        CHECK(level == 1u || (lv->pool & ~sr_level(level - 1u)->pool) == lv->fresh || !lv->fresh, "level %u: the new ones are the ones it adds", level);
        for (seed = 1; seed <= 4000; seed++) {
            uint32_t rng = seed * 2654435761u + level * 77u, has = 0;
            sr_round_t r;
            sr_make(level, &rng, last, seed % 4u == 0u, &r);
            total++;
            if (r.sc == last)
                repeat++;
            last = r.sc;
            seen |= 1u << r.sc;
            if ((lv->fresh >> r.sc) & 1u)
                fresh_n++;
            if (r.down)
                down_n++;
            CHECK((lv->pool >> r.sc) & 1u, "level %u seed %u: the road is off the level", level, seed);
            CHECK(r.root < SR_ROOTS, "level %u seed %u: root", level, seed);
            CHECK(r.nopt == lv->nopt, "level %u seed %u: %u signs", level, seed, r.nopt);
            CHECK(r.ans < r.nopt && r.opt[r.ans] == r.sc, "level %u seed %u: the road is not a sign", level, seed);
            for (i = 0; i < r.nopt; i++) {
                CHECK((lv->pool >> r.opt[i]) & 1u, "level %u seed %u: sign off the level", level, seed);
                CHECK(i == 0u || r.opt[i] > r.opt[i - 1u], "level %u seed %u: signs out of order or twice", level, seed);
            }
            CHECK(r.n >= 6u && r.n <= SR_MAX_NOTES, "level %u seed %u: %u notes", level, seed, r.n);
            for (i = 0; i < r.n; i++) {
                uint32_t pc = r.note[i] % 12u, in = 0;
                CHECK(r.note[i] <= 12u, "level %u seed %u: note above the octave", level, seed);
                CHECK(SR_KEY_C4 + r.root + r.note[i] <= 26u, "level %u seed %u: off the keyboard", level, seed);
                for (j = 0; j < SR_LEN[r.sc]; j++)
                    if (SR_DEG[r.sc][j] == pc) {
                        in = 1;
                        has |= 1u << j;
                    }
                CHECK(in, "level %u seed %u: note %u not in the scale", level, seed, i);
                CHECK(i == 0u || r.note[i] != r.note[i - 1u], "level %u seed %u: a note twice in a row", level, seed);
            }
            CHECK(has == (1u << SR_LEN[r.sc]) - 1u, "level %u seed %u: not every note of the scale", level, seed);
            CHECK(r.note[r.n - 1u] % 12u == 0u, "level %u seed %u: does not end at home", level, seed);
            CHECK(lv->shape == SRS_LICK || r.note[0] % 12u == 0u, "level %u seed %u: does not start at home", level, seed);
            CHECK(!r.down || lv->shape == SRS_UPREV, "level %u seed %u: backward on the wrong level", level, seed);
        }
        CHECK(seen == lv->pool, "level %u: not every scale came up (%x of %x)", level, seen, lv->pool);
        CHECK(!lv->fresh || fresh_n * 3u > total, "level %u: the new scales come up too seldom (%u of %u)", level, fresh_n, total);
        CHECK(lv->shape != SRS_UPREV || down_n > 0u, "level %u: never backward", level);
        CHECK(sr_bits(lv->pool) <= 2u || repeat == 0u, "level %u: the same road twice in a row %u times", level, repeat);
        printf("level %u: %u scales, %u signs, new %u of %u, backward %u\n", level, sr_bits(lv->pool), lv->nopt, fresh_n, total, down_n);
    }
    {                                    /* the same seed, the same round (every round is seeded) */
        uint32_t a = 1234u, b = 1234u;
        sr_round_t x, y;
        sr_make(6, &a, 0xFFu, 0, &x);
        sr_make(6, &b, 0xFFu, 0, &y);
        CHECK(x.sc == y.sc && x.root == y.root && x.n == y.n && x.nopt == y.nopt, "not deterministic");
    }
    if (fails)
        printf("%d FAILS\n", fails);
    else
        printf("ok\n");
    return fails ? 1 : 0;
}
