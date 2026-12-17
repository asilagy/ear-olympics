/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 asilagy */
/* A DEFLATE decoder (RFC 1951: the "raw" stream inside a .zip or .gz file, no header), written for the FM-1: no libc, no
 * allocation, about 1.6 KB of stack, never reads or writes outside the two buffers it is given.
 *
 * The art in the resource region is stored compressed, one picture at a time (app/gen_res.py compresses it with zlib,
 * app/eo_res.h unpacks a picture when the game asks for it). The method is the canonical-code decoder that zlib's "puff"
 * example teaches (bit by bit, no big tables): small and plain, and about a millisecond for one 3.4 KB picture at the
 * FM-1's clock, once, because the game keeps the pictures it drew lately.
 *
 *   uint32_t n = eo_inflate(src, src_len, dst, dst_cap);
 *   n is the number of bytes written, or EO_INF_ERR (a damaged or too-long stream, or dst_cap too small). On an error
 *   what was written so far is meaningless.
 *
 * Tested against zlib (tests/host/inflate_test.c: every kind of block, and damaged streams) and on every picture of the
 * resource file (tests/res/res_layout.c). */
#pragma once
#include <stdint.h>

#define EO_INF_ERR 0xFFFFFFFFu

typedef struct {
    uint16_t count[16];                  /* how many codes there are of each length */
    uint16_t symbol[288];                /* the symbols, in code order */
} eo_huff_t;

typedef struct {
    const uint8_t *in, *in_end;
    uint32_t bb, bn;                     /* the bit buffer and how many bits it holds */
    uint8_t *out;
    uint32_t outn, outcap;
    int err;
} eo_inf_t;

static uint32_t eo_inf_bits(eo_inf_t *s, uint32_t need)      /* the next `need` bits (0 to 13), low bit first */
{
    uint32_t v = s->bb;
    while (s->bn < need) {
        if (s->in >= s->in_end) {
            s->err = 1;
            return 0;
        }
        v |= (uint32_t)*s->in++ << s->bn;
        s->bn += 8u;
    }
    s->bb = v >> need;
    s->bn -= need;
    return v & ((1u << need) - 1u);
}

static int32_t eo_inf_decode(eo_inf_t *s, const eo_huff_t *h)    /* the next symbol, or -1 */
{
    int32_t code = 0, first = 0, index = 0;
    uint32_t len;
    for (len = 1; len <= 15u; len++) {
        int32_t count;
        code |= (int32_t)eo_inf_bits(s, 1u);
        if (s->err)
            return -1;
        count = (int32_t)h->count[len];
        if (code - count < first)
            return (int32_t)h->symbol[index + (code - first)];
        index += count;
        first += count;
        first <<= 1;
        code <<= 1;
    }
    return -1;
}

/* the code for these lengths: 0 when complete, above 0 when it leaves codes unused, below 0 when it is over-subscribed */
static int32_t eo_inf_build(eo_huff_t *h, const uint8_t *length, uint32_t n)
{
    uint16_t offs[16];
    uint32_t sym, len;
    int32_t left = 1;
    for (len = 0; len <= 15u; len++)
        h->count[len] = 0;
    for (sym = 0; sym < n; sym++)
        h->count[length[sym]]++;
    if (h->count[0] == n)
        return 0;                        /* no codes at all (a block with no distances): fine until one is read */
    for (len = 1; len <= 15u; len++) {
        left <<= 1;
        left -= (int32_t)h->count[len];
        if (left < 0)
            return left;
    }
    offs[1] = 0;
    for (len = 1; len < 15u; len++)
        offs[len + 1u] = (uint16_t)(offs[len] + h->count[len]);
    for (sym = 0; sym < n; sym++)
        if (length[sym])
            h->symbol[offs[length[sym]]++] = (uint16_t)sym;
    return left;
}

static int eo_inf_codes(eo_inf_t *s, const eo_huff_t *lc, const eo_huff_t *dc)   /* 0 when the block ended well */
{
    static const uint16_t LBASE[29] = {3, 4, 5, 6, 7, 8, 9, 10, 11, 13, 15, 17, 19, 23, 27, 31, 35, 43, 51, 59, 67, 83, 99, 115, 131,
                                       163, 195, 227, 258};
    static const uint8_t LEXT[29] = {0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 2, 2, 2, 2, 3, 3, 3, 3, 4, 4, 4, 4, 5, 5, 5, 5, 0};
    static const uint16_t DBASE[30] = {1, 2, 3, 4, 5, 7, 9, 13, 17, 25, 33, 49, 65, 97, 129, 193, 257, 385, 513, 769, 1025, 1537,
                                       2049, 3073, 4097, 6145, 8193, 12289, 16385, 24577};
    static const uint8_t DEXT[30] = {0, 0, 0, 0, 1, 1, 2, 2, 3, 3, 4, 4, 5, 5, 6, 6, 7, 7, 8, 8, 9, 9, 10, 10, 11, 11, 12, 12, 13, 13};
    for (;;) {
        int32_t sym = eo_inf_decode(s, lc);
        if (sym < 0)
            return 1;
        if (sym < 256) {
            if (s->outn >= s->outcap)
                return 1;
            s->out[s->outn++] = (uint8_t)sym;
        } else if (sym == 256) {
            return 0;
        } else {
            uint32_t len, dist;
            int32_t d;
            sym -= 257;
            if (sym >= 29)
                return 1;
            len = LBASE[sym] + eo_inf_bits(s, LEXT[sym]);
            d = eo_inf_decode(s, dc);
            if (d < 0 || d >= 30)
                return 1;
            dist = DBASE[d] + eo_inf_bits(s, DEXT[d]);
            if (s->err || dist > s->outn || len > s->outcap - s->outn)
                return 1;
            while (len--) {              /* (a copy may overlap what it is copying: byte by byte) */
                s->out[s->outn] = s->out[s->outn - dist];
                s->outn++;
            }
        }
    }
}

static int eo_inf_dynamic(eo_inf_t *s)
{
    static const uint8_t ORDER[19] = {16, 17, 18, 0, 8, 7, 9, 6, 10, 5, 11, 4, 12, 3, 13, 2, 14, 1, 15};
    uint8_t lengths[288 + 32];
    eo_huff_t lc, dc;
    uint32_t nlen = eo_inf_bits(s, 5) + 257u, ndist = eo_inf_bits(s, 5) + 1u, ncode = eo_inf_bits(s, 4) + 4u, i;
    if (s->err || nlen > 286u || ndist > 30u)
        return 1;
    for (i = 0; i < 19u; i++)
        lengths[ORDER[i]] = i < ncode ? (uint8_t)eo_inf_bits(s, 3) : 0;
    if (s->err || eo_inf_build(&lc, lengths, 19u) != 0)
        return 1;                        /* (the code for the lengths must be complete) */
    for (i = 0; i < nlen + ndist;) {
        int32_t sym = eo_inf_decode(s, &lc);
        if (sym < 0)
            return 1;
        if (sym < 16) {
            lengths[i++] = (uint8_t)sym;
        } else {
            uint32_t rep;
            uint8_t val = 0;
            if (sym == 16) {
                if (i == 0)
                    return 1;
                val = lengths[i - 1];
                rep = 3u + eo_inf_bits(s, 2);
            } else if (sym == 17) {
                rep = 3u + eo_inf_bits(s, 3);
            } else {
                rep = 11u + eo_inf_bits(s, 7);
            }
            if (s->err || i + rep > nlen + ndist)
                return 1;
            while (rep--)
                lengths[i++] = val;
        }
    }
    if (lengths[256] == 0)
        return 1;                        /* no end-of-block code */
    if (eo_inf_build(&lc, lengths, nlen) < 0 || eo_inf_build(&dc, lengths + nlen, ndist) < 0)
        return 1;
    return eo_inf_codes(s, &lc, &dc);
}

static int eo_inf_fixed(eo_inf_t *s)
{
    uint8_t lengths[288];
    eo_huff_t lc, dc;
    uint32_t i;
    for (i = 0; i < 288u; i++)
        lengths[i] = i < 144u ? 8u : i < 256u ? 9u : i < 280u ? 7u : 8u;
    (void)eo_inf_build(&lc, lengths, 288u);
    for (i = 0; i < 30u; i++)
        lengths[i] = 5u;
    (void)eo_inf_build(&dc, lengths, 30u);
    return eo_inf_codes(s, &lc, &dc);
}

static int eo_inf_stored(eo_inf_t *s)
{
    uint32_t len, nlen;
    s->bb = 0;                           /* the rest of the byte is dropped (the buffer never holds a whole byte more) */
    s->bn = 0;
    if (s->in_end - s->in < 4)
        return 1;
    len = s->in[0] | ((uint32_t)s->in[1] << 8);
    nlen = s->in[2] | ((uint32_t)s->in[3] << 8);
    s->in += 4;
    if (len != (~nlen & 0xFFFFu) || (uint32_t)(s->in_end - s->in) < len || len > s->outcap - s->outn)
        return 1;
    while (len--)
        s->out[s->outn++] = *s->in++;
    return 0;
}

static uint32_t eo_inflate(const uint8_t *src, uint32_t src_len, uint8_t *dst, uint32_t dst_cap)
{
    eo_inf_t s;
    uint32_t last, type;
    int bad = 0;
    s.in = src;
    s.in_end = src + src_len;
    s.bb = 0;
    s.bn = 0;
    s.out = dst;
    s.outn = 0;
    s.outcap = dst_cap;
    s.err = 0;
    do {
        last = eo_inf_bits(&s, 1);
        type = eo_inf_bits(&s, 2);
        if (s.err)
            return EO_INF_ERR;
        bad = type == 0 ? eo_inf_stored(&s) : type == 1 ? eo_inf_fixed(&s) : type == 2 ? eo_inf_dynamic(&s) : 1;
        if (bad || s.err)
            return EO_INF_ERR;
    } while (!last);
    return s.outn;
}
