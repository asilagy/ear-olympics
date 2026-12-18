/* SPDX-License-Identifier: MPL-2.0 */
/* Copyright (C) 2026 asilagy */
/* app/eo_theme.h, the intro theme played from notes, on its own (no simulator):
 *  1. the notes: 258 attacks (89 drum hits), each starting on its own sample, the parts in the brief's counts;
 *  2. the listening checks: the lead's climb from 5.919 s (A4 G4 A4 D5 G5 A5 D6 G6 A6 A5 G5), G6 at 6.641 s and A6 at 6.745 s,
 *     the last two chord attacks at 7.472 s and 7.782 s and nothing after them;
 *  3. the end: every note released by the cue's end (8.301 s), every voice silent soon after, the bends back in the middle,
 *     the music over at 8.50 s exactly (after the fade from 8.20 s) and silent from then on;
 *  4. an early stop (mid-climb): no new notes, the bends centred at once, every voice silent within its release;
 *  6. the owner's changes (0.55.264): the opening slide is a tom (key 45 at 0.411 s, no lead note or bend there), the last chord
 *     has no pitch drop (no bend from 7.90 s, the lead's G5 in tune to the end), each brass note scoops up 30 to 45 cents and is
 *     within 1 cent of its pitch by 80 ms, and its filter blooms open and settles back;
 *  5. the level: with the game's reverb, as loud as the recording it replaces (app/res/eo_intro.h, within 1 dB), the peak
 *     (with SMP_GAIN) below -2.5 dBFS, and a second play is the same as the first, sample for sample. */
#include <stdint.h>
#include <stdio.h>
#include "../../app/eo_theme.h"
#include "../../app/eo_adpcm.h"
#include "../../app/res/eo_intro.h"

static int fails;
#define CHECK(c, ...)                         \
    do {                                      \
        if (!(c)) {                           \
            printf("FAIL: " __VA_ARGS__);     \
            printf("\n");                     \
            fails++;                          \
        }                                     \
    } while (0)

static eo_theme_t th;
static float rv[3][2048], rv_lp[3];
static uint32_t rv_i[3];

static float reverb(float in)            /* app/app.c's small reverb (the ostinato's): three damped combs, mixed in at 0.45 */
{
    static const uint16_t len[3] = {1087, 1423, 1877};
    float wet = 0.0f;
    uint32_t j;
    for (j = 0; j < 3u; j++) {
        float y = rv[j][rv_i[j]];
        rv_lp[j] += 0.45f * (y - rv_lp[j]);
        rv[j][rv_i[j]] = in + rv_lp[j] * 0.83f;
        if (++rv_i[j] >= len[j])
            rv_i[j] = 0;
        wet += y;
    }
    return wet * 0.45f;
}

static uint32_t voices_on(void)
{
    uint32_t i, n = 0;
    for (i = 0; i < TH_PV; i++)
        n += th.v[i].on;
    return n;
}

static uint32_t notes_held(void)         /* voices not yet in their release */
{
    uint32_t i, n = 0;
    for (i = 0; i < TH_PV; i++)
        n += th.v[i].on && th.v[i].left;
    return n;
}

int main(void)
{
    static float first[TH_FADE1 + 100u];
    uint32_t i, k, drums = 0, part_n[4] = {0, 0, 0, 0}, last_attack = 0, max_on = 0, early_ok = 1;
    double sq = 0.0, rec_sq = 0.0;
    float peak = 0.0f, send, prev = 0.0f;

    /* 1. the table */
    CHECK(EO_TH_NOTES == 258u, "%u notes, the brief has 258", EO_TH_NOTES);
    for (i = 0; i < EO_TH_NOTES; i++) {
        uint32_t p = ((uint32_t)(eo_th_key[i] >> 7) << 1) | (uint32_t)(eo_th_vel[i] >> 7);
        part_n[p]++;
        drums += p == 3u;
        CHECK(i == 0 || eo_th_t[i] >= eo_th_t[i - 1], "note %u starts before the one before it", i);
        CHECK(p == 3u || eo_th_len[i] > 0u, "pitched note %u has no length", i);
        CHECK((eo_th_vel[i] & 127u) > 0u, "note %u has no velocity", i);
        if (p == 3u)
            CHECK((eo_th_key[i] & 127u) == 36u || (eo_th_key[i] & 127u) == 45u || (eo_th_key[i] & 127u) == 38u || (eo_th_key[i] & 127u) == 42u ||
                  (eo_th_key[i] & 127u) == 46u || (eo_th_key[i] & 127u) == 49u, "drum note %u is not a kit sound", i);
    }
    CHECK(drums == 90u, "%u drum hits: the brief's 89 and the tom", drums);
    printf("parts: lead %u, brass %u, bass %u, drums %u\n", part_n[0], part_n[1], part_n[2], part_n[3]);
    CHECK(part_n[2] == 24u, "%u bass notes, the brief has 24", part_n[2]);
    CHECK(EO_TH_END_MS == 8301u, "the cue ends at %u ms, not 8301", EO_TH_END_MS);
    for (k = 0; k < 3u; k++)
        CHECK(th_bv[k][th_bn[k] - 1u] == 0, "part %u's last bend is %d cents, not the middle", k, th_bv[k][th_bn[k] - 1u]);

    /* 6. the opening tom and the firm ending, in the table */
    {
        uint32_t tom = 0, slide = 0;
        for (i = 0; i < EO_TH_NOTES; i++) {
            uint32_t p = ((uint32_t)(eo_th_key[i] >> 7) << 1) | (uint32_t)(eo_th_vel[i] >> 7);
            if (p == 3u && (eo_th_key[i] & 127u) == 45u)
                tom += eo_th_t[i] == 411u;
            if (p == 0u && eo_th_t[i] < 800u)
                slide++;
        }
        CHECK(tom == 1u, "no tom at 411 ms (%u)", tom);
        CHECK(slide == 0u, "%u lead notes in the opening (the slide is gone)", slide);
        for (k = 0; k < 3u; k++) {
            for (i = 0; i < th_bn[k]; i++) {
                CHECK(th_bt[k][i] < 7900u || th_bv[k][i] == 0, "part %u bends %d cents at %u ms (the ending must stay on G)", k,
                      th_bv[k][i], th_bt[k][i]);
                CHECK(k != 0u || th_bt[k][i] >= 800u || th_bv[k][i] == 0, "the lead bends %d cents at %u ms (the slide is gone)",
                      th_bv[k][i], th_bt[k][i]);
            }
        }
    }

    /* 2. the climb and the last chords */
    {
        static const uint8_t climb[11] = {69, 67, 69, 74, 79, 81, 86, 91, 93, 81, 79};
        uint32_t c = 0, g6 = 0, a6 = 0;
        for (i = 0; i < EO_TH_NOTES; i++) {
            uint32_t p = ((uint32_t)(eo_th_key[i] >> 7) << 1) | (uint32_t)(eo_th_vel[i] >> 7), key = eo_th_key[i] & 127u;
            if (p == 0u && eo_th_t[i] >= 5919u && c < 11u) {
                CHECK(key == climb[c], "climb note %u is %u, not %u", c, key, climb[c]);
                if (key == 91u)
                    g6 = eo_th_t[i];
                if (key == 93u)
                    a6 = eo_th_t[i];
                c++;
            }
            if (eo_th_t[i] > last_attack)
                last_attack = eo_th_t[i];
        }
        CHECK(c == 11u, "the climb has %u notes, not 11", c);
        CHECK(g6 == 6641u, "G6 starts at %u ms, not 6641", g6);
        CHECK(a6 == 6745u, "A6 starts at %u ms, not 6745", a6);
        CHECK(last_attack == 7782u, "the last attack is at %u ms, not 7782", last_attack);
        for (k = 0, c = 0; k < EO_TH_NOTES; k++)
            c += eo_th_t[k] == 7472u || eo_th_t[k] == 7782u;
        CHECK(c >= 12u, "only %u attacks on the two last chords", c);
    }

    /* 3. a whole play: each note on its sample, the end, the level */
    eo_theme_start(&th);
    for (i = 0; th.run; i++) {
        uint32_t before = th.ni;
        float d = eo_theme_next(&th, &send), o;
        for (k = before; k < th.ni; k++)
            if (TH_MS(eo_th_t[k]) != i && early_ok) {
                CHECK(0, "note %u started on sample %u, not %u", k, i, TH_MS(eo_th_t[k]));
                early_ok = 0;
            }
        o = d + reverb(prev);
        prev = send;
        if (i < sizeof first / sizeof first[0])
            first[i] = d;
        if (i >= TH_MS(400u) && i < TH_MS(8200u))
            sq += (double)o * o;
        if (o * 1.1f > peak)
            peak = o * 1.1f;
        if (-o * 1.1f > peak)
            peak = -o * 1.1f;
        if (voices_on() > max_on)
            max_on = voices_on();
        if (i == TH_MS(8301u) + TH_CTL + 1u) {   /* (the bends move every TH_CTL samples) */
            CHECK(notes_held() == 0u, "%u notes still held at the cue's end", notes_held());
            for (k = 0; k < 3u; k++)
                CHECK(th.bm[k] == 1.0f, "part %u's bend is not centred at the end (%f)", k, (double)th.bm[k]);
        }
        if (i == TH_MS(8400u))
            CHECK(voices_on() == 0u, "%u voices still sounding at 8.40 s", voices_on());
        if (i == TH_MS(8150u))
            CHECK(d != 0.0f, "silent at 8.15 s, before the fade");
        if (i > TH_FADE1 + 10u)
            break;
    }
    CHECK(i == TH_FADE1 + 1u, "the music ended after %u samples, not %u (8.50 s)", i - 1u, TH_FADE1);   /* (the last call found it over) */
    CHECK(th.steals == 0u, "%u notes cut another short (a voice was still sounding)", th.steals);
    CHECK(th.ni == EO_TH_NOTES, "%u of %u notes played", th.ni, EO_TH_NOTES);
    for (k = 0; k < 100u; k++)
        CHECK(eo_theme_next(&th, &send) == 0.0f && send == 0.0f, "a sound after the end");
    printf("voices at once: %u of %u; peak with SMP_GAIN %.3f\n", max_on, TH_PV, (double)peak);
    CHECK(peak < 0.75f, "the peak is %.3f (over -2.5 dBFS)", (double)peak);

    /* the recording it replaces: the same window */
    {
        eo_adpcm_t a;
        int32_t s;
        uint32_t n0 = 400u * 8u, n1 = 8200u * 8u;
        eo_adpcm_start(&a, EO_INTRO);
        s = a.pred;
        for (k = 0; k < n1 && k + 1u < EO_INTRO_N; k++) {
            if (k >= n0)
                rec_sq += ((double)s / 32768.0) * ((double)s / 32768.0);
            s = eo_adpcm_next(&a, EO_INTRO);
        }
        sq /= (double)(TH_MS(8200u) - TH_MS(400u));
        rec_sq /= (double)(n1 - n0);
        printf("mean square 0.4 to 8.2 s: theme %.5f, recording %.5f (ratio %.3f)\n", sq, rec_sq, sq / rec_sq);
        CHECK(sq > rec_sq * 0.794 && sq < rec_sq * 1.259, "the theme is not within 1 dB of the recording's loudness");
    }

    /* 6. the brass's scoop and bloom: its first chord (0.831 s) */
    eo_theme_start(&th);
    {
        th_voice_t *b = &th.v[2];        /* (the brass's first voice) */
        float c0, f0, f12, f200;
        for (i = 0; i <= TH_MS(831u); i++)
            (void)eo_theme_next(&th, &send);
        CHECK(b->on && b->part == 1u, "no brass note at 0.831 s");
        c0 = b->pc;
        f0 = b->fe * (1.0f - b->fa);
        for (i = 0; i < TH_MS(12u); i++)
            (void)eo_theme_next(&th, &send);
        f12 = b->fe * (1.0f - b->fa);
        for (i = 0; i < TH_MS(68u); i++)
            (void)eo_theme_next(&th, &send);
        CHECK(b->pc > -1.0f && b->pc <= 0.0f, "the brass is %.2f cents off 80 ms into the note", (double)b->pc);
        for (i = 0; i < TH_MS(120u); i++)
            (void)eo_theme_next(&th, &send);
        f200 = b->fe * (1.0f - b->fa);
        printf("brass: starts %.1f cents low; filter bloom 0 ms %.2f, 12 ms %.2f, 200 ms %.2f\n", (double)c0, (double)f0, (double)f12,
               (double)f200);
        CHECK(c0 <= -30.0f && c0 >= -45.0f, "the brass scoop starts %.1f cents off, not 30 to 45 below", (double)c0);
        CHECK(f0 < 0.2f && f12 > 0.4f && f200 < f12 * 0.5f, "the brass filter does not bloom open and settle back");
    }

    /* 4. an early stop, mid-climb (G6 is sounding) */
    eo_theme_start(&th);
    for (i = 0; i < TH_MS(6700u); i++)
        (void)eo_theme_next(&th, &send);
    CHECK(notes_held() > 0u, "nothing held at 6.70 s");
    k = th.ni;
    eo_theme_halt(&th);
    for (i = 0; i < 3u; i++)
        CHECK(th.bm[i] == 1.0f, "part %u's bend not centred after the stop", i);
    CHECK(notes_held() == 0u, "notes still held after the stop");
    for (i = 0; i < TH_MS(60u); i++)
        (void)eo_theme_next(&th, &send);
    CHECK(th.ni == k, "%u notes started after the stop", th.ni - k);
    CHECK(voices_on() == 0u, "%u voices still sounding 60 ms after the stop", voices_on());
    for (i = 0; i < 3u; i++)
        CHECK(th.bm[i] == 1.0f, "part %u's bend moved after the stop", i);

    /* 5. a second play is the first again */
    eo_theme_start(&th);
    for (i = 0, k = 0; i < sizeof first / sizeof first[0] && th.run; i++)
        k += eo_theme_next(&th, &send) != first[i];
    CHECK(k == 0u, "the second play differs from the first in %u samples", k);

    if (fails)
        printf("%d failed\n", fails);
    else
        printf("theme: all checks passed\n");
    return fails ? 1 : 0;
}
