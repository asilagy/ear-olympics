/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 asilagy */
/* Tuna Tuner: the bear fisherman's game. Included into app.c (one unity build) after Chord Detective, before the select's
 * "go". The root sounds first, then his fishing line joins it, out of tune. You turn a knob (K1; K1 to K4 when he has
 * more lines) until it is in tune and press PLAY to lock it in. A miss plays it as it should be, then as you left it, so
 * every mistake is a lesson. Untimed. The levels and the rounds are in eo_tunatuner.h, the strings' sound in
 * eo_tt_voice.h; this is the round, the screen and his lines (the dialogue sheet: docs/TUNA-TUNER-LINES.md, a draft).
 * His rule (a proposal, DRAFT): every tiny act is a moral question to him, and he apologizes to whatever is on the other
 * end of it (the tuna, the line, the knob, you). Underneath: is his peace courage, or avoidance? The rare slips ask it. */
#include "eo_tunatuner.h"

enum { TT_TITLE, TT_TUNE, TT_RIGHT, TT_TEACH, TT_NEXT, TT_UP, TT_DONE };
#define TT_BEAR 5u                       /* the bear in the cast pictures (app/res/eo_cast.h) */
#define TT_TOP set.gx[0]                 /* the saved progress: levels passed (0 to 10), in the newer games' bytes */
#define TT_ROOT_MS 900u                  /* the root alone, before the lines join it */
#define TT_RIGHT_MS 2600u                /* a right answer: his line, then the next round by itself (any key goes on sooner) */
#define TT_TEACH_MS 1900u                /* a miss: as it should be for this long, then as you left it */
#define TT_REPLUCK 0.3f                  /* a plucked line turned after it has died below this rings again (with the root) */

static PLAT_POOL struct {
    tt_round_t r;
    int16_t c[TT_LINES];                 /* each line now: cents from its target */
    int16_t lock[TT_LINES];              /* where they were when you locked them in */
    uint8_t ph, lvl, prog, focus, visits, said_n, slip_ago, last_root, step, shot, tries, joined, cutaway;
    uint8_t last_line[8];                /* per line set: the last one said, so none repeats back to back */
    uint32_t t0, kn_ms[TT_LINES], drift_ms, pluck_ms;
    int32_t drift_q[TT_LINES];           /* the slip, in hundredths of a cent, per line */
    uint8_t drift_rate[TT_LINES];        /* each line's own slip speed (percent of the level's) */
    const char *line;
    char buf[112];
} tt;
static uint8_t tt_force_slip;            /* a test hook: the next right answer is a slip */

/* ---- his lines (all DRAFT, for Andrew to shape: docs/TUNA-TUNER-LINES.md; '#' is a number) */
static const char *const TT_L_HELLO[] = {"Hello. I'm going to tune my line now. I've told the tuna. They deserve to know."};
static const char *const TT_L_BACK[] = {"You came back. I'm sorry about last time. I don't know what I did, but I'm sorry.", "Visit #. I've been practicing my apology. To the tuna. It went well, I think."};
static const char *const TT_L_ASK[] = {"Here's the root. Bring my line to it. Gently. It's under enough tension already.", "Turn the knob till they agree. Nobody has to win.", "Listen for the wobble. A wobble is two notes that haven't made peace yet.", "Root first. Then my line. Then, if everyone's comfortable, we tune."};
static const char *const TT_L_AGAIN[] = {"Once more, from the root. Take all the time you need. I'm not going anywhere. I'm a bear."};
static const char *const TT_L_RIGHT[] = {"In tune. Thank you. I'll tell the tuna it was done with care.", "There. Nobody got hurt. That's all I ask of a morning.", "The wobble's gone. The line is at peace. So is the tuna. So am I, mostly.", "# cents off. I don't know what a cent is. It sounded kind.", "Perfect. Sorry. Was that too loud? I get excited."};
static const char *const TT_L_SHARP[] = {"A little sharp. Too much tension. I know the feeling. Here's where it wanted to be.", "Sharp. You pulled it a bit tight. It forgives you. Listen."};
static const char *const TT_L_FLAT[] = {"A little flat. We were too gentle. That happens to me a lot. Here's where it wanted to be.", "Flat. It went slack. I understand that more than I should. Listen."};
static const char *const TT_L_SOME[] = {"Some of them aren't at peace yet. That's on me. First how it should be, then how we left it."};
static const char *const TT_L_UP[] = {"Level #. I'm going to go apologize to the last one.", "You've earned this. I'd give you a fish, but I couldn't.", "Level #. More lines, more feelings. I'm ready. I'm not ready. I'm ready."};
static const char *const TT_L_SLIP1[] = {"Sometimes I think I'm not a pacifist. I think I'm just scared of the tuna.", "I put the tuna back every time. I tell myself it's kindness. It might just be easier.", "My father fished. He never said sorry once. I say it for both of us."};
static const char *const TT_L_SLIP2[] = {"If I let the line go slack, nobody gets hurt. Nobody catches anything either. I'm told that's a choice.", "Holding the line is the hard part. Letting go is so easy it feels like kindness.", "I'm very big. People expect me to push. I'd rather hold."};
static const char *const TT_L_DONE[] = {"All tuned. All of them. I'm going to keep holding it. I think that's the brave part."};
#define TT_NL(a) (sizeof(a) / sizeof(a[0]))
enum { TS_BACK, TS_ASK, TS_RIGHT, TS_WRONG, TS_UP, TS_SLIP1, TS_SLIP2 };   /* the sets that rotate */
/* the memos before a level with something new (DRAFT) */
static const struct { uint8_t lvl; const char *line; } TT_MEMO[] = {
    {4, "No more wobbling on the screen. You'll have to hear it. I believe in you. Sorry, is that pressure?"},
    {5, "From now on I pluck the line. Pluck. Sorry. It rings, then it fades. Like most things."},
    {7, "Two lines now. Knob 1 and knob 2. I can't choose between them, so you'll have to tune both."},
    {10, "The lines keep slipping. Every time, I let them. Today we hold. Even if it's hard. Especially if it's hard."},
};

static void tt_say(const char *s, uint32_t num)   /* he says it: '#' becomes num */
{
    uint32_t i, n = 0;
    for (i = 0; s[i] && n < sizeof tt.buf - 4u; i++) {
        if (s[i] == '#') {
            if (num >= 100u)
                tt.buf[n++] = (char)('0' + num / 100u % 10u);
            if (num >= 10u)
                tt.buf[n++] = (char)('0' + num / 10u % 10u);
            tt.buf[n++] = (char)('0' + num % 10u);
        } else
            tt.buf[n++] = s[i];
    }
    tt.buf[n] = 0;
    tt.line = tt.buf;
    tt.said_n++;
    ui.redraw = 1;
}
static const char *tt_pick(uint32_t set_ix, const char *const *l, uint32_t n)   /* one of the set, not the one said last */
{
    uint32_t i = n > 1u ? eo_rng(&eo_seed) % n : 0u;
    if (n > 1u && i == tt.last_line[set_ix])
        i = (i + 1u) % n;
    tt.last_line[set_ix] = (uint8_t)i;
    return l[i];
}

static uint32_t tt_open(void)            /* the highest level you may pick */
{
    uint32_t top = TT_TOP;
    if (set.pad & 1u)
        return TT_LEVELS;
    return top + 1u > TT_LEVELS ? TT_LEVELS : top + 1u;
}

/* ---- the sound: the root (voice 0) and the lines (1 to 4), from the phase and the cents */
static float tt_hz(uint32_t k, int32_t cents)   /* line k at cents from its target (k 0xFF: the root) */
{
    int32_t note = KEY_NOTE0 + (int32_t)tt.r.root + (k < TT_LINES ? tt.r.iv[k] : 0);
    return 440.0f * fm_exp2f((float)(note - 69) / 12.0f + (float)cents / 1200.0f);
}

static void tt_sound(uint32_t now)       /* the voices, from the phase: called on every change and every frame */
{
    uint32_t k, n = tt.r.lines, on = tt.ph == TT_TUNE || tt.ph == TT_TEACH || tt.ph == TT_RIGHT;
    const tt_level_t *lv = tt_level(tt.lvl);
    eo_tt_pluck = (uint8_t)(lv->pluck || tt.ph == TT_TEACH);   /* (the lesson is plucked, so its two halves are heard apart) */
    eo_tt_inc[0] = on ? tt_hz(0xFFu, 0) / 44100.0f : 0.0f;
    eo_tt_vol[0] = tt.ph == TT_TUNE || (tt.ph == TT_TEACH && tt.step < 2u) ? 1.0f : tt.ph == TT_RIGHT && now - tt.t0 < 1200u ? 0.6f : 0.0f;
    for (k = 0; k < TT_LINES; k++) {
        float vol = 0.0f;
        int32_t c = tt.c[k];
        if (k < n && on) {
            if (tt.ph == TT_TUNE)
                vol = !tt.joined ? 0.0f : lv->pluck || n == 1u || k == tt.focus ? 0.85f : 0.35f;   /* held: the line you turn last is loudest */
            else if (tt.ph == TT_TEACH) {
                c = tt.step == 0u ? 0 : tt.lock[k];   /* as it should be, then as you left it */
                vol = tt.step < 2u ? 0.85f : 0.0f;
            } else {
                c = tt.lock[k];
                vol = now - tt.t0 < 1200u ? 0.6f : 0.0f;
            }
        }
        eo_tt_inc[k + 1u] = k < n && on ? tt_hz(k, c) / 44100.0f : 0.0f;
        eo_tt_vol[k + 1u] = vol;
    }
}

static void tt_pluck(uint32_t lines_too) /* ring the root (and the lines) again */
{
    uint32_t k;
    eo_tt_pl[0]++;
    for (k = 0; lines_too && k < tt.r.lines; k++)
        eo_tt_pl[k + 1u]++;
}

static void tt_silence(void)
{
    uint32_t k;
    for (k = 0; k < TT_V; k++)
        eo_tt_vol[k] = 0.0f;
}

/* ---- the round */
static void tt_round(void)
{
    uint32_t k;
    const tt_level_t *lv = tt_level(tt.lvl);
    eo_seed_once();
    tt_generate(tt.lvl, &eo_seed, tt.last_root, &tt.r);
    tt.last_root = tt.r.root;
    for (k = 0; k < TT_LINES; k++) {
        tt.c[k] = tt.r.start[k];
        tt.lock[k] = 0;
        tt.drift_q[k] = 0;
        tt.drift_rate[k] = (uint8_t)(60u + eo_rng(&eo_seed) % 81u);   /* 60 to 140 percent of the level's slip */
        tt.kn_ms[k] = 0;
    }
    (void)lv;
    tt.focus = 0;
    tt.tries = 0;
    tt.joined = 0;
    tt.ph = TT_TUNE;
    tt.t0 = tt.drift_ms = tt.pluck_ms = plat_ms();
    tt_say(tt_pick(TS_ASK, TT_L_ASK, TT_NL(TT_L_ASK)), 0);
    tt_sound(tt.t0);
    tt_pluck(0);                         /* the root first */
    app_say("TUNE THE LINE", tt.r.lines > 1u ? "KNOBS, THEN PLAY" : "K1, THEN PLAY");
}

static void tt_again(void)               /* any key: from the root again */
{
    tt.t0 = plat_ms();
    tt.joined = 0;
    tt_say(TT_L_AGAIN[0], 0);
    tt_sound(tt.t0);
    tt_pluck(0);
}

static void tt_title(void)
{
    tt.ph = TT_TITLE;
    tt_silence();
    if (tt.visits <= 1u)
        tt_say(TT_L_HELLO[0], 0);
    else
        tt_say(tt.visits >= 3u ? TT_L_BACK[1] : TT_L_BACK[0], tt.visits);
}

static void tt_enter(void)
{
    uint32_t v = tt.visits, k;
    for (k = 0; k < sizeof tt; k++)
        ((uint8_t *)&tt)[k] = 0;
    for (k = 0; k < sizeof tt.last_line; k++)
        tt.last_line[k] = 0xFFu;
    tt.visits = (uint8_t)(v < 99u ? v + 1u : v);
    if (TT_TOP > TT_LEVELS) {            /* not a real record */
        TT_TOP = 0;
        set_dirty = 1;
    }
    tt.lvl = (uint8_t)tt_open();
    tt.slip_ago = 9;
    tt.last_root = 0xFFu;
    ui.state = ST_TT;
    ui.text = TX_READY;
    eo_drone_set(-1, 0.0f);
    tt_silence();
    eo_tt_on = 1;
    tt_title();
    app_say("TUNA TUNER", "");
}

static void tt_end(void)
{
    seq_on = 0;
    seq_lit = 0;
    voice_note = -1;
    tt_silence();
    eo_tt_on = 0;
    if (set_dirty && !bu_held)
        store_now();
    sel_enter();
    sel_cur = 7;                         /* back on his page of the select */
}

static void tt_begin_level(void)
{
    uint32_t i;
    tt.prog = 0;
    for (i = 0; i < TT_NL(TT_MEMO); i++)
        if (TT_MEMO[i].lvl == tt.lvl) {  /* something new: he says so first */
            tt.ph = TT_NEXT;
            tt_silence();
            tt_say(TT_MEMO[i].line, 0);
            app_say("MEMO", "");
            return;
        }
    tt_round();
}

static uint32_t tt_worst(const int16_t *c)   /* the farthest line from its target, in cents (absolute) */
{
    uint32_t k, w = 0;
    for (k = 0; k < tt.r.lines; k++) {
        uint32_t a = (uint32_t)(c[k] < 0 ? -c[k] : c[k]);
        if (a > w)
            w = a;
    }
    return w;
}

static void tt_right(void)
{
    uint32_t slip = 0;
    tt.ph = TT_RIGHT;
    tt.t0 = plat_ms();
    tt.prog++;
    tt.cutaway = (uint8_t)(eo_rng(&eo_seed) % 3u == 0u);   /* about one right answer in three: he lets a tuna go */
    app_say("IN TUNE", "");
    tt.slip_ago = (uint8_t)(tt.slip_ago < 99u ? tt.slip_ago + 1u : 99u);
    if (tt.lvl >= 4u && (tt_force_slip || (tt.slip_ago >= 3u && eo_rng(&eo_seed) % 5u == 0u)))
        slip = 1;
    tt_force_slip = 0;
    if (slip) {
        tt.slip_ago = 0;
        tt.cutaway = 1;                  /* (a slip is said with the tuna in his hands) */
        if (tt.lvl >= 7u)
            tt_say(tt_pick(TS_SLIP2, TT_L_SLIP2, TT_NL(TT_L_SLIP2)), 0);
        else
            tt_say(tt_pick(TS_SLIP1, TT_L_SLIP1, TT_NL(TT_L_SLIP1)), 0);
    } else
        tt_say(tt_pick(TS_RIGHT, TT_L_RIGHT, TT_NL(TT_L_RIGHT)), tt_worst(tt.lock));
    tt_sound(tt.t0);
}

static void tt_wrong(uint32_t in)        /* in: the lines that were in tune */
{
    uint32_t k, out = 0;
    int32_t sum = 0;
    for (k = 0; k < tt.r.lines; k++)
        if (!(in & (1u << k))) {
            out++;
            sum += tt.lock[k];
        }
    tt.ph = TT_TEACH;
    tt.step = 0;
    tt.tries++;
    tt.t0 = plat_ms();
    if (tt.r.lines > 1u && out > 1u)
        tt_say(TT_L_SOME[0], 0);
    else if (sum > 0)
        tt_say(tt_pick(TS_WRONG, TT_L_SHARP, TT_NL(TT_L_SHARP)), 0);
    else
        tt_say(tt_pick(TS_WRONG, TT_L_FLAT, TT_NL(TT_L_FLAT)), 0);
    tt_sound(tt.t0);
    tt_pluck(1);
    app_say("NOT YET", "AS IT SHOULD BE");
}

static void tt_lock(void)                /* PLAY: lock them in */
{
    uint32_t k, in;
    for (k = 0; k < TT_LINES; k++)
        tt.lock[k] = tt.c[k];
    in = tt_in_tune(tt.lvl, &tt.r, tt.lock);
    if (in == (1u << tt.r.lines) - 1u)
        tt_right();
    else
        tt_wrong(in);
}

static void tt_after(void)               /* a right answer's line is done: the next round, or the level is passed */
{
    if (tt.prog >= tt_level(tt.lvl)->rounds) {
        tt_silence();
        if (TT_TOP < tt.lvl) {           /* a level passed is kept, now, in the quiet */
            TT_TOP = tt.lvl;
            set_dirty = 1;
            store_now();
        }
        if (tt.lvl >= TT_LEVELS) {
            tt.ph = TT_DONE;
            tt_say(TT_L_DONE[0], 0);
            app_say("ALL LEVELS", "COMPLETE");
        } else {
            tt.ph = TT_UP;
            seq_on = 0;                  /* a low, gentle three-note rise: as celebratory as he gets */
            mv_sfx(0, 0, 220, 7, V_WARM);
            mv_sfx(1, 260, 220, 11, V_WARM);
            mv_sfx(2, 520, 420, 14, V_WARM);
            seq_n = 3;
            seq_end = 1000;
            eo_seq_start(0, 0);
            tt_say(tt_pick(TS_UP, TT_L_UP, TT_NL(TT_L_UP)), tt.lvl + 1u);
            app_say("LEVEL UP", "");
        }
        return;
    }
    tt_round();
}

static void tt_knob(uint32_t k, int32_t e)   /* knob k (0 is K1) turned e clicks */
{
    uint32_t now = plat_ms();
    if (tt.ph == TT_TITLE) {             /* K1 on the title: the level, among the open ones */
        int32_t l;
        if (k)
            return;
        l = clamp((int32_t)tt.lvl + (e > 0 ? 1 : -1), 1, (int32_t)tt_open());
        if (l != (int32_t)tt.lvl) {
            tt.lvl = (uint8_t)l;
            ui.redraw = 1;
        }
        return;
    }
    if (tt.ph != TT_TUNE || k >= tt.r.lines)
        return;
    tt.c[k] = (int16_t)tt_clamp_off(tt.c[k] + tt_step(e, now - tt.kn_ms[k]));
    tt.kn_ms[k] = now;
    tt.focus = (uint8_t)k;
    if (!tt.joined) {                    /* turning during the root's moment: the line joins now */
        tt.joined = 1;
        if (tt_level(tt.lvl)->pluck)
            eo_tt_pl[k + 1u]++;
    }
    if (tt_level(tt.lvl)->pluck && eo_tt_amp[k + 1u] < TT_REPLUCK * 0.85f && now - tt.pluck_ms > 400u) {
        tt.pluck_ms = now;               /* it has died away: the root and this line ring again */
        eo_tt_pl[0]++;
        eo_tt_pl[k + 1u]++;
    }
    tt_sound(now);
    ui.redraw = 1;
}

static void tt_press(uint32_t new_keys, uint32_t new_btn)
{
    if (new_btn & (1u << B_HOME)) {
        tt_end();
        return;
    }
    switch (tt.ph) {
    case TT_TITLE:
        if (new_btn & (1u << B_PLAY))
            tt_begin_level();
        return;
    case TT_TUNE:
        if (new_btn & (1u << B_PLAY))
            tt_lock();
        else if (new_keys)
            tt_again();
        return;
    case TT_RIGHT:
        if (new_keys || (new_btn & (1u << B_PLAY)))
            tt_after();
        return;
    case TT_TEACH:
        if (tt.step >= 2u && (new_keys || (new_btn & (1u << B_PLAY))))
            tt_round();                  /* a new round: the missed one does not count */
        return;
    case TT_NEXT:
        if (new_keys || (new_btn & (1u << B_PLAY)))
            tt_round();
        return;
    case TT_UP:
        if (!seq_on && (new_btn & (1u << B_PLAY))) {
            tt.lvl++;
            tt_begin_level();
        }
        return;
    case TT_DONE:
        if (new_btn & (1u << B_PLAY))
            tt_title();
        return;
    }
}

static void tt_tick(uint32_t now)
{
    const tt_level_t *lv = tt_level(tt.lvl);
    if (tt.ph == TT_TUNE) {
        if (!tt.joined && now - tt.t0 >= TT_ROOT_MS) {   /* the root has sounded alone: the lines join it */
            uint32_t k;
            tt.joined = 1;
            for (k = 0; k < tt.r.lines; k++)
                eo_tt_pl[k + 1u]++;
            ui.redraw = 1;
        }
        if (lv->drift && tt.joined && now - tt.drift_ms >= 100u) {   /* the lines slip flat, each at its own speed */
            uint32_t k, steps = (now - tt.drift_ms) / 100u;
            tt.drift_ms += steps * 100u;
            for (k = 0; k < tt.r.lines; k++) {
                tt.drift_q[k] += (int32_t)(steps * lv->drift * tt.drift_rate[k]);   /* (hundredths of a cent: drift cents per 10 s is drift per 100 ms in hundredths, times the percent) */
                while (tt.drift_q[k] >= 10000) {
                    tt.drift_q[k] -= 10000;
                    tt.c[k] = (int16_t)tt_clamp_off(tt.c[k] - 1);
                }
            }
        } else if (!lv->drift)
            tt.drift_ms = now;
        if (lv->pluck && tt.joined && now - tt.pluck_ms > 9000u && eo_tt_amp[1] < 0.02f) {
            tt.pluck_ms = now;           /* (a long think on a plucked level: it rings again by itself now and then) */
            tt_pluck(1);
        }
    }
    if (tt.ph == TT_TEACH && tt.step < 2u && now - tt.t0 >= (uint32_t)(tt.step + 1u) * TT_TEACH_MS) {
        tt.step++;                       /* as it should be, then as you left it, then quiet */
        if (tt.step == 1u) {
            tt_pluck(1);
            app_say("AS YOU LEFT IT", "");
        } else
            app_say("ANY KEY", "NEXT ROUND");
        ui.redraw = 1;
    }
    if (tt.ph == TT_RIGHT && now - tt.t0 >= TT_RIGHT_MS + (uint32_t)eo_strlen(tt.line) * 25u)
        tt_after();
    tt_sound(now);
    if (tt.ph == TT_TUNE || tt.ph == TT_TEACH || (tt.ph == TT_RIGHT && now - tt.t0 < 1500u)) {
        static uint32_t last;            /* the lines move: about 25 pictures a second */
        if (now / 40u != last) {
            last = now / 40u;
            ui.redraw = 1;
        }
    }
}

static void tt_key_levels(uint32_t *bright, uint32_t *mid, uint32_t *dim)
{
    *bright = ui.keys;
    *mid = 0u;
    *dim = 0u;
    if (tt.ph == TT_TUNE || tt.ph == TT_TEACH)
        *mid = 1u << tt.r.root;          /* the root's key, steady: what everything is tuned against */
}

/* ---- the screen: a lake at dawn, the bear on his dock, his lines down into the water, and what he says */
#define TT_INK EO_RGB(214, 170, 96)
#define TT_ROD_X 139                     /* the rod's tip, where the lines start (his picture at 3/2 from (108, 30)) */
#define TT_ROD_Y 34
#define TT_WATER 100                     /* the water's top */
static const char *const TT_IVN[20] = {"SAME", "", "", "", "", "FOURTH", "", "FIFTH", "", "", "", "", "OCTAVE", "", "", "", "", "", "", "12TH"};

static int32_t tt_bob_x(uint32_t k, uint32_t n)   /* where line k meets the water */
{
    return n <= 1u ? 70 : 22 + (int32_t)(k * 92u / (n - 1u));
}

static void tt_line(uint32_t k, uint32_t now)     /* one fishing line, from the rod to its float; it shakes as it sounds */
{
    int32_t x1 = tt_bob_x(k, tt.r.lines), y1 = TT_WATER + 10, y, h = y1 - TT_ROD_Y;
    float amp = eo_tt_amp[k + 1u], a;
    const tt_level_t *lv = tt_level(tt.lvl);
    a = amp * 5.0f;                      /* how far it shakes, at its middle */
    if (lv->wobble && tt.ph == TT_TUNE) {/* the beat, made visible: the shake swells and fades as fast as you hear it */
        float f = tt_hz(k, 0), beat = f * (float)tt_beat_harm(tt.r.iv[k]) * fm_fabsf(fm_exp2f((float)tt.c[k] / 1200.0f) - 1.0f);
        if (beat > 7.0f)                 /* too fast to follow: a rough, nervous shake */
            a *= 0.6f + 0.4f * (float)((now / 40u * 7u) % 5u) / 4.0f;
        else
            a *= fm_fabsf(fm_cosf(3.14159265f * beat * (float)now / 1000.0f));
    }
    if (((now / 40u) & 1u))
        a = -a;
    for (y = 0; y <= h; y += 2) {
        int32_t x = TT_ROD_X + (x1 - TT_ROD_X) * y / h;
        float s = (float)y / (float)h;
        x += (int32_t)(a * 4.0f * s * (1.0f - s));
        mrect(x, TT_ROD_Y + y, 1, 2, EO_RGB(230, 230, 220));
    }
    mrect(x1 - 2, y1 - 2, 5, 4, EO_RGB(220, 60, 50));   /* the float */
    mrect(x1 - 2, y1 - 2, 5, 1, C_WHITE);
}

static void tt_meter(void)               /* after PLAY: where each line was, on a tuner's scale (-50 to +50 cents) */
{
    uint32_t k, n = tt.r.lines;
    int32_t tol = tt_level(tt.lvl)->tol, x0 = 10, w = 100, y0 = 32;
    char t[24];
    mrect(x0 - 4, y0, w + 8, 18 + 12 * (int32_t)n + 14, EO_RGB(20, 24, 30));
    mrect(x0 - 4, y0, w + 8, 1, TT_INK);
    {
        const char *h = tt.ph == TT_RIGHT ? "IN TUNE" : tt.step == 0u ? "AS IT SHOULD BE" : "AS YOU LEFT IT";
        mtext(x0 + w / 2 - text_w(&FONT_XS, h) / 2, y0 + 3, &FONT_XS, h, tt.ph == TT_RIGHT ? EO_RGB(110, 210, 120) : C_WHITE);
    }
    for (k = 0; k < n; k++) {
        int32_t y = y0 + 18 + 12 * (int32_t)k, c = tt.lock[k], m;
        int32_t in = c >= -tol && c <= tol;
        mrect(x0, y + 4, w, 1, EO_RGB(90, 96, 104));
        mrect(x0 + w / 2 - tol, y + 2, tol * 2 + 1, 5, EO_RGB(40, 110, 60));   /* the window that counts */
        mrect(x0 + w / 2, y, 1, 9, C_WHITE);
        m = c < -50 ? -50 : c > 50 ? 50 : c;
        if (tt.ph == TT_TEACH && tt.step == 0u)
            m = 0;                       /* (the lesson's first half: it sits on the target) */
        mrect(x0 + w / 2 + m - 1, y, 3, 9, in || (tt.ph == TT_TEACH && tt.step == 0u) ? EO_RGB(120, 230, 130) : EO_RGB(240, 90, 70));
        if (n > 1u) {
            t[0] = 'K'; t[1] = (char)('1' + k); t[2] = 0;
            mtext(x0 - 2, y, &FONT_XS, t, C_GRAY);
        }
    }
    {                                    /* in words: the worst line, sharp or flat */
        uint32_t i, kw = 0, worst = 0, ln = 0;
        for (i = 0; i < n; i++) {
            uint32_t a = (uint32_t)(tt.lock[i] < 0 ? -tt.lock[i] : tt.lock[i]);
            if (a >= worst) {
                worst = a;
                kw = i;
            }
        }
        if (worst == 0u) {
            const char *s = "SPOT ON";
            while (s[ln]) { t[ln] = s[ln]; ln++; }
        } else {
            if (worst >= 100u) t[ln++] = (char)('0' + worst / 100u % 10u);
            if (worst >= 10u) t[ln++] = (char)('0' + worst / 10u % 10u);
            t[ln++] = (char)('0' + worst % 10u);
            {
                const char *s = tt.lock[kw] > 0 ? " CENTS SHARP" : " CENTS FLAT";
                for (i = 0; s[i]; i++) t[ln++] = s[i];
            }
        }
        t[ln] = 0;
        mtext(x0 + w / 2 - text_w(&FONT_XS, t) / 2, y0 + 18 + 12 * (int32_t)n, &FONT_XS, t, C_GRAY);
    }
}

static void tt_scene(uint32_t now)
{
    uint32_t k, n = tt.r.lines;
    int32_t i, y;
    char lb[8];
    if (tt.ph == TT_RIGHT && tt.cutaway && eo_res_ok()) {   /* the cutaway: he lets a tuna go, very gently (his left side is out of the picture) */
        mrect(0, 0, 240, 158, EO_RGB(70, 120, 160));
        mrect(0, 120, 240, 38, EO_RGB(40, 82, 120));
        cast_paint(TT_BEAR, 1u, 0, 12, 2, 1);
    } else {
        mrect(0, 26, 240, 30, EO_RGB(236, 188, 140));          /* dawn */
        mrect(0, 56, 240, 26, EO_RGB(214, 196, 170));
        mrect(0, 82, 240, 18, EO_RGB(176, 190, 196));
        mrect(0, 90, 240, 10, EO_RGB(96, 124, 120));            /* the far shore */
        for (i = 0; i < 12; i++)
            mrect(i * 22 + (i & 1) * 7, 84 - (i * 5 % 7), 9, 8 + (i * 5 % 7), EO_RGB(70, 98, 92));   /* pines */
        mrect(0, TT_WATER, 240, 58, EO_RGB(52, 96, 132));       /* the lake */
        for (i = 0; i < 7; i++)
            mrect((i * 37 + (int32_t)(now / 90u) % 40) % 230, TT_WATER + 6 + i * 7, 14, 1, EO_RGB(86, 132, 166));
        {                                /* the tuna, under the water, waiting politely */
            int32_t tx = 40 + (int32_t)((now / 60u) % 120u);
            if (tx > 100)
                tx = 200 - tx;
            mrect(tx, 138, 22, 7, EO_RGB(36, 66, 96));
            mrect(tx + 4, 136, 12, 11, EO_RGB(36, 66, 96));
            mrect(tx + 22, 136, 5, 11, EO_RGB(36, 66, 96));
        }
        mrect(116, 132, 124, 8, EO_RGB(120, 84, 52));           /* his dock */
        mrect(116, 132, 124, 1, EO_RGB(160, 118, 76));
        mrect(126, 140, 5, 18, EO_RGB(86, 60, 38));
        mrect(206, 140, 5, 18, EO_RGB(86, 60, 38));
        cast_paint(TT_BEAR, 0u, 108, 30, 3, 2);
        if (tt.ph == TT_TUNE || tt.ph == TT_TEACH || tt.ph == TT_RIGHT)
            for (k = 0; k < n; k++)
                tt_line(k, now);
        if (n && (tt.ph == TT_TUNE || tt.ph == TT_TEACH || tt.ph == TT_RIGHT))
            for (k = 0; k < n; k++) {    /* under each float: its knob and what it tunes to */
                const char *iv = TT_IVN[tt.r.iv[k] >= 0 && tt.r.iv[k] < 20 ? tt.r.iv[k] : 0];
                int32_t x = tt_bob_x(k, n);
                lb[0] = 'K'; lb[1] = (char)('1' + k); lb[2] = 0;
                mtext(x - text_w(&FONT_XS, lb) / 2, TT_WATER + 14, &FONT_XS, lb, k == tt.focus && n > 1u ? TT_INK : C_WHITE);
                mtext(x - text_w(&FONT_XS, iv) / 2, TT_WATER + 25, &FONT_XS, iv, EO_RGB(190, 210, 226));
            }
        if (tt.ph == TT_RIGHT || (tt.ph == TT_TEACH))
            tt_meter();
        {
            const char *h = 0;
            switch (tt.ph) {
            case TT_TITLE: h = "PLAY: BEGIN   K1: LEVEL"; break;
            case TT_TUNE: h = n > 1u ? "TURN THE KNOBS   PLAY: LOCK IN" : "TURN K1   PLAY: LOCK IN"; break;
            case TT_TEACH: h = tt.step >= 2u ? "ANY KEY: NEXT ROUND" : 0; break;
            case TT_NEXT: h = "ANY KEY: GO ON"; break;
            case TT_UP: h = "PLAY: NEXT LEVEL"; break;
            case TT_DONE: h = "PLAY: AGAIN"; break;
            }
            if (h) {
                mrect(0, 146, 240, 12, EO_RGB(30, 46, 62));
                mctext(147, &FONT_XS, h, C_WHITE);
            }
        }
    }
    mrect(0, 0, 240, 26, C_BLACK);
    mgame(4, &FONT_B, "TUNA TUNER", TT_INK);
    lb[0] = 'L'; lb[1] = 'V'; lb[2] = ' ';
    if (tt.lvl >= 10u) { lb[3] = '1'; lb[4] = '0'; lb[5] = 0; }
    else { lb[3] = (char)('0' + tt.lvl); lb[4] = 0; }
    mtext(4, 8, &FONT_XS, lb, C_GRAY);
    if (tt.ph != TT_TITLE) {             /* the rounds toward the level: small floats */
        uint32_t r = tt_level(tt.lvl)->rounds;
        for (k = 0; k < r; k++)
            mrect(236 - (int32_t)(r - k) * 7, 10, 5, 6, k < tt.prog ? EO_RGB(220, 60, 50) : EO_RGB(70, 68, 60));
    }
    mrect(0, 158, 240, 82, EO_RGB(30, 46, 62));            /* what he says: slowly, in a soft box */
    mrect(4, 160, 232, 76, EO_RGB(18, 26, 36));
    y = 166;
    if (tt.line)
        pp_wrap(10, y, 220, &FONT_S, tt.line, C_WHITE, 17, 0);
}

static void tt_bands(uint32_t now)
{
    static const uint8_t HY[3] = {0, 80, 160};
    uint32_t i;
    for (i = 0; i < 3u; i++) {
        mv_oy = HY[i];
        mv_h = 80;
        cv_begin(240, 80, C_BLACK);
        tt_scene(now);
        cv_blit(0, HY[i]);
    }
}
