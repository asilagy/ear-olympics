/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 asilagy */
/* The picture cache in app/eo_res.h (eo_pic: the sprites are stored compressed and unpacked a picture at a time), tested the way
 * the game uses it, against the SOURCE headers' pictures (app/res/eo_*.h):
 *   - every picture, asked for in an order that makes the six slots evict each other, is what the source says
 *   - the same picture twice in a row (a pixel loop) and a picture again after others came and went
 *   - a picture that does not exist, a stream that will not unpack and a directory that points outside the file give a blank
 *     picture (clear pixels; dots for Dogtor), never stray bytes, and never spoil the next good one
 *   - the games' words (eo_tx_load): each game's block, in any order, is what the decoder gives for it alone; asking again changes
 *     nothing; a damaged one is refused and leaves empty lines; with no region there are none
 *   - the region going away (no art installed) and coming back: nothing from before is shown, and then the art is right again
 *   cc -std=c99 -Wall -Wextra -Werror -DPLAT_HOST -Ibase/include -Iapp/build/gen -Iapp -o app/build/host/pic_cache_test tests/res/pic_cache_test.c
 *   app/build/host/pic_cache_test app/build/gen/eo_res.bin */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../../app/res/eo_cast.h"
#include "../../app/res/eo_title.h"
#include "../../app/res/eo_dog.h"
#include "../../app/res/eo_van.h"
#include "../../app/res/eo_look.h"

static uint8_t *bin;
static uint32_t bin_n;
static int region_on = 1;
const uint8_t *plat_res(uint32_t *n)              /* the base's call: where the region is and how long its payload */
{
    if (!region_on)
        return 0;
    *n = bin_n;
    return bin;
}
#include "app.h"                       /* APP_RES_SECTORS */
#include "eo_res.h"

static int fails;
#define CHECK(c, ...) do { if (!(c)) { printf("FAIL " __VA_ARGS__); printf("\n"); fails++; } } while (0)

static const uint8_t *source(uint32_t kind, uint32_t idx, uint32_t *bytes)
{
    *bytes = kind == EO_PIC_DOG ? EO_DOG_PIC_BYTES : EO_POSE_BYTES;
    switch (kind) {
    case EO_PIC_CAST: return (const uint8_t *)EO_CAST + idx * EO_POSE_BYTES;
    case EO_PIC_VAN: return (const uint8_t *)EO_VAN + idx * EO_POSE_BYTES;
    case EO_PIC_MEOWX: return (const uint8_t *)EO_MEOWX + idx * EO_POSE_BYTES;
    default: return (const uint8_t *)EO_DOG + idx * EO_DOG_PIC_BYTES;
    }
}
static const uint32_t COUNTS[EO_PIC_KINDS] = {EO_CAST_N * 2, EO_VAN_N, EO_MEOWX_N, EO_DOG_POSES};

static int is_blank(uint32_t kind, const uint8_t *p, uint32_t n)
{
    uint32_t i;
    for (i = 0; i < n; i++)
        if (p[i] != (kind == EO_PIC_DOG ? (uint8_t)'.' : 0u))
            return 0;
    return 1;
}

static void ask_all(const char *what, uint32_t stride)    /* every picture, in an order that is not the file's */
{
    uint32_t kind, k, n, bad = 0, total = 0, bytes;
    for (kind = 0; kind < EO_PIC_KINDS; kind++)
        for (k = 0; k < COUNTS[kind]; k++) {
            uint32_t idx = (k * stride) % COUNTS[kind];
            const uint8_t *got = eo_pic(kind, idx), *want = source(kind, idx, &bytes);
            total++;
            if (memcmp(got, want, bytes))
                bad++;
            n = eo_pic(kind, idx) == got;                  /* asked twice in a row: the same buffer, still right */
            CHECK(n && !memcmp(got, want, bytes), "%s: kind %u picture %u asked twice", what, (unsigned)kind, (unsigned)idx);
        }
    CHECK(!bad, "%s: %u of %u pictures are not what the source says", what, (unsigned)bad, (unsigned)total);
    printf("  ok   %-34s %u pictures\n", what, (unsigned)total);
}

int main(int argc, char **argv)
{
    FILE *f;
    uint32_t i, bytes, off;
    uint8_t *clean;
    if (argc != 2 || !(f = fopen(argv[1], "rb"))) {
        printf("usage: pic_cache_test eo_res.bin\n");
        return 2;
    }
    bin = malloc(1 << 20);
    bin_n = (uint32_t)fread(bin, 1, 1 << 20, f);
    fclose(f);
    clean = malloc(bin_n);
    memcpy(clean, bin, bin_n);
    CHECK(bin_n == EO_RES_LEN, "the file is %u bytes, the map says %u", (unsigned)bin_n, (unsigned)EO_RES_LEN);
    eo_res_refresh();
    CHECK(eo_res_ok(), "the region is not seen as this build's");
    {                                                     /* the big stills: right whatever came before, never mistaken for a game's words, none from a damaged stream */
        static uint8_t room[EO_RAW_ROOM_RLE + 1];
        const uint8_t *p = eo_still_runs(EO_ST_PRES);
        CHECK(p && !memcmp(p, EO_PRES_RLE, sizeof EO_PRES_RLE), "the presents picture's runs");
        p = eo_still_runs(EO_ST_TITLE);
        CHECK(p && !memcmp(p, EO_TITLE_RLE, sizeof EO_TITLE_RLE), "the title's runs");
        CHECK(eo_still_runs(EO_ST_TITLE) == p && eo_tx_load(0) && eo_tx_have == 1u, "a game's words after the title");
        p = eo_still_runs(EO_ST_PRES);
        CHECK(p && !memcmp(p, EO_PRES_RLE, sizeof EO_PRES_RLE), "the presents picture after a game's words");
        room[EO_RAW_ROOM_RLE] = 0xA5;
        CHECK(eo_still(EO_ST_ROOM, room) && !memcmp(room, EO_ROOM_RLE, sizeof EO_ROOM_RLE) && room[EO_RAW_ROOM_RLE] == 0xA5, "Van's room's runs");
        bin[EO_RES_OFF_TITLE_RLE] ^= 0xFF;
        CHECK(!eo_still_runs(EO_ST_TITLE) && !eo_tx_have, "a damaged title is drawn");
        bin[EO_RES_OFF_TITLE_RLE] ^= 0xFF;
        CHECK(eo_still_runs(EO_ST_TITLE) != 0, "the title is not back");
        eo_tx_have = 0;
    }

    ask_all("every picture, in order", 1);
    ask_all("every picture, striding (evicting)", 5);
    ask_all("every picture, striding the other way", 3);
    {   /* a picture again after others came and went */
        const uint8_t *first = eo_pic(EO_PIC_CAST, 4), *want = source(EO_PIC_CAST, 4, &bytes);
        for (i = 0; i < 20; i++)
            (void)eo_pic(EO_PIC_VAN, i % EO_VAN_N);
        (void)first;
        CHECK(!memcmp(eo_pic(EO_PIC_CAST, 4), want, bytes), "a picture again after twenty others");
        printf("  ok   %-34s\n", "a picture again after others");
    }
    {   /* six pictures at once stay good together (a scene's worth) */
        const uint8_t *p[EO_PIC_SLOTS];
        for (i = 0; i < EO_PIC_SLOTS; i++)
            p[i] = eo_pic(EO_PIC_CAST, i);
        for (i = 0; i < EO_PIC_SLOTS; i++)
            CHECK(!memcmp(p[i], source(EO_PIC_CAST, i, &bytes), bytes), "picture %u of six held at once", (unsigned)i);
        printf("  ok   %-34s\n", "six held at once");
    }
    /* a picture that does not exist: blank */
    CHECK(is_blank(EO_PIC_CAST, eo_pic(EO_PIC_CAST, EO_CAST_N * 2), EO_POSE_BYTES), "a cast picture past the last is not blank");
    CHECK(is_blank(EO_PIC_VAN, eo_pic(EO_PIC_VAN, 200), EO_POSE_BYTES), "a Van picture 200 is not blank");
    CHECK(is_blank(EO_PIC_DOG, eo_pic(EO_PIC_DOG, EO_DOG_POSES), EO_DOG_PIC_BYTES), "a Dogtor pose past the last is not dots");
    CHECK(is_blank(EO_PIC_MEOWX, eo_pic(9, 0), EO_POSE_BYTES), "a kind that does not exist is not blank");
    ask_all("good again after blanks", 2);
    printf("  ok   %-34s\n", "pictures that do not exist: blank");

    /* a stream that will not unpack: flip a byte in the middle of CAST picture 7's stream, and cut CAST picture 8 short */
    off = EO_RES_OFF_CAST;
    {
        uint32_t a = (uint32_t)bin[off + 7 * 4] | ((uint32_t)bin[off + 7 * 4 + 1] << 8), z = (uint32_t)bin[off + 8 * 4] | ((uint32_t)bin[off + 8 * 4 + 1] << 8);
        uint32_t pass;
        for (pass = 0; pass < 3; pass++) {
            memcpy(bin, clean, bin_n);
            if (pass == 0)
                bin[off + a + (z - a) / 2] ^= 0xFF;           /* a byte in the middle of the stream wrecked */
            else if (pass == 1)
                bin[off + 8 * 4] = (uint8_t)(a + 2u), bin[off + 8 * 4 + 1] = (uint8_t)((a + 2u) >> 8);     /* its stream now ends after two bytes */
            else
                bin[off + 8 * 4] = (uint8_t)(a - 1u), bin[off + 8 * 4 + 1] = (uint8_t)((a - 1u) >> 8);     /* its stream ends before it starts */
            eo_res_base = 0;                              /* (the cache forgets what it held: the region is seen again) */
            eo_res_refresh();
            CHECK(is_blank(EO_PIC_CAST, eo_pic(EO_PIC_CAST, 7), EO_POSE_BYTES), "damage %u: picture 7 was not blank", (unsigned)pass);
        }
        memcpy(bin, clean, bin_n);
        eo_res_base = 0;
        eo_res_refresh();
        ask_all("good again after damage", 1);
        printf("  ok   %-34s\n", "damaged streams: blank, then fine");
    }
    /* a directory entry that points outside the file */
    memcpy(bin, clean, bin_n);
    bin[EO_RES_OFF_VAN + 3 * 4 + 3] = 0x7F;                /* picture 3's start is now about 2 GB */
    eo_res_base = 0;
    eo_res_refresh();
    CHECK(is_blank(EO_PIC_VAN, eo_pic(EO_PIC_VAN, 3), EO_POSE_BYTES), "a directory entry outside the file did not give a blank");
    CHECK(is_blank(EO_PIC_VAN, eo_pic(EO_PIC_VAN, 2), EO_POSE_BYTES) || !memcmp(eo_pic(EO_PIC_VAN, 2), source(EO_PIC_VAN, 2, &bytes), bytes),
          "the picture before a bad entry is neither blank nor right");
    printf("  ok   %-34s\n", "a directory entry outside the file");
    memcpy(bin, clean, bin_n);

    /* the games' words */
    {
        static const uint32_t LEN[EO_TXG_N] = EO_TXG_LENS;
        static uint8_t want[EO_TX_CAP];
        uint32_t k, g, a, z, bad = 0;
        eo_res_base = 0;
        eo_res_refresh();
        for (k = 0; k < 4u * EO_TXG_N; k++) {
            g = k * 5u % EO_TXG_N;
            a = eo_le32(bin + EO_RES_OFF_TEXT + g * 4u);
            z = eo_le32(bin + EO_RES_OFF_TEXT + g * 4u + 4u);
            CHECK(eo_inflate(bin + EO_RES_OFF_TEXT + a, z - a, want, sizeof want) == LEN[g], "game %u's words do not unpack", (unsigned)g);
            bad += !eo_tx_load(g) || eo_tx_have != g + 1u || memcmp(eo_tx_ram, want, LEN[g]);
            bad += !eo_tx_load(g) || memcmp(eo_tx_ram, want, LEN[g]);
        }
        CHECK(!bad, "%u times a game's words were wrong", (unsigned)bad);
        CHECK(!eo_tx_load(EO_TXG_N), "a game that does not exist has words");
        g = EO_TXG_VAN;
        (void)eo_tx_load(EO_TXG_WN);
        bin[EO_RES_OFF_TEXT + g * 4u + 4u] ^= 0x10;            /* Van's stream now ends in the wrong place */
        bin[EO_RES_OFF_TEXT + eo_le32(bin + EO_RES_OFF_TEXT + g * 4u)] ^= 0xFF;
        CHECK(!eo_tx_load(g) && !eo_tx_have, "damaged words were taken");
        for (k = 0, bad = 0; k < EO_TX_CAP; k++)
            bad += eo_tx_ram[k] != 0;
        CHECK(!bad, "damaged words left %u bytes", (unsigned)bad);
        memcpy(bin, clean, bin_n);
        CHECK(eo_tx_load(g), "Van's words are not back");
        region_on = 0;
        eo_res_refresh();
        CHECK(!eo_tx_load(g) && !eo_tx_have, "words with no region");
        region_on = 1;
        eo_res_refresh();
        CHECK(eo_tx_load(g) && !memcmp(eo_tx_ram + LEN[g] - 1u, "", 1), "no words after the region came back");
        printf("  ok   %-34s\n", "the games' words");
    }

    /* the region goes away and comes back */
    {
        const uint8_t *shown = eo_pic(EO_PIC_DOG, 2);
        (void)shown;
        region_on = 0;
        eo_res_refresh();
        CHECK(!eo_res_ok(), "the region is still seen after it went");
        CHECK(is_blank(EO_PIC_DOG, eo_pic(EO_PIC_DOG, 2), EO_DOG_PIC_BYTES), "Dogtor still shown with no region");
        CHECK(is_blank(EO_PIC_CAST, eo_pic(EO_PIC_CAST, 3), EO_POSE_BYTES), "a cast picture still shown with no region");
        region_on = 1;
        eo_res_refresh();
        CHECK(eo_res_ok(), "the region is not back");
        ask_all("art back after the region came back", 1);
        printf("  ok   %-34s\n", "the region away and back");
    }
    free(bin);
    free(clean);
    printf(fails ? "PICTURE CACHE FAILED\n" : "the picture cache unpacks every picture right, and never shows stray bytes\n");
    return fails ? 1 : 0;
}
