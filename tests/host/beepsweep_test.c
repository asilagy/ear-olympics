/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 asilagy */
/* Beep Sweep's sweeps, natively: every level, many seeds and every treasure tone. cc -std=c99 -Wall -Wextra -Werror */
#include <stdio.h>
#include "../../app/eo_beepsweep.h"

static int fails;
#define CHECK(c, ...) do { if (!(c)) { printf("FAIL " __VA_ARGS__); printf("\n"); fails++; } } while (0)

static int crosses(int32_t a, int32_t b) { return (a < 0 && b > 0) || (a > 0 && b < 0); }

int main(void)
{
    uint32_t level, ref, seed, i;
    for (level = 1; level <= BS_LEVELS; level++) {
        const bs_level_t *lv = bs_level(level);
        uint32_t kinds[3] = {0, 0, 0}, nears = 0, total = 0, maxlen = 0;
        CHECK(lv->rounds >= 3 && lv->rounds <= 10, "level %u: rounds", level);
        for (ref = BS_REF_LO; ref <= (uint32_t)BS_REF_HI; ref++)
            for (seed = 1; seed <= 400; seed++) {
                uint32_t rng = seed * 7919u + ref * 31u + level, hits = 0;
                bs_sweep_t s;
                bs_generate(level, ref, &rng, &s);
                total++;
                kinds[s.kind]++;
                CHECK(s.ref == ref, "level %u: the treasure tone", level);
                CHECK(lv->kind == BS_ANY || s.kind == lv->kind, "level %u: kind", level);
                CHECK(s.n >= 3 && s.n <= BS_MAX, "level %u seed %u: %u steps", level, seed, s.n);
                CHECK(s.n + 2u <= 24u, "level %u: the sequencer holds the clunk, the tone and the sweep", level);
                CHECK(s.hit < s.n, "level %u: the treasure step", level);
                CHECK(s.hit_a < s.hit_b && s.hit_b <= s.end, "level %u seed %u: the window %u..%u (end %u)", level, seed, s.hit_a, s.hit_b, s.end);
                CHECK(s.end < 30000u, "level %u: a sweep is not too long (%u ms)", level, s.end);
                if (s.end > maxlen)
                    maxlen = s.end;
                for (i = 0; i < s.n; i++) {
                    CHECK(s.key[i] >= BS_KEY_LO && s.key[i] <= BS_KEY_HI, "level %u seed %u: step %u off the keys", level, seed, i);
                    CHECK(i == 0 || s.at[i] >= s.at[i - 1] + s.len[i - 1] || s.kind == BS_BEND, "level %u: steps overlap", level);
                    if (s.kind == BS_BEND) {
                        CHECK(s.key[i] == s.ref, "level %u: a glide stays on the treasure key", level);
                        CHECK(i == 0 || s.c0[i] == s.c1[i - 1], "level %u: a glide is continuous", level);
                        CHECK(i == 0 || s.at[i] == s.at[i - 1] + s.len[i - 1], "level %u: a glide is legato", level);
                        if (crosses(s.c0[i], s.c1[i]))
                            hits++;
                        CHECK(s.c0[i] != 0 && s.c1[i] != 0, "level %u: a glide never rests on the treasure tone", level);
                        if (i != s.hit) {   /* the near turn comes close, but not within the window */
                            int32_t m = bs_iabs(s.c0[i]) < bs_iabs(s.c1[i]) ? bs_iabs(s.c0[i]) : bs_iabs(s.c1[i]);
                            CHECK(m >= 60, "level %u seed %u: a near turn at %d cents is too close", level, seed, m);
                        }
                    } else {
                        if (i == s.hit) {
                            CHECK(s.key[i] == s.ref && s.c0[i] == 0, "level %u: the treasure is the treasure tone", level);
                            hits++;
                        } else if (i == s.near) {
                            CHECK(s.key[i] == s.ref && bs_iabs(s.c0[i]) == BS_NEAR_CENTS, "level %u: the good-energy spot", level);
                        } else {
                            int32_t d = bs_iabs((int32_t)s.key[i] - (int32_t)s.ref);
                            CHECK(d >= (lv->mind ? lv->mind : 1) && d <= 7, "level %u seed %u: decoy %d semitones away", level, seed, d);
                        }
                    }
                }
                CHECK(hits == 1, "level %u seed %u: the treasure tone comes back exactly once (%u)", level, seed, hits);
                CHECK(s.kind == BS_BEND || s.hit >= 1u, "level %u: never first", level);
                CHECK(!lv->late || s.kind != BS_MEL || s.hit >= s.n / 2u, "level %u: late", level);
                if (s.near != 0xFFu) {
                    nears++;
                    CHECK(s.near != s.hit && s.near + 1u != s.hit && s.hit + 1u != s.near, "level %u: the off spot is not beside the treasure", level);
                    CHECK(!bs_dig_ok(&s, s.at[s.near] + 100u), "level %u seed %u: a dig on the off spot is not a find", level, seed);
                }
                CHECK(lv->near || s.near == 0xFFu, "level %u: no off spot here", level);
                CHECK(bs_dig_ok(&s, s.hit_a) && bs_dig_ok(&s, s.hit_b) && !bs_dig_ok(&s, s.hit_b + 1u), "level %u: the window's edges", level);
                if (s.kind != BS_BEND && s.hit > 0u)   /* a dig on the beep before (in its own time) is not a find */
                    CHECK(!bs_dig_ok(&s, s.at[s.hit - 1u] + BS_EARLY_MS), "level %u seed %u: the beep before counts", level, seed);
            }
        {                                /* his hunches: always wrong, never close enough to the treasure to count */
            uint32_t got = 0, tries = 0;
            for (seed = 1; seed <= 600; seed++) {
                uint32_t rng = seed * 104729u + level;
                bs_sweep_t s;
                bs_generate(level, BS_REF_LO + seed % 13u, &rng, &s);
                bs_add_hunch(&s, &rng);
                tries++;
                if (s.hunch == 0xFFu)
                    continue;
                got++;
                CHECK(s.hunch < s.n && s.hunch != s.hit && s.hunch != s.near, "level %u seed %u: the hunch step", level, seed);
                CHECK(!bs_overlap(s.hunch_a, s.hunch_b, s.hit_a, s.hit_b), "level %u seed %u: a hunch dig could count as a find", level, seed);
                CHECK(!bs_dig_ok(&s, s.hunch_a) && !bs_dig_ok(&s, s.hunch_b), "level %u: the hunch window", level);
                if (s.kind != BS_BEND)
                    CHECK(s.key[s.hunch] != s.ref, "level %u seed %u: the hunch is a decoy", level, seed);
            }
            CHECK(got * 10u >= tries * 7u, "level %u: he has a hunch in most sweeps (%u of %u)", level, got, tries);
            printf("level %u: hunches %u of %u\n", level, got, tries);
        }
        if (lv->kind == BS_ANY)
            CHECK(kinds[0] > total / 5u && kinds[1] > total / 5u && kinds[2] > total / 5u, "level %u: every kind turns up", level);
        if (lv->near)
            CHECK(nears >= total * 9u / 10u || lv->kind == BS_ANY, "level %u: the off spot turns up (%u of %u)", level, nears, total);
        printf("level %u: %u sweeps, longest %u ms, kinds %u/%u/%u, off spots %u\n", level, total, maxlen, kinds[0], kinds[1], kinds[2], nears);
    }
    if (fails)
        printf("%d failures\n", fails);
    else
        printf("all ok\n");
    return fails != 0;
}
