/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 asilagy */
/* Wrong Note's puzzles, natively: every level, many seeds and every root. cc -std=c99 -Wall -Wextra -Werror */
#include <stdio.h>
#include "../../app/eo_wrongnote.h"

static int fails;
#define CHECK(c, ...) do { if (!(c)) { printf("FAIL " __VA_ARGS__); printf("\n"); fails++; } } while (0)

int main(void)
{
    uint32_t level, root, seed, i;
    for (i = 0; i < WN_TUNES; i++) {     /* the tunes fit the keyboard and the rules */
        const wn_tune_t *t = &WN_TUNE[i];
        uint32_t j;
        CHECK(t->n >= 5 && t->n <= WN_MAX_LEN, "tune %u: length", i);
        for (j = 0; j < t->n; j++) {
            CHECK(t->off[j] >= WN_OFF_LO && t->off[j] <= WN_OFF_HI, "tune %u: note %u out of range", i, j);
            CHECK(t->dur[j] == 1 || t->dur[j] == 2, "tune %u: length of note %u", i, j);
            CHECK(wn_in_scale(t->off[j]), "tune %u: note %u not in the key", i, j);
        }
    }
    for (level = 1; level <= WN_LEVELS; level++) {
        const wn_level_t *lv = wn_level(level);
        uint32_t posseen[WN_MAX_LEN] = {0}, shifted = 0, total = 0, prev = 0xFFu, again = 0;
        CHECK(lv->rounds >= 3 && lv->rounds <= 12, "level %u: rounds", level);
        CHECK(lv->src == WN_SRC_TUNE || (lv->len_lo >= 4 && lv->len_hi <= WN_MAX_LEN && lv->len_lo <= lv->len_hi), "level %u: lengths", level);
        for (root = WN_ROOT_LO; root <= (uint32_t)WN_ROOT_HI; root++)
            for (seed = 1; seed <= 500; seed++) {
                uint32_t rng = seed * 7919u + root, k;
                wn_puzzle_t p;
                int32_t d;
                wn_generate(level, root, &rng, prev, &p);
                total++;
                if (p.tune != 0xFFu && p.tune == prev)
                    again++;
                prev = p.tune;
                CHECK(p.n >= 5 && p.n <= WN_MAX_LEN, "level %u seed %u: length %u", level, seed, p.n);
                CHECK(lv->src != WN_SRC_GEN || (p.n >= lv->len_lo && p.n <= lv->len_hi), "level %u seed %u: generated length", level, seed);
                CHECK(p.pos < p.n, "level %u seed %u: position", level, seed);
                CHECK(!lv->late || p.pos >= p.n / 2u, "level %u seed %u: the change must come late", level, seed);
                CHECK(p.was == p.a[p.pos] && p.now != p.was, "level %u seed %u: the change", level, seed);
                CHECK(wn_change_ok(lv->change, p.was, p.now), "level %u seed %u: change %d -> %d not allowed", level, seed, p.was, p.now);
                d = wn_abs((int32_t)p.now - p.was);
                if (lv->change == WN_CH_LEAP)
                    CHECK(d >= 5, "level %u: a leap is far", level);
                if (lv->change == WN_CH_STEP)
                    CHECK(d <= 2 && wn_in_scale(p.now), "level %u: a step stays in the key", level);
                if (lv->change == WN_CH_CHROMA)
                    CHECK(!wn_in_scale(p.now), "level %u: a chromatic note leaves the key", level);
                CHECK(p.root1 == root, "level %u: first root", level);
                CHECK(p.root2 >= WN_ROOT_LO && p.root2 <= WN_ROOT_HI, "level %u: second root %u", level, p.root2);
                if (lv->shift) {
                    int32_t rd = wn_abs((int32_t)p.root2 - (int32_t)p.root1);
                    CHECK(rd >= 2 && rd <= 5, "level %u: the root moves 2 to 5 semitones (%d)", level, rd);
                    shifted++;
                } else
                    CHECK(p.root2 == p.root1, "level %u: the root stays", level);
                for (k = 0; k < p.n; k++) {  /* every note of both plays is on the keyboard */
                    CHECK(wn_key(&p, 1, k) <= (uint32_t)WN_KEY_MAX, "level %u seed %u: play 1 note %u off the keys", level, seed, k);
                    CHECK(wn_key(&p, 2, k) <= (uint32_t)WN_KEY_MAX, "level %u seed %u: play 2 note %u off the keys", level, seed, k);
                    if (k != p.pos)          /* the unchanged notes are the same relative to their root */
                        CHECK((int32_t)wn_key(&p, 2, k) - p.root2 == (int32_t)wn_key(&p, 1, k) - p.root1, "level %u: note %u moved", level, k);
                    CHECK(p.dur[k] == 1 || p.dur[k] == 2, "level %u: a note's length", level);
                }
                posseen[p.pos]++;
                CHECK(wn_pos_of_key(WN_POS_KEY[p.pos], p.n) == (int)p.pos, "level %u: the position key", level);
            }
        CHECK(!lv->shift || shifted == total, "level %u: every round shifts", level);
        CHECK(again == 0, "level %u: the same tune twice running (%u)", level, again);
        for (i = lv->late ? 4u : 0u; i < 5u; i++)   /* the change lands in many places, not always the same one */
            CHECK(posseen[i] > 0, "level %u: position %u never changes", level, i + 1);
    }
    CHECK(wn_pos_of_key(8, 8) < 0 && wn_pos_of_key(19, 7) < 0 && wn_pos_of_key(19, 8) == 7, "position keys");
    CHECK(wn_pos_mask(3) == ((1u << 7) | (1u << 9) | (1u << 11)), "the position mask");
    if (fails)
        printf("%d checks failed\n", fails);
    else
        printf("wrongnote: all levels ok\n");
    return fails != 0;
}
