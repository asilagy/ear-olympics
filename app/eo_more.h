/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 asilagy */
/* The second art area: 80 KB of flash above the update's staging, in two pieces (app/gen_res.py MORE has the map). It holds the story: the
 * prologue's and the cutscenes' art and scores. The update package carries it and the update loader writes it (fm1.toml extras); the loader
 * keeps no record of it, so the check is ours: a 32-byte header, then the payload, whose length and CRC-32 this build knows.
 *
 * The games need nothing from here. When it is missing (or another build's) the hidden keys say STORY NOT INSTALLED and all else plays.
 *
 * tools/install.py also sends it over USB after an update (eo_more_rx), as fm1-base's fm1_resources.py does for the region: on
 * 2026-12-28 an update by the loader alone left an FM-1 without its region's art, and nobody knows why yet. The FM-1 answers at once when
 * it holds the piece already, so this costs nothing when the loader did its work. */
#pragma once
#include <stdint.h>
#include "plat.h"
#include "eo_res_map.h"
#ifdef PLAT_HOST
#include "eo_more_data.h"
#endif

#define EO_MORE_MAGIC 0x31534F45u        /* "EOS1" */
#define EO_MORE_HEAD 32u
#define EO_MORE_CMD 0x70u                /* the computer's request (the update's framing): piece, length, CRC-32, 4 bytes each */
#define EO_MORE_DONE 0xC0000000u         /* read back by us at the end: written, or there already ... */
#define EO_MORE_FAIL 0xCF000000u         /* ... or not, with a code (the numbers of fm1-base's backup.c and res.c, and 24, ours) */
enum { EO_ME_FETCH = 2, EO_ME_ERASE = 7, EO_ME_WRITE = 8, EO_ME_PLAYING = 10, EO_ME_BUILD = 20, EO_ME_CHECK = 22, EO_ME_SAVES = 24 };
#define EO_MORE_N 2u
typedef struct { uint32_t at, sectors, len, crc; } eo_more_t;
static const eo_more_t EO_MORE[EO_MORE_N] = {
    {EO_MORE_A, EO_MORE_A_SECTORS, EO_MORE_A_LEN, EO_MORE_A_CRC},
    {EO_MORE_B, EO_MORE_B_SECTORS, EO_MORE_B_LEN, EO_MORE_B_CRC},
};
_Static_assert(EO_MORE_A >= PLAT_XDATA1_LO && EO_MORE_A + EO_MORE_A_SECTORS * 4096u <= 0xE7000u &&
               EO_MORE_B >= 0xEA000u && EO_MORE_B + EO_MORE_B_SECTORS * 4096u <= PLAT_XDATA1_HI, "clear of M-VAVE's Bluetooth calibration, 0xE7000..0xE9FFF, and of the saves");
_Static_assert(EO_MORE_HEAD + EO_MORE_A_LEN <= EO_MORE_A_SECTORS * 4096u && EO_MORE_HEAD + EO_MORE_B_LEN <= EO_MORE_B_SECTORS * 4096u, "the story's art fits");

static const uint8_t *volatile eo_more_a, *volatile eo_more_b;      /* the payloads, or 0 (eo_res.h's EO_PL_*, EO_CS_*) */

static uint32_t eo_more_u32(const uint8_t *p) { return p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24; }
static uint32_t eo_more_crc(const uint8_t *p, uint32_t n)           /* CRC-32 (zlib's) */
{
    uint32_t t[16], c = 0xFFFFFFFFu, i, k;
    for (i = 0; i < 16u; i++) {
        t[i] = i;
        for (k = 0; k < 4u; k++)
            t[i] = t[i] >> 1 ^ (t[i] & 1u ? 0xEDB88320u : 0u);
    }
    for (i = 0; i < n; i++) {
        c ^= p[i];
        c = c >> 4 ^ t[c & 15u];
        c = c >> 4 ^ t[c & 15u];
    }
    return ~c;
}
static const uint8_t *eo_more_at(uint32_t k)                        /* piece k's payload when the flash holds this build's, whole; or 0 */
{
    const eo_more_t *m = &EO_MORE[k];
    const uint8_t *p = plat_data(m->at);
    if (!p || eo_more_u32(p) != EO_MORE_MAGIC || eo_more_u32(p + 4) != m->len || eo_more_u32(p + 8) != m->crc || eo_more_u32(p + 28) != eo_more_crc(p, 28))
        return 0;
    p += EO_MORE_HEAD;
    return eo_more_crc(p, m->len) == m->crc ? p : 0;
}
static int eo_more_ok(void)                                         /* looks at every byte (some ms): once when a film is about to begin */
{
    eo_more_a = eo_more_at(0);
    eo_more_b = eo_more_at(1);
    return eo_more_a && eo_more_b;
}

/* a piece from the computer: 0 when it is there now, else EO_ME_*. Its first 32 bytes are written last, so a piece cut short is never
 * taken for a whole one. show(percent) is called as it goes, first when the screen is ours */
static uint32_t eo_more_rx(uint32_t k, uint32_t len, uint32_t crc, void (*show)(uint32_t))
{
    static uint8_t buf[256];                                        /* (ordinary RAM: the flash driver takes nothing else) */
    const eo_more_t *m;
    const uint8_t *p;
    uint32_t s, off, n, i;
    if (k >= EO_MORE_N || len != EO_MORE[k].len || crc != EO_MORE[k].crc)
        return EO_ME_BUILD;
    m = &EO_MORE[k];
    if (eo_more_at(k))
        return 0;
    if (app_backup_playing())
        return EO_ME_PLAYING;
    for (s = 0; s < m->sectors; s++)
        if (!(p = plat_data(m->at + s * 4096u)) || eo_more_u32(p) == 0x30583058u)    /* (another firmware's saves, as the loader looks for them) */
            return EO_ME_SAVES;
    eo_more_a = eo_more_b = 0;
    show(0);
    for (s = 0; s * 4096u < EO_MORE_HEAD + len; s++)
        if (plat_data_erase(m->at + s * 4096u))
            return EO_ME_ERASE;
    for (off = 0; off < len; off += n) {                            /* (as far as the end of a 256-byte page each time) */
        n = 256u - ((EO_MORE_HEAD + off) & 255u);
        if (n > len - off)
            n = len - off;
        if (plat_host_read(off, buf, n))
            return EO_ME_FETCH;
        if (plat_data_write(m->at + EO_MORE_HEAD + off, buf, n))
            return EO_ME_WRITE;
        if (!(off >> 8 & 31u))
            show(off / (len / 100u));
    }
    if (eo_more_crc(plat_data(m->at + EO_MORE_HEAD), len) != crc)
        return EO_ME_CHECK;
    for (i = 0; i < EO_MORE_HEAD; i++)
        buf[i] = 0;
    for (i = 0; i < 4u; i++) {
        buf[i] = (uint8_t)(EO_MORE_MAGIC >> (8u * i));
        buf[4u + i] = (uint8_t)(len >> (8u * i));
        buf[8u + i] = (uint8_t)(crc >> (8u * i));
    }
    n = eo_more_crc(buf, 28);
    for (i = 0; i < 4u; i++)
        buf[28u + i] = (uint8_t)(n >> (8u * i));
    if (plat_data_write(m->at, buf, EO_MORE_HEAD))
        return EO_ME_WRITE;
    return eo_more_at(k) ? 0u : (uint32_t)EO_ME_CHECK;
}

#ifdef PLAT_HOST
static void eo_more_sim(void)                                       /* the simulator's loader: the pieces are in its flash from the start (a script can take them out: data_erase) */
{
    static const uint8_t *const D[EO_MORE_N] = {EO_MORE_A_DATA, EO_MORE_B_DATA};
    static const uint32_t N[EO_MORE_N] = {sizeof EO_MORE_A_DATA, sizeof EO_MORE_B_DATA};
    static uint8_t done;
    uint32_t k;
    for (k = 0; k < EO_MORE_N && !done; k++)
        (void)plat_data_write(EO_MORE[k].at, D[k], N[k]);
    done = 1;
}
#endif
