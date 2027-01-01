/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 asilagy */
/* The cutscenes' shots (eo_cs.h), one function a scene, each shot as in its locked script (scene3_v7.py, scene4_v11.py, scene5_v8.py,
 * scene6_v8.py, scene7_v8.py, scene2_video_v26.py). They run once for every strip of a picture; CS_ONCE marks what is worked out only for the first. */
#pragma once

#define CS_ONCE if (!cs_y0)
#define CS_N(a) (sizeof(a) / sizeof((a)[0]))
#define CS_CL(who, pose) ((uint32_t)(who) * 2u + (uint32_t)(pose))
enum { CSW_SIM, CSW_SPK, CSW_VAN, CSW_RACC, CSW_CRAB, CSW_BEAR, CSW_HOG, CSW_BIRD, CSW_GOAT, CSW_SNAIL, CSW_MEOW };      /* the cast, as in eo_cast.h */
enum { CSV_TALK, CSV_LAUGH, CSV_COOKED, CSV_TAPE, CSV_SNACK, CSV_PHONE, CSV_ASLEEP };                                 /* Van's poses */

/* ---- what is being said ---- */
static const cs_say *cs_said;                                     /* the scene's lines */
static uint32_t cs_nsaid, cs_shot, cs_tk;                         /* how many; which shot it is; is someone talking now */
static int32_t cs_card;                                           /* the first line of the card that is up, or -1 */
static uint32_t cs_who;                                           /* who is talking: the first two letters of the name (0: nobody) */
static float cs_at;                                               /* and since when */
#define CS_NAME(a, b) ((uint32_t)(a) << 8 | (uint32_t)(b))
PL_SUM int32_t cs_len(const char *s) { int32_t n = 0; for (; *s; s++) n += *s == '|' ? 12 : *s == '_' ? 5 : 1; return n; }
CS_FN void cs_listen(void)
{
    uint32_t i, who = 0;
    cs_card = -1;
    cs_tk = cs_who = 0;
    for (i = 0; i < cs_nsaid; i++)
        if (cs_said[i].shot == cs_shot && cs_t * 100.0f >= (float)cs_said[i].card && (cs_card < 0 || cs_said[i].card != cs_said[cs_card].card))
            cs_card = (int32_t)i;
    for (i = cs_card < 0 ? cs_nsaid : (uint32_t)cs_card; i < cs_nsaid && cs_said[i].shot == cs_shot && cs_said[i].card == cs_said[cs_card].card; i++) {
        const char *s = cs_said[i].s, *c = s;
        float at = (float)cs_said[i].at * 0.01f, q = 1.0f / (float)cs_said[i].cps;
        while (*c && *c != ':')
            c++;
        if (*c)
            who = CS_NAME(s[0], s[1]);
        if (cs_t >= at + (*c ? (float)(c - s + 1) * q : 0.0f) && cs_t < at + (float)cs_len(s) * q) {
            cs_tk = 1;
            cs_who = who;
            cs_at = at;
        }
    }
}
#ifdef PLAT_HOST
static uint32_t cs_capsize;                                       /* (the tests: the letters' size in the card now, 0 the largest) */
#endif
CS_FN void cs_words(void)                                        /* the card, on the black bar */
{
    uint32_t n = 0, i, size;
    if (cs_y0 + CS_SH <= 194 || cs_card < 0)
        return;
    while ((uint32_t)cs_card + n < cs_nsaid && cs_said[cs_card + (int32_t)n].shot == cs_shot && cs_said[cs_card + (int32_t)n].card == cs_said[cs_card].card)
        n++;
    size = n > 2u ? 2u : 0u;                                         /* (three lines only fit in the smallest) */
    for (i = 0; i < n; i++)                                          /* the whole card in a smaller size, when one of its lines would not fit */
        while (size < 2u && cs_cw(cs_face(size), cs_said[cs_card + (int32_t)i].s) > 238 * 16)
            size++;
#ifdef PLAT_HOST
    cs_capsize = size;
#endif
    for (i = 0; i < n; i++) {
        const cs_say *q = &cs_said[cs_card + (int32_t)i];
        float u = cs_t - (float)q->at * 0.01f;
        if (u > 0.0f)
            cs_caption(q->s, (int32_t)(u * (float)q->cps), n == 1u ? 207 : n == 2u ? 196 + (int32_t)i * 22 : 191 + (int32_t)i * 15, size);
    }
}
PL_SUM const char *cs_loud(void) { return cs_card < 0 ? "" : cs_said[cs_card].s; }                /* the raccoon's lettering, when that is what the shot has */
PL_SUM int32_t cs_hop2(float a) { return -2 * (int32_t)(a * pl_abs(pl_s(cs_t * 9.0f))); }
PL_SUM int32_t cs_hop(float a) { return cs_tk ? cs_hop2(a) : 0; }                                  /* they bob with their own words */
PL_SUM int32_t cs_jit(void) { return (int32_t)(cs_i & 1u) * 2 - 1; }

/* ---- shared by scenes 4 to 6 ---- */
#define CS_FEET 92
CS_FN cs_sp cs_stand(uint32_t kind, uint32_t idx, int32_t x, int32_t feet, int32_t dy, int32_t side, uint32_t flip)      /* someone on the grass by the Key: x in the view's own dots */
{
    cs_sp s = cs_new(kind, idx);
    s.cold = s.rim = 1.0f;
    s.side = (int8_t)side;
    s.flip = (uint8_t)flip;
    s.fx = CSX_ZAP;
    cs_place(&s, x * 2, feet * 2 + dy);
    return s;
}
PL_SUM void cs_put1(uint32_t kind, uint32_t idx, int32_t x, int32_t feet, int32_t dy, int32_t side, uint32_t flip) { cs_sp s = cs_stand(kind, idx, x, feet, dy, side, flip); cs_draw(&s); }
static void cs_view(float x, float y, int32_t z) { cs_vx = x; cs_vy = y; cs_vz = z; }
CS_FN void cs_diggie(float li, uint32_t pose, float rim, uint32_t wet)      /* her, close, with the Key behind her */
{
    cs_sd v = cs_side_new(-40, li);
    cs_sp s = cs_new(CS_COAT, pose);
    v.top = 54;
    cs_side(&v, 2, 0, 0, 0);
    s.z = 3;
    s.x = 60;
    s.y = (int16_t)(194 - 186 - (cs_tk && pl_frac(cs_t / 0.27f) < 0.48f ? 3 : 0));
    s.cold = 1.0f;
    s.rim = rim;
    s.fx = CSX_ZAP;
    cs_draw(&s);
    if (wet)
        cs_wet(&s);
}

/* ==== scene 4, The Key ==== */
static const int16_t CS4_KD[9][4] = {{98, 162, -100, 80}, {142, 162, 100, 80}, {112, 158, 0, 70}, {130, 158, 0, 70}, {95, 178, -100, 100}, {146, 178, 100, 100}, {104, 190, -100, 100}, {120, 192, 0, 100}, {137, 190, 100, 100}};
static const int16_t CS4_SD[4][4] = {{42, 176, -100, 60}, {198, 176, 100, 60}, {70, 178, -50, 50}, {170, 178, 50, 50}};
CS_FN float cs_steps(const float (*w)[4], uint32_t n, float t, uint32_t *moving)
{
    float v = 0.0f;
    uint32_t i;
    *moving = 0;
    for (i = 0; i < n; i++) {
        if (t >= w[i][1])
            v = w[i][3];
        else if (t > w[i][0]) {
            *moving = 1;
            return w[i][2] + (w[i][3] - w[i][2]) * cs_ease((t - w[i][0]) / (w[i][1] - w[i][0]));
        }
    }
    return v;
}
CS_FN void cs_wide4(float dok, float solk, uint32_t temple, float hole, float li, float press, float yaw, float up, float ox)      /* li below 0: no Key */
{
    CS_ONCE {
        cs_make_wide(dok, solk, temple, 0);
        if (hole > 0.0f)
            cs_hole_make(cs_T, hole, 0);
    }
    cs_wide_strip();
    if (hole > 0.0f)
        cs_hole();
    if (li >= 0.0f)
        cs_key(li, press, yaw, up, ox, 0);
}
PL_SUM void cs_shake(uint32_t amp) { if (amp) { cs_dx = amp > 1u ? -cs_jit() : 0; cs_dy = -(int32_t)(cs_i / 2u & 1u); } }
CS_FN void cs_sink(void)                                         /* scene 3 ended inside the round hole; we sink away from it, and it goes up and flattens overhead */
{
    float k = cs_ease((cs_t - 1.0f) / 4.2f), z = fm_expf(1.7918f * (1.0f - k)), cx = 120.0f, cy = 97.0f - 73.5f * k, rx = pl_max(49.0f, 30.0f * z * (1.0f - k) + 49.0f * k), ry = 28.0f * z * (1.0f - k) + 14.0f * k, by = 4.0f - 2.6f * k;
    int32_t up = (int32_t)((1.0f - k) * 70.0f), j, x;
    CS_ONCE {
        cs_make_wide(0, 0, 0, 0);
        cs_hole_make(cs_T, 1.0f, 0);
    }
    if (k >= 1.0f) {
        cs_wide_strip();
        cs_hole();
        return;
    }
    cs_view(0, (float)-up, 1);                                       /* the land comes up from below as the view tips down */
    cs_fill(CSH(9, 12, 34));
    cs_wide_strip();
    cs_view(0, 0, 1);
    for (j = cs_y0; j < cs_y0 + CS_SH && j < 194; j++)
        for (x = 0; x < 240; x++) {
            float bx = fm_floorf(((float)x - cx) * 0.25f), bz = fm_floorf(((float)j - cy) / by), u = (bx + 0.5f) * 4.0f / rx, v = (bz + 0.5f) * by / ry, r;
            if (u * u + v * v > 1.2f)
                continue;
            r = pl_sqrt_i(u * u + v * v) + cs_rnd((uint32_t)((int32_t)bx * 73 + (int32_t)bz * 9973)) * 0.22f;
            if (r < 1.06f) {
                float d = cs_dust((int32_t)bx * 5 + 120, ((int32_t)bz + 99) * 3 % 194, cs_i);
                cs_px[(j - cs_y0) * 240 + x] = cs_gry(cs_lev((20.0f + 130.0f * d * pl_sqrt_i(d)) * (1.0f / 255.0f)));
            }
        }
    cs_fade(cs_t / 0.7f);
}
CS_FN void cs_chat(void)                                         /* SpeakHer's stream laid over the picture */
{
    static const char *const C[12] = {"PUSH IT", "push", "PUSH", "push it down", "do it", "PUSH", "lol", "PUSH NOW", "press f", "PUSH", "pls push", "PUSH IT"};
    static const uint32_t DOT[4] = {CSH(236, 120, 120), CSH(120, 210, 160), CSH(130, 170, 240), CSH(240, 200, 100)};
    int32_t n = 2 + (int32_t)(cs_t * 1.5f + pl_pow(pl_max(0.0f, cs_t - 2.2f), 1.7f) * 1.1f), j;
    cs_box(140, 8, 232, 186, CSH(18, 16, 40), CSH(110, 88, 168));
    for (j = 0; j < n && j < 10; j++) {
        int32_t k = n - 1 - j;
        const char *w = C[k * 5 % 12];
        uint32_t big = w[0] < 'a';
        cs_rect(146, 166 - j * 17, 151, 171 - j * 17, DOT[k & 3], 256);
        cs_text(big ? &FONT_B : &FONT_XS, w, 156, 162 - j * 17, big ? CSH(255, 226, 120) : CSH(214, 208, 232), 256);
    }
}
CS_FN void cs_live(int32_t x)
{
    cs_rect(x, 8, x + 44, 25, CSH(214, 48, 60), 256);
    cs_mtext(&FONT_B, "LIVE", x + 22, 9, (int32_t)(cs_t * 2.0f) & 1 ? CSH(255, 190, 190) : CSH(255, 255, 255));
}
CS_FN void cs_scene4(void)
{
    static const float RISE[4][4] = {{0.5f, 3.2f, 0, 0.36f}, {4.0f, 5.0f, 0.36f, 0.47f}, {5.7f, 7.0f, 0.47f, 0.64f}, {7.7f, 9.8f, 0.64f, 1.0f}}, KUP[2][4] = {{0.6f, 1.9f, 0, 0.45f}, {2.3f, 3.9f, 0.45f, 1.0f}};
    static const float FL[7][3] = {{0, 0.13f, 1}, {0.13f, 0.27f, 0.25f}, {0.27f, 0.47f, 0.85f}, {0.47f, 0.6f, 0.1f}, {0.6f, 0.8f, 0.55f}, {0.8f, 0.93f, 0.05f}, {0.93f, 1.2f, 0.3f}};
    float t = cs_t, u, li;
    uint32_t mv, i;
    cs_sd v;
    switch (cs_shot) {
    case CS4_SINK: cs_sink(); break;
    case CS4_DO: cs_wide4(cs_ease((t - 0.4f) / 2.6f), 0, 0, 1, -1, 0, 0, 0, 0); break;
    case CS4_SOL: cs_wide4(1, cs_ease((t - 0.4f) / 2.6f), 0, 1, -1, 0, 0, 0, 0); break;
    case CS4_CRAB: {                                                  /* his detector pulls him along; he looks down at it, then up */
        cs_sp c = cs_new(CS_CRABF, t < 1.35f ? CSF_LIDS : CSF_OPEN);
        cs_beach(30.0f + t, 1, 1.0f, 34.0f, 97.0f, 2.0f, 0);
        c.x = (int16_t)((47 - 6 + (int32_t)(3.0f * pl_s(t * 1.6f)) + (t > 1.0f ? cs_jit() : 0) - 34) * 2);
        c.y = (int16_t)((108 + cs_hop(2) - 97) * 2);
        c.cold = 1.0f;
        cs_draw(&c);
        break;
    }
    case CS4_RISE: {
        int16_t spot[17][4];
        u = cs_steps(RISE, 4, t, &mv);
        cs_shake(mv);
        cs_wide4(1, 1, 0, 1, -1, 0, 0, 0, 0);
        for (i = 0; i < 17u; i++) {
            spot[i][0] = (int16_t)(36 + 10 * (int32_t)i);
            spot[i][1] = (int16_t)(130 + 3 * (int32_t)(i & 1u));
            spot[i][2] = (int16_t)(((int32_t)spot[i][0] - 120) * 100 / 80);
            spot[i][3] = 125;
        }
        if (u > 0.0f)
            cs_wide_rise(u, mv ? cs_jit() : 0);
        for (i = 0; i < 4u; i++)
            cs_puffs(t, RISE[i][0] - 0.05f, RISE[i][1], 44.0f, (const int16_t(*)[4])spot, 17, i + 1u, 0);
        break;
    }
    case CS4_KEY:
        u = cs_steps(KUP, 2, t, &mv);
        cs_shake(mv);
        cs_wide4(1, 1, 1, 1, -1, 0, 0, 0, 0);
        for (i = 0; i < 2u; i++)
            cs_puffs(t, KUP[i][0] - 0.05f, KUP[i][1], 44.0f, CS4_KD, 9, i + 1u, 0);
        if (u > 0.0f)
            cs_key(0.35f + 0.4f * cs_ease((t - 3.9f) / 0.7f), 0, 0, u, mv ? (float)(cs_i & 1u) : 0.0f, 0);
        for (i = 0; i < 2u; i++)
            cs_puffs(t, KUP[i][0] - 0.05f, KUP[i][1], 44.0f, CS4_KD, 9, i + 1u, 1);
        break;
    case CS4_TURN:
        cs_wide4(1, 1, 1, 1, 0.75f + 0.25f * cs_ease(t), 0, cs_ease((t - 0.5f) / 3.4f), 1, 0);
        cs_puffs(t, 0.9f, 3.7f, 7.0f, CS4_SD, 4, 1, 1);
        cs_puffs(t, 3.75f, 4.0f, 40.0f, CS4_SD, 4, 2, 1);
        break;
    case CS4_DARK:
        u = t - 1.0f;
        cs_wide4(1, 1, 1, 1, u < 0.0f ? 1.0f : u < 0.13f ? 0.35f : u < 0.33f ? 0.8f : pl_max(0.0f, 0.55f * (1.0f - (u - 0.33f) / 0.9f)), 0, 1, 1, 0);
        break;
    case CS4_SIM:
        v = cs_side_new(-60, 0);
        cs_foot(&v, 60, 27, CS_FEET);
        cs_side(&v, 2, 0, 0, 0);
        cs_put1(CS_CAST, CS_CL(CSW_SIM, t > 3.8f), 30, CS_FEET, cs_hop(2), -1, 0);
        break;
    case CS4_RACC:
        v = cs_side_new(76, 0);
        cs_foot(&v, 42, 24, CS_FEET);
        cs_side(&v, 2, 0, 0, 0);
        cs_put1(CS_CAST, CS_CL(CSW_RACC, 0), 12 + (t > 3.0f && t < 4.2f && cs_i % 3u ? cs_jit() : 0), CS_FEET, cs_hop(2), 1, 0);
        break;
    case CS4_HOG:
        v = cs_side_new(76, 0);
        cs_foot(&v, 44, 22, CS_FEET);
        cs_side(&v, 2, 0, 0, 1);
        cs_put1(CS_CAST, CS_CL(CSW_HOG, 0), 46, CS_FEET, cs_hop(1), -1, 0);
        break;
    case CS4_SPK:
        v = cs_side_new(-60, 0);
        cs_foot(&v, 36, 14, CS_FEET);
        cs_side(&v, 2, 0, 0, 0);
        cs_put1(CS_CAST, CS_CL(CSW_SPK, 0), 17, CS_FEET, cs_hop(2), 1, 0);
        cs_live(8);
        cs_chat();
        break;
    case CS4_GOAT: {                                                  /* upright, behind the Key; he bears down on it twice, then Meow walks in and he is nudged out */
        float gone = cs_ease((t - 7.0f) / 1.2f), dn = 0.0f;
        uint32_t up = t < 4.0f;
        cs_sp g = cs_new(CS_CAST, CS_CL(CSW_GOAT, up));
        u = t - 4.5f;
        if (u >= 0.0f && u < 2.0f)
            dn = u < 0.8f ? cs_ease(u / 0.35f) * (1.0f - cs_ease((u - 0.55f) / 0.2f)) : cs_ease((u - 0.8f) / 0.35f) * (1.0f - cs_ease((u - 1.75f) / 0.2f));
        v = cs_side_new(-60, 0);
        if (gone > 0.0f)
            cs_foot(&v, (int32_t)(-50.0f + gone * 66.0f) + 20, 17, CS_FEET);
        if (cs_y0 < 104)
            cs_side(&v, 2, 0, 0, 0);
        g.cold = g.rim = 1.0f;
        g.x = (int16_t)(38 + (u > 1.0f && dn > 0.9f ? 2 * ((int32_t)(cs_i % 3u) - 1) : 0) + (int32_t)(gone * 160.0f));
        g.y = (int16_t)(20 + 2 * (int32_t)(dn * 7.0f) + (up ? cs_hop(2) : 0));
        cs_h = 104;
        cs_draw(&g);
        cs_h = 194;
        if (cs_y0 >= 104)
            cs_side(&v, 2, 0, 0, 0);
        if (gone > 0.0f)
            cs_put1(CS_CAST, CS_CL(CSW_MEOW, 0), (int32_t)(-50.0f + gone * 66.0f), CS_FEET, (t > 7.4f ? cs_hop(2) : 0) - (gone < 1.0f ? 2 * ((int32_t)(t * 8.0f) & 1) : 0), 1, 0);
        break;
    }
    case CS4_MEOW: {                                                  /* one confident hop on it. Nothing. A smaller one. Nothing */
        int32_t j = -(int32_t)(14.0f * pl_s(PL_PI * pl_cl((t - 0.7f) * 2.0f)));
        if (!j)
            j = -(int32_t)(6.0f * pl_s(PL_PI * pl_cl((t - 2.6f) / 0.36f)));
        v = cs_side_new(16, 0);
        v.top = 75;
        v.kb = 101;
        cs_side(&v, 2, 0, 0, 0);
        cs_put1(CS_CAST, CS_CL(CSW_MEOW, 0), 46, 79, j, -1, 0);
        break;
    }
    case CS4_VAN: {
        int32_t x = (int32_t)(-70.0f + 104.0f * cs_ease(t / 1.5f));
        v = cs_side_new(30, 0);
        cs_foot(&v, x + 27, 24, CS_FEET + 1);
        cs_side(&v, 2, 0, 0, 0);
        cs_put1(CS_HOTDOG, 0, x, CS_FEET + 1, t < 1.5f ? -2 * ((int32_t)(t * 4.0f) & 1) : cs_hop(2), -1, 0);
        break;
    }
    case CS4_DIG1: li = 0.85f * cs_ease(t - 4.4f); cs_diggie(li, DOG_WORRY, li, 0); break;
    case CS4_PRESS:
        u = t - 5.2f;
        li = u < 0.0f ? 0.85f + 0.15f * pl_s(t * 4.0f) : 0.0f;
        for (i = 0; i < 7u; i++)
            if (u >= FL[i][0] && u < FL[i][1])
                li = FL[i][2];
        cs_wide4(1, 1, 1, 1, li, u < 0.0f ? 0.0f : u < 0.5f ? cs_ease(u * 10.0f) : 1.0f - cs_ease((u - 0.5f) / 0.35f), 1, 1, 0);
        if (u >= 0.0f)
            return;
        break;
    case CS4_DIG2: cs_diggie(0, t < 3.0f ? DOG_LISTEN : DOG_WORRY, 0, 0); break;
    default:
        cs_wide4(1, 1, 1, 1, 0, 0, 1, 1, 0);
        cs_h = 240;
        cs_dx = cs_dy = 0;
        cs_beacon("Seek out the Medallions", cs_ease((t - 0.5f) / 0.8f), 28.0f + 184.0f * (t - 1.5f) / 1.1f, 217, 0, 0);
        cs_fade(1.0f - cs_ease((t - 6.2f) / 0.7f));
        break;
    }
    cs_words();
}

/* ==== scene 5, The First Medallion ==== */
#define CS5_AT_END 109.2f
static float cs_grown(float T) { return 1.0f + 0.12f * cs_ease(T / 6.0f) + 0.05f * cs_ease((T - CS5_AT_END) / 8.0f) + 0.035f * pl_s(T * 1.5f) * cs_ease(T / 1.5f); }      /* the hole breathes, and never quite goes back */
PL_SUM float cs_hum(void) { return 0.30f + 0.06f * pl_s(cs_T * 2.8f); }      /* the Key's new light, breathing */
static float cs_star_t = -1.0f;                                   /* when the stars go out (scene 6) */
CS_FN void cs_wide5(float li, uint32_t slots, float g, float hole, uint32_t gone)
{
    CS_ONCE {
        cs_make_wide(1, 1, 1, gone);
        cs_hole_make(cs_T, hole, 1);
    }
    cs_wide_strip();
    if (gone == 1u)
        cs_stars(cs_star_t);
    cs_hole();
    cs_key(li, 0, 1, 1, 0, slots);
    if (slots)
        cs_glow(57, 165, 9, g, CSH(255, 190, 84));
    if (slots & 4u)
        cs_glow(98, 165, 9, g, CSH(255, 190, 84));
    if (slots & 16u)
        cs_glow(139, 165, 9, g, CSH(255, 190, 84));
}
CS_FN void cs_close5(cs_sd *v, uint32_t filled, float g)         /* beside the Key in the rain, the coin in its slot */
{
    cs_side(v, 2, 0, 0, 0);
    cs_rain(0, 0, 0, cs_zk);
    cs_splash(146, 190, 7, 2);
    if (filled)
        cs_coin_at((float)cs_slot_x(v->x0), CS_SLOT_Y, 9, 0, g);
}
CS_FN void cs_man(uint32_t kind, uint32_t idx, int32_t x, int32_t feet, int32_t dy, int32_t side, uint32_t flip, float step)      /* someone in the rain; step: walking (0: not) */
{
    cs_sp s = cs_stand(kind, idx, x, feet, dy, side, flip);
    if (step > 0.0f)
        cs_step(&s, step);
    else
        cs_draw(&s);
    cs_wet(&s);
}
CS_FN void cs_pair5(uint32_t who, uint32_t talkpose, float come)  /* the raccoon and Van beside the coin; come: how long Van takes to stroll in */
{
    cs_sd v = cs_side_new(-14, cs_hum());
    float t = cs_t, u;
    int32_t chew;
    cs_foot(&v, 30, 22, CS_FEET);
    cs_foot(&v, 92 + (come > 0.0f ? (int32_t)(66.0f * pl_max(0.0f, 1.0f - t / come)) : 0), 22, CS_FEET + 1);
    cs_close5(&v, 1, 0.45f);
    cs_man(CS_CAST, CS_CL(CSW_RACC, 0), 2, CS_FEET, who == 'R' ? cs_hop(2) : 0, -1, 0, 0);
    if (t < come) {
        float p;
        u = t / come;
        u += 0.10f * pl_s(PL_PI * u);
        p = come / 0.24f * u;
        if (talkpose)
            cs_man(CS_VAN, CSV_TALK, (int32_t)(62.0f + 66.0f * (1.0f - u) + 0.5f), CS_FEET + 1, pl_s(PL_PI * pl_frac(p)) > 0.6f ? -2 : 0, -1, 1, p + 0.001f);
        else
            cs_man(CS_HOTDOG, 0, (int32_t)(62.0f + 66.0f * (1.0f - u) + 0.5f), CS_FEET + 1, pl_s(PL_PI * pl_frac(p)) > 0.6f ? -2 : 0, -1, 1, p + 0.001f);
        return;
    }
    chew = who == 'V' && !cs_tk && !talkpose && t > come + 0.1f && t < come + 0.5f ? -2 * ((int32_t)(t * 5.0f) & 1) : 0;
    cs_man(talkpose ? CS_VAN : CS_HOTDOG, CSV_TALK, talkpose ? 60 : 62, CS_FEET + 1, (who == 'V' ? cs_hop(talkpose ? 3 : 2) : 0) + chew, -1, 1, 0);
}
CS_FN void cs_tight(uint32_t who, int32_t z, uint32_t tk, int32_t jit, uint32_t flip, float warm, uint32_t spot)      /* one of them alone, close; z: how close, a whole number; spot: 0 scene 5's raccoon, 1 in scene 6, 2 in its stage light */
{
    static const uint8_t MID[3] = {86, 84, 80};
    cs_sd v = cs_side_new(-60, 0);
    cs_sp s = cs_new(CS_CAST, who);
    cs_side(&v, 4, 100, 0, 0);
    cs_rain(0, 0, 0, cs_zk);
    if (spot > 1u)
        cs_spot(150, 120, 100, 230, 0.8f, 10, 60);
    s.z = (uint8_t)z;
    s.x = (int16_t)(120 - 48 * z + jit);
    s.y = (int16_t)((spot && z == 3 ? 92 : MID[z - 3]) - 24 * z + (tk ? cs_hop(2) : 0));
    s.cold = 1.0f - warm;
    s.rim = 1.0f;
    s.side = (int8_t)(spot ? 1 : -1);
    s.flip = (uint8_t)flip;
    s.fx = CSX_ZAP;
    cs_draw(&s);
}
CS_FN void cs_hold5(void)                                        /* the hedgehog and his clipboard; in the flash he throws a shadow far too big for him */
{
    cs_sd v = cs_side_new(-74, cs_hum());
    cs_foot(&v, 82, 22, CS_FEET);
    cs_close5(&v, 0, 0);
    if (cs_zk > 0.02f) {
        cs_sp s = cs_new(CS_CAST, CS_CL(CSW_HOG, 0));
        const uint8_t *b = cs_bbox(&s);
        s.z = 3;
        s.x = (int16_t)(-34 - b[0] * 3);
        s.y = (int16_t)(4 - b[1] * 3);
        s.mul = 0.0f;
        s.a = pl_min(1.0f, cs_zk * 1.1f) * 0.86f;
        cs_draw(&s);
    }
    cs_man(CS_CAST, CS_CL(CSW_HOG, 0), 50, CS_FEET, cs_hop(1), -1, 0, 0);
}
CS_FN void cs_void5(void)                                        /* the hole breathes, the black bolt; then the camera comes down past the roof to Diggie, and only then does a flash reach her */
{
    float t = cs_t, zk = pl_max(cs_zk, cs_spark(t - 2.9f) * 0.8f);
    int32_t o = 2 * (int32_t)(131.0f * cs_ease((t - 4.6f) / 3.0f)), x;
    CS_ONCE {
        cs_make_wide(1, 1, 0, 0);
        cs_hole_make(cs_T, cs_grown(cs_T), 1);
    }
    if (o < 194) {
        cs_dy = -o;
        cs_view(60, 0, 2);
        cs_h = 194 - o;
        if (cs_y0 < cs_h) {
            int32_t j, y;
            for (j = cs_y0; j < cs_y0 + CS_SH && j < cs_h; j++) {
                const uint16_t *k = cs_keep((j + o) / 2);
                for (y = 0; y < 240; y++)
                    cs_px[(j - cs_y0) * 240 + y] = cs_565(k[60 + y / 2]);
            }
            cs_dy = 0;
            cs_vy = (float)(o / 2);
            cs_bolt(t - 2.9f, 124, (float)(52 - o), 96, (float)(182 - o), 7, 0);
            cs_hole();
            cs_bolt(t - 2.9f, 124, (float)(52 - o), 96, (float)(182 - o), 7, 1);
        }
        cs_view(0, 0, 1);
    }
    cs_h = 194;
    if (o > 0 && o < 262) {                                          /* what the camera passes: the edge of the temple's roof, and the tops of the columns */
        cs_dx = 0;
        cs_dy = 194 - o;
        cs_rect(0, 0, 239, 67, CSH(11, 15, 40), 256);
        cs_rect(0, 0, 239, 5, CSH(92, 104, 158), 256);
        cs_rect(0, 6, 239, 11, CSH(58, 68, 122), 256);
        cs_rect(0, 12, 239, 35, CSH(44, 54, 104), 256);
        for (x = 2; x < 120; x += 10)
            cs_rect(2 * x, 16, 2 * x + 9, 29, CSH(20, 24, 58), 256);
        cs_rect(0, 36, 239, 39, CSH(70, 82, 136), 256);
        cs_rect(0, 40, 239, 43, CSH(10, 12, 34), 256);
        for (x = 3; x < 120; x += 101) {
            for (int32_t i = 0; i < 13; i++)
                cs_rect(2 * (x + i), 58, 2 * (x + i) + 1, 67, cs_mix(CSH(11, 15, 40), CSH(48, 63, 136), 1.0f - pl_abs((float)i - 6.0f) * 0.075f), 256);
            cs_rect(2 * (x - 3), 44, 2 * (x + 15) + 1, 51, CSH(60, 72, 128), 256);
            cs_rect(2 * (x - 1), 52, 2 * (x + 13) + 1, 57, CSH(46, 58, 108), 256);
        }
        cs_dy = 0;
    }
    if (o > 68) {
        cs_dy = 262 - o;
        cs_diggie(0, DOG_LISTEN, 0, 1);
        cs_dy = 0;
    }
    cs_rain(0, o, 0, zk);
    cs_rain(1, o, 0, zk);
    cs_words();
    cs_fade(t / 1.4f);
}
CS_FN void cs_flash(const float (*f)[4], uint32_t n)             /* the lightning on the characters, by shot: which, when, how bright, from which side */
{
    uint32_t i;
    cs_zk = 0.0f;
    for (i = 0; i < n; i++)
        if ((uint32_t)f[i][0] == cs_shot) {
            cs_zk = cs_spark(cs_t - f[i][1]) * f[i][2];
            cs_zs = f[i][3] > 0.0f ? 1 : -1;
        }
}
CS_FN void cs_scene5(void)
{
    static const float FL[7][4] = {{CS5_VOID, 10.9f, 1, 1}, {CS5_MEAN, 4.0f, 0.95f, 1}, {CS5_SUSP, 7.5f, 1, -1}, {CS5_LAST, 0.75f, 0.9f, 1}, {CS5_STAKE, 0.45f, 1, -1}, {CS5_CONN, 1.15f, 1, 1}, {CS5_NOTED, 2.35f, 1, -1}};
    float t = cs_t, T = cs_T, u, y, r, k;
    int32_t x;
    cs_sd v;
    cs_flash(FL, 7);
    cs_still = cs_shot == CS5_END ? CS5_AT_END + 4.5f : 0.0f;
    switch (cs_shot) {
    case CS5_VOID: cs_void5(); return;
    case CS5_FLOAT:
        u = pl_cl((t - 0.3f) / 6.3f);
        cs_wide5(0, 0, 0, cs_grown(T), 0);
        cs_splash(140, 190, 6, 1);
        cs_rain(0, 0, 0, 0);
        cs_coin_at((float)(int32_t)(120.0f - 44.0f * cs_ease(u) + 9.0f * pl_s(t * 1.1f)), (float)(int32_t)(-18.0f + 150.0f * pl_pow(u, 0.9f)), 13, t * 4.4f, 0.5f);
        break;
    case CS5_SLOT:
        v = cs_side_new(-8, 0);
        u = t - 3.5f;
        if (u < 0.0f) {                                              /* it floats in, turns its face to us, waits, and goes home */
            float tn;
            u = cs_ease(t / 2.1f);
            k = pl_max(0.0f, (t - 2.9f) / 0.6f);
            r = pl_pow(k, 2.5f);
            y = pl_mix(-16.0f + 78.0f * u, CS_SLOT_Y, r);
            tn = (1.0f - u) * 4.62f;
            cs_close5(&v, 0, 0);
            cs_coin_at((float)cs_slot_x(-8), (float)(int32_t)(y + 1.5f * pl_s(t * 2.0f) * (1.0f - k)), (float)(int32_t)(12.5f - 3.0f * r), tn > 0.12f ? tn : 0.0f, 0.55f);
        } else {
            int16_t spot[3][4] = {{12, 148, -100, 70}, {28, 148, 100, 70}, {20, 150, 0, 60}};
            cs_shake(u < 0.16f ? 2 : u < 0.34f ? 1 : 0);
            cs_close5(&v, 1, 0.45f + 0.9f * pl_e(u * 1.6f));
            if (u < 1.8f)
                cs_puffs(u, 0, 0.12f, 90, (const int16_t(*)[4])spot, 3, 5, 0);
        }
        break;
    case CS5_HUM:
        cs_wide5((cs_hum() + 0.2f) * cs_ease((t - 1.0f) * 0.5f), 1, 0.5f + 0.12f * pl_s(T * 2.8f), cs_grown(T), 0);
        cs_rain(0, 0, 0, 0);
        break;
    case CS5_MEAN:                                                    /* he is bent over the coin already */
        v = cs_side_new(46, cs_hum());
        cs_foot(&v, 26, 24, CS_FEET);
        cs_close5(&v, 1, 0.45f);
        cs_man(CS_CAST, CS_CL(CSW_RACC, 0), t > 4.0f && t < 4.5f ? cs_jit() : 0, CS_FEET, cs_hop(2), 1, 0, 0);
        break;
    case CS5_WHAT: cs_pair5('V', 0, 1.5f); break;
    case CS5_WORK: cs_tight(CS_CL(CSW_RACC, 0), 3, 1, t > 3.3f && t < 3.9f ? cs_jit() : 0, 0, 0, 0); break;
    case CS5_SUSP: cs_tight(CS_CL(CSW_RACC, 0), 4, 1, t > 7.5f && t < 8.0f ? 2 * cs_jit() : 0, (t > 1.9f && t < 3.4f) || (t > 4.3f && t < 4.8f), 0, 0); break;
    case CS5_WEB: {                                                   /* he paces the length of the Key and back, thinking */
        uint32_t go = (t > 0.1f && t < 2.8f) || (t > 3.3f && t < 5.1f), back = t > 3.05f && t < 5.15f;
        x = (int32_t)(2.0f + 56.0f * cs_ease(t / 2.9f) - 28.0f * cs_ease((t - 3.2f) * 0.5f));
        v = cs_side_new(-8, cs_hum());
        cs_foot(&v, x + 30, 22, CS_FEET);
        cs_close5(&v, 1, 0.45f);
        cs_man(CS_CAST, CS_CL(CSW_RACC, 0), x, CS_FEET, go ? -2 * ((int32_t)(t * 4.8f) & 1) : cs_hop(2), back ? -1 : 1, back, 0);
        break;
    }
    case CS5_VEND: cs_pair5('V', 0, 1.6f); break;
    case CS5_YES:
        if (t < 4.1f)
            cs_tight(CS_CL(CSW_RACC, 0), 3, 1, 0, 0, 0, 0);
        else
            cs_pair5('R', 0, 0);
        break;
    case CS5_LAST: case CS5_STAKE: case CS5_CONN:
        cs_tight(CS_CL(CSW_RACC, 0), cs_shot == CS5_LAST ? 3 : cs_shot == CS5_STAKE ? 4 : 5, 0, t < 0.5f || cs_shot == CS5_CONN ? cs_jit() : 0, 0, 0, 0);
        cs_rain(1, 0, 0, cs_zk);
        cs_h = 240;
        cs_ransom(cs_loud(), t);
        return;
    case CS5_STEAK: cs_pair5('V', 1, 0.85f); break;
    case CS5_SPELL: case CS5_NOTED: cs_hold5(); break;
    case CS5_SLAM:
        cs_h = 240;
        cs_smash(t, cs_loud(), 1.0f);
        return;
    default:                                                          /* it strikes behind the temple; when the flash is gone, so are the hills, and the rain hangs still */
        u = t - 4.4f;
        cs_wide5(cs_hum() + 0.15f, 1, 0.6f, cs_grown(T), u > 0.1f);
        if (u < 0.0f)
            cs_splash(140, 190, 6, 1);
        if (u >= 0.0f && u < 1.6f) {                                 /* (the light is on everything but the hole; the temple stands in front of the bolt) */
            int32_t j;
            cs_bolt(u, 150, 34, 214, 112, 3, 0);
            cs_bolt(u, 150, 34, 214, 112, 3, 1);
            cs_hole();
            for (j = cs_y0; j < cs_y0 + CS_SH; j++)
                if (j >= 58 && j < 134)
                    for (x = 0; x < CS_TW; x++)
                        if (cs_temple[(j - 58) * CS_TW + x])
                            cs_px[(j - cs_y0) * 240 + x + 24] = cs_mix(cs_565(cs_keep(j)[x + 24]), CSH(255, 164, 235), cs_spark(u) * 0.62f);
        }
        cs_rain(0, 0, 0, cs_spark(u) * 0.8f);
        cs_rain(1, 0, 0, cs_spark(u) * 0.8f);
        cs_h = 240;
        cs_beacon("1 of 12", cs_ease((t - 0.6f) / 0.8f), 84.0f + 72.0f * (t - 1.6f) / 1.1f, 217, 0, 0);
        cs_fade(1.0f - cs_ease(t - 8.5f));
        return;
    }
    cs_dx = cs_dy = 0;
    cs_rain(1, 0, 0, cs_zk);
    cs_words();
}

/* ==== scene 6, Every Ear for Itself ==== */
PL_SUM float cs_hole6(void) { return 1.24f + 0.035f * pl_s(cs_T * 1.5f); }
static void cs_wide6(float li) { cs_wide5(li, 5, 0.5f + 0.10f * pl_s(cs_T * 2.8f), cs_hole6(), 1); }
CS_FN cs_sp cs_warm(uint32_t kind, uint32_t idx, float k, int32_t x, int32_t feet, int32_t z)      /* someone in the stage light: k, how much of their own colour it gives back. x, feet: on the screen */
{
    cs_sp s = cs_new(kind, idx);
    s.cold = 1.0f - k;
    s.rim = 1.0f;
    s.z = (uint8_t)z;
    cs_place(&s, x, feet);
    return s;
}
CS_FN void cs_onkey(uint32_t pose, float x, int32_t dy, float drift, float step)      /* Meow on top of the Key; drift: how far the light has wandered off */
{
    cs_sd v = cs_side_new(16, 0);
    cs_sp m = cs_new(CS_CAST, CS_CL(CSW_MEOW, pose));
    float w = (float)cs_wide(&m) * 0.5f, cx = x * 2.0f + w, lx = drift >= 0.0f ? 92.0f + w + drift : cx;
    v.top = 75;
    v.kb = 101;
    cs_side(&v, 2, 0, 0, 0);
    cs_rain(0, 0, 0, 0);
    cs_spot(lx + 50.0f, lx, 46, 158, 1, 9, 20);
    m = cs_warm(CS_CAST, CS_CL(CSW_MEOW, pose), 0.75f * pl_max(0.0f, 1.0f - pl_abs(lx - cx) * 0.02f), (int32_t)(x * 2.0f), 158 + dy, 2);
    if (step > 0.0f)
        cs_step(&m, step);
    else
        cs_draw(&m);
    cs_wet(&m);
}
static const float CS6_STOP[7][2] = {{1.0f, 7.4f}, {9.4f, 12.0f}, {22.4f, 4.8f}, {28.2f, 9.9f}, {39.1f, 12.8f}, {52.9f, 9.8f}, {63.7f, 7.4f}};      /* Meow's walk down the line: when he arrives, how long he stays */
CS_FN float cs_along(float t, uint32_t *go)                      /* where the camera is, and whether he is walking */
{
    float c = t < 1.0f ? 60.0f - 54.0f * (1.0f - cs_ease(t)) : 60.0f;
    uint32_t k;
    *go = t < 0.95f;
    for (k = 1; k < 7u; k++) {
        float a = CS6_STOP[k][0] - 1.5f;
        if (t >= a)
            c = 60.0f + 104.0f * ((float)(k - 1u) + cs_ease((t - a) / 1.4f));
        if (t > a && t < CS6_STOP[k][0] - 0.15f)
            *go = 1;
    }
    return c;
}
CS_FN void cs_inline(uint32_t kind, uint32_t idx, int32_t cd, uint32_t k, int32_t dx, uint32_t name, int32_t dy, uint32_t flip)      /* someone in the line, at stop k */
{
    int32_t x = (60 + 104 * (int32_t)k + dx - cd) * 2;
    cs_sp s;
    if (x <= -200 || x >= 244)
        return;
    s = cs_new(kind, idx);
    s.cold = s.rim = 1.0f;
    s.flip = (uint8_t)flip;
    s.side = flip ? -1 : 1;
    cs_place(&s, x, 182 + (cs_who == name ? cs_hop2(2) : 0) + dy);
    cs_draw(&s);
}
CS_FN void cs_lineup(void)
{
    static const uint8_t W[7][2] = {{36, 24}, {34, 42}, {38, 26}, {42, 30}, {37, 24}, {38, 27}, {36, 30}}, SH[7] = {2, 4, 6, 6, 4, 2, 0}, BX[4] = {0, 33, 62, 96};
    static const uint32_t BN[3] = {CS_NAME('D', 'o'), CS_NAME('F', 'i'), CS_NAME('H', 'o')};
    uint32_t go, k;
    float t = cs_t, cam = cs_along(t, &go), u;
    int32_t cd = (int32_t)(cam + 0.25f);
    cs_sd v = cs_side_new(200, 0);
    cs_sp m;
    v.strip = 1;
    v.cam = cd;
    for (k = 0; k < 7u; k++) {
        int32_t fx = 60 + 104 * (int32_t)k + W[k][0] + 42 - cd;
        if (fx > -60 && fx < 180)
            cs_foot(&v, fx, W[k][1], 91);
    }
    cs_foot(&v, 21, 15, 92);
    cs_side(&v, 2, 0, 0, 0);
    cs_rain(0, 0, cam, 0);
    cs_splash(150, 184, 7, 2);
    cs_inline(CS_CAST, CS_CL(CSW_GOAT, pl_frac(t * 1.25f) < 0.5f && cs_who != CS_NAME('G', 'o')), cd, 0, 50, CS_NAME('G', 'o'), 0, 0);      /* he never stops doing reps */
    for (k = 0; k < 3u; k++) {                                       /* the three birds, cut from their one picture and off their wire */
        int32_t x = (60 + 104 + 35 + 26 * (int32_t)k - cd) * 2;
        cs_sp s;
        if (x <= -200 || x >= 244)
            continue;
        s = cs_new(CS_CAST, CS_CL(CSW_BIRD, 0));
        s.cold = s.rim = 1.0f;
        s.fx = CSX_BIRDS;
        s.x0 = BX[k];
        s.x1 = BX[k + 1u];
        cs_place(&s, x, 182 + (cs_who == BN[k] ? cs_hop2(2) : 0));
        s.x = (int16_t)(x - 2 * (int32_t)(k == 0u ? cs_bbox(&s)[0] : BX[k] + 1u));
        s.y = (int16_t)(182 - 144 + (cs_who == BN[k] ? cs_hop2(2) : 0));
        cs_draw(&s);
    }
    u = t - 22.4f;
    cs_inline(CS_HOTDOG, 0, cd, 2, 52, CS_NAME('V', 'a'), u > 0.0f && u < 7.0f && !cs_who ? -2 * ((int32_t)(t * 5.0f) & 1) : 0, 1);
    cs_inline(CS_CAST, CS_CL(CSW_BEAR, 0), cd, 5, 54, CS_NAME('B', 'e'), t > 59.6f ? 2 : 0, 0);
    u = t - 28.2f;
    cs_inline(CS_CAST, CS_CL(CSW_CRAB, u > 0.1f && u < 4.2f), cd, 3, 48 + (u > 4.3f ? SH[pl_min(6.0f, (u - 4.3f) * 4.0f) < 0.0f ? 0 : (uint32_t)pl_min(6.0f, (u - 4.3f) * 4.0f)] : 0), CS_NAME('C', 'r'), 0, 0);      /* cross-legged for the wisdom; then he shows what he means */
    u = t - 39.1f;
    cs_inline(CS_CAST, CS_CL(CSW_SIM, u > 0.3f && u < 6.6f), cd, 4, 51, CS_NAME('S', 'i'), 0, 0);
    cs_inline(CS_CAST, CS_CL(CSW_SNAIL, 0), cd, 6, 50 + (int32_t)pl_min(5.0f, pl_max(0.0f, t - 63.7f) * 0.6f), CS_NAME('S', 'n'), 0, 0);
    u = t / 0.22f;
    m = cs_warm(CS_CAST, CS_CL(CSW_MEOW, 0), 0, 8, 184 + (go ? pl_s(PL_PI * pl_frac(u)) > 0.6f ? -2 : 0 : cs_who == CS_NAME('M', 'e') ? cs_hop2(2) : 0), 2);
    if (go)
        cs_step(&m, u);
    else
        cs_draw(&m);
    cs_rain(1, 0, cam, 0);
}
CS_FN void cs_night(uint32_t hog)                                /* a close-up in the cold light out here, and in the lightning; hog: the hedgehog's shadow thrown across the page (night, flash_on) */
{
    int32_t i;
    cs_sp s = cs_new(CS_CAST, CS_CL(CSW_HOG, 0));
    const uint8_t *b = cs_bbox(&s);
    for (i = 0; i < 240 * CS_SH; i++) {
        uint32_t c = cs_px[i];
        pl_c o = cs_un(c), n;
        float l = o.r * 0.3f + o.g * 0.55f + o.b * 0.15f, k = cs_zk;
        if (c >> 24)                                                 /* (an edge that catches the warm light stays as it is) */
            n = o;
        else if (o.r > o.g * 2.2f && o.r > 0.47f)
            n = (pl_c){o.r * 0.92f, o.g * 0.55f, o.b * 0.95f};
        else
            n = (pl_c){(0.047f + 0.282f * l) * 0.84f + o.r * 0.24f * (1.0f - 0.5f * l), (0.055f + 0.424f * l) * 0.84f + o.g * 0.18f * (1.0f - 0.5f * l), (0.157f + 0.886f * l) * 0.84f + o.b * 0.24f * (1.0f - 0.5f * l)};
        if (k > 0.02f) {
            float m = pl_max(n.r, pl_max(n.g, n.b));
            int32_t x = i % 240, y = cs_y0 + i / 240;
            pl_c f = {n.r * 2.2f + 0.18f + 0.078f * m * m, n.g * 1.05f + 0.024f + 0.294f * m * m, n.b * 1.25f + 0.133f};
            if (n.r > n.g * 2.2f && n.r > 0.43f)
                f = PLC(150, 0, 50);
            if (hog && x >= 74 && y >= 46 && cs_src(&s, (x - 74) / 3 + b[0], (y - 46) / 3 + b[1]) != CS_CLEAR)
                f = (pl_c){0.078f + n.r * 0.38f, 0.024f + n.g * 0.38f, 0.133f + n.b * 0.38f};
            n = pl_lerp(n, f, k);
        }
        cs_px[i] = cs_to(n);
    }
}
#define CS_HOT 0x1000000u                                        /* (cs_night leaves this colour alone) */
PL_SUM void cs_rect2(int32_t x0, int32_t y0, int32_t x1, int32_t y1, uint32_t c) { cs_rect(2 * x0, 2 * y0, 2 * x1 + 1, 2 * y1 + 1, c, 256); }
CS_FN void cs_pin6(void)                                         /* one card on his cork board: a drawing of the hole. It lands, and the pin goes in */
{
    static const int16_t B[3][4] = {{-8, -6, 22, 24}, {98, -10, 130, 18}, {100, 64, 130, 96}};
    float t = cs_t, u = pl_min(1.0f, t / 0.45f), f = t - 0.55f;
    int32_t y = u < 1.0f ? (int32_t)(8.0f - 70.0f * (1.0f - u) * (1.0f - u)) : 8, i;
    cs_h = 240;
    cs_fill(CSH(74, 58, 84));
    cs_shake(f < 0.0f ? 0 : f < 0.14f ? 2 : f < 0.3f ? 1 : 0);
    for (i = 0; i < 700; i++) {
        int32_t yy = (int32_t)(cs_hash((uint32_t)i + 900u) % 120u), xx = (int32_t)(cs_hash((uint32_t)i * 3u) % 120u);
        if (cs_line(2 * yy + cs_dy) || cs_line(2 * yy + 1 + cs_dy))
            cs_rect2(xx, yy, xx, yy, i & 1 ? CSH(98, 76, 96) : CSH(56, 44, 72));
    }
    for (i = 0; i < 3; i++) {
        cs_rect2(B[i][0], B[i][1], B[i][2], B[i][3], CSH(40, 38, 72));
        cs_rect2(B[i][0] + 1, B[i][1] + 1, B[i][2] - 1, B[i][3] - 1, CSH(118, 126, 170));
    }
    cs_rect2(30, y + 3, 92, y + 57, CSH(38, 30, 54));
    cs_rect2(28, y, 90, y + 54, CSH(24, 20, 44));
    cs_rect2(29, y + 1, 89, y + 53, CSH(206, 210, 236));
    for (i = 36; i < 83; i++) {
        float e = (float)(i - 59) * (1.0f / 24.0f);
        int32_t h = (int32_t)(9.0f * pl_sqrt(pl_max(0.0f, 1.0f - e * e))) + (int32_t)(cs_hash((uint32_t)i) % 3u);
        cs_rect2(i, y + 20 - h, i, y + 20 + h, CSH(18, 14, 30));
    }
    cs_mtext(&FONT_L, "WHO?", 118, 2 * y + 68, CSH(170, 40, 64));
    cs_rect2(90, y + 1, 90, y + 53, CSH(238, 150, 62) | CS_HOT);
    if (f > 0.0f) {
        cs_oval(118, (float)(2 * y + 2), 7, 7, CSH(60, 10, 24), 256);
        cs_oval(118, (float)(2 * y + 2), 5, 5, CSH(232, 72, 84), 256);
        cs_rect2(58, y, 58, y, CSH(255, 190, 190));
    }
    cs_dx = cs_dy = 0;
    cs_night(0);
    if (f > 0.1f)
        cs_ransom(cs_loud(), f - 0.1f);
}
CS_FN void cs_sheet6(void)                                       /* the hedgehog's clipboard, close: the names go in one by one. The twelfth line stays empty */
{
    static const char *const R[11] = {"MEOW (obviously)", "GOAT (for the reps)", "BIRDS (as a dog, a fish, a horse)", "VAN (will there be snacks?)", "BEAR (sorry)", "SNAIL (already won)", "SPEAKHER (live)", "SIMONE (who is asking?)", "CRAB (just here for the energy)", "DIGGIE (nervous)", "RACCOON (under protest)"};
    float t = cs_t, px = -1.0f, py = 0.0f, u;
    int32_t j, m;
    cs_h = 240;
    cs_fill(CSH(24, 28, 62));
    cs_box(8, 6, 231, 245, CSH(58, 48, 84), CSH(14, 12, 30));
    cs_rect(16, 16, 223, 239, CSH(204, 212, 240), 256);
    cs_box(92, 1, 148, 14, CSH(128, 138, 180), CSH(14, 12, 30));
    cs_mtext(&FONT_B, "EAR OLYMPICS SIGN-UP SHEET", 120, 20, CSH(34, 36, 84));
    for (j = 0; j < 12; j++) {
        int32_t y = 52 + j * 16, x = 45;
        char n[4] = {(char)(j < 9 ? '1' + j : '1'), (char)(j < 9 ? '.' : '0' + j - 9), (char)(j < 9 ? 0 : '.'), 0};
        cs_rect(22, y + 4, 218, y + 4, CSH(150, 164, 212), 256);
        cs_text(&FONT_XS, n, 36 - text_w(&FONT_XS, n), y - 11, CSH(84, 92, 150), 256);
        if (j < 11 && t >= 0.7f + 0.72f * (float)j) {
            const char *s = R[j];
            char w[40];
            m = (int32_t)((t - 0.7f - 0.72f * (float)j) / 0.55f * (float)eo_strlen(s)) + 1;
            for (int32_t i = 0; i < 39; i++) {
                w[i] = i < m ? s[i] : 0;
                if (!w[i])
                    break;
            }
            w[39] = 0;
            x = cs_text(&FONT_S, w, 40, y - 11, CSH(30, 30, 66), 256);
            if (j == 7 && m > 5) {                                   /* her accent */
                char a[6] = {'S', 'I', 'M', 'O', 'N', 0};
                int32_t e = 40 + text_w(&FONT_S, a) + 3;
                cs_rect(e, y - 11, e + 1, y - 11, CSH(30, 30, 66), 256);
                cs_rect(e - 1, y - 10, e, y - 10, CSH(30, 30, 66), 256);
            }
            px = (float)x;
            py = (float)y;
        }
    }
    if (t >= 8.7f) {
        u = cs_ease((t - 8.7f) / 0.7f);
        px = pl_mix(px, 48.0f, u);
        py = pl_mix(py, 228.0f, u);
    }
    if (t > 11.8f) {                                                 /* he thinks about it, and takes the pen away */
        u = cs_ease((t - 11.8f) / 0.9f);
        px = 48.0f + 190.0f * u;
        py = 228.0f + 60.0f * u;
    }
    if (px >= 0.0f) {
        px = (float)((int32_t)px / 2 * 2);
        py = (float)((int32_t)py / 2 * 2) - (t < 8.5f ? 2.0f * (float)((int32_t)(t * 14.0f) & 1) : 0.0f);
        cs_seg(px, py, px + 26.0f, py - 30.0f, 7, CSH(16, 16, 36), 256);
        cs_seg(px + 5.0f, py - 5.0f, px + 26.0f, py - 30.0f, 4, CSH(96, 120, 216), 256);
        cs_seg(px, py, px + 4.0f, py - 4.0f, 3, CSH(236, 226, 190), 256);
    }
    cs_rect(222, 18, 223, 239, CSH(238, 150, 62) | CS_HOT, 256);
    cs_night(1);
}
CS_FN void cs_corner(uint32_t hog, int32_t x, int32_t feet, int32_t dy)      /* the raccoon and his board on its easel, in the rain */
{
    cs_sd v = cs_side_new(hog ? 200 : 100, 0);
    cs_sp s;
    cs_side(&v, 2, 0, 0, 0);
    cs_rain(0, 0, 40, cs_zk);
    cs_splash(150, 190, 7, 2);
    s = cs_new(CS_EASEL, 0);
    s.cold = s.rim = 1.0f;
    s.fx = CSX_ZAPR;
    cs_place(&s, x, feet + dy);
    cs_draw(&s);
}
CS_FN void cs_scene6(void)
{
    static const float FL[3][4] = {{CS6_RACC, 2.75f, 1, 1}, {CS6_PIN, 2.0f, 1, 1}, {CS6_SHEET, 10.7f, 1, -1}};
    float t = cs_t, T = cs_T, u, cam = 0.0f;
    uint32_t i;
    cs_sd v;
    cs_sp s;
    cs_flash(FL, 3);
    cs_star_t = -1.0f;
    switch (cs_shot) {
    case CS6_OPEN: {                                                  /* rain, two slots are lit, nobody moves. Then a stage light clunks on */
        cs_wide6(cs_hum());
        cs_rain(0, 0, 0, 0);
        if (t >= 2.4f)
            cs_spot(170, 120, 34, 146, t > 2.5f && t < 2.6f ? 0.36f : 0.9f, 7, 12);
        s = cs_warm(CS_CAST, CS_CL(CSW_MEOW, 0), t >= 2.4f ? t > 2.5f && t < 2.6f ? 0.3f : 0.75f : 0.0f, 103, 147, 1);
        if (t < 2.4f)
            s.mul = 0.44f;
        cs_draw(&s);
        break;
    }
    case CS6_SPK:
        v = cs_side_new(62, 0);
        cs_foot(&v, 38, 14, CS_FEET);
        cs_side(&v, 2, 0, 0, 0);
        cs_rain(0, 0, cam = 70, 0);
        s = cs_warm(CS_CAST, CS_CL(CSW_SPK, 0), 0, 36, 184 + cs_hop(2), 2);
        cs_draw(&s);
        cs_live(184);
        break;
    case CS6_SING: {
        uint32_t up = t >= 0.25f && t < 3.55f;
        float last = 9.0f;
        for (i = 0; i < 9u; i++)
            if (t >= 0.35f + 0.2f * (float)i)
                last = t - 0.35f - 0.2f * (float)i;
        cs_onkey(up, up ? 40 : 46, t >= 1.95f && up ? -6 : -2 * (int32_t)(3.0f * pl_max(0.0f, 1.0f - last / 0.18f)), -1, 0);
        break;
    }
    case CS6_HUSH:                                                    /* nobody claps. The light gets bored and wanders off; he shuffles after it */
        cs_onkey(0, 46.0f + 31.0f * cs_ease((t - 5.7f) / 0.9f), cs_hop(2), 62.0f * cs_ease((t - 4.0f) / 0.9f), t > 5.7f && t < 6.6f ? t / 0.18f : 0.0f);
        break;
    case CS6_KNOW: case CS6_CON: case CS6_NOB: cs_tight(CS_CL(CSW_MEOW, 0), 3, 1, 0, 0, 0.75f, 2); break;
    case CS6_BEAR:
        v = cs_side_new(62, 0);
        cs_side(&v, 2, 0, 0, 0);
        cs_rain(0, 0, cam = 70, 0);
        s = cs_warm(CS_CAST, CS_CL(CSW_BEAR, 0), 0, 74, 184 + cs_hop(2), 2);
        cs_draw(&s);
        break;
    case CS6_R1: case CS6_R2:                                         /* the rhyme, over the things it names: the hole, then Do and Sol */
        cs_view(cs_shot == CS6_R1 ? 60 : t < 2.7f ? 0 : 120, 0, 2);
        CS_ONCE {
            cs_make_wide(1, 1, 1, 1);
            cs_hole_make(T, cs_hole6(), 1);
        }
        cs_wide_strip();
        cs_stars(-1);
        cs_hole();
        cs_view(0, 0, 1);
        cs_rain(0, 0, 0, 0);
        break;
    case CS6_R3:                                                      /* everybody knows this line. They sway to it in front of the Key, whose light is out */
        if (t >= 2.6f) {                                             /* the great Key, close: not glowing */
            cs_view(48, 74, 2);
            CS_ONCE cs_make_wide(1, 1, 1, 1);
            cs_wide_strip();
            cs_key(0, 0, 1, 1, 0, 5);
            cs_view(0, 0, 1);
            cs_glow(18, 182, 18, 0.5f, CSH(255, 190, 84));
            cs_glow(100, 182, 18, 0.5f, CSH(255, 190, 84));
            cs_spot(148, 144, 68, 144, 0.9f, 14, 44);
            s = cs_warm(CS_CAST, CS_CL(CSW_MEOW, 0), 0.75f, 110, 146 - 2 * (int32_t)(cs_tk && pl_s(T * 5.0f) > 0.0f), 2);
            cs_draw(&s);
            break;
        }
        cs_wide6(0);
        cs_rain(0, 0, 0, 0);
        cs_spot(170, 120, 34, 146, 0.9f, 7, 12);
        s = cs_warm(CS_CAST, CS_CL(CSW_MEOW, 0), 0.75f, 103, 147 - (int32_t)(cs_tk && pl_s(T * 5.0f) > 0.0f), 1);
        cs_draw(&s);
        for (i = 0; i < 5u; i++) {
            static const uint8_t P[5][3] = {{CS_CAST, 16, 0}, {CS_HOTDOG, 0, 34}, {CS_CAST, 8, 102}, {CS_CAST, 10, 64}, {CS_CAST, 0, 178}};
            u = T * 3.4907f;
            s = cs_warm(P[i][0], P[i][1], 0, P[i][2] + (pl_s(u) > 0.0f), 191 - 2 * (int32_t)(cs_tk && pl_s(u + (float)i * 2.1f) > 0.3f), 1);
            cs_draw(&s);
        }
        break;
    case CS6_BABY: case CS6_ASK:
        cs_diggie(0, DOG_LISTEN, 0, 1);
        break;
    case CS6_INS: case CS6_RULE: cs_onkey(0, 46, cs_hop(2), -1, 0); break;
    case CS6_NAME:
        cs_wide6(cs_hum() + 0.15f);
        cs_rain(0, 0, 0, 0);
        cs_spot(170, 120, 34, 146, 0.9f, 7, 12);
        s = cs_warm(CS_CAST, CS_CL(CSW_MEOW, 0), 0.75f, 103, 147 - (t < 1.2f ? 2 * (int32_t)(3.0f * pl_abs(pl_s(t * 4.0f))) : 0), 1);
        cs_draw(&s);
        cs_rain(1, 0, 0, 0);
        cs_h = 240;
        cs_beacon("The Ear Olympics", cs_ease((t - 0.4f) / 0.6f), 50.0f + 140.0f * (t - 1.3f) / 1.2f, 217, 0, 0);
        return;
    case CS6_LINE: cs_lineup(); cs_words(); return;
    case CS6_BEST: cs_tight(CS_CL(CSW_MEOW, 0), 3, 1, 0, 0, 0, 1); break;
    case CS6_RACC: cs_corner(0, 26, 184, cs_hop(2)); cam = 40; break;
    case CS6_ACC:
        cs_tight(CS_CL(CSW_RACC, 0), 4, 0, t < 0.5f ? cs_jit() : 0, 0, 0, 1);
        cs_h = 240;
        cs_ransom(cs_loud(), t);
        return;
    case CS6_PIN: cs_pin6(); return;
    case CS6_HOG: {                                                   /* he walks up behind the raccoon, who does not turn round */
        cs_corner(1, 116, 178, t - 2.3f * fm_floorf(t / 2.3f) < 0.9f ? -2 * ((int32_t)(t * 3.2f) & 1) : 0);
        u = pl_min(1.0f, t / 1.6f);
        s = cs_warm(CS_CAST, CS_CL(CSW_HOG, t > 1.9f && t < 6.0f), 0, (int32_t)(-130.0f + 126.0f * u), 186 + (u < 1.0f ? pl_s(PL_PI * pl_frac(t / 0.26f)) > 0.6f ? -2 : 0 : cs_hop(1)), 2);
        if (u < 1.0f)
            cs_step(&s, t / 0.26f);
        else
            cs_draw(&s);
        cam = 40;
        break;
    }
    case CS6_SHEET: cs_sheet6(); return;
    default:
        if (t > 10.0f) {                                             /* black, and two lines in the lighthouse gold */
            float k = cs_ease((t - 10.0f) / 0.8f) * (1.0f - cs_ease((t - 14.0f) / 0.9f)), x = 50.0f + 140.0f * (t - 10.6f) / 2.2f;
            cs_h = 240;
            cs_beacon("ACT 2", k, x, 109, 0, 0);
            cs_beacon("A Test of Sorts", k, x - 30.0f, 139, 1, 0);
            return;
        }
        cs_star_t = t;
        cs_wide6(cs_hum() + 0.15f);
        cs_rain(0, 0, 0, 0);
        cs_rain(1, 0, 0, 0);
        cs_h = 240;
        cs_beacon("2 of 12", cs_ease((t - 4.6f) / 0.8f), 84.0f + 72.0f * (t - 5.6f) / 1.1f, 217, 0, 0);
        cs_fade(1.0f - cs_ease(t - 8.6f));
        return;
    }
    cs_dx = cs_dy = 0;
    cs_rain(1, 0, cam, cs_zk);
    cs_words();
}

/* ==== scene 7, The First Jam (scene7_v8.py) ==== */
/* The times below are the script's own clock, which stands still through the shot that was put in later (CS7_LOUD). */
#define CS7_SLOTS 21u                                             /* three medallions in */
PL_SUM float cs_T7(void) { return cs_shot > CS7_LOUD ? cs_T - 5.6f : cs_T; }
PL_SUM float cs_hum7(void) { return 0.36f + 0.06f * pl_s(cs_T7() * 2.8f); }
static float cs_hole7(void)                                       /* the hole grows while they play, in steps it never gives back, and breathes faster */
{
    float T = cs_T7(), fast = 1.0f + 2.2f * (cs_ease((T - 31.2f) / 6.0f) - cs_ease(T - 43.4f)) + 2.6f * (cs_ease((T - 69.0f) / 2.0f) - cs_ease((T - 73.4f) / 1.5f));
    return 1.28f + 0.06f * cs_ease((T - 31.2f) / 7.0f) + 0.08f * cs_ease((T - 38.2f) / 2.6f) + 0.14f * cs_ease((T - 69.3f) / 4.4f) - 0.03f * cs_ease((T - 73.4f) / 2.0f) + 0.035f * pl_s(T * 1.5f * fast);
}
static void cs_wide7(float li) { cs_wide5(li, CS7_SLOTS, 0.5f + 0.1f * pl_s(cs_T7() * 2.8f), cs_hole7(), 2); }
CS_FN int32_t cs_bob7(float p, float ph) { return pl_s(6.2831853f * (cs_T7() / p + ph)) > 0.3f ? -2 : 0; }      /* playing: each on their own beat */
CS_FN uint32_t cs_flex(void) { return pl_frac(cs_T7() * 0.8f) < 0.5f; }
CS_FN void cs_big7(uint32_t who, int32_t z, int32_t dy, int32_t jit, int32_t x0)      /* one of them, alone and close, on a dry night */
{
    static const uint8_t MID[2] = {92, 84};
    cs_sd v = cs_side_new(x0, 0);
    cs_sp s = cs_new(CS_CAST, who);
    cs_side(&v, 4, 100, 0, 0);
    s.z = (uint8_t)z;
    s.x = (int16_t)(120 - 48 * z + jit);
    s.y = (int16_t)(MID[z - 3] - 24 * z + dy);
    s.cold = s.rim = 1.0f;
    cs_draw(&s);
}
static int32_t cs_dy7;                                            /* how far the one being drawn has jumped */
CS_FN void cs_bird7(uint32_t k, int32_t x)                        /* one of the three birds, cut from their one picture and off their wire */
{
    static const uint8_t BX[4] = {0, 33, 62, 96};
    cs_sp s = cs_new(CS_CAST, CS_CL(CSW_BIRD, 0));
    s.cold = s.rim = 1.0f;
    s.fx = CSX_BIRDS;
    s.x0 = BX[k];
    s.x1 = BX[k + 1u];
    s.x = (int16_t)(x - 2 * (int32_t)(k ? BX[k] + 1u : cs_bbox(&s)[0]));
    s.y = (int16_t)(182 - 144 + cs_dy7);
    cs_draw(&s);
}
/* the band along the steps: who, where (the strip's dots), when they come in (1/20 s), how long their own beat is (1/100 s), and where in it they start (sevenths) */
enum { C7_MEOW, C7_GOAT, C7_DOG, C7_FISH, C7_HORSE, C7_VAN, C7_CRAB, C7_SIM, C7_BEAR, C7_SPK, C7_RACC, C7_HOG, C7_SNAIL, C7_N };
static const struct { uint8_t who, play; uint16_t x; uint8_t in, beat, ph; } CS_BAND[C7_N] = {
    {CS_CL(CSW_MEOW, 0), 1, 8, 7, 60, 5}, {CS_CL(CSW_GOAT, 0), 1, 58, 3, 30, 0}, {CS_CL(CSW_BIRD, 0), 0, 112, 34, 50, 0}, {CS_CL(CSW_BIRD, 0), 0, 140, 43, 70, 0},
    {CS_CL(CSW_BIRD, 0), 0, 166, 51, 43, 5}, {CS_CL(CSW_VAN, 0), 1, 206, 64, 46, 6}, {CS_CL(CSW_CRAB, 0), 0, 262, 83, 50, 5}, {CS_CL(CSW_SIM, 0), 1, 318, 101, 80, 6},
    {CS_CL(CSW_BEAR, 0), 0, 372, 119, 120, 0}, {CS_CL(CSW_SPK, 0), 1, 426, 136, 35, 0}, {CS_CL(CSW_RACC, 0), 0, 470, 151, 90, 1}, {CS_CL(CSW_HOG, 0), 0, 606, 255, 100, 0}, {CS_CL(CSW_SNAIL, 0), 0, 0, 255, 100, 0}};
CS_FN void cs_steps7(float cam, uint32_t who, float t, float snail)      /* the steps of the temple from dot `cam` on. who: which of them are there (bits); t: how long they have been playing, or below 0; snail: where he is */
{
    int32_t cd = (int32_t)(cam + 0.5f), k;
    cs_sd v = cs_side_new(200, 0);
    v.strip = 1;
    v.cam = cd;
    for (k = 0; k < C7_N; k++) {
        int32_t fx = (k == C7_SNAIL ? (int32_t)snail : CS_BAND[k].x) + 36 - cd;
        if (who >> k & 1u && fx > -60 && fx < 180)
            cs_foot(&v, fx, 24, 91);
    }
    cs_side(&v, 2, 0, 0, 0);
    for (k = 0; k < C7_N; k++) {
        uint32_t on = t * 20.0f >= (float)CS_BAND[k].in, w = CS_BAND[k].who;
        int32_t x = k == C7_SNAIL ? (int32_t)((snail - (float)cd) * 2.0f) : (CS_BAND[k].x - cd) * 2;
        cs_sp s;
        if (!(who >> k & 1u) || x <= -200 || x >= 244)
            continue;
        cs_dy7 = on ? cs_bob7(k == C7_VAN ? 0.4615f : (float)CS_BAND[k].beat * 0.01f, (float)CS_BAND[k].ph * (1.0f / 7.0f)) : 0;
        if (k >= C7_DOG && k <= C7_HORSE) {
            cs_bird7((uint32_t)(k - C7_DOG), x);
            continue;
        }
        on = on && CS_BAND[k].play && (k != C7_GOAT || cs_flex());
        s = k == C7_VAN ? cs_new(CS_VAN, on ? CSV_LAUGH : CSV_TALK) : cs_new(CS_CAST, w + on);
        s.cold = s.rim = 1.0f;
        cs_place(&s, x, 182 + cs_dy7);
        cs_draw(&s);
    }
}
CS_FN void cs_walk7(uint32_t c7, uint32_t who, int32_t off)       /* Meow walks up to one of them: him on the left, them beside him */
{
    cs_sp s;
    cs_steps7((float)(CS_BAND[c7].x - off), who, -1.0f, 0);
    s = cs_new(CS_CAST, CS_CL(CSW_MEOW, 0));
    s.cold = s.rim = 1.0f;
    cs_place(&s, 8, 182);
    cs_draw(&s);
}
CS_FN void cs_all7(float t)                                       /* the second jam, all at once, until the bolt comes down on the Key */
{
    static const int16_t P[8][4] = {{CSW_MEOW, 103, 147, 30}, {CSW_GOAT, -10, 193, 30}, {CSW_VAN, 16, 193, 46}, {CSW_BIRD, 40, 193, 43}, {CSW_BEAR, 64, 193, 120}, {CSW_CRAB, 150, 193, 50}, {CSW_SIM, 176, 193, 80}, {CSW_SPK, 204, 193, 35}};
    float f = t - 4.4f, li = f < 0.0f ? 0.36f + 0.30f * pl_abs(pl_s(t * 13.0f)) * (cs_i * 7u % 5u > 1u ? 1.0f : 0.2f) : f < 0.13f ? 0.95f : 0.36f * cs_ease((f - 0.9f) / 1.6f) + 0.06f;
    uint32_t i, on = f < 0.0f, worry = f > 0.45f;
    cs_zk = 0.0f;
    cs_wide7(li);
    cs_zk = cs_spark(f);
    cs_zs = 1;
    if (cs_zk > 0.02f)
        for (i = 0; i < 240u * CS_SH; i++)
            cs_px[i] = cs_zapped(cs_px[i]);
    if (!on && f < 1.6f) {
        cs_bolt(f, 118, 30, 121, 152, 5, 0);
        cs_hole();
        cs_bolt(f, 118, 30, 121, 152, 5, 1);
    }
    for (i = 0; i < 8u; i++) {
        uint32_t w = (uint32_t)P[i][0], up = on && w != CSW_BIRD && w != CSW_BEAR && w != CSW_CRAB && (w != CSW_GOAT || cs_flex());
        cs_sp s = w == CSW_VAN ? cs_new(CS_VAN, worry ? CSV_COOKED : on ? CSV_LAUGH : CSV_TALK) : w == CSW_CRAB && worry ? cs_new(CS_CRABF, CSF_WORRY) : cs_new(CS_CAST, CS_CL(w, w == CSW_SIM || w == CSW_SPK ? 0u : up));
        s.cold = s.rim = 1.0f;
        if (cs_zk > 0.08f)                                           /* (only while it shows: that light is worked out dot by dot) */
            s.fx = CSX_ZAP;
        s.z = 1;
        cs_place(&s, P[i][1], P[i][2] + (on ? cs_bob7((float)P[i][3] * 0.01f, 0) : 0));
        cs_draw(&s);
    }
}
CS_FN void cs_glass7(int32_t x)                                   /* the raccoon beside the Key, his magnifying glass up */
{
    cs_sp s = cs_new(CS_EASEL, 1);
    s.cold = s.rim = 1.0f;
    cs_place(&s, x, CS_FEET * 2);
    cs_draw(&s);
}
/* the side of the Key through the glass */
PL_SUM int32_t cs_sock(uint32_t j, uint32_t row) { static const int8_t U[12] = {0, 2, 4, 6, 8, 10, 12, 1, 3, 7, 9, 11}; return row ? j < 7u ? 71 : 60 : 24 + U[j] * 13 / 2; }      /* a slot's middle, in the view's dots */
CS_FN void cs_coins7(int32_t z)                                   /* the three medallions in their slots, z times the view's dots */
{
    uint32_t j;
    for (j = 0; j < 5u; j += 2u) {
        float x = (float)(cs_sock(j, 0) * z), y = (float)(71 * z), r = (float)z;
        cs_oval(x, y, 4.0f * r, 4.0f * r, CSH(255, 206, 84), 256);
        cs_oval(x - r, y - r, 2.0f * r, 2.0f * r, CSH(255, 232, 150), 256);
    }
}
CS_FN void cs_ghost7(uint32_t n, int32_t cx, int32_t cy, float k)   /* a faint face in an empty slot: whose medallion it waits for */
{
    static const uint8_t F[3][6] = {{CS_CL(CSW_BEAR, 0), 18, 0, 59, 30, 20}, {CS_CL(CSW_HOG, 0), 15, 0, 65, 30, 20}, {CS_CL(CSW_MEOW, 0), 27, 0, 42, 30, 24}};
    const uint8_t *f = F[n];
    cs_sp s = cs_new(CS_CAST, f[0]);
    int32_t i, j;
    for (j = 0; j < f[5] * 2; j++) {
        uint32_t *p = cs_line(cy - f[5] + j + cs_dy);
        for (i = 0; p && i < 60; i++) {
            uint32_t c = cs_src(&s, f[1] + (2 * (i / 2) + 1) * f[3] / 60, (2 * (j / 2) + 1) * f[3] / 60), m;
            int32_t x = cx - 30 + i + cs_dx;
            if (c == CS_CLEAR || (uint32_t)x >= 240u)
                continue;
            m = c >> 16 > (c >> 8 & 255u) ? c >> 16 : c >> 8 & 255u;
            m = m > (c & 255u) ? m : c & 255u;
            p[x] = cs_mix(p[x], CSH(255, 200, 120), (0.35f + 0.6f * (float)m * (1.0f / 255.0f)) * k);
        }
    }
}
CS_FN void cs_lens(float t)                                       /* his glass slides from slot to slot; each step is one turn of its rim, like a knob. Inside it, twice the size */
{
    static const uint8_t AT[5][2] = {{6, 1}, {36, 3}, {66, 5}, {96, 6}, {114, 10}};
    static const float R = 58.0f;
    float px = (float)(2 * cs_sock(1, 0)), py = 142.0f, turn = 0.0f, u, w, a;
    int32_t j, x, k, in[CS_SH][2];
    uint32_t *keep = (uint32_t *)(void *)cs_out[0], n = 0, any = 0;      /* (the strip's middle: this strip's picture goes to the held one) */
    cs_sd v = cs_side_new(6, 0.36f);
    for (k = 1; k < 5; k++) {
        u = cs_ease((t - (float)AT[k][0] * 0.1f + 0.5f) * 2.0f);
        px += (float)(2 * (cs_sock(AT[k][1], 0) - cs_sock(AT[k - 1][1], 0))) * u;
        py += (float)(2 * (cs_sock(AT[k][1], 1) - cs_sock(AT[k - 1][1], 1))) * u;
        turn += u * (PL_PI / 6.0f);
    }
    for (j = 0; j < CS_SH; j++) {
        w = (float)(cs_y0 + j) - py;
        w = R * R - w * w;
        w = w > 0.0f ? pl_sqrt(w) : -1.0f;
        in[j][0] = w < 0.0f ? 0 : (int32_t)pl_max(0.0f, px - w + 0.5f);
        in[j][1] = w < 0.0f ? -1 : (int32_t)pl_min(239.0f, px + w);
        any |= w >= 0.0f;
    }
    if (any) {
        cs_side(&v, 4, (int32_t)px, (int32_t)py, 0);
        cs_dx = -(int32_t)px;
        cs_dy = -(int32_t)py;
        cs_coins7(4);
        for (k = 0; k < 3; k++) {
            float f = cs_ease((t - (float)AT[k][0] * 0.1f - 0.2f) / 0.8f);
            if (f > 0.0f) {
                x = cs_sock(AT[k][1], 0) * 4;
                cs_glow((float)x, 284, 26, 0.35f * f, CSH(255, 190, 84));
                cs_ghost7((uint32_t)k, x, 284, f);
            }
        }
        cs_dx = cs_dy = 0;
        for (j = 0; j < CS_SH; j++)
            for (x = in[j][0]; x <= in[j][1]; x++)
                keep[n++] = cs_px[j * 240 + x];
    }
    cs_side(&v, 2, 0, 0, 0);
    cs_coins7(2);
    for (j = 0; j < 240 * CS_SH; j++)
        cs_px[j] = cs_mix_i(0, cs_px[j], 141);
    for (n = 0, j = 0; j < CS_SH; j++)
        for (x = in[j][0]; x <= in[j][1]; x++)
            cs_px[j * 240 + x] = keep[n++];
    for (j = cs_y0; j < cs_y0 + CS_SH; j++) {                        /* its rim: dark outside, brass inside */
        uint32_t *p = cs_line(j);
        for (x = 0; p && x < 240; x++) {
            w = pl_sqrt_i(((float)x - px) * ((float)x - px) + ((float)j - py) * ((float)j - py)) - R;
            if (w > -1.0f && w < 5.5f)
                p[x] = w < 3.3f ? CSH(176, 124, 52) : CSH(40, 26, 12);
        }
    }
    for (k = 0; k < 16; k++) {
        a = turn + (float)k * (PL_PI / 8.0f);
        cs_seg(px + (R + 1.0f) * pl_c0s(a), py + (R + 1.0f) * pl_s(a), px + (R + 4.0f) * pl_c0s(a), py + (R + 4.0f) * pl_s(a), 2, CSH(90, 58, 20), 256);
    }
    for (k = 0; k < 7; k++) {                                        /* and a glint */
        a = 3.4907f + (float)k * 0.1247f;
        cs_seg(px + (R - 9.0f) * pl_c0s(a), py + (R - 9.0f) * pl_s(a), px + (R - 9.0f) * pl_c0s(a + 0.1247f), py + (R - 9.0f) * pl_s(a + 0.1247f), 2, CSH(230, 240, 255), 256);
    }
}
CS_FN void cs_scene7(void)
{
    float t = cs_t, u;
    cs_sd v;
    cs_sp s;
    switch (cs_shot) {
    case CS7_OPEN: cs_wide7(cs_hum7()); break;
    case CS7_BEAR:
        v = cs_side_new(62, 0);
        cs_foot(&v, 44, 22, CS_FEET);
        cs_side(&v, 2, 0, 0, 0);
        s = cs_warm(CS_CAST, CS_CL(CSW_BEAR, 0), 0, 74, CS_FEET * 2, 2);
        cs_draw(&s);
        break;
    case CS7_MEOW: cs_big7(CS_CL(CSW_MEOW, 0), 3, t >= 2.99f && t < 3.99f ? -3 : 0, 0, -60); break;      /* he lifts his chin while he drags out MY */
    case CS7_COUNT: case CS7_COUNT2: {                                /* he counts in, at twice the speed, flexing on every number */
        uint32_t p = pl_frac(t * 1.6f) < 0.5f;
        cs_big7(CS_CL(CSW_GOAT, p), 3, p ? -2 : 0, t < 1.2f ? cs_jit() : 0, -60);
        break;
    }
    case CS7_JAM1:                                                    /* the camera holds on Meow, walks along the band as each one joins, then goes on to the one at the end, who was not asked */
        cs_steps7(t < 1.0f ? 0.0f : t < 8.2f ? 440.0f * (t - 1.0f) / 7.2f : 440.0f + 136.0f * cs_ease(t - 8.2f), (1u << C7_SNAIL) - 1u, t, 0);
        break;
    case CS7_VOID1:                                                   /* meanwhile, above them: the hole drinks the noise, swells, and answers */
        u = cs_ease(t / 4.4f);
        cs_view((float)(int32_t)(60.5f + 8.0f * u), (float)(int32_t)(0.5f + 4.0f * u), 0);
        cs_vs = (120.0f - 16.0f * u) * (1.0f / 240.0f);
        CS_ONCE {
            cs_make_wide(1, 1, 1, 2);
            cs_hole_make(cs_T, cs_hole7(), 1);
        }
        cs_wide_strip();
        cs_bolt(t - 2.6f, 124, 40, 98, 190, 7, 0);
        cs_hole();
        cs_bolt(t - 2.6f, 124, 40, 98, 190, 7, 1);
        cs_view(0, 0, 1);
        break;
    case CS7_STOP:                                                    /* he yells over all of them */
        if (t < 0.5f)
            cs_big7(CS_CL(CSW_MEOW, 0), 3, cs_bob7(0.6f, 0), 0, -60);
        else
            cs_big7(CS_CL(CSW_MEOW, 1), 4, t < 1.5f ? -4 : 0, t < 1.5f ? 2 * cs_jit() : 0, -60);
        break;
    case CS7_FLAT: cs_walk7(C7_BEAR, 1u << C7_BEAR, 48); break;
    case CS7_SHARP: cs_walk7(C7_VAN, 1u << C7_VAN, 48); break;
    case CS7_LOUD: cs_walk7(C7_CRAB, 1u << C7_CRAB, 48); break;
    case CS7_BIRDS: cs_walk7(C7_DOG, 1u << C7_DOG | 1u << C7_FISH | 1u << C7_HORSE, 42); break;
    case CS7_DIG:
        v = cs_side_new(62, 0);
        cs_side(&v, 2, 0, 0, 0);
        s = cs_new(CS_DOG, t > 1.03f && t < 1.7f ? DOG_WORRY : DOG_LISTEN);
        s.z = 3;
        s.x = 40;
        s.y = 8;
        s.cold = s.rim = 1.0f;
        cs_draw(&s);
        break;
    case CS7_JAM2: cs_all7(t); break;
    case CS7_SNAIL: cs_steps7(596, 3u << C7_HOG, -1.0f, 736.0f - 66.0f * cs_ease(t / 7.4f)); break;      /* the snail arrives as it ends */
    case CS7_RACC: case CS7_HOG:
        v = cs_side_new(100, cs_hum7());
        cs_side(&v, 2, 0, 0, 0);
        if (cs_shot == CS7_HOG) {                                    /* he walks up behind the raccoon, who does not turn round */
            s = cs_warm(CS_CAST, CS_CL(CSW_HOG, 0), 0, (int32_t)(-150.0f + 130.0f * cs_ease(t / 1.8f)), CS_FEET * 2 - 4 - (t < 1.8f && pl_s(PL_PI * pl_frac(t / 0.26f)) > 0.6f ? 2 : 0), 2);
            cs_draw(&s);
        }
        cs_glass7(cs_shot == CS7_HOG ? 96 : 78);
        break;
    case CS7_LENS: cs_lens(t); break;
    case CS7_WIPED: cs_big7(CS_CL(CSW_RACC, 0), 4, 0, t < 1.6f ? cs_jit() : 0, -30); break;
    default:
        cs_wide7(cs_hum7() + 0.08f);
        cs_h = 240;
        cs_beacon("3 of 12", cs_ease((t - 2.6f) / 0.8f), 60.0f + 120.0f * (t - 3.4f) / 1.1f, 217, 0, 0);
        cs_fade(1.0f - cs_ease(t - 6.8f));
        return;
    }
    cs_dx = cs_dy = 0;
    cs_h = 240;
    cs_rect(0, 194, 239, 239, 0, 256);                               /* (the flash stays out of the captions' bar) */
    cs_words();
}

/* ==== scene 3, The Silence ==== */
enum { CSR_STAGE, CSR_PEAKS, CSR_OFFICE, CSR_DESK, CSR_TRACK, CSR_STREAM, CSR_WIRE, CSR_LAKE };
CS_FN void cs_at_home(uint32_t room, uint32_t idx, int32_t x, int32_t y, int32_t dy, float gray)      /* one of them in their own room, both at twice their size; gray: 0 in colour, 1 in the Silence's light, between: on the way (who) */
{
    cs_sp s = cs_new(CS_CAST, idx);
    uint32_t k;
    int32_t i;
    cs_room_strip(room, gray >= 1.0f, gray, 2, 0, 0);
#define TONE(r, g, b) cs_tone(CSH(r, g, b), gray >= 1.0f, gray)
    if (room == CSR_LAKE)
        for (i = 0; i < 7; i++) {
            int32_t q = (i * 37 + (int32_t)(cs_t * 5.0f)) % 112;
            if (!(i >= 5 && q > 26))                                 /* (not over the jetty) */
                cs_rect2(q, 56 + i * 6, q + 7, 56 + i * 6, TONE(86, 132, 166));
        }
    if (room == CSR_STREAM) {
        static const uint32_t D[4] = {CSH(236, 120, 120), CSH(120, 210, 160), CSH(130, 170, 240), CSH(240, 200, 100)};
        int32_t n = 3 + (cs_t > 2.6f ? (int32_t)((cs_t - 2.6f) / 0.16f) : 0);
        for (i = 0; i < n && i < 9; i++) {
            k = (uint32_t)(n - 1 - i);
            cs_rect2(83, 69 - i * 7, 86, 72 - i * 7, cs_tone(D[k & 3u], 1, 0));
            cs_rect2(89, 70 - i * 7, 91 + (int32_t)(k * 37u % 21u), 71 - i * 7, TONE(214, 208, 232));
        }
    }
#undef TONE
    s.cold = gray;
    s.rim = gray >= 1.0f ? 1.0f : 0.0f;
    s.x = (int16_t)(x * 2);
    s.y = (int16_t)(y * 2 + dy);
    cs_draw(&s);
}
PL_SUM int32_t cs_bob(void) { return 2 * ((int32_t)(cs_t * 2.0f) & 1); }
CS_FN void cs_bear3(float t, float ex, float ey)                 /* the bear at his lake; his float's line ends at ex, ey (bear in board.py) */
{
    int32_t i;
    float was = cs_t;
    cs_t = t;
    cs_at_home(CSR_LAKE, CS_CL(CSW_BEAR, 0), 30, 14, 0, 0);
    cs_t = was;
    for (i = 0; i < 12; i++) {
        float a = (float)i * (1.0f / 12.0f), b = (float)(i + 1) * (1.0f / 12.0f);
        cs_seg(2.0f * (50.0f + (ex - 50.0f) * a), 2.0f * (16.0f + (ey - 16.0f) * a - 9.0f * pl_s(PL_PI * a)), 2.0f * (50.0f + (ex - 50.0f) * b), 2.0f * (16.0f + (ey - 16.0f) * b - 9.0f * pl_s(PL_PI * b)), 2, CSH(238, 238, 230), 256);
    }
    cs_rect2((int32_t)ex - 1, (int32_t)ey - 1, (int32_t)ex + 1, (int32_t)ey + 1, CSH(220, 60, 50));
}
CS_FN void cs_simone(float t, uint32_t talk, uint32_t seer)      /* her own starry room from the game */
{
    int32_t i, x, y;
    cs_sp s = cs_new(CS_CAST, CS_CL(CSW_SIM, seer));
    cs_fill(CSH(22, 10, 40));
    for (i = 0; i < 18; i++) {
        x = (i * 53 + 17) % 236;
        y = (i * 37 + 9) % 184;
        if (((int32_t)(t / 0.26f) + i) % 6)
            cs_rect(x, y, x + 1, y + 1, CSH(120, 100, 170), 256);
    }
    s.x = 24;
    s.y = (int16_t)(26 + (talk ? -2 * (int32_t)(2.0f * pl_abs(pl_s(t * 9.0f))) : (int32_t)(t * 2.0f) & 1 ? 2 : 0));
    cs_draw(&s);
}
CS_FN void cs_bar(void)                                          /* nothing of the picture on the words' bar */
{
    int32_t j, x;
    for (j = cs_y0; j < cs_y0 + CS_SH; j++)
        for (x = 0; x < 240 && j >= 194; x++)
            cs_px[(j - cs_y0) * 240 + x] = 0;
}
/* how Van and Diggie move (act12.py): offsets right and up, in the shot's own dots */
enum { CSM_BOP, CSM_SLEEP, CSM_WOOZY, CSM_LAUGH, CSM_SHAKE, CSM_NOD, CSM_NONE };
PL_SUM float cs_sp1(float t, float p) { return pl_s(6.2831853f * pl_frac(t / p)); }
PL_SUM int32_t cs_near(float x) { return cs_int(x + 0.5f); }
CS_FN void cs_vanmove(float t, uint32_t say, uint32_t mood, int32_t *x, int32_t *y)
{
    const float BEAT = 0.4615f;
    *x = *y = 0;
    if (mood == CSM_SLEEP)
        *y = cs_near(0.9f + 0.9f * cs_sp1(t, 3.4f));
    else if (mood == CSM_WOOZY) {
        *x = cs_near(2.4f * cs_sp1(t, 2.6f));
        *y = cs_near(0.6f * cs_sp1(t, 1.3f)) - 1;
    } else if (mood == CSM_LAUGH)
        *y = t > 1.3f && t < 2.9f ? -2 * ((int32_t)(t * 7.5f) & 1) : t >= 2.9f && t < 3.9f ? -((int32_t)(t * 5.0f) & 1) : 0;
    else if (say) {
        *x = cs_near(1.6f * cs_sp1(t, 1.15f));
        *y = cs_near(3.0f * pl_abs(cs_sp1(t, 0.92f))) - 2;
    } else
        *y = pl_frac(t / BEAT) < 0.45f ? -1 : 0;
}
CS_FN void cs_dogmove(float t, uint32_t say, uint32_t mood, int32_t *x, int32_t *y)
{
    *x = 0;
    if (mood == CSM_SHAKE && t < 1.0f) {
        *x = cs_i & 1u ? 1 : -1;
        *y = 0;
    } else if (mood == CSM_NOD) {
        float k = t - 2.6f * fm_floorf(t / 2.6f);
        *y = -cs_near(pl_min(4.0f, t * 0.55f) + (k < 1.8f ? 1.5f * pl_s(pl_min(1.0f, k / 1.6f) * PL_PI * 0.5f) : 0.0f));
    } else if (say)
        *y = pl_frac(t / 0.27f) < 0.48f;
    else
        *y = cs_sp1(t, 3.2f) > 0.55f ? -1 : 0;
}
CS_FN void cs_van3(uint32_t kind, uint32_t idx, int32_t ox, int32_t oy, float cold, float dim, float gray)      /* Van, close, in his room (vancu) */
{
    cs_sp s = cs_new(kind, idx);
    cs_van_room(3, 156, 40, dim, 0, cold > 0.0f, gray);
    s.z = 3;
    s.x = (int16_t)(-24 + ox * 3);
    s.y = (int16_t)(20 - oy * 3);
    s.flip = 1;
    s.cold = s.rim = cold;
    cs_draw(&s);
}
CS_FN void cs_bust(uint32_t pose, int32_t z, int32_t x, int32_t y, float cold)      /* Diggie from the chest up, facing Van; her coat runs on below */
{
    cs_sp s = cs_new(CS_COAT, pose);
    s.z = (uint8_t)z;
    s.x = (int16_t)x;
    s.y = (int16_t)y;
    s.flip = pose != DOG_LISTEN;
    s.cold = s.rim = cold;
    cs_draw(&s);
}
CS_FN void cs_dog3(uint32_t pose, int32_t ox, int32_t oy, float cold, float dim)      /* Diggie, close, in Van's room (dogcu) */
{
    cs_van_room(3, 92, 20, dim, 1, cold > 0.0f, 0);
    cs_bust(pose, 3, 36 + ox * 3, 2 - oy * 3, cold);
}
CS_FN void cs_crab3(float p, uint32_t face, float rim, int32_t dy, float eat, uint32_t close)      /* the crab on his gray beach (world in crab6.py) */
{
    cs_sp c = cs_new(CS_CRABF, face);
    if (close)
        cs_beach(p, 1, eat, 66, 56, 2, 0);
    else
        cs_beach(p, 1, eat, 0, 0, 1, 0);
    c.z = close ? 2 : 1;
    c.x = close ? -38 : 47;
    c.y = (int16_t)(close ? (108 + dy - 56) * 2 : 108 + dy);
    c.cold = 1.0f;
    c.rim = rim;
    cs_draw(&c);
}
CS_FN void cs_scene3(void)
{
    float t = cs_t, u, k, g;
    int32_t x, y, h = cs_tk ? cs_hop2(2) : cs_bob();
    uint32_t two = cs_card < 0 ? 0u : (uint32_t)cs_card;
    while (two + 1u < cs_nsaid && cs_said[two + 1u].shot == cs_shot)
        two++;
    two = cs_card >= 0 && t * 100.0f >= (float)cs_said[two].at - 20.0f;      /* the last line has (nearly) begun */
    cs_sp s;
    g = cs_ease((cs_T - 34.6f) / 6.6f);                              /* static and gray rise across the cuts, until everything stops at 41.2 */
    switch (cs_shot) {
    case CS3_CRAB: case CS3_FREEZE:
        if (cs_shot == CS3_FREEZE && t >= 1.2f) {                    /* two seconds of true silence */
            cs_crab3(0, CSF_SHUT, 1, 0, 0, 0);
            break;
        }
        u = cs_shot == CS3_CRAB ? t * 0.6f : 5.1f;
        cs_beach(u, 0, 0, 0, 0, 1, 0);
        s = cs_new(CS_CAST, CS_CL(CSW_CRAB, 0));
        s.z = 1;
        s.x = (int16_t)(26.0f + u * 4.0f);
        s.y = (int16_t)(108 - ((int32_t)(u * 3.3f) & 1));
        cs_draw(&s);
        if (cs_shot == CS3_FREEZE) {
            cs_gray(0.95f);
            cs_gray(0.6f);
            cs_static(0.65f + 0.21f * t);
        }
        break;
    case CS3_BEAR:                                                    /* the float flies out, lands, and bobs */
        u = pl_cl((t - 0.6f) / 0.9f);
        if (u < 1.0f)
            cs_bear3(t, (float)(int32_t)(46.0f - 34.0f * u), (float)(int32_t)(20.0f + 46.0f * u - 26.0f * pl_s(PL_PI * u)));
        else
            cs_bear3(t, 12, (float)(66 + ((int32_t)(t * 2.5f) & 1)));
        break;
    case CS3_MEOW: cs_at_home(CSR_STAGE, CS_CL(CSW_MEOW, 1), 12, 18, -2 * (int32_t)(2.0f * pl_abs(pl_s(t * 4.0f))), 0); break;
    case CS3_GOAT: cs_at_home(CSR_PEAKS, CS_CL(CSW_GOAT, 0), 12, 16, -2 * (int32_t)(4.0f * pl_abs(pl_s(t * 5.2f))), 0); break;
    case CS3_RACC: cs_at_home(CSR_OFFICE, CS_CL(CSW_RACC, 0), 14, 16, h, 0); break;
    case CS3_VAN: cs_vanmove(t, 0, CSM_BOP, &x, &y); cs_van3(CS_VAN, CSV_SNACK, x, y, 0, 0.10f, 0); break;
    case CS3_SIM1: cs_simone(t, cs_tk, t > 0.3f); break;
    case CS3_SIM2: cs_simone(t + 5.0f, cs_tk, t < 3.65f); break;
    case CS3_DIG: cs_dog3(t > 0.55f ? DOG_LISTEN : DOG_IDLE, 0, t > 0.55f && t < 0.75f, 0, 0.10f); cs_static(0.12f * cs_ease(t / 2.4f)); break;
    case CS3_BEAR2:                                                   /* his line hangs in mid-air */
        u = 0.62f * pl_pow(cs_ease(t / 1.7f), 0.6f);
        cs_bear3(3, (float)(int32_t)(46.0f - 34.0f * u), (float)(int32_t)(20.0f + 46.0f * u - 26.0f * pl_s(PL_PI * u)));
        cs_gray(fm_floorf(g * 4.0f + 0.5f) * 0.125f);
        cs_static(0.15f + 0.4f * g);
        break;
    case CS3_MEOW2: cs_at_home(CSR_STAGE, CS_CL(CSW_MEOW, 1), 12, 18, 0, fm_floorf(g * 4.0f + 0.5f) * 0.2f); cs_static(0.15f + 0.45f * g); break;
    case CS3_VAN2: cs_van3(CS_VAN, CSV_SNACK, 0, -1, 0, 0.10f, 0); cs_gray(fm_floorf(g * 4.0f + 0.5f) * 0.2f); cs_static(0.15f + 0.45f * g); break;
    case CS3_SIM3: cs_simone(9, 0, 0); cs_gray(fm_floorf(g * 4.0f + 0.5f) * 0.2f); cs_static(0.15f + 0.5f * g); break;
    case CS3_MEOW3:
        if (t < 3.6f) {
            cs_at_home(CSR_STAGE, CS_CL(CSW_MEOW, t < 0.45f), 12, 18, t < 0.45f ? 0 : h, 1);
            break;
        }
        x = 120 + (t < 4.9f ? 4 * ((int32_t)((t - 3.6f) * 15.0f) & 1 ? 1 : -1) : 0);                   /* the hiss, close: he shakes with it */
        cs_room_strip(CSR_STAGE, 1, 0, 4, x, 52);
        s = cs_new(CS_CAST, CS_CL(CSW_MEOW, 0));
        s.z = 4;
        s.x = (int16_t)(48 - x);
        s.y = 20;
        s.cold = s.rim = 1.0f;
        cs_draw(&s);
        break;
    case CS3_GOAT3: cs_at_home(CSR_PEAKS, CS_CL(CSW_GOAT, 0), 12, 16, h, 1); break;
    case CS3_BEAR3: cs_at_home(CSR_LAKE, CS_CL(CSW_BEAR, two), two ? 28 : 30, two ? 17 : 14, h, 1); break;
    case CS3_RACC3: cs_at_home(CSR_OFFICE, CS_CL(CSW_RACC, t >= 1.1f), 14, 16, h, 1); break;
    case CS3_RANT: {                                                  /* his rant: ransom notes, and three outbursts */
        int32_t i = (int32_t)(t * 15.0f), a = 2 + (int32_t)(5.0f * t / 11.0f + 0.5f);
        const char *l = cs_loud();
        u = t - (float)cs_said[cs_card].card * 0.01f;
        cs_h = 240;
        if (cs_said[cs_card].card == 0u || cs_said[cs_card].card == 550u || cs_said[cs_card].card == 840u) {
            cs_smash(u, l, (float)cs_said[cs_card].card * 0.01f);
            return;
        }
        x = 92 + a * ((i & 1) * 2 - 1);
        y = 74 + a / 2 * ((i / 2 & 1) * 2 - 1);
        cs_room_strip(CSR_OFFICE, 1, 0, 4, x, y);
        s = cs_new(CS_CAST, CS_CL(CSW_RACC, 1));
        s.z = 3;
        s.x = (int16_t)(72 - x);
        s.y = (int16_t)(60 - y);
        s.cold = s.rim = 1.0f;
        cs_draw(&s);
        cs_ransom(l, u);
        return;
    }
    case CS3_HOG3: cs_at_home(CSR_DESK, CS_CL(CSW_HOG, two), 8, 14, h / 4 * 2, 1); break;
    case CS3_BIRDS3: case CS3_BIRDS4: {
        static const uint8_t BX[4] = {0, 33, 62, 96};
        static const uint16_t BN[3] = {CS_NAME('D', 'o'), CS_NAME('F', 'i'), CS_NAME('H', 'o')};
        uint32_t i, woof = cs_shot == CS3_BIRDS4 && t >= 2.2f;
        cs_room_strip(CSR_WIRE, 1, 0, 2, 0, 0);
        cs_rect(0, 146, 239, 149, CSH(4, 5, 14), 256);
        for (i = 0; i < 3u; i++) {
            s = cs_new(CS_CAST, CS_CL(CSW_BIRD, 0));
            s.cold = s.rim = 1.0f;
            s.fx = CSX_BIRDS;
            s.x0 = BX[i];
            s.x1 = BX[i + 1u];
            s.x = 24;
            s.y = (int16_t)(14 + (woof ? i == 0u && t < 3.8f ? 2 : 0 : cs_who == BN[i] ? cs_hop2(2) : 0));      /* on his woof the dog sinks instead of hopping */
            cs_draw(&s);
        }
        break;
    }
    case CS3_SNAIL3: cs_at_home(CSR_TRACK, CS_CL(CSW_SNAIL, 1), -6 + (int32_t)(t * 3.0f), 18, 0, 1); break;      /* flat out, and barely moving */
    case CS3_SPK3: cs_at_home(CSR_STREAM, CS_CL(CSW_SPK, 0), -8, 16, h, 1); break;
    case CS3_DIG3: cs_dog3(two ? DOG_WORRY : DOG_LISTEN, 0, h < 0, 1, 0.10f); break;
    case CS3_VAN3: cs_vanmove(t, cs_tk, CSM_BOP, &x, &y); cs_van3(CS_GRAYDOG, 0, x, y, 1, 0.10f, 0); break;
    case CS3_WIDE1:
        k = pl_pow(pl_cl((t - 1.3f) / 0.85f), 1.8f);
        cs_crab3(t, t < 2.75f ? CSF_SHUT : t < 3.25f ? CSF_OPEN : CSF_HOLE, pl_max(0.0f, 1.0f - 1.15f * k), t >= 2.75f && t < 2.87f ? -1 : 0, k, 0);
        break;
    case CS3_SEE: cs_crab3(4.6f + t, t > 3.05f && t < 3.2f ? CSF_OPEN : CSF_HOLE, 0, cs_tk ? -(int32_t)(1.5f * pl_abs(pl_s(t * 11.0f)) + 0.5f) : 0, 1, 1); break;
    case CS3_CHOOSE: cs_crab3(11.8f + t, t < 0.9f ? CSF_LIDS : CSF_SHUT, 0, -cs_near(2.0f * pl_s(PL_PI * pl_cl((t - 0.4f) / 1.1f))) + (cs_tk ? -(int32_t)(3.0f * pl_abs(pl_s(t * 11.0f))) : 0), 1, 0); break;
    case CS3_FAIR: cs_crab3(18.6f + t, t > 2.8f && t < 5.0f ? CSF_PEEK : CSF_SHUT, 0, cs_tk ? -(int32_t)(1.5f * pl_abs(pl_s(t * 11.0f)) + 0.5f) : 0, 1, 1); break;
    case CS3_FAIR2: cs_crab3(24.2f + t, CSF_SHUT, 0, cs_tk ? -(int32_t)(1.5f * pl_abs(pl_s(t * 11.0f)) + 0.5f) : 0, 1, 1); break;
    case CS3_SIM4: {                                                  /* Simone, still in the dark: only her ball has light of its own, and it goes when she forgets */
        static const uint8_t R[3][4] = {{64, 14, 13, 40}, {46, 22, 21, 54}, {30, 36, 34, 72}};
        uint32_t up = t > 0.3f && t < 4.1f;
        float gl = up ? pl_min(1.0f, (t - 0.3f) / 0.4f) : t >= 4.1f ? pl_max(0.0f, 1.0f - (t - 4.1f) / 0.45f) : 0.0f;
        int32_t i;
        gl = fm_floorf(gl * 4.0f + 0.5f) * 0.25f * (1.0f + 0.07f * pl_s(t * 5.0f));
        cs_fill(CSH(8, 7, 28));
        for (i = 0; i < 3 && gl > 0.1f; i++) {
            float q = (float)R[i][0] * pl_min(1.0f, gl);
            cs_oval(120, 44, q, q, CSH(R[i][1], R[i][2], R[i][3]), 256);
        }
        for (i = 0; i < 18; i++) {
            x = (i * 53 + 17) % 236;
            y = (i * 37 + 9) % 184;
            if (((int32_t)((t + 12.0f) / 0.26f) + i) % 6)
                cs_rect(x, y, x + 1, y + 1, CSH(44, 56, 120), 256);
        }
        s = cs_new(CS_CAST, CS_CL(CSW_SIM, up));
        s.x = 24;
        s.y = (int16_t)(26 + h);
        s.fx = CSX_BALL;
        s.k = pl_min(1.0f, gl);
        cs_draw(&s);
        break;
    }
    case CS3_HOLE:                                                    /* the slow push into it, over the beach, still dark */
        k = pl_max(0.0f, (t - 0.8f) / 5.8f);
        k = k * k * (0.4f + 0.6f * k);
        u = fm_expf(1.6094f * k);
        g = pl_min(1.0f, 2.2f * k);
        {
            float vx = (float)CS_HX - ((float)CS_HX + (120.0f - (float)CS_HX) * g) / u, vy = (float)CS_HY - ((float)CS_HY + (97.0f - (float)CS_HY) * g) / u;
            cs_beach(27.8f + t, 1, 1, vx, vy, pl_max(u, 1.0001f), 0);
            s = cs_new(CS_CRABF, CSF_SHUT);
            s.cold = 1.0f;
            cs_draw_at(&s, (47.0f - vx) * u, (108.0f - vy) * u, u);
        }
        break;
    default: break;                                                   /* black */
    }
    cs_bar();
    cs_words();
}

/* ==== scene 2, The skip ==== */
CS_FN void cs_pair2(uint32_t vp, uint32_t dp, float dim, int32_t vx, int32_t vy, int32_t dx, int32_t dy, uint32_t dog)      /* Van and Diggie in his room (pair) */
{
    cs_sp s = cs_new(CS_VAN, vp);
    cs_van_room(2, 120, 18, dim, 1, 0, 0);
    s.x = (int16_t)((vp == CSV_ASLEEP ? 60 : 74) + vx * 2);
    s.y = (int16_t)((vp == CSV_ASLEEP ? 72 : 82) - vy * 2);
    s.flip = vp != CSV_ASLEEP;
    cs_draw(&s);
    if (dog)
        cs_bust(dp, 2, dx * 2, 66 - dy * 2, 0);
}
CS_FN void cs_wide2(void)                                        /* the whole room, Van by his beanbag */
{
    cs_sp s = cs_new(CS_VAN, CSV_SNACK);
    cs_van_room(1, 0, 0, 0.2f, 0, 0, 0);
    cs_oval(167, 131, 29, 6, CSH(44, 32, 42), 256);
    s.z = 1;
    s.x = 118;
    s.y = 66;
    s.flip = 1;
    cs_draw(&s);
}
#define CS_FROZEN 0x40000000u                                    /* the kept view is the frozen gray room */
CS_FN void cs_freeze(void)                                       /* the room and Van without Diggie, in gray, kept to be bent */
{
    int32_t was = cs_y0, y, x;
    if (cs_back_id == CS_FROZEN)
        return;
    cs_back_id = CS_FROZEN;
    for (cs_y0 = 0; cs_y0 < 194; cs_y0 += CS_SH) {
        cs_pair2(CSV_SNACK, 0, 0.42f, 0, 0, 0, 0, 0);
        for (y = cs_y0; y < cs_y0 + CS_SH && y < 194; y++)
            for (x = 0; x < 240; x++) {
                uint32_t c = cs_px[(y - cs_y0) * 240 + x], l = ((c >> 16) * 77u + (c >> 8 & 255u) * 150u + (c & 255u) * 29u) * 295u >> 16;
                cs_keep(y)[x] = (uint16_t)(l > 255u ? 255u : l);     /* (a brightness, not a colour) */
            }
        pl_poll();
    }
    cs_y0 = was;
}
PL_IN int32_t cs_fold(float q, int32_t n) { int32_t v = (int32_t)(q + 64.0f * (float)n) % (2 * n); return v >= n ? 2 * n - 1 - v : v; }      /* (folded back at the edges, so it never runs out) */
/* the skip (bend in warp26.py): the frozen room tips over like a Mode 7 floor, ripples and turns, and the dust from the prologue's first seconds shows through behind it. Each row is one depth.
 * tilt in radians; rip the ripple's size; more: how much dust. Seen larger (zb) round (54, 113) with that point at fx, fy: the last push */
CS_FN void cs_bend(float t, float tilt, float turn, float rip, float slide, float more, float zb, float fx, float fy)
{
    int32_t j, x, big = zb > 1.0f;
    float ct = fm_cosf(tilt), st = fm_sinf(tilt), cu = fm_cosf(turn), su = fm_sinf(turn), iz = 1.0f / zb;
    for (j = cs_y0; j < cs_y0 + CS_SH && j < cs_h; j++) {
        int32_t sy = big ? cs_fold(113.0f + ((float)j + 0.5f - fy) * iz, 194) : j;
        float yy = (float)sy - 96.5f, den = 240.0f * ct + yy * st, b = den > 6.0f ? yy * 240.0f / den : 0.0f, z = (240.0f - b * st) * (1.0f / 240.0f), B = b + rip * 0.5f * pl_s(b * 0.09f - t * 6.1f), fog = den > 6.0f ? pl_cl((z - 1.6f) * (1.0f / 3.5f)) : 1.0f, rp = rip * pl_s(b * 0.045f + t * 5.2f);
        uint32_t *p = cs_px + (j - cs_y0) * 240;
        for (x = 0; x < 240; x++) {
            int32_t sx = big ? cs_fold(54.0f + ((float)x + 0.5f - fx) * iz, 240) : x;
            float A = ((float)sx - 119.5f) * z + rp, g = (float)cs_keep(cs_fold(A * su + B * cu + 97.0f - slide, 194))[cs_fold(A * cu - B * su + 119.5f, 240)], d = cs_dust(sx, sy, cs_i), k;
            uint32_t v;
            pl_c c;
            k = pl_max(pl_max(fog, pl_cl((d * 1.45f + more * 2.0f - 1.5f) * 3.0f)), more * 0.35f);
            c = pl_lerp_i((pl_c){g, g, g}, (pl_c){d * 212.0f, d * 194.0f, d * 262.0f}, k);
            v = CSH((uint32_t)pl_min(255.0f, c.r), (uint32_t)pl_min(255.0f, c.g), (uint32_t)pl_min(255.0f, c.b));
            p[x] = v;
        }
    }
}
static uint32_t cs_eyes_at;                                       /* which of her eyes' pictures is unpacked (+ 1) */
CS_FN void cs_eyes(float t)                                      /* very close: she looks left, right, to the middle, and her eyes widen (eyes27.py) */
{
    uint8_t *b = cs_room_px, *d = b + 83 + 48 + 936;
    uint32_t i = (uint32_t)clamp((int32_t)(t * 15.0f), 0, 82), len, n;
    int32_t j, x;
    const uint8_t *p;
    if (cs_have_room != 100u) {
        p = cs_pic(14, &len);
        eo_inflate(p, len, b, 83u + 48u + 936u);
        cs_have_room = 100;
        cs_eyes_at = 0;
    }
    n = b[i];
    if (cs_eyes_at != n + 1u) {
        for (i = 0; i < 936u; i++)
            d[i] = 0;
        if (n) {
            p = cs_pic(14u + n, &len);
            eo_inflate(p, len, d, 936);
        }
        cs_eyes_at = n + 1u;
    }
    for (j = cs_y0; j < cs_y0 + CS_SH && j < 194; j++)
        for (x = 0; x < 240; x++) {
            uint32_t o = (uint32_t)(j / 5) * 48u + (uint32_t)x / 5u, v = b[131u + o / 2u] ^ d[o / 2u];
            v = o & 1u ? v & 15u : v >> 4;
            cs_px[(j - cs_y0) * 240 + x] = cs_rgb3(b + 83u + 3u * v);
        }
}
CS_FN void cs_waves(float t, float amp, int32_t h)               /* the picture in slow S shapes, each row slid sideways: falling asleep */
{
    uint32_t *r = cs_w.slide;
    int32_t j, x;
    for (j = cs_y0; j < cs_y0 + CS_SH && j < h; j++) {
        uint32_t *p = cs_px + (j - cs_y0) * 240;
        int32_t s = cs_int(amp * pl_s((float)j * 0.0654498f - t * 3.6f + 63.0f));
        for (x = 0; x < 240; x++)
            r[x] = p[x];
        for (x = 0; x < 240; x++) {
            int32_t q = (x + s + 480) % 480;
            p[x] = r[q >= 240 ? 479 - q : q];
        }
    }
}
/* the dream (dream23.py). While the city is flown over, the prologue's own painter has the memory: cs_city is that part's picture */
#define CS2_CITY 10.6f
static uint32_t cs_painter;                                       /* 1: the prologue's painter has the memory */
PL_SUM float cs_trip(float t) { return t < 5.8f ? 620.0f + 95.0f * t : 1171.0f + 95.0f * (t - 5.8f) - 47.5f * (t - 5.8f) * (t - 5.8f); }      /* along the street: forward, a stop, then back the way we came, faster */
CS_FN void cs_painter_in(void)
{
    uint32_t i;
    if (cs_painter)
        return;
    for (i = 0; i < EO_PIC_SLOTS; i++)
        eo_pic_id[i] = 0;
    for (i = 0; i < EO_PL_NOISE_BYTES; i++)
        pl_noise[i] = EO_PL_NOISE[i];
    for (i = 0; i < EO_PL_CITY_BYTES; i++)
        pl_city[i] = EO_PL_CITY[i];
    pl_tables();
    cs_painter = 1;
    cs_px = (uint32_t *)(void *)pl_out;
    cs_back_id = cs_have_temple = cs_have_mask = cs_have_room = 0;
    cs_l.of[0] = cs_l.of[1] = 0;
}
CS_FN void cs_painter_out(void)
{
    uint32_t i;
    if (!cs_painter)
        return;
    for (i = 0; i < EO_PIC_SLOTS; i++)
        eo_pic_id[i] = 0;
    cs_painter = 0;
    cs_px = CS_PX;
    cs_back_id = cs_have_temple = cs_have_mask = cs_have_room = 0;
    cs_l.of[0] = cs_l.of[1] = 0;
}
CS_FN void cs_city(float t)                                      /* history, flown over once more, with time running backwards and the towers sinking into the ground; into pl_fb */
{
    pl_scene *q = &pl_sc[0];
    float u = pl_max(0.0f, t - 5.8f), n = pl_min(33.0f + 0.22f * t - 0.198f * u * u, PL_STOP - 0.1f);
    pl_h = 240;
    pl_nspot = 0;
    pl_dk = 0.0f;
    q->id = PL_HISTORY;
    q->slot = 0;
    q->t = n;
    q->nl = 0;
    q->line = 0.0f;
    q->s0 = q->s1 = q->s2 = 0;
    q->w = 1.0f;
    q->b = n;
    q->a = 2.6f;
    q->top = PLC(52, 50, 70);
    q->bot = PLC(170, 144, 142);
    pl_fly_at(q, 0.0f, cs_trip(t), 0.10f * pl_s(t * 0.5f + 1.0f), 56.0f, 76.0f, 0.09f * pl_s(t * 0.8f), 330.0f, 1.4f, 1.3f);
    pl_overhead_at(q, n);
    q->sad = pl_max(0.0001f, t - 6.8f);
    pl_light_up(0.0f, PLC(0, 0, 0), cs_ease((t - 7.4f) / 3.0f));
    {
        uint32_t j;
        for (j = 0; j < PL_W; j++)
            pl_clip[j] = q->land[j];
        pl_overhead_over(q, 1.0f - cs_ease((t - 7.4f) / 2.0f));
        for (j = 0; j < PL_W; j++)
            pl_clip[j] = 255;
    }
}
CS_FN void cs_light2(float x, float y, float r, pl_c col, float k, float t)      /* a small round light with a tight halo, so the dark round it stays black */
{
    int32_t i, j;
    float b = 1.0f + 0.05f * pl_s(t * 2.3f + x), R = r * 6.0f;
    for (j = cs_y0; j < cs_y0 + CS_SH; j++) {
        uint32_t *p = cs_px + (j - cs_y0) * 240;
        float dy = (float)j - y;
        if (pl_abs(dy) > R)
            continue;
        for (i = (int32_t)pl_max(0.0f, x - R); i < 240 && (float)i < x + R; i++) {
            float e = pl_sqrt_i(dy * dy + ((float)i - x) * ((float)i - x)), a = e / (r * 1.5f * b), g = (pl_e_i(a * a) * 0.65f + pl_e_i(e / (r * 1.15f * b)) * 0.42f) * k, m = pl_cl((r * 0.62f - e) * 0.5f + 0.5f) * k;
            pl_c c;
            if (g < 0.004f && m <= 0.0f)
                continue;
            c = pl_add_i(cs_un(p[i]), col, g);
            a = e / (r * 0.5f);
            if (m > 0.0f)
                c = pl_lerp_i(c, pl_lerp_i(col, PLC_I(255, 252, 238), pl_e_i(a * a)), m);
            p[i] = cs_dot(c, i, j, 0.06f);
        }
    }
}
static const float CS2_LIT[3][5] = {{11.6f, 62, 60, 12, 0}, {14.2f, 120, 34, 14, 1}, {12.9f, 178, 60, 12, 2}};      /* the three lights: when, where, how big: Do, Sol, Mi */
CS_FN void cs_void2(float t)                                     /* black, then Do, Mi and Sol where the prologue put them, and small orbs drifting up between them */
{
    static const uint8_t ORB[3] = {0, 2, 1};
    pl_c col[3] = {PLC(255, 174, 66), PLC(84, 206, 240), PLC(255, 96, 104)};
    uint32_t i;
    float gloom = (1.0f - 0.4f * cs_ease((t - 24.2f) * 0.2f) * (1.0f - cs_ease((t - 34.0f) / 13.0f))) * (1.0f - cs_ease((t - 29.0f) / 12.0f));
    cs_fill(0);
    if (gloom <= 0.01f)
        return;
    for (i = 0; i < 3u; i++) {
        const float *l = CS2_LIT[i];
        float k = cs_ease((t - l[0]) / 1.1f);
        if (k <= 0.0f)
            continue;
        cs_light2(l[1] + 2.0f * pl_s(t * 0.7f + l[1]), l[2] + 3.0f * pl_s(t * 1.1f + l[1]), l[3] * (0.55f + 0.45f * k), col[i], k * gloom, t);
    }
    for (i = 0; i < 26u; i++) {
        uint32_t w = ORB[i % 3u], s = 5000u + i * 5u;
        float v = 3.0f + 5.0f * cs_rnd(s + 2u), y = cs_rnd(s + 1u) * 210.0f - v * t, x = 8.0f + 224.0f * cs_rnd(s), ph = 6.28f * cs_rnd(s + 3u), k = cs_ease((t - CS2_LIT[w][0] - 0.5f - (float)(i % 7u) * 0.3f) / 1.5f), r = 1.0f + 1.3f * cs_rnd(s + 4u);
        y -= 216.0f * fm_floorf(y / 216.0f) + 4.0f;
        k *= (0.65f + 0.35f * pl_s(t * 1.7f + ph)) * cs_ease(y / 20.0f) * cs_ease((206.0f - y) / 40.0f) * gloom;
        x += 7.0f * pl_s(t * 0.5f + ph);
        if (k > 0.02f)
            {
            cs_glow(x, y, r * 1.15f, k, cs_to(col[w]));
            cs_glow(x, y, r * 2.4f, k * 0.28f, cs_to(col[w]));
        }
    }
}
#define cs_soft ((uint8_t (*)[48][4])(void *)cs_l.temple)         /* Van at half size, out of focus: colour and how solid, 30 x 48 */
CS_FN void cs_ghost_make(float rad)                              /* rad: how far out of focus, in his own dots */
{
    cs_sp s = cs_new(CS_VAN, CSV_TALK);
    float (*a)[4] = cs_w.ga;
    int32_t i, j, q, u;
    float g[8], sum = 0.0f, sg = pl_max(rad * 0.5f, 0.3f);
    s.flip = 0;
    for (j = 0; j < 30; j++)
        for (i = 0; i < 48; i++) {
            uint32_t r = 0, gg = 0, b = 0, n = 0;
            for (q = 0; q < 4; q++) {
                uint32_t c = cs_src(&s, 95 - (i * 2 + (q & 1)), j * 2 + (q >> 1));
                if (c != CS_CLEAR) {
                    r += c >> 16;
                    gg += c >> 8 & 255u;
                    b += c & 255u;
                    n++;
                }
            }
            cs_soft[j][i][0] = (uint8_t)(r / 4u);
            cs_soft[j][i][1] = (uint8_t)(gg / 4u);
            cs_soft[j][i][2] = (uint8_t)(b / 4u);
            cs_soft[j][i][3] = (uint8_t)(n * 255u / 4u);
        }
    for (i = 0; i < 8; i++) {
        g[i] = fm_expf(-0.5f * (float)(i * i) / (sg * sg));
        sum += i ? 2.0f * g[i] : g[i];
    }
    for (q = 0; q < 2; q++) {                                        /* across, then down */
        int32_t n = q ? 30 : 48, m = q ? 48 : 30;
        for (j = 0; j < m; j++) {
            for (i = 0; i < n; i++)
                for (u = 0; u < 4; u++) {
                    float t = 0.0f;
                    int32_t e;
                    for (e = -7; e <= 7; e++)
                        if ((uint32_t)(i + e) < (uint32_t)n)
                            t += (float)(q ? cs_soft[i + e][j][u] : cs_soft[j][i + e][u]) * g[e < 0 ? -e : e];
                    a[i][u] = t / sum;
                }
            for (i = 0; i < n; i++)
                for (u = 0; u < 4; u++)
                    *(q ? &cs_soft[i][j][u] : &cs_soft[j][i][u]) = (uint8_t)a[i][u];
        }
    }
    cs_have_temple = cs_have_mask = 0;
}
CS_FN void cs_ghost(float t)                                     /* Van over the void, see-through: a picture lying on a Mode 7 plane that is still tipping up to face her, with a ripple */
{
    float q = t - 24.2f, f = cs_ease((t - 34.0f) / 13.0f), k = cs_ease(q / 6.5f), near = cs_ease(q / 11.0f), tilt = (0.95f - 0.5f * near) * (1.0f - f) + 0.13f * pl_s(q * 1.3f), size = (2.3f + 1.5f * near) * (1.0f - f) + 3.1f * f, rip = 15.0f * (1.0f - f) + 4.0f * f, turn = (0.35f * pl_s(q * 0.5f) + 0.3f) * (1.0f - f) + 0.07f * pl_s(q * 1.1f);
    float here = cs_ease((t - 40.0f) / 10.5f), bowl = (0.33f + 0.05f * pl_s(q * 1.7f)) * (1.0f - 0.8f * here), rad = (11.0f - 3.0f * near) * pl_pow(1.0f - f, 1.25f), ct = fm_cosf(tilt), st = fm_sinf(tilt), cu = fm_cosf(turn), su = fm_sinf(turn), sharp = 1.0f - pl_cl(rad * 0.3f), hop = cs_tk && cs_who == CS_NAME('V', 'a') ? 1.6f * pl_abs(pl_s((t - cs_at) * 3.4f)) : 0.0f, h = cs_ease((f - 0.25f) / 0.75f), al = k * (0.80f * (1.0f - f) + 0.56f * f + 0.40f * here * f);
    int32_t j, x;
    cs_sp s;
    CS_ONCE cs_ghost_make(rad / size);
    s = cs_new(CS_VAN, CSV_TALK);
    for (j = cs_y0; j < cs_y0 + CS_SH; j++) {
        uint32_t *p = cs_px + (j - cs_y0) * 240;
        float y = (float)j - 104.0f, den = pl_max(20.0f, 240.0f * ct + y * st), b = y * 240.0f / den, z = (240.0f - b * st) * (1.0f / 240.0f), rx = rip * pl_s(y * 0.045f + t * (1.6f + 2.0f * f) + 63.0f), B = b + rip * 0.6f * pl_s(b * 0.05f - t * (1.9f + 2.0f * f) + 188.0f), row = pl_cl((float)(204 - j) * (1.0f / 18.0f)) * (1.0f - here) + (j < 194 ? here : 0.0f);
        for (x = 0; x < 240; x++) {
            float A = ((float)x - 120.0f) * z + rx, dx = A - 4.0f * pl_s(q * 0.7f), r2 = (dx * dx + (B + 6.0f) * (B + 6.0f)) * (1.0f / 14400.0f), rr = pl_min(r2, 1.6f), m = (0.90f + 0.08f * here) * (1.0f + bowl * rr), a = A / m, bb = B / m - 7.0f * (1.0f - rr) * (1.0f - 0.8f * here);
            float u = (a * cu - bb * su) / size + 48.0f, v = (a * su + bb * cu) / size + 27.0f + hop, o, lift;
            pl_c c = {0, 0, 0};
            if (u < -5.0f || u >= 101.0f || v < -5.0f || v >= 62.0f)
                continue;
            {                                                        /* out of focus: between the half-size dots */
                float us = pl_max(0.0f, pl_min(46.9f, u * 0.5f - 0.5f)), vs = pl_max(0.0f, pl_min(28.9f, v * 0.5f - 0.5f));
                int32_t iu = (int32_t)us, iv = (int32_t)vs;
                const uint8_t *e = cs_soft[iv][iu], *g = cs_soft[iv + 1][iu];
                us -= (float)iu;
                vs -= (float)iv;
#define SOFT(n) pl_mix(pl_mix((float)e[n], (float)e[n + 4], us), pl_mix((float)g[n], (float)g[n + 4], us), vs)
                o = SOFT(3);
                if (o > 2.0f)
                    c = (pl_c){SOFT(0) / o, SOFT(1) / o, SOFT(2) / o};
                o *= 1.0f / 255.0f;
#undef SOFT
            }
            if (sharp > 0.0f) {
                uint32_t w = u >= 0.0f && u < 96.0f && v >= 0.0f && v < 60.0f ? cs_src(&s, 95 - (int32_t)u, (int32_t)v) : CS_CLEAR;
                float so = w == CS_CLEAR ? 0.0f : 1.0f;
                if (so > 0.0f)
                    c = pl_lerp_i(c, cs_un(w), o < 0.05f ? 1.0f : sharp);
                o = pl_mix(o, so, sharp);
            }
            o *= pl_cl((58.0f - v) / (9.0f - 7.5f * here)) * row * al;
            if (o < 0.01f)
                continue;
            lift = (0.74f + 0.50f * pl_min(r2, 1.1f)) * (1.0f - here) + here;
            c = pl_mul_i(c, lift);
            if (f < 1.0f) {
                float g = pl_avg(c), w = 0.6f + 0.4f * near;
                c = pl_lerp_i((pl_c){(0.063f + 0.18f * g) * w, (0.047f + 0.141f * g) * w, (0.118f + 0.306f * g) * w}, c, h);
            }
            p[x] = cs_dot(pl_lerp_i(cs_un(p[x]), c, pl_cl(o)), x, j, 0.03f * (1.0f - f) + 0.01f);
        }
    }
}
CS_FN void cs_room2(float t)                                     /* Van's room behind the void: out of focus and swaying at first, then simply there */
{
    float k = cs_ease((t - 40.0f) / 10.5f), k2 = pl_pow(k, 1.3f), sway = (1.0f - k) * 14.0f + 2.5f, rad = 9.0f * (1.0f - k);
    uint32_t col[16], i;
    int32_t j, x, e;
    for (i = 0; i < 16u; i++)
        col[i] = cs_van_colour(i, 0.42f);
    for (j = cs_y0; j < cs_y0 + CS_SH; j++) {
        uint32_t *p = cs_px + (j - cs_y0) * 240;
        float s = sway * pl_s((float)j * 0.05f - t * 2.1f + 125.0f);
        if (j >= 194) {
            for (x = 0; x < 240; x++)
                p[x] = cs_mix(p[x], 0, k2);
            continue;
        }
        cs_van_line(40 + clamp(j + (rad > 0.6f ? (int32_t)(cs_rnd((uint32_t)j) * rad) - (int32_t)(rad * 0.5f) : 0), 0, 193) / 3, 0);
        for (x = 0; x < 240; x++) {
            uint32_t r = 0, g = 0, b = 0, c;
            for (e = -2; e <= 2; e++) {
                c = col[cs_van_row[156 + clamp((int32_t)((float)x + s + (float)e * rad * 0.6f), 0, 239) / 3] & 15u];
                r += c >> 16;
                g += c >> 8 & 255u;
                b += c & 255u;
            }
            c = CSH(r / 5u, g / 5u, b / 5u);
            p[x] = cs_mix_i(p[x], c, (uint32_t)(k2 * 256.0f));
        }
    }
}
CS_FN void cs_dream(float t)
{
    float lift = cs_ease((t - 7.7f) / 2.9f), a;
    uint32_t pose = t < 6.8f || t > 11.6f ? DOG_LISTEN : DOG_WORRY, i;
    int32_t j;
    cs_sp s;
    if (t < CS2_CITY) {                                              /* the prologue's picture, then Diggie floating in front of it */
        CS_ONCE {
            cs_city(t);
            if (cs_have_room != 200u + pose) {                       /* (the sprites' memory holds the noise: her picture is unpacked by itself) */
                const uint8_t *item = eo_res_base + EO_RES_OFF_DOG;
                uint32_t b = eo_le32(item + pose * 4u);
                eo_inflate(item + b, eo_le32(item + pose * 4u + 4u) - b, cs_room_px, EO_DOG_PIC_BYTES);
                cs_have_room = 200u + pose;
            }
        }
        for (j = 0; j < CS_SH; j++)
            for (i = 0; i < 240u; i++)
                cs_px[(uint32_t)j * 240u + i] = cs_565(swap16(pl_pal[pl_fb[(uint32_t)(cs_y0 + j) * 240u + i]]));
        s = (cs_sp){.kind = CS_COAT, .z = 2, .x1 = EO_DOG_W, .y1 = 64, .a = 1.0f, .side = 1, .px = cs_room_px};
    } else {
        cs_void2(t);
        s = cs_new(CS_COAT, pose);
        s.y1 = 64;
    }
    a = (1.0f - 0.62f * cs_ease((t - 11.0f) / 2.6f)) * (1.0f - cs_ease((t - 37.0f) / 6.0f));
    s.x = 72;
    s.y = (int16_t)cs_near(114.0f - 34.0f * lift + 2.4f * pl_s(t * 1.2f));
    s.fx = CSX_MELT;
    s.a = a;
    s.k = lift;
    s.rim = cs_ease((t - 6.8f) / 1.3f);
    s.mul = cs_ease((t - 6.8f) / 3.2f);                              /* (how far she has come back to her own colours) */
    if (a > 0.01f)
        cs_draw(&s);
    if (t > 16.0f && t < 24.3f) {
        float q = t < 20.1f ? t - 16.0f : t - 20.3f, L = t < 20.1f ? 3.9f : 4.0f;
        cs_beacon(t < 20.1f ? "The trials will begin soon." : "They aren't ready yet.", cs_ease(q) * cs_ease((L - q) / 0.7f), 120.0f + 24.0f * (q - L * 0.5f), 219, t < 20.1f ? 0 : 1, 1);
    }
    if (t > 40.0f)
        cs_room2(t);
    if (t > 24.2f)
        cs_ghost(t);
    if (t < 3.4f) {                                                  /* the way in: the same waves, dying away */
        cs_waves(t, 30.0f * (1.0f - cs_ease(t / 3.4f)), 240);
        cs_fade(cs_ease((t - 0.2f) / 2.2f));
    }
    if (cs_card >= 0 && cs_t * 100.0f > (float)cs_said[cs_card].at)
        cs_caption(cs_said[cs_card].s, (int32_t)((t - (float)cs_said[cs_card].at * 0.01f) * (float)cs_said[cs_card].cps), 209, 0);
}
CS_FN void cs_push(float u, float z)                             /* the camera goes for her eyes, faster and faster; the room comes along at half the rate */
{
    float k = pl_pow(pl_max(0.0f, (u - 0.06f) / 0.94f), 2.5f), zz = fm_expf(1.8718f * k), p = pl_min(1.0f, pl_pow(k, 0.55f)), fx = 54.0f + 66.0f * p, fy = 113.0f - 16.0f * p, zb = pl_sqrt(zz), t = u * 4.6f, q = pl_max(0.0f, t - 0.5f), kk = cs_ease((t - 0.5f) / 4.1f);
    cs_sp s;
    (void)z;
    cs_bend(q, 1.36f * kk, 0.9f * pl_s(q * 1.15f) * kk, t < 0.5f ? 0.0f : 17.0f * cs_ease(q / 1.2f), q * q * 13.0f, 1.05f * cs_ease((t - 2.07f) / 2.3f), pl_max(zb, 1.0001f), fx, fy);
    s = cs_new(CS_COAT, DOG_SHOCK);
    s.flip = 1;
    cs_draw_at(&s, fx - 27.5f * 2.0f * zz, fy - 23.5f * 2.0f * zz, 2.0f * zz);
}
CS_FN void cs_scene2(void)
{
    float t = cs_t, m = cs_T, u, k;
    int32_t vx, vy, dx, dy;
    uint32_t v = cs_who == CS_NAME('V', 'a'), d = cs_who == CS_NAME('D', 'i');
    CS_ONCE {
        if (cs_shot == CS2_DREAM && t < CS2_CITY)
            cs_painter_in();
        else
            cs_painter_out();
    }
    switch (cs_shot) {
    case CS2_OPEN: cs_wide2(); break;                                /* Van keeps still until his first line */
    case CS2_NIGHT: cs_dogmove(m, d, 0, &dx, &dy); cs_pair2(CSV_SNACK, DOG_THINK, 0.42f, 0, 0, dx, dy, 1); break;
    case CS2_TRAGIC: case CS2_PIZZA: cs_vanmove(m, v, CSM_BOP, &vx, &vy); cs_van3(CS_VAN, CSV_SNACK, vx, vy, 0, 0.42f, 0); break;
    case CS2_CLOSET: case CS2_SCARED: cs_vanmove(m, v, CSM_BOP, &vx, &vy); cs_van3(CS_VAN, CSV_TALK, vx, vy, 0, 0.42f, 0); break;
    case CS2_MINOR: case CS2_FRIDGE:
        cs_vanmove(m, v, CSM_BOP, &vx, &vy);
        cs_dogmove(m, d, 0, &dx, &dy);
        cs_pair2(cs_shot == CS2_MINOR ? CSV_TALK : CSV_SNACK, cs_shot == CS2_MINOR ? DOG_IDLE : DOG_THINK, 0.42f, vx, vy, dx, dy, 1);
        break;
    case CS2_SKIP:                                                    /* gray for a blink, a jump cut to her eyes, back, then it bends. Diggie stays whole: only she notices */
        CS_ONCE cs_freeze();
        if (t >= 0.33f && t < 5.83f) {
            cs_eyes(t - 0.33f);
            break;
        }
        k = cs_ease((t - 6.23f) / 7.1f);
        u = pl_max(0.0f, t - 6.23f);
        cs_bend(u, 1.12f * k, 0.42f * pl_s(u * 0.95f) * k, 14.0f * cs_ease(u / 2.4f), 130.0f * u * u * (1.0f / 50.41f), 0.70f * k, 1, 0, 0);
        cs_bust(t < 0.33f ? DOG_THINK : DOG_WORRY, 2, 0, 66, 0);
        break;
    case CS2_HEAR: cs_dogmove(t, d, CSM_SHAKE, &dx, &dy); cs_dog3(DOG_SHOCK, dx, dy, 0, 0.42f); break;
    case CS2_MUNCH: cs_van3(CS_VAN, CSV_SNACK, 0, 0, 0, 0.42f, 0); break;
    case CS2_HEART:
        cs_vanmove(t, v, d ? CSM_BOP : CSM_LAUGH, &vx, &vy);
        cs_dogmove(t, d, 0, &dx, &dy);
        cs_pair2(d ? CSV_SNACK : CSV_LAUGH, DOG_WORRY, 0.42f, vx, vy, dx, dy, 1);
        break;
    case CS2_CASE: cs_dogmove(t, 0, 0, &dx, &dy); cs_dog3(DOG_LISTEN, dx, dy, 0, 0.42f); break;      /* a voiceover: only breathing */
    case CS2_FULL: cs_vanmove(t, v, CSM_WOOZY, &vx, &vy); cs_dogmove(t, 0, 0, &dx, &dy); cs_pair2(CSV_COOKED, DOG_THINK, 0.5f, vx, vy, dx, dy, 1); break;
    case CS2_DOZE:                                                    /* she drops off in the middle of the word, and the room goes into waves */
        u = pl_min(t, 7.0f);
        cs_vanmove(u, 0, CSM_SLEEP, &vx, &vy);
        cs_dogmove(u, 0, CSM_NOD, &dx, &dy);
        cs_pair2(CSV_ASLEEP, DOG_YAWN, 0.56f, vx, vy, dx, dy, 1);
        cs_bar();
        if (t < 7.6f)
            cs_words();
        u = pl_max(0.0f, t - 7.0f);
        if (u > 0.0f) {
            cs_waves(u, 30.0f * cs_ease(u / 3.2f), 240);
            cs_fade(1.0f - cs_ease((u - 2.0f) / 2.6f));
        }
        return;
    case CS2_DREAM: cs_h = 240; cs_dream(t); return;
    case CS2_JOLT: cs_dog3(DOG_SHOCK, 0, 0, 0, 0.42f); break;
    case CS2_WOKE:                                                    /* closer than any other shot of her in the room */
        cs_dogmove(t, d, 0, &dx, &dy);
        cs_van_room(4, 98, 22, 0.42f, 1, 0, 0);
        cs_bust(DOG_WORRY, 4, 24 + dx * 4, 6 - dy * 4, 0);
        break;
    case CS2_AGAIN:
        if (t < 1.2f) {
            cs_vanmove(t, 0, CSM_BOP, &vx, &vy);
            cs_dogmove(t, 0, 0, &dx, &dy);
            cs_pair2(CSV_SNACK, DOG_WORRY, 0.42f, vx, vy, dx, dy, 1);
        } else if (t < 5.8f) {
            CS_ONCE cs_freeze();
            cs_push((t - 1.2f) / 4.6f, 0);
        }
        break;
    default:                                                          /* you: out of the dark, straight at the player */
        cs_dogmove(t, d, 0, &dx, &dy);
        cs_bust(t < 4.0f ? DOG_WORRY : DOG_LISTEN, 3, 36 + dx * 3, 2 - dy * 3, 0);
        cs_fade(cs_ease(t / 1.4f));
        cs_bar();
        cs_words();
        cs_fade(1.0f - cs_ease((t - 7.2f) / 1.1f));
        return;
    }
    cs_bar();
    cs_words();
}
