/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 asilagy */
/* Tuna Tuner's strings: the root and up to four fishing lines, each at any pitch (a phase step, not a MIDI note), so a
 * line can sit a few cents off and beat against the root. Held (a steady tone) or plucked (bright at first, then it
 * rings and dies away). The warm table (harmonics 1 to 7) gives the partials that beat for an octave, a fifth or a
 * fourth; the soft table is what a plucked string mellows into. Included into app.c after the voices' tables; the
 * audio interrupt calls eo_tt_next once a sample (rend_part), the game (eo_tt_game.h) sets the volatile fields. */
#define TT_V 5u                          /* voice 0: the root; 1 to 4: the lines */
#define TT_GAIN 0.36f                    /* a voice at full level, before MASTER (five at once peak near -12 dBFS at half MASTER in the simulator) */
#define TT_DECAY 0.99999093f             /* a plucked string: exp(-t / 2.5 s), per sample */
static volatile float eo_tt_inc[TT_V];   /* the phase step per sample (eo_note_inc0 times the detune); 0: off */
static volatile float eo_tt_vol[TT_V];   /* its level, 0..1 (glides there in about 5 ms, so nothing clicks) */
static volatile uint32_t eo_tt_pl[TT_V]; /* counted up: pluck it again */
static volatile uint8_t eo_tt_on;        /* the strings are in use (the game is open) */
static volatile uint8_t eo_tt_pluck;     /* 1: plucked strings (they die away); 0: held */
static volatile float eo_tt_amp[TT_V];   /* (for the screen: how loud each one rings now, 0..1) */
static PLAT_POOL float tt_ph[TT_V], tt_lv[TT_V], tt_dec[TT_V];
static PLAT_POOL uint32_t tt_seen[TT_V], tt_n;
static uint8_t tt_quiet = 1;

static float eo_tt_next(void)            /* one sample of the strings */
{
    uint32_t v;
    float out = 0.0f;
    if (!eo_tt_on && tt_quiet)
        return 0.0f;
    tt_quiet = !eo_tt_on;
    for (v = 0; v < TT_V; v++) {
        float inc = eo_tt_inc[v], tgt, x;
        if (tt_seen[v] != eo_tt_pl[v]) { /* a pluck: from where it is, so a string still ringing does not click */
            tt_seen[v] = eo_tt_pl[v];
            tt_dec[v] = 1.0f;
        }
        tgt = inc > 0.0f ? eo_tt_vol[v] * (eo_tt_pluck ? tt_dec[v] : 1.0f) : 0.0f;
        tt_lv[v] += (tgt - tt_lv[v]) * 0.0045f;
        if (eo_tt_pluck)
            tt_dec[v] *= TT_DECAY;
        if (tt_lv[v] < 0.00002f && tgt <= 0.0f)
            continue;
        tt_quiet = 0;
        if (inc > 0.0f) {                /* (a voice turned off keeps its last pitch while it fades) */
            tt_ph[v] += inc;
            if (tt_ph[v] >= 1.0f)
                tt_ph[v] -= 1.0f;
        }
        {
            float soft = eo_lookup(eo_wt_soft, tt_ph[v]), bright = eo_tt_pluck ? 0.35f + 0.65f * tt_dec[v] : 0.75f;
            x = soft + (eo_lookup(eo_wt, tt_ph[v]) - soft) * bright;
        }
        out += x * tt_lv[v];
    }
    if (++tt_n >= 256u) {                /* the screen's copy, now and then */
        tt_n = 0;
        for (v = 0; v < TT_V; v++)
            eo_tt_amp[v] = tt_lv[v];
    }
    return out * TT_GAIN;
}
