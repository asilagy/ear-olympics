/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 asilagy */
/* Wrong Note's puzzles, natively: every level, many seeds and every root. cc -std=c99 -Wall -Wextra -Werror */
#include <stdio.h>
#include "../../app/eo_wrongnote.h"

static int fails;
#define CHECK(c, ...) do { if (!(c)) { if (fails < 40) { printf("FAIL " __VA_ARGS__); printf("\n"); } fails++; } } while (0)

static uint32_t bits(uint32_t m) { uint32_t n = 0; for (; m; m >>= 1) n += m & 1u; return n; }

int main(void)
{
    uint32_t level, root, seed, i;
    for (i = 0; i < WN_TUNES; i++) {     /* the tunes fit the keyboard and the rules */
        const wn_tune_t *t = &WN_TUNE[i];
        uint32_t j;
        CHECK(t->n >= 5 && t->n <= WN_TUNE_LEN, "tune %u: length", i);
        for (j = 0; j < t->n; j++) {
            CHECK(t->off[j] >= WN_OFF_LO && t->off[j] <= WN_OFF_HI, "tune %u: note %u out of range", i, j);
            CHECK(t->dur[j] == 1 || t->dur[j] == 2, "tune %u: length of note %u", i, j);
            CHECK(wn_in_scale(t->off[j]), "tune %u: note %u not in the key", i, j);
        }
    }
    for (i = 0; i < WN_OPENS + WN_ANSWERS + WN_MIDS; i++) {   /* every written bar is full, and has a long enough note for a slip out of the key */
        const uint8_t *r = i < WN_OPENS ? WN_OPEN[i].len : i < WN_OPENS + WN_ANSWERS ? WN_ANSWER[i - WN_OPENS].len : WN_MID[i - WN_OPENS - WN_ANSWERS].d.len;
        uint32_t k, sum = 0, n = 0, slow = 0, max = i >= WN_OPENS && i < WN_OPENS + WN_ANSWERS ? 4u : 5u;
        for (k = 0; k < max && r[k]; k++) {
            sum += r[k] & 0x7Fu;
            slow += r[k] >= 2u && !(r[k] & WN_R);
            n++;
        }
        CHECK(sum == WN_BAR && n >= 3 && slow, "written bar %u: %u ticks, %u notes", i, sum, n);
    }
    for (level = 1; level <= WN_LEVELS; level++) {
        uint32_t seen[WN_MAX_BOX] = {0}, rows[256] = {0}, total = 0, clears = 0, run = 0, notes = 0, late = 0, early = 0, fit = 0, fits = 0, home = 0, sort[3] = {0}, changes = 0, hard = 0, moves = 0, small = 0;
        wn_puzzle_t p = {0};
        p.tune = 0xFFu;
        for (i = 1; i < wn_level(level)->rounds; i++)      /* never two peaks running, and the last round is not one */
            CHECK(!(WN_ARC[level - 1u][i] == WN_STEP && (WN_ARC[level - 1u][i - 1u] == WN_STEP || i + 1u == wn_level(level)->rounds)), "level %u: round %u", level, i + 1u);
        CHECK(wn_level(level)->rounds >= 3 && wn_level(level)->rounds <= 12, "level %u: rounds", level);
        for (root = WN_ROOT_LO; root <= (uint32_t)WN_ROOT_HI; root++)
            for (seed = 1; seed <= 500; seed++) {
                uint32_t rng = seed * 7919u + root, k, prev = p.tune, prow = p.row, wrong = 0, box = 0, of = 0;
                const wn_level_t *lv;
                p.round = (uint8_t)(seed % wn_level(level)->rounds);
                p.miss = seed % 11u == 0u ? 2u : 0u;
                wn_generate(level, root, &rng, &p);
                lv = wn_level(p.row);
                total++;
                rows[p.row]++;
                notes += p.n;
                CHECK(level == WN_LEVELS ? p.row != WN_LEVELS && p.row != prow : p.row == level, "level %u: rule %u after %u", level, p.row, prow);
                CHECK(p.tune == 0xFFu || p.tune != prev, "level %u: the same tune twice running", level);
                CHECK((p.tune == 0xFFu) == (lv->bars != 0), "level %u: a tune or his own", level);
                CHECK(p.n >= 5 && p.n <= WN_MAX_LEN, "level %u seed %u: length %u", level, seed, p.n);
                CHECK(p.nbox >= 4 && p.nbox <= WN_MAX_BOX && p.nbox == (p.bybar ? lv->bars : p.n), "level %u seed %u: %u boxes", level, seed, p.nbox);
                CHECK(p.root1 == root && p.root2 >= WN_ROOT_LO && p.root2 <= WN_ROOT_HI, "level %u: roots", level);
                if (lv->shift) {
                    int32_t rd = wn_abs((int32_t)p.root2 - (int32_t)p.root1);
                    CHECK(rd >= 2 && rd <= 5, "level %u: the root moves 2 to 5 semitones (%d)", level, rd);
                } else
                    CHECK(p.root2 == p.root1, "level %u: the root stays", level);
                for (k = 0; k < p.n; k++) {
                    uint32_t pl, x = wn_box(&p, k), diff;
                    CHECK(p.a[k] >= WN_OFF_LO && p.a[k] <= WN_OFF_HI && wn_in_scale(p.a[k]), "level %u seed %u: note %u", level, seed, k);
                    for (pl = 1; pl <= 2; pl++) {   /* on the keyboard, in order, one note at a time, inside the melody */
                        CHECK(wn_key(&p, pl, k) <= (uint32_t)WN_KEY_MAX, "level %u seed %u: play %u note %u off the keys", level, seed, pl, k);
                        CHECK(wn_len(&p, pl, k) >= 1 && wn_len(&p, pl, k) <= 8, "level %u seed %u: play %u note %u length", level, seed, pl, k);
                        CHECK(k + 1u == p.n || wn_at(&p, pl, k) + wn_len(&p, pl, k) <= wn_at(&p, pl, k + 1u), "level %u seed %u: play %u note %u overlaps", level, seed, pl, k);
                    }
                    CHECK(!p.bybar || p.at[k] / WN_BAR == (p.at[k] + p.dur[k] - 1u) / WN_BAR, "level %u: note %u crosses a bar", level, k);
                    diff = p.a[k] != p.b[k] || wn_at(&p, 1, k) != wn_at(&p, 2, k);
                    wrong += diff;
                    if (diff) {
                        box |= 1u << x;
                        CHECK(x < p.nbox, "level %u: box %u", level, x);
                        seen[x]++;
                        if (lv->change == WN_CH_NOTE) {
                            uint32_t in = (uint32_t)wn_in_scale(p.b[k]), d = (uint32_t)wn_abs(p.b[k] - p.a[k]);
                            uint32_t kd = !in ? WN_OUT : d <= 2u ? WN_STEP : WN_LEAP;
                            CHECK(wn_change_ok(kd, p.a[k], p.b[k], p.dur[k]), "level %u seed %u: change %d -> %d", level, seed, p.a[k], p.b[k]);
                            CHECK(kd == p.kind || (lv->wrong > 1u && kd == WN_LEAP), "level %u seed %u: a %u in a %u round", level, seed, kd, p.kind);
                            CHECK(kd != WN_STEP || !p.bybar || (p.hard && wn_twice(p.nbox, x)), "level %u seed %u: a step in bar %u", level, seed, x + 1u);
                            sort[kd]++;
                            of += kd == p.kind;
                            changes++;
                        }
                    }
                }
                if (lv->bars) {
                    for (k = 1; k < p.n; k++) {
                        moves++;
                        small += wn_abs(p.a[k] - p.a[k - 1u]) <= 4;
                    }
                }
                if (lv->bars > 2u) {      /* a long one says its ideas again: which bars are the same */
                    static const uint8_t SAME[8] = {0, 1, 0, 3, 4, 5, 0, 3};
                    uint32_t b, i0, i1, t;
                    for (b = 0; b < lv->bars; b++)
                        for (t = 0; t < WN_BAR; t++) {
                            for (i0 = 0; i0 < p.n && p.at[i0] != b * WN_BAR + t; i0++) {}
                            for (i1 = 0; i1 < p.n && p.at[i1] != SAME[b] * WN_BAR + t; i1++) {}
                            CHECK((i0 < p.n) == (i1 < p.n) && (i0 == p.n || (p.a[i0] == p.a[i1] && p.dur[i0] == p.dur[i1])), "level %u seed %u: bar %u is not bar %u again", level, seed, b + 1u, SAME[b] + 1u);
                        }
                    CHECK(p.a[p.n - 1u] % 12 == 0, "level %u seed %u: it does not end on do", level, seed);
                }
                hard += p.hard;
                CHECK(lv->change != WN_CH_NOTE || !p.bad || of, "level %u seed %u: no wrong note of kind %u", level, seed, p.kind);
                {                         /* the arc: this round's kind, easier after two misses (and one OUT in three leaps) */
                    uint32_t want = WN_ARC[level - 1u][p.round];
                    want -= p.miss && want;
                    CHECK(p.kind == want || (want == WN_OUT && p.kind == WN_LEAP), "level %u round %u: kind %u", level, p.round, p.kind);
                }
                CHECK(box == p.bad, "level %u seed %u: the wrong boxes %x, marked %x", level, seed, box, p.bad);
                if (p.bad)
                    CHECK(wrong == lv->wrong && bits(p.bad) == lv->wrong, "level %u seed %u: %u wrong", level, seed, wrong);
                else {
                    CHECK(lv->clear, "level %u seed %u: nothing wrong", level, seed);
                    clears++;
                }
                if (level >= WN_CHORD_LV) {       /* the chords: one a bar, allowed on this level, and they fit the right version */
                    uint8_t ch[WN_MAX_BARS] = {0};
                    uint32_t bars = wn_harmony(&p, level, ch), b, v;
                    CHECK(bars >= 1 && bars <= WN_MAX_BARS && (!lv->bars || bars == lv->bars), "level %u: %u bars of chords", level, bars);
                    for (b = 0; b < bars; b++) {
                        uint32_t in = 0, all = 0;
                        int32_t n4[4];
                        CHECK(wn_chord_ok(level, ch[b]), "level %u: chord %u", level, ch[b]);
                        for (k = 0; k < p.n; k++)
                            if (p.at[k] / WN_BAR == b) {
                                all += p.dur[k];
                                in += wn_in_chord(p.a[k], ch[b]) ? p.dur[k] : 0u;
                            }
                        CHECK(in, "level %u seed %u: bar %u has no note of its chord", level, seed, b);
                        fit += in;
                        fits += all;
                        home += b + 1u == bars && ch[b] == 0u;
                        wn_voicing(level, ch[b], 53 + (int32_t)p.root2, n4);
                        for (v = 0; v < 4; v++)
                            CHECK((n4[v] >= 50 && n4[v] <= 61) || (v == 3 && level < 8u && n4[v] == -1), "level %u: pad note %d", level, n4[v]);
                    }
                }
                run = p.bad ? run + 1u : 0u;
                CHECK(level != 6u || run <= 3u, "level 6: %u rounds with no all clear", run);
                late += p.td > 0;
                early += p.td < 0;
                if (lv->change == WN_CH_TIME)
                    for (k = 0; k < p.n; k++)
                        CHECK(p.a[k] == p.b[k], "level %u: only the timing changes", level);
                if (lv->change == WN_CH_SWAP) {
                    int32_t sa = 0, sb = 0;
                    for (k = 0; k < p.n; k++) { sa += p.a[k]; sb += p.b[k]; }
                    CHECK(sa == sb, "level %u: a trade keeps the same notes", level);
                }
                CHECK(bits(wn_answer_keys(&p)) == p.nbox + lv->clear, "level %u: the answer keys", level);
                CHECK(wn_box_of_key(&p, WN_POS_KEY[p.nbox]) == (lv->clear ? (int)p.nbox : -1), "level %u: the all clear key", level);
                CHECK(wn_box_of_key(&p, 8) < 0, "level %u: a black key is not an answer", level);
            }
        for (i = 0; i < (level == 5 || level == 6 || level == 11 ? 4u : 5u); i++)   /* the change lands everywhere */
            CHECK(seen[i] > 0 || (level == 7 && !i), "level %u: box %u never changes", level, i + 1);
        if (changes) {
            printf("          wrong notes: %u%% out of the key, %u%% leap, %u%% a step inside it; %u%% of the rounds are hard\n", sort[WN_OUT] * 100u / changes, sort[WN_LEAP] * 100u / changes, sort[WN_STEP] * 100u / changes, hard * 100u / total);
            CHECK(sort[WN_OUT] && sort[WN_LEAP] && sort[WN_STEP], "level %u: every kind comes", level);
        }
        if (moves) {
            printf("          melody: %u%% steps and thirds\n", small * 100u / moves);
            CHECK(small * 100u / moves >= 90u, "level %u: too many leaps", level);
        }
        if (level == 6)
            CHECK(clears * 100u / total >= 30u && clears * 100u / total <= 50u, "level 6: %u of %u all clear", clears, total);
        if (level == 7)
            CHECK(late * 3u > early && early * 3u > late, "level 7: %u late, %u early", late, early);
        if (level == 12)
            for (i = 0; i < sizeof WN_MIX; i++)
                CHECK(rows[WN_MIX[i]] > total / 14u, "level 12: rule %u came %u times", WN_MIX[i], rows[WN_MIX[i]]);
        if (fits) {
            printf("          chords: %u%% of the melody is in its chord, %u%% end on the root's\n", (uint32_t)(fit * 100ull / fits), home * 100u / total);
            CHECK(fit * 100ull / fits >= 55u, "level %u: the chords do not fit", level);
        }
        printf("level %2u: %u.%u notes on average, %u%% all clear\n", level, notes / total, notes * 10u / total % 10u, clears * 100u / total);
    }
    if (fails)
        printf("%d checks failed\n", fails);
    else
        printf("wrongnote: all levels ok\n");
    return fails != 0;
}
