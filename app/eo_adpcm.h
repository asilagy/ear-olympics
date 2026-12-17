/* SPDX-License-Identifier: MPL-2.0 */
/* Copyright (C) 2026 asilagy */
/* IMA ADPCM, 4 bits a sample: the intro music (app/res/eo_intro.h, made by app/gen_intro.py). No libc, no tables to fill in at
   start: the two small tables below are constant.

   The data: 3 bytes (the first sample as 16 bits little-endian, then the step index), then one 4-bit code for each sample after
   the first, two to a byte, the low half first. A decoder is three numbers; it only ever steps forward, one sample at a time,
   and reads each data byte once or twice, so the music plays straight from the resource region with nothing unpacked into RAM. */
#ifndef EO_ADPCM_H
#define EO_ADPCM_H

typedef struct {
    int32_t pred;       /* the sample just made */
    int32_t ix;         /* the step size's place in the table */
    uint32_t k;         /* which sample that is (0 is the first) */
} eo_adpcm_t;

static const uint16_t eo_ima_step[89] = {
    7, 8, 9, 10, 11, 12, 13, 14, 16, 17, 19, 21, 23, 25, 28, 31, 34, 37, 41, 45, 50, 55, 60, 66, 73, 80, 88, 97, 107, 118, 130,
    143, 157, 173, 190, 209, 230, 253, 279, 307, 337, 371, 408, 449, 494, 544, 598, 658, 724, 796, 876, 963, 1060, 1166, 1282,
    1411, 1552, 1707, 1878, 2066, 2272, 2499, 2749, 3024, 3327, 3660, 4026, 4428, 4871, 5358, 5894, 6484, 7132, 7845, 8630,
    9493, 10442, 11487, 12635, 13899, 15289, 16818, 18500, 20350, 22385, 24623, 27086, 29794, 32767};
static const int8_t eo_ima_adj[8] = {-1, -1, -1, -1, 2, 4, 6, 8};

/* the first sample is the data's own; the step index is clamped, so damaged data cannot point outside the table */
static void eo_adpcm_start(eo_adpcm_t *d, const uint8_t *data)
{
    d->pred = (int32_t)(int16_t)((uint32_t)data[0] | ((uint32_t)data[1] << 8));
    d->ix = data[2] > 88u ? 88 : (int32_t)data[2];
    d->k = 0;
}

/* the next sample; the caller keeps k below the sample count, so the byte it reads is inside the data */
static int32_t eo_adpcm_next(eo_adpcm_t *d, const uint8_t *data)
{
    uint32_t b = data[3u + (d->k >> 1)], code = (d->k & 1u) ? (b >> 4) : (b & 15u);
    int32_t st = (int32_t)eo_ima_step[d->ix], df = st >> 3;
    if (code & 1u)
        df += st >> 2;
    if (code & 2u)
        df += st >> 1;
    if (code & 4u)
        df += st;
    d->pred += (code & 8u) ? -df : df;
    if (d->pred > 32767)
        d->pred = 32767;
    if (d->pred < -32768)
        d->pred = -32768;
    d->ix += eo_ima_adj[code & 7u];
    if (d->ix < 0)
        d->ix = 0;
    if (d->ix > 88)
        d->ix = 88;
    d->k++;
    return d->pred;
}
#endif
