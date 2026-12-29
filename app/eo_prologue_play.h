/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 asilagy */
/* The prologue in the game (eo_prologue.h draws and plays it): the highest key starts it, on the power-on title or on the game select,
 * and any key or button leaves it for the select. Two extras, to see how it runs: REC shows a small readout (pictures a second, the
 * slowest picture, how busy the sound keeps the chip), and knob 1 skips five seconds at a time.
 * It needs the resource region: without it the key does nothing. */
#pragma once

static uint32_t pl_kwas, pl_bwas, pl_btn, pl_pics, pl_show;          /* the panel at the last look; new buttons; pictures drawn; the readout */
static int32_t pl_turn;                                               /* knob 1's clicks */
static uint32_t pl_sec, pl_cnt, pl_slow, pl_fps, pl_worst, pl_took;  /* this second's pictures and its slowest (ms); the last second's */

PL_ONCE void pl_poll(void)                                            /* new presses and turns are kept, also those made while a picture is drawn (input() comes here too) */
{
    uint32_t k = plat_keys() | eo_midi_keys, b = plat_buttons(), i;
    for (i = 0; i < NE; i++) {
        int32_t e = plat_enc((int)i);
        if (i == EN_K1)
            pl_turn += e;
    }
    pl_latch |= k & ~pl_kwas;
    pl_btn |= b & ~pl_bwas;
    pl_kwas = k;
    pl_bwas = b;
}
PL_ONCE void pl_borrow(void)                                          /* the memory is given back empty, so nobody takes the film for their own picture */
{
    uint32_t i, j;
    for (i = 0; i < EO_PIC_SLOTS; i++)
        eo_pic_id[i] = 0;
    for (i = 0; i < TD_N; i++)
        eo_td_buf[i] = 0;                                            /* (the cutscenes' working memory) */
    for (i = 0; i < 3u * KS_N; i++)
        (&eo_ks[0][0])[i] = 0.0f;                                    /* (a cutscene's notes) */
    for (i = 0; i < SK_DL; i++)
        sk_dl[i] = 0;                                                /* (the cutscenes' copy of Van's room) */
    van_room_ix_ok = 0;
    eo_tx_have = 0;
    for (i = 0; i < EO_TX_CAP; i++)
        eo_tx_ram[i] = 0;
    for (j = 0; j < 3u; j++) {
        for (i = 0; i < RV_N; i++)
            eo_rv[j][i] = eo_rv2[j][i] = 0.0f;
        eo_rv_lp[j] = eo_rv2_lp[j] = 0.0f;
    }
}
static void pl_enter(void)
{
    uint32_t i;
    if (!eo_res_ok())
        return;
    app_panic();
    eo_smp_halt++;
    mv_wave_t0 = 0;
    eo_sel_in = 0;
    eo_pad_vol = 0.0f;
    ui.state = ST_PROLOGUE;
    pl_kwas = plat_keys() | eo_midi_keys;
    pl_bwas = plat_buttons();
    pl_latch = pl_btn = pl_pics = pl_show = pl_cnt = pl_slow = pl_fps = pl_worst = pl_took = 0;
    pl_turn = 0;
    lcd_fill(0, 0, 240, 240, C_BLACK);                               /* (and the canvas is free: the panel has taken its last strip) */
    pl_borrow();
    for (i = 0; i < EO_PL_NOISE_BYTES; i++)
        pl_noise[i] = EO_PL_NOISE[i];
    for (i = 0; i < EO_PL_CITY_BYTES; i++)
        pl_city[i] = EO_PL_CITY[i];
    pl_tables();
    pl_sound_tables();
    pl_run = 2;                                                      /* from here the sound is the film's */
    pl_sound_at(0.0f);
    pl_sec = plat_ms();
    pl_run = 1;
}
PL_ONCE void pl_leave(void)
{
    pl_run = 2;
    lcd_fill(0, 0, 240, 240, C_BLACK);
    pl_borrow();
    pl_run = 0;
    sel_enter();
}
PL_ONCE void pl_send(void)                                            /* the picture to the screen, a strip at a time: one is coloured in while the last is on its way */
{
    uint32_t y, i;
    for (y = 0; y < 240u; y += PL_STRIP) {
        uint16_t *o = pl_out + (y / PL_STRIP & 1u) * 240u * PL_STRIP;
        const uint8_t *p = pl_fb + y * 240u;
        for (i = 0; i < 240u * PL_STRIP; i += 4u) {
            o[i] = pl_pal[p[i]];
            o[i + 1u] = pl_pal[p[i + 1u]];
            o[i + 2u] = pl_pal[p[i + 2u]];
            o[i + 3u] = pl_pal[p[i + 3u]];
        }
        lcd_blit(0, y, 240, PL_STRIP, o);
    }
}
PL_SUM char *pl_num(char *p, uint32_t v, const char *after)
{
    if (v > 999u)
        v = 999u;
    if (v > 99u)
        *p++ = (char)('0' + v / 100u);
    if (v > 9u)
        *p++ = (char)('0' + v / 10u % 10u);
    *p++ = (char)('0' + v % 10u);
    while (*after)
        *p++ = *after++;
    *p = 0;
    return p;
}
PL_ONCE void pl_readout(void)
{
    char s[48], *p;
    uint32_t i, x;
    float at = 4.0f;
    pl_glyph g;
    p = pl_num(s, pl_fps, " fps, slowest ");
    p = pl_num(p, pl_worst, " ms, sound ");
    pl_num(p, plat_cpu_pct(), "%");
    pl_flat(8, PLC(120, 230, 140));
    for (i = 0; i < 20u * 240u; i++)
        pl_fb[i] = 0;
    for (x = 0; s[x]; x++) {
        pl_char(19, s[x], at, -4.0f, PLC(120, 230, 140), 1.0f, 88, 0.0f);
        at += pl_letter(19, s[x], &g) ? g.adv : 0.0f;
    }
}
PL_ONCE void pl_frame(void)                                           /* (from app_frame, while it plays) */
{
    uint32_t t0 = plat_ms(), us;
    float t = pl_time();
    pl_poll();
    if (pl_turn) {                                                   /* skip: the sound stops, moves and goes on */
        pl_run = 2;
        t = pl_max(0.0f, pl_min(PL_END - 1.0f, t + 5.0f * (float)pl_turn));
        pl_turn = 0;
        pl_sound_at(t);
        pl_run = 1;
    }
    if (pl_btn & (1u << B_REC))
        pl_show ^= 1u;
    if (pl_latch || (pl_btn & ~(1u << B_REC)) || t >= PL_END || !eo_res_ok()) {
        pl_leave();
        ui.keys = pl_kwas;                                           /* the press that left does nothing else */
        ui.btn = pl_bwas;
        lights();
        return;
    }
    pl_btn = 0;
    pl_scenes(pl_min(PL_END, t + 0.001f * (float)(pl_took > 150u ? 150u : pl_took)));     /* where the sound will be when the picture is up */
    if (pl_show)
        pl_readout();
    pl_send();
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
