/* SPDX-License-Identifier: MPL-2.0 */
/* Copyright (C) 2026 asilagy */
/* Render the intro theme (app/eo_theme.h) to a file, for listening and for tools/theme_tune.py.

     cc -O2 -o theme_render tools/theme_render.c
     ./theme_render out.f32 [name=value ...]      (names: lead.fc, brass.sus, kit.hgain, out ... ; see P below)
     ./theme_render out.wav                       (a .wav name writes 16-bit 44.1 kHz mono)

   The reverb here is the game's own (app/app.c's three damped combs, the same lengths, darkening and feedback, mixed in at 0.45),
   so what this writes is what the game plays, before the master level. */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define EO_THEME_TUNE
#include "../app/eo_theme.h"

#define SECS 8.9
static float rv[3][2048], rv_lp[3];
static uint32_t rv_i[3];
static const uint16_t rv_len[3] = {1087, 1423, 1877};

static float reverb(float in)            /* app.c: the ostinato's reverb, as the movie's music hears it */
{
    float wet = 0.0f;
    uint32_t j;
    for (j = 0; j < 3u; j++) {
        float y = rv[j][rv_i[j]];
        rv_lp[j] += 0.45f * (y - rv_lp[j]);
        rv[j][rv_i[j]] = in + rv_lp[j] * 0.83f;
        if (++rv_i[j] >= rv_len[j])
            rv_i[j] = 0;
        wet += y;
    }
    return wet * 0.45f;
}

#define F(s, f) {#s "." #f, &s.f}
static th_part_t *const L = &th_part[0], *const B = &th_part[1], *const S = &th_part[2];
static struct { const char *n; float *p; } P[192];
static int np;
static void add(const char *n, float *p) { P[np].n = n; P[np].p = p; np++; }
static void table(void)
{
    static const char *pn[3] = {"lead", "brass", "bass"};
    static const char *fn[29] = {"att", "sus", "dec", "rel", "fc", "fenv", "fdec", "q", "gain", "sq", "det", "track", "send", "hp",
                                 "pw", "pwm", "pwr", "detl", "fatt", "fvel", "pe", "ped", "pvel", "ssn", "ssd", "ssl", "vib", "vrate", "vdel"};
    static char names[3][29][24];
    int p, f;
    for (p = 0; p < 3; p++)
        for (f = 0; f < 29; f++) {
            snprintf(names[p][f], 24, "%s.%s", pn[p], fn[f]);
            add(names[p][f], &((float *)&th_part[p])[f]);
        }
    {
        static const char *kn[34] = {"kf0", "kf1", "kfd", "kdec", "kclick", "kgain", "sf", "sdec_t", "stone", "snf", "snq", "sdec_n", "sgain",
                                     "hf", "hdec", "hgain", "odec", "ogain", "cf", "cdec", "cgain", "send",
                                     "tf0", "tf1", "tfd", "tdec", "tratio", "tindex", "tidec", "tgain", "clp0", "clp1", "clpd", "cmet"};
        static char names2[34][24];
        int k;
        for (k = 0; k < 34; k++) {
            snprintf(names2[k], 24, "kit.%s", kn[k]);
            add(names2[k], &((float *)&th_kit)[k]);
        }
    }
    {
        static const char *bn[10] = {"dtime", "dfb", "dmix", "dlp", "sck", "scb", "satt", "srel", "dlo", "dhi"};
        static char names3[10][24];
        int k;
        for (k = 0; k < 10; k++) {
            snprintf(names3[k], 24, "bfx.%s", bn[k]);
            add(names3[k], &((float *)&th_bfx)[k]);
        }
    }
    {
        static const char *cn[8] = {"rate", "cms", "dms", "mix", "lp", "taps", "rate2", "dms2"};
        static char names4[8][24];
        int k;
        for (k = 0; k < 8; k++) {
            snprintf(names4[k], 24, "cho.%s", cn[k]);
            add(names4[k], &((float *)&th_cho)[k]);
        }
    }
    {
        static const char *ln[8] = {"nfm", "nlp", "drive", "crunch", "ltime", "lfb", "lmix", "llp"};
        static char names5[8][24];
        int k;
        for (k = 0; k < 8; k++) {
            snprintf(names5[k], 24, "lfx.%s", ln[k]);
            add(names5[k], &((float *)&th_lfx)[k]);
        }
    }
    add("out", &th_out);
    add("lim", &th_lim);
    (void)L; (void)B; (void)S;
}

int main(int argc, char **argv)
{
    (void)eo_theme_halt;
    static eo_theme_t th;
    uint32_t n = (uint32_t)(SECS * 44100.0), i;
    float *buf = malloc(n * sizeof(float)), send = 0.0f, prev = 0.0f;
    double sq = 0.0, peak = 0.0;
    int a;
    if (argc < 2) {
        fprintf(stderr, "usage: %s out.f32|out.wav [name=value ...]\n", argv[0]);
        return 2;
    }
    table();
    if (argc > 2 && !strcmp(argv[2], "--dump")) {   /* the settings as compiled (tools/theme_tune.py starts from them) */
        int k;
        for (k = 0; k < np; k++)
            printf("%s=%.6g\n", P[k].n, *P[k].p);
        return 0;
    }
    for (a = 2; a < argc; a++) {
        char *eq = strchr(argv[a], '=');
        int k, ok = 0;
        if (!eq)
            return 2;
        *eq = 0;
        for (k = 0; k < np; k++)
            if (!strcmp(P[k].n, argv[a])) {
                *P[k].p = (float)atof(eq + 1);
                ok = 1;
            }
        if (!ok) {
            fprintf(stderr, "unknown setting %s\n", argv[a]);
            return 2;
        }
    }
    eo_theme_start(&th);
    for (i = 0; i < n; i++) {
        float d = eo_theme_next(&th, &send);
        buf[i] = d + reverb(prev);       /* (one sample late into the reverb, as in the game) */
        prev = send;
        sq += (double)buf[i] * buf[i];
        if (buf[i] > peak) peak = buf[i];
        if (-buf[i] > peak) peak = -buf[i];
    }
    {
        FILE *f = fopen(argv[1], "wb");
        size_t l = strlen(argv[1]);
        if (!f)
            return 1;
        if (l > 4 && !strcmp(argv[1] + l - 4, ".wav")) {
            uint32_t bytes = n * 2u, v32;
            uint16_t v16;
            fwrite("RIFF", 1, 4, f); v32 = 36u + bytes; fwrite(&v32, 4, 1, f); fwrite("WAVEfmt ", 1, 8, f);
            v32 = 16; fwrite(&v32, 4, 1, f); v16 = 1; fwrite(&v16, 2, 1, f); fwrite(&v16, 2, 1, f);
            v32 = 44100; fwrite(&v32, 4, 1, f); v32 = 88200; fwrite(&v32, 4, 1, f); v16 = 2; fwrite(&v16, 2, 1, f);
            v16 = 16; fwrite(&v16, 2, 1, f); fwrite("data", 1, 4, f); fwrite(&bytes, 4, 1, f);
            for (i = 0; i < n; i++) {
                float x = buf[i] * 32767.0f;
                int16_t s = (int16_t)(x > 32767.0f ? 32767 : x < -32768.0f ? -32768 : x);
                fwrite(&s, 2, 1, f);
            }
        } else {
            fwrite(buf, sizeof(float), n, f);
        }
        fclose(f);
    }
    printf("rms %.6f peak %.6f\n", sq > 0 ? __builtin_sqrt(sq / n) : 0.0, peak);
    return 0;
}
