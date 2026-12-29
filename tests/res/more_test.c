/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 asilagy */
/* The second art area (app/eo_more.h) on a flash made of memory:
 *   - the files gen_res.py wrote are taken as this build's; one wrong bit anywhere in header or payload, and they are not
 *   - no sector of them has an update record's mark (the loader would wipe it), and they stay clear of 0xE7000..0xE9FFF
 *   - sent over USB (eo_more_rx): over an empty flash, over another build's art, twice (the second time nothing is written), while a game
 *     plays (refused), another build's (refused), over another firmware's saves (refused), and with the cable, an erase or a write failing at
 *     every step: what is left is never taken for the art, and sending it again puts it right. Nothing outside the piece is touched.
 *   cc -std=c99 -Wall -Wextra -Werror -DPLAT_HOST -Ibase/include -Iapp/build/gen -Iapp -o app/build/host/more_test tests/res/more_test.c
 *   app/build/host/more_test app/build/gen/eo_more_a.bin app/build/gen/eo_more_b.bin */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "app.h"
#include "eo_more.h"

static uint8_t nor[0x100000], was[0x100000], file[2][0x20000];
static uint32_t file_n[2], ops, fail_at, playing, sending;
static int fails;
#define CHECK(c, ...) do { if (!(c)) { printf("FAIL " __VA_ARGS__); printf("\n"); fails++; } } while (0)

const uint8_t *plat_data(uint32_t off) { return PLAT_DATA_OK(off, 1u) ? nor + off : 0; }
static int op(void) { return ++ops == fail_at; }
int plat_data_erase(uint32_t off)
{
    if ((off & 0xFFFu) || !PLAT_DATA_OK(off, 0x1000u) || op())
        return -1;
    memset(nor + off, 0xFF, 0x1000);
    return 0;
}
int plat_data_write(uint32_t off, const void *src, uint32_t n)
{
    uint32_t i;
    if (!PLAT_DATA_OK(off, n))
        return -1;
    if (op()) {                                      /* (cut off half way through) */
        n /= 2;
        for (i = 0; i < n; i++)
            nor[off + i] &= ((const uint8_t *)src)[i];
        return -1;
    }
    for (i = 0; i < n; i++)
        nor[off + i] &= ((const uint8_t *)src)[i];
    return 0;
}
int plat_host_read(uint32_t addr, uint8_t *dst, uint32_t n)
{
    if (n > 512u || addr + n > file_n[sending] - 32u || op())
        return -1;
    memcpy(dst, file[sending] + 32 + addr, n);
    return 0;
}
int app_backup_playing(void) { return (int)playing; }
static void show(uint32_t p) { CHECK(p <= 101u, "the bar at %u", (unsigned)p); }
static uint32_t send(uint32_t k) { sending = k; ops = 0; return eo_more_rx(k, EO_MORE[k].len, EO_MORE[k].crc, show); }
static int outside_same(uint32_t k)
{
    uint32_t lo = EO_MORE[k].at, hi = lo + EO_MORE[k].sectors * 4096u;
    return !memcmp(nor, was, lo) && !memcmp(nor + hi, was + hi, sizeof nor - hi);
}

int main(int argc, char **argv)
{
    uint32_t k, i, n, seed = 7;
    if (argc != 3)
        return 2;
    for (k = 0; k < 2u; k++) {
        FILE *f = fopen(argv[1 + k], "rb");
        if (!f)
            return 2;
        file_n[k] = (uint32_t)fread(file[k], 1, sizeof file[k], f);
        fclose(f);
        CHECK(file_n[k] == EO_MORE[k].len + 32u && file_n[k] <= EO_MORE[k].sectors * 4096u, "piece %u: its size", (unsigned)k);
        for (i = 0; i + 0xF08u <= file_n[k]; i += 0x1000u)
            CHECK(memcmp(file[k] + i + 0xF06, "AT", 2), "piece %u: an update record's mark in sector %u", (unsigned)k, (unsigned)(i >> 12));
    }
    memset(nor, 0xFF, sizeof nor);
    CHECK(!eo_more_ok(), "an empty flash has no story");
    eo_more_sim();
    CHECK(eo_more_ok() && eo_more_a == nor + EO_MORE_A + 32u && eo_more_b == nor + EO_MORE_B + 32u, "this build's files are taken");
    CHECK(!memcmp(nor + EO_MORE_A, file[0], file_n[0]) && !memcmp(nor + EO_MORE_B, file[1], file_n[1]), "the simulator has the files the package has");
    for (k = 0; k < 2u; k++)                          /* a wrong bit: every one of the header's, and many of the payload's */
        for (i = 0; i < 256u + 400u; i++) {
            uint32_t bit = i < 256u ? i : 256u + (seed = seed * 1103515245u + 12345u) % (EO_MORE[k].len * 8u);
            nor[EO_MORE[k].at + bit / 8u] ^= (uint8_t)(1u << (bit & 7u));
            CHECK(!eo_more_at(k), "piece %u with bit %u wrong is taken", (unsigned)k, (unsigned)bit);
            nor[EO_MORE[k].at + bit / 8u] ^= (uint8_t)(1u << (bit & 7u));
        }
    for (k = 0; k < 2u; k++) {
        uint32_t all, step;
        for (i = 0; i < sizeof nor; i++)               /* another build's art, and things of others all around */
            nor[i] = (uint8_t)((seed = seed * 1103515245u + 12345u) >> 16);
        for (i = 0; i < EO_MORE[k].sectors; i++)
            nor[EO_MORE[k].at + i * 4096u] = 0;
        memcpy(was, nor, sizeof nor);
        playing = 1;
        CHECK(send(k) == EO_ME_PLAYING && !memcmp(nor, was, sizeof nor), "refused while a game plays, nothing touched");
        playing = 0;
        CHECK(eo_more_rx(k, EO_MORE[k].len, EO_MORE[k].crc ^ 1u, show) == EO_ME_BUILD && eo_more_rx(2, 1, 1, show) == EO_ME_BUILD && !memcmp(nor, was, sizeof nor),
              "another build's is refused, nothing touched");
        memcpy(nor + EO_MORE[k].at + (EO_MORE[k].sectors - 1u) * 4096u, "X0X0", 4);
        CHECK(send(k) == EO_ME_SAVES && outside_same(k), "another firmware's saves are left alone");
        memcpy(nor, was, sizeof nor);
        CHECK(send(k) == 0 && eo_more_at(k) && outside_same(k) && !memcmp(nor + EO_MORE[k].at, file[k], file_n[k]), "piece %u is written, as its file is", (unsigned)k);
        all = ops;
        CHECK(send(k) == 0 && ops == 0, "sent again: there already, nothing written");
        step = all > 120u ? all / 60u : 1u;
        for (n = 1; n <= all; n += n + step < all || n == all ? step : all - n) {      /* everything that can fail, failing */
            uint32_t rc;
            memcpy(nor, was, sizeof nor);
            fail_at = n;
            rc = send(k);
            fail_at = 0;
            CHECK(rc && !eo_more_at(k) && outside_same(k), "piece %u, step %u of %u failing: code %u", (unsigned)k, (unsigned)n, (unsigned)all, (unsigned)rc);
            CHECK(send(k) == 0 && eo_more_at(k), "and sent again after it");
        }
    }
    printf(fails ? "MORE TEST FAILED\n" : "the second art area: checked, sent and refused as it should be\n");
    return fails ? 1 : 0;
}
