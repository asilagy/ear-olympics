/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 asilagy */
/* Tweet Sheet's phrases, natively: every level, many seeds. cc -std=c99 -Wall -Wextra -Werror */
#include <stdio.h>
#include "../../app/eo_tweetsheet.h"

static int fails;
#define CHECK(c, ...) do { if (!(c)) { printf("FAIL " __VA_ARGS__); printf("\n"); fails++; } } while (0)

int main(void)
{
    uint32_t level, seed, i, k;
    /* the key signatures spell the scales: every step of a key is in its major scale */
    for (k = 0; k < TS_KEYS; k++)
        for (i = 0; i <= (uint32_t)TS_STEP_MAX; i++) {
            int32_t pc = ((ts_step_semis(k, (int32_t)i) - ts_step_semis(k, TS_TONIC[k])) % 12 + 12) % 12;
            CHECK(pc == 0 || pc == 2 || pc == 4 || pc == 5 || pc == 7 || pc == 9 || pc == 11, "key %u step %u: not in the scale", k, i);
            CHECK(ts_step_key(k, (int32_t)i) >= 7u && ts_step_key(k, (int32_t)i) <= 26u, "key %u step %u: off the keyboard", k, i);
        }
    CHECK(ts_step_key(TS_K_C, 0) == 7u && ts_step_key(TS_K_C, 11) == 26u, "C4 and G5 keys");
    CHECK(ts_step_key(TS_K_G, 3) == 13u, "F#4 in G");
    CHECK(ts_step_key(TS_K_F, 6) == 17u, "Bb4 in F");
    for (level = 1; level <= TS_LEVELS; level++) {
        const ts_level_t *lv = ts_level(level);
        uint32_t keys_seen = 0, last = 0xFFu, same_key = 0, total = 0, must_hit = 0;
        CHECK(lv->rounds >= 3 && lv->rounds <= 8, "level %u: rounds", level);
        CHECK(lv->len >= 3 && lv->len <= TS_MAX_LEN, "level %u: length", level);
        CHECK(lv->hi <= TS_STEP_MAX && lv->lo <= lv->hi, "level %u: range", level);
        for (seed = 1; seed <= 3000; seed++) {
            uint32_t rng = seed * 2654435761u + level;
            ts_phrase_t p;
            ts_generate(level, &rng, last, &p);
            total++;
            if (p.key == last)
                same_key++;
            last = p.key;
            keys_seen |= 1u << p.key;
            CHECK(p.n == lv->len, "level %u seed %u: length %u", level, seed, p.n);
            CHECK(p.key < TS_KEYS, "level %u seed %u: key", level, seed);
            CHECK(lv->key == TS_K_MIX || p.key == lv->key, "level %u seed %u: wrong key", level, seed);
            CHECK(lv->start || p.step[0] == (int8_t)TS_TONIC[p.key], "level %u seed %u: does not start on the root", level, seed);
            CHECK(ts_chord_tone(p.key, p.step[0]), "level %u seed %u: start off the chord", level, seed);
            CHECK(ts_chord_tone(p.key, p.step[p.n - 1u]), "level %u seed %u: end off the chord", level, seed);
            {
                int hit = !lv->must;
                for (i = 0; i < p.n; i++) {
                    CHECK(p.step[i] >= (int8_t)lv->lo && p.step[i] <= (int8_t)lv->hi, "level %u seed %u: note %u out of range", level, seed, i);
                    CHECK(p.bird[i] < 3u, "level %u seed %u: bird", level, seed);
                    if (i) {
                        int32_t d = p.step[i] - p.step[i - 1u];
                        if (d < 0)
                            d = -d;
                        CHECK(d >= 1 && d <= (int32_t)lv->move + 1, "level %u seed %u: move %d at %u", level, seed, (int)d, i);
                    }
                    if (i >= 2u)
                        CHECK(!(p.bird[i] == p.bird[i - 1u] && p.bird[i] == p.bird[i - 2u]), "level %u seed %u: three birds the same", level, seed);
                    if (lv->must && p.step[i] >= (int8_t)lv->must)
                        hit = 1;
                }
                must_hit += (uint32_t)hit;
            }
        }
        CHECK(must_hit * 100u >= total * 95u, "level %u: the new notes show in only %u of %u phrases", level, must_hit, total);
        if (lv->key == TS_K_MIX) {
            CHECK(keys_seen == (1u << TS_KEYS) - 1u, "level %u: not every key", level);
            CHECK(same_key == 0u, "level %u: the key repeated", level);
        }
    }
    CHECK(ts_sag_at(0, 10) == 0 && ts_sag_at(239, 10) <= 1 && ts_sag_at(120, 10) == 10, "the sag");
    printf(fails ? "%d FAILED\n" : "tweetsheet ok\n", fails);
    return fails != 0;
}
