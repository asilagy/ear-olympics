/* Jam (Name That Interval): a separate mode, late in the game. A bed underneath (bass, soft pad, a brush), you play the white keys (the bottom row), and Van answers
 * when you pause; now and then he asks for an interval (one you have played in Play That Interval, or the octave) and he hears it by the distance between two notes
 * played one after the other. No score, no failure. PLAY ends it; HOME leaves the game as usual. (Included by eo_van_game.h, before van_key.) */
#define VAN_JAM_UNLOCK 4u                /* different intervals played in Play That Interval before the first offer */
#define VAN_JAM_BEAT 700u                /* the bed's beat in ms (about 86 bpm) */
#define VAN_JAM_PAUSE 1100u              /* nothing from you for this long: he answers */
#define VAN_JAM_GAP 2500u                /* two notes this close together are one phrase (and the pair for an interval) */
#define VAN_JAM_SEEN 16u                 /* van_seen bit 4: you have jammed once (the first time is not a choice) */
#define VAN_JAMQ 250u                    /* the beat number of the "Wanna jam?" question (it is not in the beat table) */
enum { VJ_YOU, VJ_VAN, VJ_END };         /* whose turn: yours, his, or winding down */
static const van_beat_t van_jam_beat = {{"Wanna jam?", 0, 0, 0}, K_ASK, P_LOUNGE, {"Yeah", "Nah", 0}, {0, 0, 0}, 0, 0};
static const char *const van_jam_open[4] = {"Hey dude, you wanna jam?", "...Great. I'm counting that as a yes.", "I'll play underneath. The bottom row fits best, but the top row works too. C is home.", "I answer when you stop. Play whatever."};   /* the first time ever (not a choice) */
static const char *const van_jam_again = "Okay. Same deal. I go when you stop.";
static const char *const van_jam_nah[2] = {"Rain check.", "Sure. Another time."};
static const char *const van_jam_first = "Hm. Okay. Me.";
static const char *const van_jam_turn[3] = {"Okay dude, your turn.", "Your turn.", "Go on."};
static const char *const van_jam_nudge[2] = {"Any key on the bottom row. I'll wait.", "Take your time. The bed isn't going anywhere."};
static const char *const van_jam_stopline[2] = {"You can stop playing whenever. If you wanna do something else, I'll get the hint.", "Stop whenever you like. I'm fine either way. I have the bed."};   /* the organic way out: he says it once, and then a long quiet is the answer */
static const char *const van_jam_try[3] = {"Let me try something.", "Hold on. I've got one.", "Ooh. Okay. Listen to this."};   /* before a composed phrase */
static const char *const van_jam_ack[4] = {"There it is!", "Oh, I heard that.", "Yeah, that's the one.", "Nice. I like where you're going with that."};   /* from the brief */
static const char *const van_jam_asks_pre[3] = {"Sneak ", "Try working ", "See if you can find a little "};
static const char *const van_jam_asks_post[3] = {" in there.", " into that.", " somewhere."};
static const char *const van_jam_nopress = "No pressure on that one.";
static const char *const van_jam_close[3] = {"Okay. That was a whole song. Nice.", "...I'm getting sleepy. Good set.", "That's a good place to stop. I'll keep that one."};   /* it wound down by itself */
static const char *const van_jam_bye[3] = {"Alright. That was fun.", "Cool. Thanks for the jam, dude.", "Done? Good jam. Good jam."};   /* PLAY ended it */
static uint8_t van_jam_on, van_jam_st, van_jam_ex, van_jam_ask, van_jam_nn, van_jam_hits, van_jam_due = 7u, van_jam_outn, van_jam_hinted, van_jam_comp_last, van_jam_why, van_jam_nudged, van_jam_turns;
static int8_t van_jam_held = -1;
static uint8_t van_jam_pk[12], van_jam_out[8];
static uint32_t van_jam_pt[12], van_jam_t0, van_jam_last, van_jam_beat_n, van_jam_msg_t, van_jam_ask_t, van_jam_van_end, van_jam_end_t, van_jam_wmask, van_jam_noticed_t, van_jam_ask_ex;
static float van_jam_bed;               /* the bed's level, 0 to 1 (it fades out at the end) */
static char van_jam_pb[96];
static const char *van_jam_prompt;       /* the ask now standing (shown again when other words have gone) */
static uint32_t van_jam_white(uint32_t k) { uint32_t pc = (uint32_t)(KEY_NOTE0 + (int32_t)k) % 12u; return pc == 0u || pc == 2u || pc == 4u || pc == 5u || pc == 7u || pc == 9u || pc == 11u; }
static uint32_t van_jam_stable(uint32_t k) { uint32_t pc = (uint32_t)(KEY_NOTE0 + (int32_t)k) % 12u; return pc == 0u || pc == 4u || pc == 7u; }   /* C, E, G */
static uint32_t van_jam_unlocked(void)
{
    uint32_t i, n = 0;
    for (i = 1; i <= 12u; i++)
        n += (set.van_played >> i) & 1u;
    return n >= VAN_JAM_UNLOCK;
}
static void van_jam_say(const char *t)   /* words in the box (typed out) */
{
    uint32_t now = plat_ms();
    van_cd[0] = t;
    van_cn = 1;
    van_ci = 0;
    van_jam_msg_t = now;
    van_card_start(now);
}
static void van_jam_offer(void)          /* the first time ever it is not a question; after that, Yeah or Nah */
{
    van_lock_req = 1;
    if (!(set.van_seen & VAN_JAM_SEEN)) {
        van_say(P_LOUNGE, VN_JAM, van_jam_open[0], van_jam_open[1], van_jam_open[2], van_jam_open[3]);
    } else {
        van_cur = (uint8_t)VAN_JAMQ;
        van_say(P_LOUNGE, VN_CHOICE, van_jam_beat.c[0], 0, 0, 0);
    }
}
static void van_jam_start(void)
{
    uint32_t i, now = plat_ms();
    van_jam_on = 1;
    van_jam_st = VJ_YOU;
    van_jam_ex = van_jam_ask = van_jam_nn = van_jam_hits = van_jam_outn = van_jam_hinted = van_jam_comp_last = van_jam_nudged = van_jam_turns = 0;
    van_jam_held = -1;
    van_jam_t0 = now;
    van_jam_last = now;
    van_jam_beat_n = 0;
    van_jam_prompt = 0;
    van_jam_noticed_t = 0;
    van_jam_ask_ex = 2;
    van_jam_bed = 1.0f;
    van_jam_wmask = 0;
    for (i = 0; i < NKEYS; i++)
        if (van_jam_white(i))
            van_jam_wmask |= 1u << i;
    set.van_seen |= VAN_JAM_SEEN;
    set_dirty = 1;
    van_stop_sound();
    van_mode = VM_JAM;
    van_chips = 0;
    van_cam = 0;
    van_pose = P_LOUNGE;
    van_pl = 0;
    eo_voice_trim = 1.0f;                /* (the notes are in the open now, not under his voice) */
    van_jam_say("");
    ui.redraw = 1;
}
static void van_jam_bed_off(void)
{
    eo_pad_vol = 0.0f;
    eo_pad_n[0] = eo_pad_n[1] = eo_pad_n[2] = -1;
}
static void van_jam_cleanup(void)        /* leaving for any reason: the bed stops, the voices are the game's again */
{
    if (!van_jam_on)
        return;
    van_jam_on = 0;
    van_jam_held = -1;
    van_jam_bed_off();
    seq_on = 0;
    voice_note = -1;
    voice_fx = 0xFFu;
    eo_voice_trim = 0.3f;
}
static void van_jam_finish(void)         /* the bed is gone: back to the chat, with his closing words */
{
    const char *l = van_jam_why ? van_jam_bye[van_rnd(3u)] : van_jam_close[van_rnd(3u)];
    van_jam_cleanup();
    van_jam_due = (uint8_t)(van_qs + 14u);
    van_since = 0;
    van_say(P_LOUNGE, VN_BEAT, l, 0, 0, 0);
    ui.redraw = 1;
}
static void van_jam_wind(uint32_t why, uint32_t now)   /* winding down: why 0 by itself, 1 you pressed PLAY */
{
    if (van_jam_st == VJ_END)
        return;
    van_jam_why = (uint8_t)why;
    van_jam_st = VJ_END;
    van_jam_end_t = now;
    van_jam_prompt = 0;
    van_jam_say(why ? van_jam_bye[van_rnd(3u)] : van_jam_close[van_rnd(3u)]);
}
static const char *van_jam_ask_line(uint32_t semi)
{
    uint32_t v = van_rnd(3u);
    const char *nm = van_name_lc[semi - 1u];
    van_jam_pb[0] = 0;
    text_cat(van_jam_pb, van_jam_asks_pre[v]);
    text_cat(van_jam_pb, nm[0] == 'o' ? "an " : "a ");
    text_cat(van_jam_pb, nm);
    text_cat(van_jam_pb, van_jam_asks_post[v]);
    return van_jam_pb;
}
static void van_jam_do_ask(uint32_t semi, uint32_t now)   /* he asks for one interval (it stands until you play it, or about forty seconds) */
{
    van_jam_ask = (uint8_t)semi;
    van_jam_ask_t = now;
    van_jam_prompt = van_jam_ask_line(semi);
    van_jam_say(van_jam_prompt);
}
static uint8_t van_jam_ask_last;
static void van_jam_pick_ask(uint32_t now)   /* one you have played in Play That Interval, or the octave; never the one just before */
{
    uint32_t c[13], n = 0, i, k;
    for (i = 1; i <= 12u; i++)
        if (((set.van_played >> i) & 1u) || i == 12u)
            c[n++] = i;
    k = van_rnd(n);
    if (n > 1u && c[k] == van_jam_ask_last)
        k = (k + 1u) % n;
    van_jam_ask_last = (uint8_t)c[k];
    van_jam_do_ask(c[k], now);
}
/* ---- his answer: rules, not a model. It moves on the white keys (steps of the scale), mostly by step; a leap of a fourth or more is closed by a step back;
 * it ends on C, E or G; it is about as long as your phrase and keeps its rhythm. Three moves: an echo with a twist, a mirror, a fresh answer. */
static uint32_t van_jam_wl[NKEYS], van_jam_nwl;
static void van_jam_wl_build(void)
{
    uint32_t i;
    van_jam_nwl = 0;
    for (i = 0; i < NKEYS; i++)
        if (van_jam_white(i))
            van_jam_wl[van_jam_nwl++] = i;
}
static int32_t van_jam_wi(uint32_t k)    /* a key's place among the white keys (the nearest one, for a black key) */
{
    int32_t i, best = 0;
    for (i = 0; i < (int32_t)van_jam_nwl; i++)
        if (van_jam_wl[i] <= k)
            best = i;
    return best;
}
static void van_jam_make(uint32_t move, const uint8_t *pk, uint32_t n, uint8_t *out, uint32_t on)   /* out: key numbers, on of them */
{
    int32_t w[8], i, hi = (int32_t)van_jam_nwl - 1, lastw = van_jam_wi(pk[n - 1u]);
    static const int8_t TW[5] = {-1, 1, 0, 2, -2};
    if (!van_jam_nwl)
        van_jam_wl_build();
    hi = (int32_t)van_jam_nwl - 1;
    lastw = van_jam_wi(pk[n - 1u]);
    for (i = 0; i < (int32_t)on; i++) {
        int32_t src = van_jam_wi(pk[(uint32_t)i % n]);
        if (move == 0u)
            w[i] = src + TW[van_rnd(5u)];                      /* echo with a twist */
        else if (move == 1u)
            w[i] = 2 * van_jam_wi(pk[0]) - src + (int32_t)van_rnd(3u) - 1;   /* mirror about the first note */
        else if (i == 0)
            w[i] = lastw + (van_rnd(2u) ? 1 : -1);              /* a fresh answer: from near where you stopped, mostly stepping down */
        else
            w[i] = w[i - 1] + (van_rnd(4u) == 0u ? 1 : van_rnd(3u) == 0u ? -2 : -1);
        if (w[i] < 0)
            w[i] = 0;
        if (w[i] > hi)
            w[i] = hi;
    }
    for (i = 1; i < (int32_t)on; i++) {   /* a leap of a fourth or more (three steps of the scale) is closed by a step back; no note three times in a row */
        int32_t d = w[i] - w[i - 1];
        if ((d >= 3 || d <= -3) && i + 1 < (int32_t)on)
            w[i + 1] = w[i] + (d > 0 ? -1 : 1);
        if (i >= 2 && w[i] == w[i - 1] && w[i - 1] == w[i - 2])
            w[i] += (w[i] < hi) ? 1 : -1;
        if (w[i] < 0)
            w[i] = 0;
        if (w[i] > hi)
            w[i] = hi;
    }
    {   /* the last note comes to rest on the nearest C, E or G */
        int32_t best = w[on - 1u], bd = 99;
        for (i = 0; i <= hi; i++)
            if (van_jam_stable(van_jam_wl[i])) {
                int32_t d = i > w[on - 1u] ? i - w[on - 1u] : w[on - 1u] - i;
                if (d < bd) {
                    bd = d;
                    best = i;
                }
            }
        w[on - 1u] = best;
    }
    for (i = 0; i < (int32_t)on; i++)
        out[i] = (uint8_t)van_jam_wl[w[i]];
}
static void van_jam_composed(uint32_t now);
static void van_jam_reply(uint32_t now)  /* his turn: he starts on the next beat of the bed, in your rhythm */
{
    uint32_t n = van_jam_nn, on, i, at, cum = 0, mv, span = 0;
    uint32_t ioi[8];
    if (n < 1u)
        return;
    if (van_jam_ex >= 3u && !van_jam_comp_last && van_rnd(3u) == 0u) {   /* now and then, something composed on the bed instead of an answer to you */
        van_jam_say(van_jam_try[van_rnd(3u)]);
        van_jam_composed(now);
        return;
    }
    van_jam_comp_last = 0;
    on = n < 3u ? 3u : n > 6u ? 6u : n;
    mv = van_rnd(3u);
    van_jam_make(mv, van_jam_pk, n, van_jam_out, on);
    van_jam_outn = (uint8_t)on;
    for (i = 0; i < on; i++) {           /* your rhythm: the gaps between your notes, kept in a sensible range */
        uint32_t src = n > 1u ? (i % (n - 1u)) : 0u, d = n > 1u ? van_jam_pt[src + 1u] - van_jam_pt[src] : 420u;
        ioi[i] = d < 240u ? 240u : d > 700u ? 700u : d;
        span += ioi[i];
    }
    if (span > 3600u)
        for (i = 0; i < on; i++)
            ioi[i] = ioi[i] * 3600u / span;
    at = VAN_JAM_BEAT - ((now - van_jam_t0) % VAN_JAM_BEAT);   /* the next beat of the bed */
    if (at < 220u)
        at += VAN_JAM_BEAT;
    for (i = 0; i < on; i++) {
        uint32_t len = i + 1u == on ? 800u : ioi[i] * 9u / 10u;
        mv_sfx(i, at + cum, len, van_jam_out[i], V_EPIANO);
        cum += ioi[i];
    }
    seq_n = on;
    seq_end = at + cum + 500u;
    van_jam_van_end = now + at + cum + 500u;
    eo_seq_start(0, 0);
    van_jam_st = VJ_VAN;
    van_pose = P_TALK;
    van_jam_nn = 0;
    van_jam_ex++;
}
/* ---- now and then something composed instead of a mirror: two bars of melody on the chords of the bed (chord tones, a motif, an answering motif),
 * starting on the next bar so it lands with the changes. The chords are C, Am, Dm, G, one to a bar, as in the bed. */
static void van_jam_composed(uint32_t now)
{
    static const uint8_t CT[4][4] = {{7, 11, 14, 19}, {4, 7, 11, 16}, {9, 12, 16, 21}, {6, 9, 14, 18}};   /* the chord tones, as keys: C E G C / A C E A / D F A D / B D G B */
    static const uint8_t MO[6][4] = {{0, 1, 2, 1}, {2, 1, 0, 1}, {1, 2, 3, 2}, {3, 2, 1, 2}, {0, 2, 1, 2}, {2, 3, 2, 0}};
    static const uint16_t RT[4] = {0, 1050u, 1400u, 2100u}, LN[4] = {1000u, 330u, 650u, 700u};   /* when in the bar the four notes start (beat 1, the "and" of 2, beat 3, beat 4) and how long they hold */
    uint32_t el = now - van_jam_t0, bt = el / VAN_JAM_BEAT, nb = (bt / 4u + 1u) * 4u, at = nb * VAN_JAM_BEAT - el, bar = nb / 4u, i, j, m1 = van_rnd(6u), m2 = (m1 + 1u + van_rnd(5u)) % 6u;
    if (at < 500u) {
        at += 4u * VAN_JAM_BEAT;
        bar++;
    }
    for (j = 0; j < 2u; j++) {
        uint32_t ch = (bar + j) % 4u, m = j ? m2 : m1;
        for (i = 0; i < 4u; i++) {
            uint32_t ix = MO[m][i], k = CT[ch][ix];
            if (j == 1u && i == 3u)             /* the last note rests on the chord's root or its third */
                k = CT[ch][ix > 2u ? 1u : 0u];
            van_jam_out[j * 4u + i] = (uint8_t)k;
            mv_sfx(j * 4u + i, at + j * 4u * VAN_JAM_BEAT + RT[i], i == 3u && j == 1u ? 1200u : (uint32_t)LN[i], k, V_EPIANO);
        }
    }
    van_jam_outn = 8;
    seq_n = 8;
    seq_end = at + 8u * VAN_JAM_BEAT + 200u;
    van_jam_van_end = now + seq_end;
    eo_seq_start(0, 0);
    van_jam_st = VJ_VAN;
    van_pose = P_TALK;
    van_jam_nn = 0;
    van_jam_ex++;
    van_jam_comp_last = 1;
}
static void van_jam_hit(uint32_t semi, uint32_t now)   /* you played the interval: asked for, or by luck */
{
    van_jam_hits++;
    if (semi == van_jam_ask)
        van_jam_ask = 0;
    van_jam_prompt = 0;
    van_jam_noticed_t = now;
    van_jam_ask_ex = (uint32_t)van_jam_ex + 3u;
    van_jam_say(van_jam_ack[van_rnd(4u)]);
}
static void van_jam_note(uint32_t k, uint32_t now)   /* a key in the jam */
{
    uint32_t i;
    if (van_jam_st == VJ_END)
        return;
    if (seq_on)                          /* he is playing: the keys are silent */
        return;
    voice_fx = V_WARM;
    voice_vel = 0.9f;
    voice_note = KEY_NOTE0 + (int32_t)k;
    van_jam_held = (int8_t)k;
    if (van_jam_nn && now - van_jam_last > VAN_JAM_GAP)
        van_jam_nn = 0;
    if (van_jam_nn) {                    /* the distance to the note before: an interval */
        uint32_t pk = van_jam_pk[van_jam_nn - 1u], d = k > pk ? k - pk : pk - k;
        if (d >= 1u && d <= 12u) {
            if (van_jam_ask && d == van_jam_ask)
                van_jam_hit(d, now);
            else if (!van_jam_ask && ((set.van_played >> d) & 1u || d == 12u) && now - van_jam_noticed_t > 20000u && van_jam_ex >= 1u && van_rnd(4u) == 0u)
                van_jam_hit(d, now);    /* he notices one by luck, now and then */
        }
    }
    if (van_jam_nn < 12u) {
        van_jam_pk[van_jam_nn] = (uint8_t)k;
        van_jam_pt[van_jam_nn] = now;
        van_jam_nn++;
    } else {                              /* a long phrase: it keeps the last twelve */
        for (i = 1; i < 12u; i++) {
            van_jam_pk[i - 1u] = van_jam_pk[i];
            van_jam_pt[i - 1u] = van_jam_pt[i];
        }
        van_jam_pk[11] = (uint8_t)k;
        van_jam_pt[11] = now;
    }
    van_jam_last = now;
    van_jam_nudged = 0;
}
static void van_jam_step(uint32_t now)   /* every frame: the bed, whose turn it is, his words */
{
    uint32_t bt = (now - van_jam_t0) / VAN_JAM_BEAT;
    static const uint8_t CH[4][3] = {{60, 64, 67}, {57, 60, 64}, {62, 65, 69}, {55, 59, 62}};   /* C, Am, Dm, G: the white keys only */
    static const uint8_t BR[4] = {36, 33, 38, 31};                                              /* the bass roots */
    if (!van_jam_nwl)
        van_jam_wl_build();
    if (van_jam_st != VJ_END)            /* the bed comes in over a second and a half, so the radio going quiet and the bed starting never pile up */
        van_jam_bed = now - van_jam_t0 < 1500u ? (float)(now - van_jam_t0) / 1500.0f : 1.0f;
    if (van_jam_st == VJ_END) {          /* the bed fades over about three seconds, then back to the chat */
        float f = 1.0f - (float)(now - van_jam_end_t) / 3000.0f;
        van_jam_bed = f < 0.0f ? 0.0f : f;
        if (now - van_jam_end_t >= 3200u) {
            van_jam_finish();
            return;
        }
    }
    if (bt != van_jam_beat_n || van_jam_beat_n == 0u) {   /* a new beat: the chord on the bar, bass on 1 and 3, the brush on 2 and 4 */
        uint32_t b = bt % 4u, ch = (bt / 4u) % 4u;
        van_jam_beat_n = bt ? bt : 1u;
        if (van_jam_bed > 0.02f) {
            if (b == 0u) {
                eo_pad_n[0] = CH[ch][0];
                eo_pad_n[1] = CH[ch][1];
                eo_pad_n[2] = CH[ch][2];
            }
            eo_pad_vol = 0.45f * van_jam_bed;
            if (b == 0u || b == 2u) {
                eo_bass_note = b == 0u ? BR[ch] : BR[ch] + 7;
                eo_bass_vel = 0.8f * van_jam_bed;
                eo_bass_trig++;
            } else {
                eo_brush_vel = 0.8f * van_jam_bed;
                eo_brush_trig++;
            }
        } else {
            van_jam_bed_off();
        }
    }
    if (van_jam_st == VJ_END)
        return;
    if (van_jam_st == VJ_VAN && !seq_on && now >= van_jam_van_end) {   /* his phrase is done: your turn (he says so now and then) */
        van_jam_st = VJ_YOU;
        van_pose = P_LOUNGE;
        van_jam_last = now;
        if (van_jam_ex >= 3u && !van_jam_hinted) {   /* the way out, in his words (once): a long quiet after this is how you stop */
            van_jam_hinted = 1;
            van_jam_say(van_jam_stopline[van_rnd(2u)]);
        } else if (van_jam_ex == 1u && !van_jam_ask)
            van_jam_say(van_jam_turn[0]);
        else if (van_jam_turns++ % 3u == 2u && !van_jam_ask)
            van_jam_say(van_jam_turn[1u + van_rnd(2u)]);
    }
    if (van_jam_st == VJ_YOU) {
        if (van_jam_nn && now - van_jam_last >= VAN_JAM_PAUSE && !(ui.keys & van_jam_wmask)) {
            if (van_jam_ex == 0u && van_jam_msg_t + 800u < now)
                van_jam_say(van_jam_first);
            van_jam_reply(now);
            return;
        }
        if (!van_jam_nn && !van_jam_nudged && now - van_jam_last > 14000u) {   /* nothing for a while */
            van_jam_nudged = 1;
            van_jam_say(van_jam_nudge[van_rnd(2u)]);
        }
        if (!van_jam_nn && van_jam_hinted && now - van_jam_last > 12000u)    /* it has had its run, and you have stopped: he winds down */
            van_jam_wind(0, now);
        if (!van_jam_nn && now - van_jam_last > 45000u)
            van_jam_wind(0, now);
        if (van_jam_ex >= 12u && !van_jam_nn)
            van_jam_wind(0, now);
        if (!van_jam_ask && !van_jam_nn && van_jam_ex >= van_jam_ask_ex && van_jam_ex > 0u && now - van_jam_last > 1500u) {
            van_jam_pick_ask(now);
            van_jam_ask_ex = (uint32_t)van_jam_ex + 3u;
        }
        if (van_jam_ask && now - van_jam_ask_t > 40000u) {
            van_jam_ask = 0;
            van_jam_prompt = 0;
            van_jam_say(van_jam_nopress);
        }
    }
    if (van_jam_msg_t && now - van_jam_msg_t > 5000u && van_jam_prompt && van_jam_st != VJ_END && van_cd[0] != van_jam_prompt) {   /* the ask comes back after other words */
        van_jam_say(van_jam_prompt);
    }
}
