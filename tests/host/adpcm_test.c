/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 asilagy */
/* app/eo_adpcm.h (the player's decoder) against the intro music (app/res/eo_intro.h):
 *  - every one of the 71,279 samples, unpacked with the player's code, adds up to the checksum that app/gen_intro.py made with its
 *    own, separately written decoder (EO_INTRO_SUM), so the two agree sample for sample;
 *  - the samples are not silent and do not clip: the peak is below full scale, and the music has real loudness (mean square);
 *  - the step index never leaves its table, even from damaged data: a header that points past the table is clamped, and every
 *    byte value, run through the decoder from any starting index, stays inside the 16-bit range;
 *  - a start in the middle (the player only ever goes forward) is the same as stepping from the start.
 *   cc -std=c99 -Wall -Wextra -Werror -O2 -o app/build/host/adpcm_test tests/host/adpcm_test.c  (tests/run_tests.sh) */
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "../../app/eo_adpcm.h"
#include "../../app/res/eo_intro.h"

static int fails;
#define CHECK(c, ...) do { if (!(c)) { printf("FAIL " __VA_ARGS__); printf("\n"); fails++; } } while (0)

int main(void)
{
    eo_adpcm_t d;
    uint32_t sum = 0, k, i;
    int32_t peak = 0, s;
    double sq = 0.0;
    static int16_t all[EO_INTRO_N];

    CHECK(sizeof EO_INTRO == EO_INTRO_LEN, "the data is %u bytes, the header says %u", (unsigned)sizeof EO_INTRO, EO_INTRO_LEN);
    CHECK(EO_INTRO_LEN == 3u + (EO_INTRO_N - 1u + 1u) / 2u, "the length does not fit the sample count");

    eo_adpcm_start(&d, EO_INTRO);
    s = d.pred;
    all[0] = (int16_t)s;
    for (k = 0; k < EO_INTRO_N; k++) {
        if (k)
            s = eo_adpcm_next(&d, EO_INTRO);
        all[k] = (int16_t)s;
        sum = sum * 31u + ((uint32_t)s & 0xFFFFu) + k;
        if (s > peak)
            peak = s;
        if (-s > peak)
            peak = -s;
        sq += (double)s * (double)s;
        CHECK(d.ix >= 0 && d.ix <= 88, "step index %d out of its table at sample %u", (int)d.ix, k);
        CHECK(d.k == k, "the sample counter is %u at %u", d.k, k);
    }
    CHECK(sum == EO_INTRO_SUM, "the checksum is %u, gen_intro.py made %u", sum, EO_INTRO_SUM);
    CHECK(peak > 8000 && peak < 32000, "the peak is %d: silent, or touching full scale", (int)peak);
    {
        double ms = sq / (double)EO_INTRO_N;           /* the mean square: RMS is its root (no libm here), so test 1,000 and 12,000 squared */
        CHECK(ms > 1.0e6 && ms < 1.44e8, "the loudness (mean square) is %.0f", ms);
        printf("intro: %u samples, peak %d, mean square %.0f\n", EO_INTRO_N, (int)peak, ms);
    }

    {   /* a start part of the way in is the same stepping: restart, skip 5,000 samples, compare the next 100 */
        eo_adpcm_t e;
        eo_adpcm_start(&e, EO_INTRO);
        for (k = 0; k < 5000u; k++)
            (void)eo_adpcm_next(&e, EO_INTRO);
        for (i = 0; i < 100u; i++)
            CHECK(eo_adpcm_next(&e, EO_INTRO) == all[5001u + i], "the sample after a skip differs at %u", i);
    }

    {   /* damaged data: a step index past the table; then every byte value from every index, both halves */
        uint8_t hdr[4] = {0, 0, 255, 0x77};
        eo_adpcm_t e;
        int32_t ix;
        uint32_t b;
        eo_adpcm_start(&e, hdr);
        CHECK(e.ix == 88, "a step index of 255 was not clamped: %d", (int)e.ix);
        (void)eo_adpcm_next(&e, hdr);
        CHECK(e.ix >= 0 && e.ix <= 88, "the index left its table: %d", (int)e.ix);
        for (ix = 0; ix <= 88; ix++) {
            for (b = 0; b < 256u; b++) {
                uint8_t two[4] = {0x34, 0x12, (uint8_t)ix, (uint8_t)b};
                eo_adpcm_t g;
                int32_t a, c;
                eo_adpcm_start(&g, two);
                a = eo_adpcm_next(&g, two);
                c = eo_adpcm_next(&g, two);
                CHECK(a >= -32768 && a <= 32767 && c >= -32768 && c <= 32767, "a sample left the 16-bit range");
                CHECK(g.ix >= 0 && g.ix <= 88, "the index left its table from %d, byte %u", (int)ix, b);
            }
        }
    }

    if (fails) {
        printf("adpcm_test: %d FAIL\n", fails);
        return 1;
    }
    printf("adpcm_test: ok\n");
    return 0;
}
