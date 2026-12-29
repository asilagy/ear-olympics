/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 asilagy */
/* The resource file against the C compiler's own reading of the source headers: tests/run_tests.sh builds this with the SOURCE headers
 * (app/res/eo_*.h, the arrays as C reads them) and checks that app/gen_res.py packed every array, byte for byte, where its map
 * (eo_res_map.h) says, 4-byte aligned, in order, with nothing else in the gaps. The sprites (CAST, VAN, MEOWX, DOG) are stored
 * compressed, a picture at a time: each is unpacked here with the game's own decoder (app/eo_inflate.h) and compared with the source's
 * picture, byte for byte.
 *   cc -std=c99 -Wall -Wextra -Werror -Iapp/build/gen -o app/build/host/res_layout tests/res/res_layout.c
 *   app/build/host/res_layout app/build/gen/eo_res.bin */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../../app/res/eo_cast.h"
#include "../../app/res/eo_title.h"
#include "../../app/res/eo_dog.h"
#include "../../app/res/eo_van.h"
#include "../../app/res/eo_look.h"
#include "../../app/res/eo_prologue.h"
#include "../../app/res/eo_cs.h"
#include "eo_res_map.h"
#define EO_TX_ONLY_LEN
#include "eo_text.h"
#include "../../app/eo_inflate.h"

static const uint8_t *bin;
static size_t bin_n, cursor;           /* the end of the last array checked */
static int fails;

static void check(const char *name, uint32_t off, const void *src, size_t n)
{
    int ok = 1;
    if (off % 4u) {
        printf("FAIL %s: offset %u is not 4-byte aligned\n", name, off);
        ok = 0;
    }
    if (off < cursor) {
        printf("FAIL %s: offset %u overlaps the one before (it ends at %zu)\n", name, off, cursor);
        ok = 0;
    }
    if (off + n > bin_n) {
        printf("FAIL %s: ends at %zu, past the file's %zu bytes\n", name, off + n, bin_n);
        fails++;
        return;
    }
    for (size_t i = cursor; ok && i < off && i < bin_n; i++)
        if (bin[i]) {
            printf("FAIL %s: byte %zu in the gap before it is not zero\n", name, i);
            ok = 0;
        }
    if (ok && memcmp(bin + off, src, n)) {
        size_t i = 0;
        while (bin[off + i] == ((const uint8_t *)src)[i])
            i++;
        printf("FAIL %s: differs from the header's array at byte %zu\n", name, i);
        ok = 0;
    }
    if (ok)
        printf("  ok %-10s at %7u, %6zu bytes\n", name, off, n);
    fails += !ok;
    cursor = off + n;
}

static uint32_t le32(const uint8_t *p) { return p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24); }

/* a compressed item: a directory of n + 1 stream starts, then the streams (app/gen_res.py ZITEMS); src is the n pictures as the source holds them */
static void check_z(const char *name, uint32_t off, const void *src, size_t total, size_t pic)
{
    size_t n = total / pic, i, in_bytes;
    uint8_t out[4096];
    int ok = 1;
    if (total % pic || pic > sizeof out) {
        printf("FAIL %s: %zu bytes is not a whole number of %zu-byte pictures\n", name, total, pic);
        fails++;
        return;
    }
    if (off % 4u || off < cursor || off + (n + 1u) * 4u > bin_n) {
        printf("FAIL %s: offset %u is misplaced (4-byte aligned, after %zu, inside the file)\n", name, off, cursor);
        fails++;
        return;
    }
    for (i = cursor; i < off; i++)
        if (bin[i]) {
            printf("FAIL %s: byte %zu in the gap before it is not zero\n", name, i);
            ok = 0;
            break;
        }
    if (le32(bin + off) != (n + 1u) * 4u) {
        printf("FAIL %s: the first stream should start right after the %zu-entry directory\n", name, n + 1u);
        ok = 0;
    }
    for (i = 0; ok && i < n; i++) {
        uint32_t a = le32(bin + off + i * 4u), z = le32(bin + off + i * 4u + 4u);
        if (a > z || off + z > bin_n) {
            printf("FAIL %s: picture %zu's stream runs %u..%u, not inside the file\n", name, i, a, z);
            ok = 0;
        } else if (eo_inflate(bin + off + a, z - a, out, (uint32_t)pic) != pic) {
            printf("FAIL %s: picture %zu does not unpack to %zu bytes\n", name, i, pic);
            ok = 0;
        } else if (memcmp(out, (const uint8_t *)src + i * pic, pic)) {
            printf("FAIL %s: picture %zu unpacks to other bytes than the header's\n", name, i);
            ok = 0;
        }
    }
    in_bytes = ok ? le32(bin + off + n * 4u) : 0;
    if (ok)
        printf("  ok %-10s at %7u, %zu pictures of %zu bytes: %6zu packed to %6zu\n", name, off, n, pic, total, in_bytes);
    fails += !ok;
    cursor = off + in_bytes;
}

int main(int argc, char **argv)
{
    FILE *f;
    uint16_t one = 1;
    if (argc != 2 || !(f = fopen(argv[1], "rb"))) {
        printf("usage: res_layout eo_res.bin\n");
        return 2;
    }
    if (*(const uint8_t *)&one != 1) {          /* the packer writes little-endian; so does the FM-1 */
        printf("this check needs a little-endian computer\n");
        return 2;
    }
    {
        uint8_t *p = malloc(1 << 20);
        bin_n = fread(p, 1, 1 << 20, f);
        bin = p;
        fclose(f);
    }
    check("CAST_PAL", EO_RES_OFF_CAST_PAL, EO_CAST_PAL, sizeof EO_CAST_PAL);
    check_z("CAST", EO_RES_OFF_CAST, EO_CAST, sizeof EO_CAST, EO_POSE_BYTES);
    check("PRES_PAL", EO_RES_OFF_PRES_PAL, EO_PRES_PAL, sizeof EO_PRES_PAL);
    check("PRES_ROW", EO_RES_OFF_PRES_ROW, EO_PRES_ROW, sizeof EO_PRES_ROW);
    check("PRES_RLE", EO_RES_OFF_PRES_RLE, EO_PRES_RLE, sizeof EO_PRES_RLE);
    check("TITLE_PAL", EO_RES_OFF_TITLE_PAL, EO_TITLE_PAL, sizeof EO_TITLE_PAL);
    check("TITLE_ROW", EO_RES_OFF_TITLE_ROW, EO_TITLE_ROW, sizeof EO_TITLE_ROW);
    check("TITLE_RLE", EO_RES_OFF_TITLE_RLE, EO_TITLE_RLE, sizeof EO_TITLE_RLE);
    check_z("DOG", EO_RES_OFF_DOG, EO_DOG, sizeof EO_DOG, (EO_DOG_W + 1) * EO_DOG_H);
    check_z("VAN", EO_RES_OFF_VAN, EO_VAN, sizeof EO_VAN, EO_POSE_BYTES);
    check_z("MEOWX", EO_RES_OFF_MEOWX, EO_MEOWX, sizeof EO_MEOWX, EO_POSE_BYTES);
    check("ROOM_PAL", EO_RES_OFF_ROOM_PAL, EO_ROOM_PAL, sizeof EO_ROOM_PAL);
    check("ROOM_ROW", EO_RES_OFF_ROOM_ROW, EO_ROOM_ROW, sizeof EO_ROOM_ROW);
    check("ROOM_RLE", EO_RES_OFF_ROOM_RLE, EO_ROOM_RLE, sizeof EO_ROOM_RLE);
    check("LOOK_BODY_PAL", EO_RES_OFF_LOOK_BODY_PAL, EO_LOOK_BODY_PAL, sizeof EO_LOOK_BODY_PAL);
    check("LOOK_BODY", EO_RES_OFF_LOOK_BODY, EO_LOOK_BODY, sizeof EO_LOOK_BODY);
    check("LOOK_FACE", EO_RES_OFF_LOOK_FACE, EO_LOOK_FACE, sizeof EO_LOOK_FACE);
    check("LOOK_ARC", EO_RES_OFF_LOOK_ARC, EO_LOOK_ARC, sizeof EO_LOOK_ARC);
    check("LOOK_MUG_PAL", EO_RES_OFF_LOOK_MUG_PAL, EO_LOOK_MUG_PAL, sizeof EO_LOOK_MUG_PAL);
    check("LOOK_MUG", EO_RES_OFF_LOOK_MUG, EO_LOOK_MUG, sizeof EO_LOOK_MUG);
    check("PL_NOISE", EO_RES_OFF_PL_NOISE, EO_PL_NOISE, sizeof EO_PL_NOISE);
    check("PL_CITY", EO_RES_OFF_PL_CITY, EO_PL_CITY, sizeof EO_PL_CITY);
    check("PL_LAYOUT", EO_RES_OFF_PL_LAYOUT, EO_PL_LAYOUT, sizeof EO_PL_LAYOUT);
    check("PL_ART", EO_RES_OFF_PL_ART, EO_PL_ART, sizeof EO_PL_ART);
    check("PL_F26", EO_RES_OFF_PL_F26, EO_PL_F26, sizeof EO_PL_F26);
    check("PL_F38", EO_RES_OFF_PL_F38, EO_PL_F38, sizeof EO_PL_F38);
    check("PL_NOTES", EO_RES_OFF_PL_NOTES, EO_PL_NOTES, sizeof EO_PL_NOTES);
    check("CS_FACE", EO_RES_OFF_CS_FACE, EO_CS_FACE, sizeof EO_CS_FACE);
    check("CS_PICS", EO_RES_OFF_CS_PICS, EO_CS_PICS, sizeof EO_CS_PICS);
    check("CS_BOX", EO_RES_OFF_CS_BOX, EO_CS_BOX, sizeof EO_CS_BOX);
    check("CS_SKY", EO_RES_OFF_CS_SKY, EO_CS_SKY, sizeof EO_CS_SKY);
    check("CS_NOTES", EO_RES_OFF_CS_NOTES, EO_CS_NOTES, sizeof EO_CS_NOTES);
    {                                            /* the games' words (app/gen_text.py), a stream a game: each unpacks, with the game's own decoder, to whole strings and to the length the game expects */
        static const uint32_t LEN[EO_TXG_N] = EO_TXG_LENS;
        static uint8_t out[EO_TX_CAP];
        uint32_t g, i, strings = 0, off = EO_RES_OFF_TEXT, end = (EO_TXG_N + 1u) * 4u;
        int ok = off % 4u == 0 && off >= cursor && off - cursor < 4u && off + end <= bin_n;
        for (g = 0; ok && g < EO_TXG_N; g++) {
            uint32_t a = le32(bin + off + g * 4u), z = le32(bin + off + g * 4u + 4u);
            ok = a == end && z > a && off + z <= bin_n && LEN[g] > 1000u && eo_inflate(bin + off + a, z - a, out, sizeof out) == LEN[g] && !out[LEN[g] - 1u];
            for (i = 0; ok && i < LEN[g]; i++)
                strings += !out[i];
            end = z;
        }
        printf("  %s TEXT       at %7u, %u games' words packed to %u bytes, %u strings\n", ok ? "ok" : "FAIL", off, (unsigned)EO_TXG_N, end, strings);
        fails += !ok;
        cursor = off + end;
    }
    {                                            /* the prologue's words, plain: whole strings */
        uint32_t off = EO_RES_OFF_TEXTP;
        int ok = off % 4u == 0 && off >= cursor && off - cursor < 4u && off + EO_TP_LEN <= bin_n && !bin[off + EO_TP_LEN - 1u];
        printf("  %s TEXTP      at %7u, %6u bytes\n", ok ? "ok" : "FAIL", off, EO_TP_LEN);
        fails += !ok;
        cursor = off + EO_TP_LEN;
    }
    if (EO_RES_LEN != bin_n || (EO_RES_LEN - cursor) >= 4u) {
        printf("FAIL the file is %zu bytes, the map says %u, the arrays end at %zu\n", bin_n, EO_RES_LEN, cursor);
        fails++;
    }
    printf(fails ? "RES LAYOUT FAILED\n" : "the resource file holds every array, where the map says\n");
    return fails ? 1 : 0;
}
