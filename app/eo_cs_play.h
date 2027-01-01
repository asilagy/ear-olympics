/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 asilagy */
/* The cutscenes in the game (eo_cs.h): the six lowest keys start them on the power-on title or on the game select, scene 2 on the
 * lowest. As in the prologue, any key or button leaves for the select, REC shows the readout and knob 1 skips five seconds.
 * Here too: the rainbow that wipes the game away and carries a title (title11.py), which opens scenes 2, 3, 6 and 7. */
#pragma once

static uint32_t cs_game;                                          /* the game's own screen is still there, ahead of the rainbow */
typedef struct { void (*draw)(void); const uint16_t *len; const cs_say *say; uint8_t shots, says, title; uint32_t kept; } cs_film;      /* kept: the shots (bits) that use the kept view's memory, so their pictures can't be held there */
#define CS_K(s) (1u << (s))
static const cs_film CS_FILM[6] = {
    {cs_scene2, CS2_LEN, CS2_SAY, CS2_SHOTS, CS_N(CS2_SAY), 10, CS_K(CS2_SKIP) | CS_K(CS2_DREAM) | CS_K(CS2_AGAIN)},
    {cs_scene3, CS3_LEN, CS3_SAY, CS3_SHOTS, CS_N(CS3_SAY), 11, 0},
    {cs_scene4, CS4_LEN, CS4_SAY, CS4_SHOTS, CS_N(CS4_SAY), 0, CS_K(CS4_SINK) | CS_K(CS4_DO) | CS_K(CS4_SOL) | CS_K(CS4_RISE) | CS_K(CS4_KEY) | CS_K(CS4_TURN) | CS_K(CS4_DARK) | CS_K(CS4_PRESS) | CS_K(CS4_TILE)},
    {cs_scene5, CS5_LEN, CS5_SAY, CS5_SHOTS, CS_N(CS5_SAY), 0, CS_K(CS5_VOID) | CS_K(CS5_FLOAT) | CS_K(CS5_HUM) | CS_K(CS5_END)},
    {cs_scene6, CS6_LEN, CS6_SAY, CS6_SHOTS, CS_N(CS6_SAY), 12, CS_K(CS6_OPEN) | CS_K(CS6_R1) | CS_K(CS6_R2) | CS_K(CS6_R3) | CS_K(CS6_NAME) | CS_K(CS6_END)},
    {cs_scene7, CS7_LEN, CS7_SAY, CS7_SHOTS, CS_N(CS7_SAY), 27, CS_K(CS7_OPEN) | CS_K(CS7_VOID1) | CS_K(CS7_JAM2) | CS_K(CS7_END)},
};

/* ---- the title's rainbow ---- */
#define CS_BIT(m, x, y) ((m)[(uint32_t)(y) * 30u + ((uint32_t)(x) >> 3)] >> (7u - ((uint32_t)(x) & 7u)) & 1u)
PL_ONCE void cs_title_mask(uint32_t pic)                          /* the letters, and their edge: 3 dots all round, and once more 4 dots lower */
{
    static const uint8_t R[4] = {3, 3, 2, 1};
    uint8_t *m = cs_mask, *e = cs_mask + 7200;
    uint32_t len, i;
    int32_t x, y, a, b;
    const uint8_t *p = cs_pic(pic, &len);
    if (cs_have_mask == pic)
        return;
    eo_inflate(p, len, m, 7200);
    for (i = 0; i < 7200u; i++)
        e[i] = 0;
    for (y = 0; y < 240; y++)
        for (x = 0; x < 240; x++)
            if (CS_BIT(m, x, y))
                for (a = -3; a <= 3; a++)
                    for (b = -(int32_t)R[a < 0 ? -a : a]; b <= (int32_t)R[a < 0 ? -a : a]; b++)
                        if ((uint32_t)(x + b) < 240u && (uint32_t)(y + a) < 240u)
                            e[(y + a) * 30 + ((x + b) >> 3)] |= (uint8_t)(128u >> ((x + b) & 7));
    for (y = 239; y >= 4; y--)
        for (x = 0; x < 30; x++)
            e[y * 30 + x] |= e[(y - 4) * 30 + x];
    cs_have_mask = pic;
    cs_have_temple = 0;
}
CS_FN void cs_title(float t, void (*draw)(void), uint32_t pic)
{
    static const uint32_t C[7] = {CSH(232, 64, 72), CSH(244, 140, 52), CSH(246, 210, 70), CSH(96, 200, 96), CSH(70, 170, 230), CSH(96, 104, 220), CSH(170, 96, 210)};
    float lead = -124.0f + 404.0f * cs_ease((t - 0.4f) / 1.6f), trail = -124.0f + 404.0f * cs_ease((t - 4.5f) / 1.6f), an = 0.25f * pl_s(t * 0.9f + 63.0f), ca, sa, z = 1.0f + 0.18f * pl_s(t * 1.7f), k = (t - 0.75f) / 1.5f, dx;
    int32_t j, x, i;
    uint32_t stand = cs_on == 7u, al = stand ? (uint32_t)(256.0f * cs_ease((t - 1.3f) * 2.0f)) : 256u;      /* (scene 7's letters come up where they stand) */
    ca = fm_cosf(an) * z;
    sa = fm_sinf(an) * z;
    dx = -250.0f * pl_pow(1.0f - cs_ease(k), 1.3f) + (k < 1.0f ? 0.0f : (t - 2.25f) * 1.5f - 2.0f) + 270.0f * pl_pow(cs_ease((t - 4.6f) / 1.5f), 1.4f);
    CS_ONCE {
        if (cs_on >= 6u)
            cs_make_wide(1, 1, 1, cs_on - 5u);                             /* (the temple's picture and the letters share their memory) */
        cs_title_mask(pic);
    }
    if (trail > -124.0f) {                                           /* behind it: the first shot, waiting */
        cs_t = 0.0f;
        cs_shot = 1;
        cs_listen();
        draw();
        cs_shot = 0;
        cs_dx = cs_dy = 0;
        cs_h = 240;
    }
    for (j = 0; j < CS_SH; j++) {
        float y = (float)(cs_y0 + j), wob = 6.0f * pl_s(y * 0.07f + t * 5.0f), off = (240.0f - y) * 0.35f - wob, rx = 2.2f * pl_s(y * 0.07f + t * 5.0f) - dx + 0.5f;
        uint32_t *p = cs_px + j * 240;
        int32_t x0 = cs_int(trail + off) + 1, x1 = -cs_int(-(lead + off));
        x0 = x0 < 0 ? 0 : x0;
        x1 = clamp(x1, 0, 240);
        if (trail <= -124.0f)
            x0 = 0;
        cs_edge[j] = (uint8_t)x1;
        for (x = x0; x < x1; x++) {
            float a = (float)x - 120.0f, b = y - 120.0f, v = b * ca - a * sa, u = a * ca + b * sa + v * 0.35f + 5.0f * pl_s_i(v * 0.05f + t * 4.0f) + t * 60.0f, sh = pl_s_i(u * 0.05f - t * 7.0f + v * 0.02f);
            int32_t X = stand ? x : cs_int((float)x + rx), Y = stand ? cs_y0 + j : cs_int(y + 2.0f * pl_s_i(((float)x - dx) * 0.045f + t * 3.2f) + 0.5f);
            uint32_t c = C[((int32_t)(u * (1.0f / 16.0f) + 7000.0f)) % 7];
            if (sh > 0.0f) {
                sh *= sh;
                sh *= sh;
                c = cs_mix_i(c, 0xFFFFFFu, (uint32_t)(sh * sh * 153.0f));
            }
            if ((uint32_t)X < 240u && (uint32_t)Y < 240u) {
                if (CS_BIT(cs_mask, X, Y)) {                         /* a glint of the rainbow runs across the letters */
                    float g = (float)x + y * 0.6f - t * 150.0f + 3300.0f, q = g - 330.0f * (float)(int32_t)(g * (1.0f / 330.0f)), w = 1.0f - pl_abs(q - 40.0f) * (1.0f / 26.0f);
                    c = cs_mix_i(c, stand ? 0xFFFFFFu : CSH(255, 250, 236), al);
                    if (w > 0.0f && !stand)
                        c = cs_mix_i(c, C[((int32_t)((g - 3300.0f) * (1.0f / 9.0f) + 7000.0f)) % 7], (uint32_t)(w * 192.0f));
                } else if (CS_BIT(cs_mask + 7200, X, Y))
                    c = cs_mix_i(c, CSH(34, 20, 66), al);
            }
            p[x] = c;
        }
        if (!cs_game)
            for (x = x1; x < 240; x++)
                p[x] = 0;
    }
    for (i = 0; i < 90; i++) {                                       /* sparks in it */
        uint32_t h = cs_hash((uint32_t)i * 97u + (uint32_t)(t * 30.0f) * 1021u);
        int32_t X = (int32_t)(h % 240u), Y = (int32_t)((h >> 9) % 240u), e = Y - cs_y0;
        for (j = e - 1; j <= e + 1; j++)
            for (x = X - 1; x <= X + 1; x++) {
                float s;
                if ((uint32_t)j >= CS_SH || (uint32_t)x >= 240u || (x != X && j != e) || ((x != X || j != e) && h >> 24 > 77u))
                    continue;
                s = (float)x - (240.0f - (float)Y) * 0.35f + 6.0f * pl_s((float)Y * 0.07f + t * 5.0f);
                if (s > trail && s < lead - 1.0f && cs_px[j * 240 + x] != CSH(34, 20, 66))
                    cs_px[j * 240 + x] = x == X && j == e ? 0xFFFFFFu : cs_mix_i(cs_px[j * 240 + x], 0xFFFFFFu, 120);
            }
    }
}

/* ---- a picture ---- */
PL_ONCE void cs_readout(void)
{
    char s[48], *p;
    if (cs_y0 >= 16)
        return;
    p = pl_num(s, pl_fps, " fps, slowest ");
    p = pl_num(p, pl_worst, " ms, sound ");
    pl_num(p, plat_cpu_pct(), "%");
    cs_dx = cs_dy = 0;
    cs_h = 240;
    cs_rect(0, 0, 239, 15, 0, 256);
    cs_text(&FONT_XS, s, 4, 0, CSH(120, 230, 140), 256);
}
static PLAT_RAM_CODE __attribute__((noinline)) void cs_lay(uint16_t *o, const uint32_t *p, uint32_t y)      /* the strip in the screen's 16 bits, the rest of each colour as fine dots (a colour the screen has stays as it is) */
{
    uint32_t j, x;
    for (j = 0; j < CS_SH; j++) {
        const uint8_t *r = pl_bay[(y + j) & 7u];
        for (x = 0; x < 240u; x++) {
            uint32_t c = *p++, b = r[x & 7u], k = 31u + 3u * b, u = (c & 0xFF00FFu) * 31u + (k << 16 | k), g = (c >> 8 & 255u) * 63u + 63u + 2u * b, v;
            u += u >> 8 & 0xFF00FFu;                                 /* (red and blue at once; q + q / 256, over 256, is q / 255) */
            v = u >> 24 << 11 | (g + (g >> 8)) >> 8 << 5 | (u >> 8 & 31u);
            *o++ = (uint16_t)(v << 8 | v >> 8);
        }
    }
}
static uint32_t cs_held, cs_spoilt;                                /* pictures that went up whole; and those of them that something wrote over */
PL_ONCE void cs_picture(float T)
{
    const cs_film *f = &CS_FILM[cs_on - 2u];
    uint32_t n = 0, j, at = 0, held;
    while (n + 1u < f->shots && T * 100.0f >= (float)(at + f->len[n]))
        at += f->len[n++];
    cs_T = T;
    cs_i = (uint32_t)(T * (float)CS_FPS + 0.01f);
    cs_said = f->say;
    cs_nsaid = f->says;
    held = !(f->kept >> n & 1u) && (n || !f->title);
    if (held)
        cs_back_id = 0;
    for (cs_y0 = 0; cs_y0 < 240; cs_y0 += CS_SH) {
        uint32_t hold = held && cs_y0 < (int32_t)CS_HELD;
        uint16_t *o = hold ? cs_keep(cs_y0) : cs_out[cs_y0 / CS_SH & 1];
        uint32_t title = !n && f->title;
        cs_shot = n;
        cs_t = pl_max(0.0f, T - (float)at * 0.01f);
        cs_listen();
        cs_dx = cs_dy = 0;
        cs_h = 240;
        cs_fill(0);
        cs_h = 194;
        cs_zk = 0.0f;
        cs_view(0, 0, 1);
        if (title)
            cs_title(cs_t, f->draw, f->title);
        else
            f->draw();
        if (!title)
            cs_game = 0;
        if (pl_show)
            cs_readout();
        PLAT_FAR(cs_lay)(o, cs_px, (uint32_t)cs_y0);
        if (title && cs_game) {
            for (j = 0; j < CS_SH; j++)
                if (cs_edge[j])
                    lcd_blit(0, cs_y0 + (int32_t)j, cs_edge[j], 1, o + j * 240u);
        } else if (!hold)
            lcd_blit(0, cs_y0, 240, CS_SH, o);
        else if (cs_y0 + CS_SH == (int32_t)CS_HELD) {                /* the picture is finished: up it goes */
            cs_held++;
            cs_spoilt += cs_back_id || cs_painter;                   /* (the tests: nothing else used its memory) */
            lcd_blit(0, 0, 240, CS_MID, cs_keep(0));
            lcd_blit(0, CS_MID, 240, CS_HELD - CS_MID, cs_keep(CS_MID));
        }
        pl_poll();
    }
}

/* ---- in and out ---- */
PL_SUM float cs_end(void)
{
    const cs_film *f = &CS_FILM[cs_on - 2u];
    uint32_t n, e = 0;
    for (n = 0; n < f->shots; n++)
        e += f->len[n];
    return (float)e * 0.01f;
}
PL_ONCE void cs_enter(uint32_t n)
{
    uint32_t len;
    const uint8_t *p;
    if (!eo_res_ok())
        return;
    app_panic();
    pl_run = 2;                                                      /* silence, and nothing else uses the memory it borrows */
    eo_smp_halt++;
    mv_wave_t0 = 0;
    eo_sel_in = 0;
    eo_pad_vol = 0.0f;
    ui.state = ST_PROLOGUE;
    pl_kwas = plat_keys() | eo_midi_keys;
    pl_bwas = plat_buttons();
    pl_latch = pl_btn = pl_pics = pl_show = pl_cnt = pl_slow = pl_fps = pl_worst = pl_took = 0;
    pl_turn = 0;
    cs_game = CS_FILM[n - 2u].title != 0u;                           /* the rainbow comes over the game's own screen */
    if (cs_game)
        lcd_blit(239, 239, 1, 1, cs_out[0]);                         /* (one dot: after it the panel has taken the canvas's last strip, and the canvas is free) */
    else
        lcd_fill(0, 0, 240, 240, C_BLACK);
    pl_borrow();
    pl_tables();
    pl_sound_tables();
    cs_px = CS_PX;
    cs_back_id = cs_have_room = cs_have_temple = cs_have_mask = cs_painter = 0;
    cs_l.of[0] = cs_l.of[1] = 0;
    cs_van_y = -1;
    cs_DO = PLC(255, 174, 66);
    cs_SOL = PLC(84, 206, 240);
    (void)eo_still(EO_ST_ROOM, cs_van_rle);
    p = cs_pic(13, &len);
    eo_inflate(p, len, cs_coin, sizeof cs_coin);
    cs_on = n;
    cs_sound_at(0.0f);
    pl_sec = plat_ms();
    pl_run = 1;
}
PL_ONCE void cs_leave(void)
{
    pl_run = 2;
    cs_hush();
    pl_leave();
    cs_on = 0;
}
PL_ONCE void cs_frame(void)                                           /* (from app_frame, while one plays) */
{
    uint32_t t0 = plat_ms(), us;
    float t = pl_time(), end = cs_end();
    pl_poll();
    if (pl_turn) {
        pl_run = 2;
        t = pl_max(0.0f, pl_min(end - 1.0f, t + 5.0f * (float)pl_turn));
        pl_turn = 0;
        cs_game = 0;
        cs_sound_at(t);
        pl_run = 1;
    }
    if (pl_btn & (1u << B_REC))
        pl_show ^= 1u;
    if (pl_latch || (pl_btn & ~(1u << B_REC)) || t >= end || !eo_res_ok()) {
        cs_leave();
        ui.keys = pl_kwas;                                           /* the press that left does nothing else */
        ui.btn = pl_bwas;
        lights();
        return;
    }
    pl_btn = 0;
    cs_picture(pl_min(end - 0.001f, t + 0.0005f * (float)(pl_took > 200u ? 200u : pl_took)));     /* where the sound will be when the picture is half up */
    pl_pics++;
    pl_cnt++;
    us = plat_ms() - t0;
    pl_took = us;
    if (us > pl_slow)
        pl_slow = us;
    if (plat_ms() - pl_sec >= 1000u) {
        pl_fps = (pl_cnt * 1000u + 500u) / (plat_ms() - pl_sec);
        pl_worst = pl_slow;
        pl_cnt = pl_slow = 0;
        pl_sec = plat_ms();
    }
}
