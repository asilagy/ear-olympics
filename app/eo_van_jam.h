/* Jam (Name That Interval): a separate mode, late in the game. A bed underneath (bass, soft pad, a brush), you play the white keys (the bottom row), and Van answers
 * when you pause; now and then he asks for an interval (one you have played in Play That Interval, or the octave) and he hears it by the distance between two notes
 * played one after the other. No score, no failure. PLAY ends it; HOME leaves the game as usual. (Included by eo_van_game.h, before van_key.) */
#define VAN_JAM_UNLOCK 4u                /* different intervals played in Play That Interval before the first offer */
#define VAN_JAM_BEAT 700u                /* the bed's beat in ms (about 86 bpm) */
#define VAN_JAM_PAUSE 2000u              /* nothing from you for this long: he answers (long enough for a rest in your playing) */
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
/* a guest on the bed, now and then, instead of an answer: Meow (one in five) takes a virtuoso solo in his meow voice, singing; Simone (rarer) is cut away to, and the whole room sounds under water */
enum { VJA_NONE, VJA_MEOW, VJA_FISH };
static const char *const van_jam_meow_in[2] = {"*A wild Meow has appeared", "*Meow enters the room"};   /* the blue text, before he sings */
static const char *const van_jam_meow_say[4] = {"Look who joined the party!", "It's Meow!", "Yea Meow!", "MEEEEEEOOOOW LETS GOOOOOO!"};
static const char *const van_jam_fish_in[2] = {"*Cut to: Simon~. This is what she hears.", "*Simon~'s view of the room."};
static const char *const van_jam_fish_say[2] = {"...Why does everything sound so wet?", "Huh. So that's how she hears it."};   /* over the shot of Simone, after the blue text */
#define VJ_LONG (van_jam_voice == V_MEOW ? 1400u : 0u)   /* Meow's solos end on a longer held note (with vibrato, in the voice) */
static uint8_t van_jam_voice = V_EPIANO, van_jam_act, van_jam_act_said, van_jam_act_force = 255u;
static uint32_t van_jam_fish_bub, van_jam_act_t, van_jam_act_say_t, van_jam_fish_end, van_jam_fish_last;
static uint8_t van_jam_fish_force, van_jam_guests_off;   /* (the off switch is for tests: their scripts need a turn that is always his own)*/
static const char *van_jam_act_line;
static int8_t van_jam_held = -1;
static uint8_t van_jam_pk[12], van_jam_out[24];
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
    eo_jam_fx = 1;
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
    eo_jam_fx = 0;
    van_jam_held = -1;
    van_jam_bed_off();
    seq_on = 0;
    voice_note = -1;
    voice_fx = 0xFFu;
    eo_voice_trim = 0.3f;
    van_jam_act = VJA_NONE;
    van_jam_voice = V_EPIANO;
    eo_van_water = 0;
    eo_fb_vol = 1.0f;
    eo_fb_send = 0.0f;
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
static uint32_t van_jam_wants_comp(void)   /* a coin toss, once he has answered you twice */
{
    return van_jam_ex >= 2u && van_rnd(2u) == 0u;
}
static void van_jam_reply(uint32_t now)  /* his turn: he starts on the next beat of the bed, in your rhythm */
{
    uint32_t n = van_jam_nn, on, i, at, cum = 0, mv, span = 0;
    uint32_t ioi[8];
    if (n < 1u)
        return;
    if (van_jam_act == VJA_FISH) {      /* back from the bowl */
        van_jam_act = VJA_NONE;
        eo_van_water = 0;
        eo_fb_vol = 1.0f;
        eo_fb_send = 0.0f;
    }
    if (van_jam_act_force == VJA_MEOW || (!van_jam_guests_off && van_jam_ex >= 2u && van_rnd(5u) == 0u)) {   /* Meow takes the turn */
        uint32_t who = VJA_MEOW;
        van_jam_act_force = 255u;
        van_jam_act = (uint8_t)who;
        van_jam_act_said = 0;
        van_jam_act_t = now;
        van_jam_act_say_t = now + 2400u;
        van_jam_voice = V_MEOW;
        van_jam_say(van_jam_meow_in[van_rnd(2u)]);
        van_jam_act_line = van_jam_meow_say[van_rnd(4u)];
        van_jam_composed(now);
        return;
    }
    if (van_jam_wants_comp()) {   /* half the time, something composed on the bed instead of an answer to you */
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
        mv_sfx(i, at + cum, len, van_jam_out[i], van_jam_voice);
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
/* ---- now and then something composed instead of a mirror: two bars, on the chords of the bed, meant to be showy. It starts on the next bar so it lands with the changes.
 * Bar 1 (the first chord): eight eighth notes, an arpeggio rising through the chord tones across about an octave and a half, then falling back a little.
 * Bar 2 (the next chord): a high note on the chord, held a beat, then a run of eight sixteenths down the scale that lands exactly on a chord tone, then the chord's root, held.
 * The chords are C, Am, Dm, G, one to a bar, as in the bed. */
static uint32_t van_jam_tones(uint32_t ch, uint32_t *t)   /* the chord's tones among the keys 4 to 23, low to high */
{
    static const uint8_t PC[4][3] = {{0, 4, 7}, {9, 0, 4}, {2, 5, 9}, {7, 11, 2}};
    uint32_t k, n = 0;
    for (k = 4; k <= 23u; k++) {
        uint32_t pc = (uint32_t)(KEY_NOTE0 + (int32_t)k) % 12u;
        if (pc == PC[ch][0] || pc == PC[ch][1] || pc == PC[ch][2])
            t[n++] = k;
    }
    return n;
}
static void van_jam_comp_arp(uint32_t now, uint32_t at, uint32_t bar)   /* style 0: the showy one, an arpeggio up and a run down */
{
    uint32_t t1[16], t2[16], n1, n2, i, s, pk, root, o = 0, bar_ms = 4u * VAN_JAM_BEAT;
    int32_t w0, tw, wi;
    static const int8_t UP[6][8] = {{0, 1, 2, 3, 4, 3, 2, 1}, {0, 1, 2, 1, 3, 2, 4, 3}, {0, 2, 1, 3, 2, 4, 3, 2}, {0, 1, 2, 3, 4, 5, 4, 3}, {0, 1, 0, 2, 1, 3, 2, 4}, {0, 2, 4, 3, 1, 2, 4, 5}};   /* the arpeggio's path through the chord tones */
    static const uint16_t RUNSP[2][8] = {{175, 175, 175, 175, 175, 175, 175, 175}, {233, 233, 233, 233, 117, 117, 117, 117}};   /* the run's spacing: even, or speeding up */
    static uint8_t last_pat = 255u, last_run = 255u;
    uint32_t pat, rv, hi2, rt = 0;
    do {                                             /* never the same arpeggio and run as the time before */
        pat = van_rnd(6u);
        rv = van_rnd(3u);
    } while (pat == last_pat && rv == last_run);
    last_pat = (uint8_t)pat;
    last_run = (uint8_t)rv;
    hi2 = van_rnd(2u);                               /* the peak: the top tone, or the one below it */
    n1 = van_jam_tones(bar % 4u, t1);
    n2 = van_jam_tones((bar + 1u) % 4u, t2);
    for (s = 0; s + 5u < n1 && t1[s] < 7u; s++) {   /* the lowest tone from C4 up */
    }
    for (i = 0; i < 8u; i++) {                       /* bar 1 */
        uint32_t ix = s + (uint32_t)UP[pat][i], k = t1[ix < n1 ? ix : n1 - 1u];
        van_jam_out[o] = (uint8_t)k;
        mv_sfx(o, at + i * (VAN_JAM_BEAT / 2u), i == 7u ? 330u : 340u, k, van_jam_voice);
        o++;
    }
    pk = t2[n2 - 1u];                                /* bar 2: the peak, held a beat */
    if ((pk > 23u || hi2) && n2 > 1u)
        pk = t2[n2 - 2u];
    van_jam_out[o] = (uint8_t)pk;
    mv_sfx(o, at + bar_ms, VAN_JAM_BEAT - 20u, pk, van_jam_voice);
    o++;
    root = t2[0];                                    /* the chord's root, in the middle of the range, is where the run lands */
    for (i = 0; i < n2; i++)
        if (t2[i] >= 7u && t2[i] <= 14u && ((uint32_t)(KEY_NOTE0 + (int32_t)t2[i]) % 12u) == ((uint32_t)(KEY_NOTE0 + (int32_t)t2[0]) % 12u)) {
            root = t2[i];
            break;
        }
    if (root < 7u)
        for (i = 0; i < n2; i++)
            if (t2[i] >= 7u) {
                root = t2[i];
                break;
            }
    w0 = van_jam_wi(pk) - 1;                         /* the run: down the white keys in eight steps, ending on a tone of the chord near the root */
    tw = van_jam_wi(root);
    {
        uint32_t land = root;
        int32_t span = w0 - tw;
        if (span < 7) {                              /* too short a fall: land an octave lower is out of range, so start higher up the scale */
            w0 = tw + 7;
            if (w0 > (int32_t)van_jam_nwl - 1)
                w0 = (int32_t)van_jam_nwl - 1;
            span = w0 - tw;
        }
        for (i = 0; i < 8u; i++) {
            wi = w0 - (int32_t)((uint32_t)span * i * 2u + 7u) / 14;   /* evenly down, rounded */
            if (rv == 1u && (i & 1u) && i < 7u && wi < w0)   /* a zigzag: every other note one step back up */
                wi++;
            if (i == 7u)
                wi = tw;
            van_jam_out[o] = (uint8_t)van_jam_wl[wi];
            mv_sfx(o, at + bar_ms + VAN_JAM_BEAT + rt, RUNSP[rv == 2u][i] - 10u, van_jam_wl[wi], van_jam_voice);
            rt += RUNSP[rv == 2u][i];
            o++;
        }
        (void)land;
    }
    van_jam_out[o] = (uint8_t)root;                  /* and the root, held to the end of the bar */
    mv_sfx(o, at + bar_ms + 3u * VAN_JAM_BEAT, 1400u + VJ_LONG, root, van_jam_voice);
    o++;
    van_jam_outn = (uint8_t)o;
    seq_n = o;
    seq_end = at + 2u * bar_ms + 700u + VJ_LONG;
    (void)now;
}
/* a note in the chord's landing range: a tone of the triad in keys 7 to 15 nearest to the key given */
static uint32_t van_jam_land(uint32_t ch, uint32_t near)
{
    uint32_t t[16], n = van_jam_tones(ch, t), i, best = t[0], bd = 99u;
    for (i = 0; i < n; i++) {
        uint32_t d = t[i] > near ? t[i] - near : near - t[i];
        if (t[i] >= 7u && t[i] <= 15u && d < bd) {
            bd = d;
            best = t[i];
        }
    }
    return best;
}
/* style 1: a jazz line. Swung eighths (the second of each pair late), the strong beats on chord tones (with sevenths and ninths), the notes between them
 * approaching the next one from a semitone away or passing through the scale, a breath or two, the change of chord crossed with an approach note, and a held landing. */
static void van_jam_comp_jazz(uint32_t now, uint32_t at, uint32_t bar)
{
    static const uint8_t JP[4][5] = {{0, 4, 7, 11, 2}, {9, 0, 4, 7, 11}, {2, 5, 9, 0, 4}, {7, 11, 2, 5, 9}};   /* C, Am, Dm, G with the seventh and the ninth */
    uint32_t tg[8], i, j, k, o = 0, rests = 0, last = 10u;
    int32_t dir = van_rnd(2u) ? 1 : -1;
    if (!van_jam_nwl)
        van_jam_wl_build();
    for (j = 0; j < 8u; j++) {
        uint32_t ch = (bar + (j >= 4u ? 1u : 0u)) % 4u, t[20], n = 0, ni = 0, bd = 99u;
        int32_t ix;
        for (k = 4; k <= 23u; k++) {
            uint32_t pc = (uint32_t)(KEY_NOTE0 + (int32_t)k) % 12u, q;
            for (q = 0; q < 5u; q++)
                if (pc == JP[ch][q]) {
                    t[n++] = k;
                    break;
                }
        }
        for (i = 0; i < n; i++) {
            uint32_t d = t[i] > last ? t[i] - last : last - t[i];
            if (d < bd) {
                bd = d;
                ni = i;
            }
        }
        ix = (int32_t)ni;
        if (j) {
            int32_t st = (int32_t)van_rnd(4u) == 0 ? -dir : dir * (1 + (int32_t)van_rnd(2u));
            ix += st;
        }
        if (ix < 0 || ix >= (int32_t)n) {
            dir = -dir;
            ix = ix < 0 ? 1 : (int32_t)n - 2;
        }
        tg[j] = t[ix];
        last = tg[j];
    }
    tg[7] = van_jam_land((bar + 1u) % 4u, tg[6]);    /* the landing: a chord tone of the second chord, held */
    for (j = 0; j < 8u; j++) {
        mv_sfx(o, at + j * VAN_JAM_BEAT, j == 7u ? 1600u + VJ_LONG : 420u, tg[j], van_jam_voice);
        van_jam_out[o++] = (uint8_t)tg[j];
        if (j < 7u) {
            uint32_t r = van_rnd(6u), a = tg[j], b = tg[j + 1u], m, key;
            if (r == 4u && (rests >= 2u || j >= 6u))
                r = 0;
            if (r == 4u) {                           /* a breath */
                rests++;
                continue;
            }
            if (r < 2u || j == 6u)
                key = b > 4u ? b - 1u : b + 1u;      /* from a semitone below */
            else if (r == 2u)
                key = b < 23u ? b + 1u : b - 1u;     /* from a semitone above */
            else if (r == 3u) {                      /* passing through the scale */
                m = van_jam_wl[van_jam_wi((a + b) / 2u)];
                key = (m == a || m == b) ? (b > a ? a + 1u : a > 4u ? a - 1u : a + 1u) : m;
            } else                                   /* a neighbour above */
                key = a < 22u ? a + 2u : a - 2u;
            mv_sfx(o, at + j * VAN_JAM_BEAT + 450u, 230u, key, van_jam_voice);
            van_jam_out[o++] = (uint8_t)key;
        }
    }
    van_jam_outn = (uint8_t)o;
    seq_n = o;
    seq_end = at + 7u * VAN_JAM_BEAT + 1900u + VJ_LONG;
    (void)now;
}
/* style 2: a motif and what happens to it. Four notes, said three times, each a little higher (or a step then a leap higher), then two notes down to a held landing. Swung or straight. */
static void van_jam_comp_motif(uint32_t now, uint32_t at, uint32_t bar)
{
    static const int8_t M[5][4] = {{0, 2, 1, 3}, {0, 1, 2, 4}, {0, 3, 2, 1}, {0, -1, 1, 0}, {0, 2, 4, 2}};
    uint32_t i, k, o = 0, sw = van_rnd(2u) ? 90u : 0u, mi = van_rnd(5u);
    int32_t base, d = 1 + (int32_t)van_rnd(2u), lo, hi, lastw = 0, tw;
    if (!van_jam_nwl)
        van_jam_wl_build();
    lo = van_jam_wi(5u);
    hi = van_jam_wi(23u);
    base = van_jam_wi(8u + van_rnd(4u));
    for (k = 0; k < 3u; k++)
        for (i = 0; i < 4u; i++) {
            int32_t w = base + (int32_t)k * d + M[mi][i];
            w = w < lo ? lo : w > hi ? hi : w;
            mv_sfx(o, at + k * 2u * VAN_JAM_BEAT + i * (VAN_JAM_BEAT / 2u) + ((i & 1u) ? sw : 0u), i == 3u ? 330u : 300u, van_jam_wl[w], van_jam_voice);
            van_jam_out[o++] = (uint8_t)van_jam_wl[w];
            lastw = w;
        }
    {
        uint32_t land = van_jam_land((bar + 1u) % 4u, van_jam_wl[lastw] > 15u ? 12u : van_jam_wl[lastw]);
        tw = van_jam_wi(land);
        for (i = 1; i <= 2u; i++) {                  /* down toward the landing in two steps */
            int32_t w = lastw + (tw - lastw) * (int32_t)i / 3;
            mv_sfx(o, at + 6u * VAN_JAM_BEAT + (i - 1u) * (VAN_JAM_BEAT / 2u) + (i == 2u ? sw : 0u), 320u, van_jam_wl[w], van_jam_voice);
            van_jam_out[o++] = (uint8_t)van_jam_wl[w];
        }
        mv_sfx(o, at + 7u * VAN_JAM_BEAT, 1500u + VJ_LONG, land, van_jam_voice);
        van_jam_out[o++] = (uint8_t)land;
    }
    van_jam_outn = (uint8_t)o;
    seq_n = o;
    seq_end = at + 7u * VAN_JAM_BEAT + 1800u + VJ_LONG;
    (void)now;
}
static uint8_t van_jam_sty_last = 255u, van_jam_sty_force = 255u;
static void van_jam_composed(uint32_t now)
{
    uint32_t el = now - van_jam_t0, bt = el / VAN_JAM_BEAT, nb = (bt / 4u + 1u) * 4u, at = nb * VAN_JAM_BEAT - el, bar = nb / 4u, sty, r = van_rnd(4u);
    if (!van_jam_nwl)
        van_jam_wl_build();
    if (at < 500u) {
        at += 4u * VAN_JAM_BEAT;
        bar++;
    }
    sty = r == 0u ? 0u : r == 1u ? 2u : 1u;          /* the jazz line twice as often as either of the others */
    if (sty == van_jam_sty_last)
        sty = (sty + 1u) % 3u;                       /* never the same kind twice running */
    if (van_jam_sty_force < 3u)
        sty = van_jam_sty_force;
    van_jam_sty_last = (uint8_t)sty;
    if (sty == 0u)
        van_jam_comp_arp(now, at, bar);
    else if (sty == 1u)
        van_jam_comp_jazz(now, at, bar);
    else
        van_jam_comp_motif(now, at, bar);
    eo_seq_start(0, 0);
    van_jam_van_end = now + seq_end;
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
    if (!van_jam_nn && van_jam_act == VJA_NONE && (van_jam_fish_force || (!van_jam_guests_off && van_jam_ex >= 2u && now - van_jam_fish_last > 30000u && van_rnd(10u) == 0u))) {
        van_jam_fish_force = 0;          /* the first note of a phrase: cut away to Simone for a few seconds, and the room (your playing too) sounds as it does in her bowl */
        van_jam_act = VJA_FISH;
        van_jam_act_t = now;
        van_jam_fish_end = now + 7000u;
        van_jam_fish_last = now;
        eo_van_water = 2;                /* the deep, muffled, reverberant one */
        van_jam_fish_bub = now + 400u;
        van_jam_say(van_jam_fish_in[van_rnd(2u)]);
        van_jam_act_line = van_jam_fish_say[van_rnd(2u)];
        van_jam_act_said = 0;
        van_jam_act_say_t = now + 2200u;
    }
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
    static const uint8_t BR[4] = {48, 45, 50, 43};                                              /* the bass roots */
    if (!van_jam_nwl)
        van_jam_wl_build();
    if (van_jam_st != VJ_END)            /* the bed comes in over a second and a half, so the radio going quiet and the bed starting never pile up */
        van_jam_bed = now - van_jam_t0 < 2500u ? (float)(now - van_jam_t0) / 2500.0f : 1.0f;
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
            if (b == 0u || b == 2u) {         /* the bass on 1 and 3 (not in the first bar: the pad starts alone) */
                if (bt >= 4u) {
                    eo_bass_note = b == 0u ? BR[ch] : BR[ch] + 7;
                    eo_bass_vel = 0.8f * van_jam_bed;
                    eo_bass_trig++;
                }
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
    if (van_jam_act == VJA_FISH && now < van_jam_fish_end && now >= van_jam_fish_bub) {   /* Simone's bubbles: the fish's own bubble voice, sent into the long reverb, now and then */
        eo_fb_vol = 0.55f;
        eo_fb_send = 3.0f;
        eo_fb_note = van_rnd(3u) != 0u ? 55 + (int32_t)van_rnd(10u) : 72 + (int32_t)van_rnd(13u);
        eo_fb_trig++;
        van_jam_fish_bub = now + 350u + van_rnd(900u);
    }
    if (van_jam_act == VJA_FISH && now >= van_jam_fish_end) {   /* back from the bowl */
        van_jam_act = VJA_NONE;
        eo_van_water = 0;
        eo_fb_vol = 1.0f;
        eo_fb_send = 0.0f;
    }
    if (van_jam_act && !van_jam_act_said && now >= van_jam_act_say_t) {   /* the guest has come in: Van says something about it (over the shot of Meow, or of Simone) */
        van_jam_act_said = 1;
        van_jam_say(van_jam_act_line);
    }
    if (van_jam_st == VJ_VAN && !seq_on && now >= van_jam_van_end) {   /* his phrase is done: your turn (he says so now and then) */
        van_jam_st = VJ_YOU;
        van_pose = P_LOUNGE;
        van_jam_last = now;
        if (van_jam_act == VJA_MEOW) {   /* Meow leaves: his own voice again */
            van_jam_act = VJA_NONE;
            van_jam_voice = V_EPIANO;
        }
        if (van_jam_ex >= 3u && !van_jam_hinted) {   /* the way out, in his words (once): a long quiet after this is how you stop */
            van_jam_hinted = 1;
            van_jam_say(van_jam_stopline[van_rnd(2u)]);
        } else if (van_jam_ex == 1u && !van_jam_ask)
            van_jam_say(van_jam_turn[0]);
        else if (van_jam_turns++ % 3u == 2u && !van_jam_ask)
            van_jam_say(van_jam_turn[1u + van_rnd(2u)]);
    }
    if (van_jam_st == VJ_YOU) {
        if (van_jam_nn && van_jam_act != VJA_FISH && now - van_jam_last >= VAN_JAM_PAUSE && !(ui.keys & van_jam_wmask)) {   /* (not while you are in Simone's bowl: he answers when you are back) */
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
