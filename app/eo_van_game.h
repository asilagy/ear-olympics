/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 asilagy */
/* Name That Interval: Van's hangout. Included into app.c (one unity build) just before the select's "go".
 * Mostly chat: Van talks, a card at a time (any key goes on). Every few beats he measures two notes and you name how far apart
 * they are on the lit answer keys. Nothing is ever lost: a wrong answer is a shrug and the right key lights. */
#include "eo_font_v.h"                 /* FONT_V: Van's dialogue font, 19 px with lower case (made by gen_vfont.py) */
#include "eo_interval.h"

enum { VM_CARDS, VM_ASK, VM_CHOICE, VM_HUM, VM_FISH, VM_BLINK, VM_TEN, VM_TITLE, VM_LISTEN, VM_MOMENT, VM_TVQ, VM_JAM };   /* VM_TVQ: the game on the TV and nobody talking, until a point is scored */   /* VM_TITLE: before the chat, where the level is picked */                        /* what the keys do now */
enum { VN_BEAT, VN_ASK, VN_CHOICE, VN_HUM, VN_FISH, VN_BLINK, VN_TEN, VN_LISTEN, VN_MOMENT, VN_RULES, VN_TENEND, VN_JAM };                         /* what comes when the cards run out */
#define VAN_CARDS 24u
#define VAN_LINES 10u
#define VAN_CPS 18u                                                  /* the typing speed: letters a second */
#define VAN_HUM_MS 15000u
#define VAN_FISH_MS 10000u                                            /* the long look at the fish: a quiet moment, not skippable */
#define VAN_RUSH_TAPS 3u                                              /* skipped lines in a row before the measurements come faster */
#define VAN_BLINK_MS 26000u                                           /* the staring contest: he loses at the end, unskippably (ten calm seconds, then fourteen of him straining) */
#define VAN_BLINK_STRAIN0 10000u                                      /* where the straining starts: speed lines, a shake, and his green turning red while he shivers */
#define VAN_BLINK_STRAIN 14000u                                       /* ...and how long it lasts */
#define VAN_SNACK_MS 40000u                                          /* this long on a question: Van wonders if it is a snack break */

#define VAN_NSET 17u
static uint8_t van_cr_q, van_cr_gone, van_force_close;     /* the cricket lives on for this many more questions; the next cards are a close-up (a squint) */
static uint32_t van_ten_t0;               /* when the 10ish TV went on: his reflection's distance undulates from there, ten seconds each way, as the game is played and he talks */
#define VAN_TEN_CLICK 1000u                                          /* the TV comes on: a second of static, then the game clicks on */
#define VAN_TEN_RETRACT 1500u                                        /* and his face slides back into place behind it */
static uint8_t van_replayed;                                         /* you pressed PLAY to hear this question again before answering */
static uint32_t pg_run;                                              /* ms the game has actually run */
static uint32_t van_tvq_out, van_tvq_play;   /* the little "Van is concentrating" text is fading out before he speaks again (when it began), and whether PLAY asked him to */
static uint32_t van_tvq_hold;                                        /* the five-second breather after the rules (ms; 0: none) */
#define VAN_TVQ_GAP 5000u
static uint8_t van_ten_fx;                                           /* the static's sound is on (until the click) */
static uint32_t van_lis_t0, van_cr_once, van_cr_next;   /* the fridge listening; a cricket trill due at (ms); the next stray trill */
static float van_cr_vol;
static uint8_t van_norm, van_mom, van_mom_ev;
static uint8_t pg_over, pg_end_done, van_rules_seen, van_more_n;   /* 10-ISH: someone has scored 9 and the game is frozen; the end has been said; the rules were said this visit; how many times he has offered more after a nah */
static uint8_t van_more_due;             /* the question count at which he asks again, after a nah (0: not now) */
static uint8_t van_win_on;               /* the talk after the window is on: the window picture, the rain and its sound carry on under the cards */
static uint8_t van_station, van_stn_force = 0xFFu, van_scan_done, van_arr_ix, van_scan_n, van_mom_long, van_st_heard;   /* ...how many scans this visit, whether this one is the long first one, and which of the three new stations have been heard (bits 1-3) */   /* the radio: which station is on (0 the bossa), the test hook's forced next one, and whether this scan has landed */
static uint32_t van_set_used, van_mom_t0;        /* ordinary topics since the last set piece; which set pieces have had their turn this visit */
static uint8_t van_ivn;   /* the interval a bigger/smaller question is about to introduce (0: none) */
static uint8_t van_scan_just;            /* a test hook: when due, he changes the station without asking */
static uint8_t van_double_n;             /* second measurements started this visit */
static uint8_t van_pl_told;              /* the full Play set-up has been told this sitting (not saved) */
static uint8_t van_pl_lvl_seen;          /* the level a Play question was last asked on this visit (0: none yet) */
static uint8_t van_fish_ok = 1, van_hum_ok = 1, van_fish_done, van_hum_done;   /* the fish talk and the TV static are on this visit; done: it has played since the game was switched on */
static uint8_t van_hum_seen;
#define VAN_TV_OUT ((((set.van_seen & 2u) != 0u) && set.van_lvl > 1u) || van_hum_seen)   /* the TV set piece is not offered: seen before (on a later level), or its static has just played this visit */
static uint8_t van_drop_force, van_drops;   /* the TV static gag this visit; name-drops (the force is a test hook) */    /* name-drops after higher/lower answers (the force is a test hook) */
#define VAN_SEEN_PLAY 8u                 /* van_seen bit 3: the full set-up for the first Play question has been told */
static uint8_t van_pl_rootk = ROOT_MIN;  /* a Play question's root: C (key 7) on the fixed levels, anywhere it fits in the hard mode */
#define VAN_PL_ROOT ((uint32_t)van_pl_rootk)
static uint8_t van_qroot = ROOT_MIN;     /* the root of the question's notes (the hard mode moves it) */
/* the right, played and tier bits of one interval: the 12 of the fixed levels live in the older fields, the six hard ones (13, 14, 17, 18, 20, 21 semitones) in the newer */
static int32_t van_hb(uint32_t sm)
{
    return sm == 13u ? 0 : sm == 14u ? 1 : sm == 17u ? 2 : sm == 18u ? 3 : sm == 20u ? 4 : sm == 21u ? 5 : -1;
}
static uint32_t van_right_get(uint32_t sm)
{
    int32_t h = van_hb(sm);
    return h >= 0 ? (uint32_t)((set.van_hr >> h) & 1u) : sm < 13u ? (uint32_t)((set.van_right >> sm) & 1u) : 0u;
}
static void van_right_set(uint32_t sm)
{
    int32_t h = van_hb(sm);
    if (h >= 0)
        set.van_hr |= (uint8_t)(1u << h);
    else if (sm < 13u)
        set.van_right |= (uint16_t)(1u << sm);
}
static uint32_t van_played_get(uint32_t sm)
{
    int32_t h = van_hb(sm);
    return h >= 0 ? (uint32_t)((set.van_hp >> h) & 1u) : sm < 13u ? (uint32_t)((set.van_played >> sm) & 1u) : 0u;
}
static void van_played_set(uint32_t sm)
{
    int32_t h = van_hb(sm);
    if (h >= 0)
        set.van_hp |= (uint8_t)(1u << h);
    else if (sm < 13u)
        set.van_played |= (uint16_t)(1u << sm);
}
#define VAN_PL_QUIET_MS 2000u            /* no new comment this soon after the last one (he does not talk over a fast player) */
#define VAN_PL_FAST_MS 900u              /* ... nor when the notes are coming faster than this */
#define VAN_PL_IDLE_MS 20000u            /* this long without a key in a Play question: the keyboard reminder (once a visit) */
static uint8_t van_pl, van_pl_ph, van_pl_intro, van_pl_have_root, van_pl_lastroot, van_pl_miss, van_pl_np, van_pl_prev, van_pl_back, van_pl_rem, van_pl_cnt, van_pl_shown, van_pl_done, van_pl_n, van_pl_tier, van_pl_out;   /* a Play question is on; the lights (0 none, 1 root, 2 whole keyboard, 3 solved); the first-ever set-up; ... */
static uint8_t van_pl_last[8], van_pl_lg = 0xFFu, van_pl_force, van_pl_cnt_force;   /* the last comment's group (a test reads it); a test hook that forces a Play question for one interval */
static int8_t van_pl_held = -1;          /* the key whose note is sounding */
static uint32_t van_pl_cmt_t, van_pl_key_t;
static const char *van_pl_qcard;         /* the instruction card, which comes back after a comment */
static char van_plb[4][96];
static uint8_t pg_offers, van_qs;            /* 10-ISH invitations made, and questions answered this visit */
static uint8_t pg_after_remark;          /* the card just said was a score remark: the next bit follows it, not another quiet stretch */
static uint32_t pg_q_t0, pg_q_pts, pg_q_sv;       /* the quiet stretch: when it began and the score then */
static uint8_t pg_on;                        /* 10-ISH is on the TV: the wallpaper of the rest of the chat */
static void van_next_beat(void);
static void van_pl_cue(uint32_t now);
static void van_fisheye(uint32_t now);
static void van_meow_sleep(uint32_t t);
static void van_hand(int32_t ex, int32_t ty, uint32_t t);
static void van_tape_txt(int32_t x, int32_t y, const char *str, int32_t xmax);
static void van_tv_curve(int32_t x0, int32_t y0, int32_t w, int32_t h, int32_t amt);
static void van_tv_glare(int32_t x0, int32_t y0);
static void van_tv_reflect(uint32_t now, int32_t x0, int32_t y0, int32_t w, int32_t h, int32_t cx, int32_t cy, int32_t sc0, int32_t R, int32_t blend);
static void van_tv_vignette(int32_t x0, int32_t y0, int32_t w, int32_t h, int32_t amt);
static int32_t fz_und = 0;   /* how far Van's reflection breathes in and out, in permille of its size */
static int32_t fz_zoom = 1000, fz_kmin = 450;   /* the bowl shot's extra zoom in permille (1000 = as is; the opening look starts closer and pulls out) and the lens's strength at its centre (450 = as is, lower bulges more) */
static int32_t fz_s = 4, fz_cx = 120, fz_cy = 122;   /* the fish bowl's size (4 = full screen, 3 = in the top band over the words), and its centre */
static uint8_t van_tvshot, van_tv_arm;      /* tvshot 1: the static gag's after-cards keep the TV shot (and its hiss); 2: the fish look's after-cards keep the bowl; arm = the very next van_say is such a set */
static uint8_t van_tvshot_dummy_unused;                  /* 1: the cards after the static gag stay on the static's picture (the TV shot) until the drawl is done */
static uint8_t van_cam, van_flip, van_cut;   /* the multicam: which camera is live (3 is the TV) */   /* the multicam: which camera is live */
static uint8_t van_mode, van_after, van_chips, van_cn, van_ci, van_pose;
static const char *van_cd[VAN_CARDS];
static uint32_t van_scan_due;            /* the question count at which he next changes the station on his own (first around the 8th, then every 15 to 25 questions) */
static uint8_t van_th_told[(VAN_PLAIN + 7u) / 8u];   /* which ordinary topics have been told this visit (bits) */
static uint8_t van_conv_n, van_conv_used;   /* longer conversations this visit (at most two), and which of the four have been told */
static uint32_t van_conv_due;            /* the question count at which the next one starts */
static uint8_t van_scan_hold;            /* after quiet time he leaves the dial alone for a couple of turns */
static uint8_t van_purr_on;              /* Meow's purr, in the asleep moment, is sounding */
static uint8_t van_blink_fx = 2;             /* how the staring contest goes strange: 0 speed lines only, 1 tunnel, 2 rolling room, 3 floor plane, 4 spirals */
static uint32_t van_fish_t0, van_fish_bub, van_fish_next, van_blink_t0, van_blink_tk;
static uint32_t van_t0, van_typed_last, van_hum_t0, van_ask_t0, van_ev_at;
static uint8_t van_ev;                                               /* 1: play the interval again at van_ev_at */
static uint8_t van_since, van_snacked, van_first_q, van_cur, van_first_beat;         /* beats since a question; the beat now; ... */
static uint8_t van_recent[6];
static uint8_t van_lock, van_lock_req, van_lock_names, van_set_q;   /* teaching and scripted dialogue cannot be tapped through until it has typed out (lock; asked for just before a say; set by naming cards); the question count at the last set piece */
static uint8_t van_rush_ok, van_card_fin;   /* these cards are an ordinary chat beat (so skipping them counts); */   /* a tap has already finished or passed this card */
static uint8_t van_beat_seen;   /* the first beat of the talk proper has come this visit: the intro and the openers before it never count as skipping */
static uint8_t van_rush_n, van_rush_left, van_rush_said, van_rush_ack;   /* tapping through the talk: how many quick taps in a row, how many questions are brought forward, how many times he has said so this visit, and whether he says it at the next question */
static uint8_t van_reminded, van_noplay, van_cake, van_named5, van_named8, van_brunched, van_joked, van_again2, van_again_cd;   /* the cake beat was told; the brunch line and the 10ish joke used this visit; a second measurement is due; a rest between those */
static const char *van_lead_ov;   /* the 10-second nudge: said once per question; and the question's notes are not replayed after it */
static uint8_t van_missed, van_th = 0xFFu, van_tp, van_th_recent[3], van_resume, van_cmp, van_q_semi2, van_dir;   /* the thread now and where in it; a link back after a question; the compare question */
static uint8_t van_ls[VAN_LINES], van_ll[VAN_LINES], van_ln;         /* the card, wrapped */
static uint8_t van_q_semi, van_q_n, van_q_right, van_q_pick, van_last_semi;
static uint8_t van_q_semis[VAN_MAX_KEYS];
static uint8_t van_quiet_force;   /* a test hook: the next topic's end is a quiet stretch for sure */
static uint8_t van_joke_ix = 0xFFu, van_joke_force;   /* which chip is the joke answer (none: 0xFF); a test hook that forces one */
static const char *van_lbl[VAN_MAX_KEYS];                            /* the chips' names */
static char van_nbuf[3][44];
static uint8_t van_maxlines;

static uint32_t van_rnd(uint32_t n);
static uint32_t van_score_remark_now(void)   /* a word about a point: one time in four (4 Dec) */
{
    return van_rnd(4u) == 0u;
}
static uint8_t van_use[10][48], van_uselast[10];   /* how often each line of a pool has been said this visit: the next one comes from the least used */
static uint32_t van_bag(uint32_t slot, uint32_t n)   /* a random line from those said least so far this visit, never the one just said */
{
    uint32_t i, best = 255u, cnt = 0, r, pick = 0;
    if (n > 48u)
        n = 48u;
    for (i = 0; i < n; i++)
        if (van_use[slot][i] < best)
            best = van_use[slot][i];
    for (i = 0; i < n; i++)
        if (van_use[slot][i] == best && (n < 2u || i != van_uselast[slot]))
            cnt++;
    if (cnt == 0u)
        cnt = 1u;
    r = van_rnd(cnt);
    for (i = 0; i < n; i++)
        if (van_use[slot][i] == best && (n < 2u || i != van_uselast[slot])) {
            if (r == 0u) {
                pick = i;
                break;
            }
            r--;
        }
    if (van_use[slot][pick] < 255u)
        van_use[slot][pick]++;
    van_uselast[slot] = (uint8_t)pick;
    return pick;
}
static uint8_t van_lastpick[6];
static uint32_t van_pick(uint32_t slot, uint32_t n)      /* a random line, never the one just used from this pool */
{
    uint32_t r = van_rnd(n);
    if (n > 1u && r == van_lastpick[slot])
        r = (r + 1u + van_rnd(n - 1u)) % n;
    van_lastpick[slot] = (uint8_t)r;
    return r;
}
static const char *van_right_line(void)   /* a reply to a right answer: the general ones, plus the ones that fit this kind of question */
{
    uint32_t n = VAN_RIGHT_N + (van_cmp ? 2u : 1u), k = van_bag(3u, n);
    return k < VAN_RIGHT_N ? van_right[k] : van_cmp ? van_right_gap[k - VAN_RIGHT_N] : van_right_num[0];
}
static const char *van_lead2;            /* a second card that goes with the lead-in just picked (or 0) */
static const char *van_lead_pick(void)
{
    uint32_t k = 1u + van_bag(0u, VAN_LEAD_N - 1u);
    van_lead2 = k == VAN_LEAD_TERVAL ? van_lead_terval2 : 0;
    return van_lead[k];
}
static uint32_t van_rnd(uint32_t n)
{
    eo_seed_once();
    eo_seed = eo_seed * 1664525u + 1013904223u;
    return (eo_seed >> 16) % n;
}
static uint32_t van_mask(uint32_t n)     /* the answer keys that are lit */
{
    uint32_t m = 0, i;
    for (i = 0; i < n && i < VAN_MAX_KEYS; i++)
        m |= 1u << van_answer_key[i];
    return m;
}

/* ---- the card: its words, wrapped to the dialogue box, typed out letter by letter */
static const char *van_text(const char *c) { return (c[0] == '*' || c[0] == '#' || c[0] == '@' || c[0] == '%' || c[0] == '_') ? c + 1 : c; }
static uint32_t van_kind(const char *c) { return c[0] == '*' ? 1u : c[0] == '#' ? 2u : c[0] == '@' ? 3u : c[0] == '%' ? 4u : c[0] == '_' ? 5u : 0u; }   /* 5: quiet speech, in the smaller font and a dimmer white */   /* 1 stage direction (slanted), 2 his own symbols, 3 a drawl: big and slow */
static uint8_t van_wrap_small;           /* wrap for the smaller font (quiet speech) */
static uint32_t van_wrap_into(const char *s, uint8_t *ls, uint8_t *ll)   /* returns the line count (up to VAN_LINES) */
{
    uint32_t len = eo_strlen(s), i = 0, n = 0;
    while (i < len && n < VAN_LINES) {
        uint32_t st, j, best = 0;
        while (i < len && (s[i] == ' ' || s[i] == '\n'))
            i++;
        if (i >= len)
            break;
        st = j = i;
        while (j < len) {
            uint32_t e = j, m = 0, k;
            char buf[64];
            while (e < len && s[e] != ' ' && s[e] != '\n')
                e++;
            for (k = st; k < e && m < 62u; k++)
                buf[m++] = s[k] == '~' ? 'e' : s[k];
            buf[m] = 0;
            if (best && text_w(van_wrap_small ? &FONT_S : &FONT_V, buf) > 224)
                break;
            best = e;
            j = e;
            if (j < len && s[j] == '\n')     /* a forced line break (a nudge, then the question on its own line) */
                break;
            while (j < len && s[j] == ' ')
                j++;
        }
        ls[n] = (uint8_t)st;
        ll[n] = (uint8_t)(best - st);
        n++;
        i = j;
    }
    return n;
}
static int32_t van_song_ix(const char *c);
static void van_sing_start(const char *card, uint32_t now, uint32_t ms);
static void van_sing_stop(void);
static uint32_t van_sing_on;
static int32_t van_song_cur = -1;
static uint8_t van_song_done, van_song_paused;   /* the song has been sung this sitting (a second time he skips it); the song is paused because you are touching the volume */
static uint32_t van_vol_last, van_pause_prev;     /* when the volume last moved; the last time the song's clocks were pushed on while paused */
#define VAN_SONG_CPS 12u                                             /* the song's cards type slowly, so there is time to sing them */
static uint8_t van_special, van_special_next;   /* a beat whose picture is the point (the phone call, the fridge, a moment, the blink, the hum): never the TV */
static int van_beat_sings(void)          /* the cards now hold the song: the whole song is a cutaway on Van, never the TV */
{
    uint32_t i;
    for (i = 0; i < van_cn; i++)
        if (van_song_ix(van_cd[i]) >= 0)
            return 1;
    return 0;
}
static void van_card_start(uint32_t now)
{
    van_card_fin = 0;
    van_cut++;                           /* every card is a cut: wide on the first, then medium and close, flipping sides */
    {
        uint32_t cam, last = (van_cn > 1u && (uint32_t)van_ci + 1u == van_cn);
        if (van_pose == P_FISH)
            cam = 0u;
        else if (van_after == VN_TENEND && pg_over)
            cam = 3u;                    /* the end of a game: the TV, with the score on it */
        else if (pg_on && !van_beat_sings() && !van_special && van_pose != P_PHONE && van_pose != P_ASLEEP)                  /* with the game on: the talk stays on the TV, the game running under it */
            cam = (van_cut % 5u == 0u && pg_run > 15000u && plat_ms() - van_ten_t0 >= VAN_TEN_CLICK + VAN_TEN_RETRACT) ? ((van_cut & 1u) ? 1u : 2u) : 3u;   /* (no cutaway in the game's first 15 seconds) */   /* mostly the TV, the talk carries on over the game; a cutaway on Van only now and then */
        else if (van_ci == 0u)
            cam = 0u;
        else if (last)
            cam = 2u;                    /* the last line of a bit gets the close-up */
        else
            cam = (van_cut & 1u) ? 1u : 2u;
        if (van_force_close) {           /* a squint: the close-up */
            cam = 2u;
            van_force_close--;
        }
        van_cam = (uint8_t)cam;
        van_flip = (uint8_t)((van_cut >> 1) & 1u);
    }
    van_wrap_small = van_kind(van_cd[van_ci]) == 5u;
    van_ln = (uint8_t)van_wrap_into(van_text(van_cd[van_ci]), van_ls, van_ll);
    van_wrap_small = 0;
    van_t0 = now;
    van_typed_last = 0;
    if (van_ci < van_cn && van_song_ix(van_cd[van_ci]) >= 0)    /* a card of the song: he sings it */
        van_sing_start(van_cd[van_ci], now, (uint32_t)eo_strlen(van_text(van_cd[van_ci])) * 1000u / VAN_SONG_CPS + 300u);
    else if (van_song_cur >= 0)
        van_sing_stop();
    van_pl_cue(now);
    ui.redraw = 1;
}
static uint32_t van_len(void)
{
    return van_kind(van_cd[van_ci]) == 2u ? 26u : eo_strlen(van_text(van_cd[van_ci]));
}
/* ---- the song: Van sings the mashed-potatoes song, a bad singer: each song card has a phrase (MIDI note, weight; note 0 = a breath), stretched over the card's typing time */
#define C4 60
#define D4 62
#define E4 64
#define F4 65
#define G4 67
#define A4 69
static const uint8_t van_ph_a[] = {G4, 2, G4, 2, E4, 2, E4, 2, C4, 4, 0, 2, G4, 2, G4, 2, E4, 2, E4, 2, C4, 4, 0, 2, E4, 3, G4, 1, A4, 2, G4, 2, E4, 2, D4, 2, C4, 4, 0, 0};
static const uint8_t van_ph_b[] = {E4, 3, G4, 1, A4, 2, G4, 2, E4, 2, D4, 2, C4, 4, 0, 1, G4, 2, E4, 2, C4, 4, 0, 0};
static const uint8_t van_ph_ab[] = {G4, 2, G4, 2, E4, 2, E4, 2, C4, 4, 0, 2, G4, 2, G4, 2, E4, 2, E4, 2, C4, 4, 0, 2, E4, 3, G4, 1, A4, 2, G4, 2, E4, 2, D4, 2, C4, 4, 0, 2,
                                     E4, 3, G4, 1, A4, 2, G4, 2, E4, 2, D4, 2, C4, 4, 0, 1, G4, 2, E4, 2, C4, 4, 0, 0};
static const uint8_t van_ph_soft[] = {C4, 2, D4, 2, E4, 2, G4, 2, E4, 2, D4, 2, C4, 4, 0, 2, E4, 2, D4, 2, C4, 4, 0, 0};
static const uint8_t van_ph_night[] = {G4, 2, G4, 2, E4, 2, E4, 2, C4, 4, 0, 2, E4, 3, G4, 1, A4, 2, G4, 2, E4, 2, D4, 2, C4, 4, 0, 2, A4, 2, A4, 2, G4, 2, F4, 2, E4, 2, D4, 2, C4, 4, 0, 0};
static const uint8_t van_ph_bridge[] = {0, 10, A4, 2, A4, 2, 0, 1, A4, 1, G4, 2, F4, 2, A4, 6, 0, 2, G4, 4, 0, 0};
static const uint8_t van_ph_doot[] = {G4, 2, E4, 2, C4, 4, 0, 1, G4, 2, E4, 2, C4, 4, 0, 1, G4, 3, 0, 2, E4, 3, 0, 2, C4, 8, 0, 0};
static const uint8_t van_ph_end[] = {G4, 4, 0, 2, E4, 2, C4, 2, C4, 6, 0, 0};
static const uint8_t van_ph_long[] = {C4, 8, 0, 0};
static const uint8_t *const van_phr[14] = {0, van_ph_a, van_ph_b, van_ph_ab, 0, van_ph_soft, van_ph_night, van_ph_ab, van_ph_bridge, van_ph_ab, van_ph_doot, van_ph_long, van_ph_end, 0};
#undef C4
#undef D4
#undef E4
#undef F4
#undef G4
#undef A4
static int32_t van_song_ix(const char *c)       /* which card of the song this is, or -1 */
{
    uint32_t i;
    for (i = 0; i < VAN_NSONG; i++)
        if (c == van_song[i])
            return (int32_t)i;
    return -1;
}
/* The song is on a steady beat (104 bpm), so the text can be timed to it: every card gets a whole number of beats, its words type across them, the cards change by themselves
 * on the beat (the song cannot be tapped through), and a plucked oompah bass keeps the beat. A phrase is notes in quarter-beats; its length rounds up to whole beats. */
#define VAN_UNIT_MS 144u                                             /* a quarter of a beat at 104 bpm */
static uint32_t van_song_units(int32_t ix)       /* a card's length in quarter-beats, rounded up to whole beats */
{
    uint32_t u = 0, i;
    const uint8_t *p = van_phr[ix];
    if (!p)
        return 16u;                                  /* a stage direction: four beats */
    for (i = 0; p[i + 1u]; i += 2u)
        u += p[i + 1u];
    if (ix == 11)
        u = 24u;                                     /* the long note: six beats */
    return (u + 3u) & ~3u;
}
static uint32_t van_song_t0, van_song_end[VAN_NSONG], van_song_bass_beat;
static void van_song_plan(uint32_t now)
{
    uint32_t i, t = now;
    for (i = 0; i < VAN_NSONG; i++) {
        t += van_song_units((int32_t)i) * VAN_UNIT_MS;
        van_song_end[i] = t;
    }
    van_song_t0 = now;
    van_song_bass_beat = 0;
}
static uint32_t van_nightmare(uint32_t now)       /* the one tilted shot at the second verse: from the cut in until the cut away. Used by the picture and the voice */
{
    return van_song_cur == 6 && now >= van_song_end[5] && now < van_song_end[6];
}
static uint32_t van_meow_cut(uint32_t now)        /* in the disco build-up Van is cut away from: Meow, on the sofa, hearing it through the wall. Four beats. Used by the picture and the sound */
{
    uint32_t st = van_song_end[9] + 14u * VAN_UNIT_MS;
    return van_song_cur == 10 && now >= st && now < st + 16u * VAN_UNIT_MS;
}
static const uint8_t *van_sing_p;
static uint32_t van_sing_onset;      /* when the last sung note began: the last bars squash to his singing, not to the bass */
static uint32_t van_sing_t0, van_sing_pos, van_sing_cum;
static void van_sing_stop(void)
{
    van_sing_p = 0;
    van_sing_on = 0;
    van_song_cur = -1;
    eo_sing_ms = 0;
    eo_sing_trig++;
}
static void van_sing_start(const char *card, uint32_t now, uint32_t ms)   /* a new song card: the clock starts with the first, and its phrase begins */
{
    int32_t ix = van_song_ix(card);
    (void)ms;
    if (ix < 0)
        return;
    van_song_done = 1;
    if (ix == 0 || van_song_cur < 0)
        van_song_plan(now - (ix ? van_song_end[ix - 1] - van_song_t0 : 0u));
    van_song_cur = ix;
    van_sing_p = van_phr[ix];
    van_sing_t0 = van_song_end[ix] - van_song_units(ix) * VAN_UNIT_MS;
    van_sing_pos = 0;
    van_sing_cum = 0;
    van_sing_on = 1;
}
static void van_sing_tick(uint32_t now)
{
    eo_sing_muffle = van_song_cur >= 0 && van_meow_cut(now);
    if (van_song_cur >= 0 && now < van_song_end[12]) {   /* the bass keeps the beat and stops with the last sung word: not on the beat where he opens his eyes, the song is over */
        while (van_song_t0 + van_song_bass_beat * 4u * VAN_UNIT_MS <= now) {
            eo_sbass_note = (van_song_bass_beat & 1u) ? 60 : 53;   /* F then C: the tune is in F. An octave up from the bottom, so a small speaker can play it */
            eo_sbass_trig++;
            van_song_bass_beat++;
        }
    }
    while (van_sing_p && van_sing_p[van_sing_pos + 1u]) {
        uint32_t start = van_sing_t0 + van_sing_cum * VAN_UNIT_MS, w = van_sing_p[van_sing_pos + 1u], end = start + w * VAN_UNIT_MS;
        if (now < start)
            return;
        if (van_sing_p[van_sing_pos]) {
            van_sing_onset = start;
            eo_sing_note = van_sing_p[van_sing_pos] + 5;     /* up to a singing register */
            eo_sing_ms = (van_song_cur == 11) ? 3300u : (end - start) * 92u / 100u;
            eo_sing_long = van_song_cur == 11;
            eo_sing_trig++;
        }
        van_sing_cum += w;
        van_sing_pos += 2u;
    }
}
static uint32_t van_typed(uint32_t now)
{
    if (van_mode == VM_CARDS && van_ci < van_cn && van_song_cur >= 0 && van_song_ix(van_cd[van_ci]) == van_song_cur) {   /* a card of the song: the words type across its beats */
        uint32_t l = van_len(), len_ms = van_song_units(van_song_cur) * VAN_UNIT_MS, st = van_song_end[van_song_cur] - len_ms, span = len_ms - 300u, el;
        if (now <= st)
            return 0;
        el = now - st;
        return (uint32_t)((uint64_t)l * (el > span ? span : el) / span);
    }
    if (van_cur == 82u && van_mode == VM_CARDS && van_ci < van_cn && van_cd[van_ci] == van_beat[82].c[0]) {   /* "So." and then a medium pause before "What do you think?" */
        uint32_t el = now - van_t0, t3 = 3u * 1000u / VAN_CPS, l = van_len(), n;
        n = el < t3 + 1300u ? (el * VAN_CPS / 1000u > 3u ? 3u : el * VAN_CPS / 1000u) : (el - 1300u) * VAN_CPS / 1000u;
        return n > l ? l : n;
    }
    if (van_cur == 29u && van_mode == VM_CARDS && van_ci < van_cn && van_cd[van_ci] == van_beat[29].c[0]) {   /* "...when there's chips." and a little pause before "Same thing, probably." */
        uint32_t el = now - van_t0, l = van_len(), p = l - 21u, tp = p * 1000u / VAN_CPS, n;
        n = el < tp ? el * VAN_CPS / 1000u : el < tp + 900u ? p : (el - 900u) * VAN_CPS / 1000u;
        return n > l ? l : n;
    }
    uint32_t n = (now - van_t0) * (van_ci < van_cn && van_kind(van_cd[van_ci]) == 3u ? 4u : (van_ci < van_cn && van_kind(van_cd[van_ci]) == 4u) ? 2u : VAN_CPS) / 1000u, l = van_len();
    return n > l ? l : n;
}
static void van_say(uint32_t pose, uint32_t after, const char *a, const char *b, const char *c, const char *d)
{
    const char *l[4] = {a, b, c, d};
    uint32_t i;
    van_special = van_special_next;
    van_special_next = 0;
    van_lock = van_lock_req;             /* teaching lines and scripted events cannot be tapped through (see the tap handler) */
    van_lock_req = 0;
    van_rush_ok = 0;                     /* (only an ordinary chat beat turns this back on, right after it is said: lead-ins, questions, replies to answers and scripted events never count as skipping the talk) */
    if (van_tv_arm) {
        van_tvshot = van_tv_arm;
        van_tv_arm = 0;
    } else if (van_tvshot) {             /* the static gag's cards are done: the hiss fades and the room comes back */
        van_tvshot = 0;
        eo_noise_on = 0;
        eo_noise_dark = 0;
        eo_tv_hum = 0;
    }
    van_cn = 0;
    for (i = 0; i < 4u; i++)
        if (l[i] && l[i][0])
            van_cd[van_cn++] = l[i];
    van_ci = 0;
    van_pose = (uint8_t)pose;
    van_after = (uint8_t)after;
    van_mode = VM_CARDS;
    van_chips = 0;
    van_card_start(plat_ms());
}

/* ---- the sounds */
static void van_stop_sound(void);
static uint32_t van_hard_root(uint32_t semi, uint32_t avoid)   /* the hard mode's root for an interval: anywhere from F3 up that keeps the top note on the keyboard (and under G4), never the one just used */
{
    uint32_t hi = 26u - semi, r;
    if (hi > 14u)
        hi = 14u;
    if (hi == 0u)
        return 0;
    r = van_rnd(hi + 1u);
    if (r == avoid && hi > 0u)
        r = (r + 1u + van_rnd(hi)) % (hi + 1u);
    return r;
}
static void van_play_pair(uint32_t root, uint32_t semi)    /* two notes, root then the other: warm, never lit */
{
    van_stop_sound();
    mv_sfx(0, 80, 640, root, V_WARM);
    mv_sfx(1, 860, 760, root + semi, V_WARM);
    seq_n = 2;
    seq_end = 1700;
    eo_seq_start(0, 0);
}
static void van_play_q(void)             /* the question's notes: one pair, or two (a gap, then another gap) */
{
    uint32_t r = van_qroot;
    if (!van_cmp) {
        van_play_pair(r, van_q_semi);
        return;
    }
    van_stop_sound();
    mv_sfx(0, 80, 520, r, V_WARM);
    mv_sfx(1, 700, 640, r + van_q_semi, V_WARM);
    mv_sfx(2, 2000, 520, r, V_WARM);
    mv_sfx(3, 2620, 640, r + van_q_semi2, V_WARM);
    seq_n = 4;
    seq_end = 3400;
    eo_seq_start(0, 0);
}
static void van_blip(uint32_t n)         /* an alien chirp for a letter: an FM warble that glides up or down */
{
    static const uint8_t SC[5] = {0, 2, 5, 7, 10};
    static const float GL[5] = {0.55f, -0.35f, 0.3f, -0.5f, 0.75f};
    eo_blub_soft = 1;
    eo_blub_glide = GL[(n + van_ci) % 5u];
    eo_blub_note = 62 + SC[(n * 3u + van_ci * 2u) % 5u] + ((n % 7u) == 0u ? 7 : 0);
    eo_blub_trig++;
}
static void van_stop_sound(void)
{
    van_win_on = 0;
    van_tvshot = 0;
    eo_noise_dark = 0;
    eo_noise_on = 0;
    eo_tv_hum = 0;
    seq_on = 0;
    seq_lit = 0;
    voice_note = -1;
    voice_fx = 0xFFu;
    eo_drone_set(-1, 0.0f);
}
#include "eo_van_jam.h"
#include "eo_van_hard.h"


static void van_pl_show(const char *t);
static uint32_t van_pl_pick_cmt(uint32_t g)   /* which of a group's lines: never the one just said */
{
    uint32_t n = van_pl_cmt_n[g], r = van_rnd(n);
    if (n > 1u && r == van_pl_last[g])
        r = (r + 1u + van_rnd(n - 1u)) % n;
    van_pl_last[g] = (uint8_t)r;
    return r;
}
static char van_pl_fb[3][176];           /* the follow-up cards after a count, filled in */
static uint8_t van_pl_fn, van_pl_fi, van_pl_expl;   /* how many are queued, the next one, and which explainers were said this sitting (bit 0 bottom row, bit 1 top row) */
static uint16_t van_pl_hold = 3500u;     /* how long the comment stays before the instruction comes back */
static void van_pl_lc(char *d, const char *s)   /* copy with the first letter lower case */
{
    d[0] = 0;
    text_cat(d, s);
    if (d[0] >= 'A' && d[0] <= 'Z')
        d[0] = (char)(d[0] + 32);
}
static const char *van_pl_short(uint32_t sm)   /* "fifth": the name without perfect, minor or major */
{
    const char *nm = van_name_lc[sm - 1u];
    if (nm[0] == 'p' || nm[0] == 'm') {   /* perfect, minor, major: skip the first word */
        while (*nm && *nm != ' ')
            nm++;
        return *nm ? nm + 1 : nm;
    }
    return nm;
}
static void van_pl_follow_build(void)    /* after the count: now and then a joke about the two ways of counting (VAN-749 to 756, 760), and once a sitting each way, why (VAN-758, 759) */
{
    static const uint8_t ORD[13] = {0, 2, 2, 3, 3, 4, 0, 5, 6, 6, 7, 7, 8};   /* the number in the name: a fifth is 5 (a tritone has none) */
    uint32_t sm = van_q_semi, k;
    char n[12], o[12], on[12];
    if (sm > 12u) {                      /* the hard intervals: no counting jokes */
        van_pl_fn = van_pl_fi = 0;
        return;
    }
    const char *nm = van_name_lc[sm - 1u], *sh = van_pl_short(sm);
    van_pl_fn = 0;
    van_pl_fi = 0;
    van_pl_lc(n, van_pl_num[sm]);
    on[0] = 0;
    o[0] = 0;
    if (ORD[sm]) {
        van_pl_lc(o, van_pl_num[ORD[sm]]);
        text_cat(on, van_pl_num[ORD[sm]]);
    }
    if (van_rnd(3u) != 0u) {             /* two times in three: a joke */
        char *b = van_pl_fb[van_pl_fn];
        b[0] = 0;
        if (sm == 12u) {                 /* VAN-760 */
            text_cat(b, "Twelve steps, every key. Bottom row only, that's eight. Octave. ...Okay, that one's fair.");
        } else if (sm == 2u) {           /* VAN-756 */
            text_cat(b, "Two steps. That's a second. Finally, one that makes sense.");
        } else {
            k = van_rnd(ORD[sm] ? 5u : 2u);   /* a tritone has no number to be confused by: only the plain ones */
            if (!ORD[sm])
                k = k ? 2u : 0u;
            if (k == 0u) {               /* VAN-749 */
                text_cat(b, van_pl_num[sm]);
                text_cat(b, sm == 1u ? " step. That's a " : " steps. That's a ");
                text_cat(b, nm);
                text_cat(b, ".");
            } else if (k == 1u) {        /* VAN-750, and now and then VAN-751 after it */
                text_cat(b, van_pl_num[sm]);
                text_cat(b, " equals ");
                text_cat(b, o);
                text_cat(b, ". Human math, dude. Wild.");
                if (van_rnd(10u) < 7u) {
                    van_pl_fn++;
                    van_pl_fb[van_pl_fn][0] = 0;
                    text_cat(van_pl_fb[van_pl_fn], "Don't ask me. I just work here.");
                }
            } else if (k == 2u) {        /* VAN-752 */
                text_cat(b, "Okay, so that's ");
                text_cat(b, n);
                text_cat(b, sm == 1u ? " little step. Apparently that's a " : " little steps. Apparently that's a ");
                text_cat(b, nm);
                text_cat(b, ". You guys named this stuff?");
            } else if (k == 3u) {        /* VAN-753 */
                text_cat(b, "Count's ");
                text_cat(b, n);
                text_cat(b, ". Name's ");
                text_cat(b, sh);
                text_cat(b, ". Two different numbers for one gap. Bold.");
            } else {                     /* VAN-754 */
                text_cat(b, van_pl_num[sm]);
                text_cat(b, sm == 1u ? " step and you call it " : " steps and you call it ");
                text_cat(b, o);
                text_cat(b, ". I measure things for a living and even I'm confused.");
            }
        }
        van_pl_fn++;
    }
    if (sm != 2u && sm != 12u) {         /* the explainer, once a sitting for each kind of key */
        uint32_t top = !van_jam_white(VAN_PL_ROOT + sm);
        if (!(van_pl_expl & (1u << top))) {
            char *b = van_pl_fb[van_pl_fn];
            van_pl_expl |= (uint8_t)(1u << top);
            b[0] = 0;
            if (!top) {                  /* VAN-758: a bottom-row target */
                text_cat(b, "Count only the bottom row and you get ");
                text_cat(b, o);
                text_cat(b, ". That's the name. ...");
                text_cat(b, van_pl_num[sm]);
                text_cat(b, "'s the real distance if you count to top notes too. Humans wanted both.");
            } else {                     /* VAN-759: a top-row target */
                text_cat(b, "The name only counts the bottom row. The distance counts every key. Don't ask me.");
            }
            van_pl_fn++;
        }
    }
    (void)on;
}
static void van_pl_count(void)           /* "Count with me. Every key, top row too. Seven steps up from the C.": the notes go up by half steps, each key lighting, to the target */
{
    uint32_t i;
    static char cb[84];
    van_pl_cnt = 1;
    van_pl_cnt_force = 0;
    van_pl_lg = 8;
    if (van_rnd(2u) == 0u) {
        cb[0] = 0;
        text_cat(cb, "Count with me. Every key, top row too. ");   /* VAN-757 */
        text_cat(cb, van_pl_num[van_q_semi]);
        text_cat(cb, set.van_lvl >= VAN_LEVELS ? " steps up from the root." : " steps up from the C.");
        van_pl_show(cb);
    } else {
        van_pl_show(van_pl_count_slow);
    }
    van_pl_follow_build();
    van_stop_sound();
    for (i = 1; i <= van_q_semi; i++)
        mv_sfx(i - 1u, 300u + i * 460u, 380, VAN_PL_ROOT + i, 0xFFu);
    seq_n = (uint8_t)van_q_semi;
    seq_end = 300u + van_q_semi * 460u + 600u;
    eo_seq_start(0, 1);                  /* shown: each key lights as it sounds */
}
static void van_answer(uint32_t ix);
static uint32_t van_pl_count_of(uint32_t sm)   /* Play questions found right for this interval (0 to 3); one done before the tiers counts as one */
{
    int32_t h = van_hb(sm);
    uint32_t c = h >= 0 ? (uint32_t)(((set.van_ht0 >> h) & 1u) | (((set.van_ht1 >> h) & 1u) << 1)) : ((set.van_t0 >> sm) & 1u) | (((set.van_t1 >> sm) & 1u) << 1);
    if (!c && van_played_get(sm))
        c = 1;
    return c;
}
static void van_pl_set_count(uint32_t sm, uint32_t c)
{
    int32_t h = van_hb(sm);
    if (h >= 0) {
        set.van_ht0 = (uint8_t)((set.van_ht0 & ~(1u << h)) | ((c & 1u) << h));
        set.van_ht1 = (uint8_t)((set.van_ht1 & ~(1u << h)) | (((c >> 1) & 1u) << h));
    } else {
        set.van_t0 = (uint16_t)((set.van_t0 & ~(1u << sm)) | ((c & 1u) << sm));
        set.van_t1 = (uint16_t)((set.van_t1 & ~(1u << sm)) | (((c >> 1) & 1u) << sm));
    }
    set_dirty = 1;
}
static uint32_t van_pl_tier_of(uint32_t sm)   /* tier 1: the first one (all the notes you like); tier 2: the next two (three tries); tier 3: from then on (one try) */
{
    uint32_t c = van_pl_count_of(sm);
    return c == 0u ? 1u : c < 3u ? 2u : 3u;
}
static void van_pl_win(uint32_t k)       /* the right note: the interval is named, the question counts, and nothing was ever lost for a wrong note */
{
    if (!van_missed) {                   /* a tier 3 miss or running out of tier 2 tries is a question that does not count (van_missed), and the tier does not move */
        uint32_t c = van_pl_count_of(van_q_semi);
        if (c < 3u)
            van_pl_set_count(van_q_semi, c + 1u);
    }
    van_played_set(van_q_semi);
    set_dirty = 1;
    van_pl_ph = 3;
    van_pl_done = 1;
    van_pl_back = 1;
    van_pl_prev = 1;
    van_answer(van_q_right);
    voice_note = KEY_NOTE0 + (int32_t)k; /* the note you found keeps ringing while the key is down */
    van_pl_held = (int8_t)k;
}

/* ---- Play That Interval (slice 1, tier 1): Van plays the root and then the target; you find the target on the whole keyboard */
static void van_play_root(void)          /* the root alone (set-up card 3) */
{
    van_stop_sound();
    mv_sfx(0, 80, 700, VAN_PL_ROOT, V_WARM);
    seq_n = 1;
    seq_end = 1100;
    eo_seq_start(0, 0);
}
static const char *van_pl_name(uint32_t slot, const char *pre, uint32_t semi, uint32_t art, const char *post)   /* "pre a perfect fifth post" */
{
    char *p = van_plb[slot];
    const char *nm = van_name_lc[semi - 1u];
    p[0] = 0;
    text_cat(p, pre);
    if (art)
        text_cat(p, nm[0] == 'o' ? "an " : "a ");
    text_cat(p, nm);
    text_cat(p, post);
    return p;
}
static uint32_t van_pl_pick_semi(void)   /* a Play question now? 0 = no, else the interval (one the player has already got right; ones not yet played first) */
{
    const van_level_t *lv = van_level(set.van_lvl);
    uint32_t i, n = 0, nu = 0, c[12], cu[12];
    if (van_pl_force)
        return van_pl_force;
    if (set.van_lvl < 3u || lv->cmp)
        return 0;
    if (van_pl_prev && set.van_lvl < 7u)   /* two in a row only from level 7 */
        return 0;
    for (i = 0; i < lv->pn; i++) {
        uint32_t sm = lv->pool[i];
        if (!van_right_get(sm))
            continue;
        c[n++] = sm;
        if (!van_played_get(sm))
            cu[nu++] = sm;
    }
    if (!n)
        return 0;
    {   /* the odds grow with the levels (1 in 4, then 1 in 3), and every level has at least one in its second half */
        uint32_t den = set.van_lvl < 5u ? 4u : 3u;
        uint32_t due = van_pl_lvl_seen != set.van_lvl && set.van_prog >= VAN_ROUNDS / 2u;
        if (!due && van_rnd(den) != 0u)
            return 0;
    }
    van_pl_lvl_seen = set.van_lvl;
    return nu ? cu[van_rnd(nu)] : c[van_rnd(n)];
}
static void van_pl_begin(uint32_t semi)  /* the question: the set-up cards (the full five the first time ever, one card after), then the keys are live */
{
    uint32_t first = !van_pl_told && set.van_lvl < VAN_LEVELS, b;      /* the full set-up: the first Play question of every sitting (it is not kept: every playthrough gets it) */
    van_pl = 1;
    van_cmp = 0;
    van_q_semi = (uint8_t)semi;
    van_pl_rootk = set.van_lvl >= VAN_LEVELS ? (uint8_t)van_hard_root(semi, van_pl_rootk) : (uint8_t)ROOT_MIN;
    van_q_n = 0;
    van_q_right = 0;
    van_q_pick = 0xFFu;
    van_joke_ix = 0xFFu;
    van_missed = 0;
    van_replayed = 0;
    van_snacked = 1;                     /* (the "wait, was that a snack break" line and the ten-second nudge are for the multiple-choice questions) */
    van_reminded = 1;
    van_pl_have_root = van_pl_lastroot = 0;
    van_pl_miss = van_pl_np = van_pl_cnt = van_pl_shown = van_pl_done = van_pl_out = van_pl_fn = van_pl_fi = 0;
    van_pl_tier = (uint8_t)van_pl_tier_of(semi);
    van_pl_cmt_t = van_pl_key_t = 0;
    van_pl_ph = 0;
    van_pl_held = -1;
    if (van_pl_n < 255u)
        van_pl_n++;
    if (first) {
        const char *c5;
        uint32_t k5 = van_rnd(3u);
        van_pl_told = 1;
        van_pl_intro = 1;
        van_noplay = 1;                  /* the cards play the notes themselves */
        c5 = k5 == 2u ? van_pl_name(1u, van_pl_a5[2], semi, 0u, " above it. Take your time. I'll just be here.") : van_pl_a5[k5];
        van_lock_req = 1;
        van_say(P_TAPE, VN_ASK, van_pl_a1[van_rnd(3u)], van_pl_a2[van_rnd(3u)], van_pl_a2b[van_rnd(3u)], van_pl_a3);
        van_cd[van_cn++] = van_pl_name(0u, "And here's ", semi, 1u, " above it.");
        van_cd[van_cn++] = c5;
    } else {
        b = van_pick(0u, 4u);
        van_pl_intro = 0;
        van_noplay = 0;                  /* the root and the target play when the card is done */
        van_pl_ph = 1;
        van_lock_req = 1;                /* what to do with the keys: not tapped through */
        van_say(P_TAPE, VN_ASK, van_pl_name(2u, van_pl_b_pre[b], semi, b == 2u ? 0u : 1u, van_pl_b_post[b]), 0, 0, 0);
    }
    van_pl_qcard = van_cd[van_cn - 1u];
    van_first_q = 0;
    van_lead_ov = 0;
}
static uint32_t van_pl_hold_until;      /* the first set-up: no tapping on until this time (the notes and lights of the card are done) */
static void van_pl_cue(uint32_t now)     /* the first set-up's cards: the sound and the lights go with the words */
{
    if (!van_pl || !van_pl_intro || van_mode != VM_CARDS)
        return;
    van_pl_hold_until = now + (van_ci == 4u ? 2600u : van_ci == 3u ? 1800u : 900u);
    if (van_ci == 3u) {                  /* "Here's a root note.": C plays and its key lights */
        van_pl_ph = 1;
        van_play_root();
    } else if (van_ci == 4u) {           /* "And here's a fifth above it.": C, then the target; the target does not light */
        van_play_pair(VAN_PL_ROOT, van_q_semi);
    } else if (van_ci == 5u) {           /* "Now you play both.": the whole keyboard lights softly */
        van_pl_ph = 2;
    }
}
static void van_pl_show(const char *t)   /* a comment in the question's place; the instruction comes back after a few seconds */
{
    van_cd[0] = t;
    van_cn = 1;
    van_ci = 0;
    van_pl_cmt_t = plat_ms();
    van_pl_shown = 1;
    van_pl_hold = 3500u;
    van_card_start(van_pl_cmt_t);
}
static void van_pl_note(uint32_t k, uint32_t now)   /* a key in a Play question */
{
    uint32_t rk = VAN_PL_ROOT, tk = VAN_PL_ROOT + van_q_semi, g, r, fast, i;
    int32_t d;
    if (seq_on)                          /* (the demo is playing: the keys are silent) */
        return;
    van_pl_fn = van_pl_fi = 0;           /* a key played: the rest of the count's talk is dropped */
    voice_fx = V_WARM;                   /* your notes sound in his voice (the same warm synth as the root and the interval he plays) */
    voice_vel = 0.9f;
    voice_note = KEY_NOTE0 + (int32_t)k;
    van_pl_held = (int8_t)k;
    fast = now - van_pl_key_t < VAN_PL_FAST_MS || now - van_pl_cmt_t < VAN_PL_QUIET_MS;
    van_pl_key_t = now;
    van_ask_t0 = now;
    if (van_pl_np < 255u)
        van_pl_np++;
    if (k == tk) {
        van_pl_win(k);
        return;
    }
    if (k == rk) {
        if (!van_pl_lastroot)
            van_pl_have_root = 1;        /* the first note: nothing to say */
        else if (!fast)
            {
            van_pl_lg = 7;
            van_pl_show(van_pl_cmt[7][van_pl_pick_cmt(7u)]);
        }
        van_pl_lastroot = 1;
        return;
    }
    van_pl_lastroot = 0;
    if (van_pl_miss < 255u)
        van_pl_miss++;
    if (van_pl_np == 1u && !van_pl_rem) {   /* the first note of the question is one of the old answer keys: a heads up, once a visit */
        for (i = 0; i < VAN_MAX_KEYS; i++)
            if (k == van_answer_key[i]) {
                van_pl_rem = 1;
                if (van_pl_tier > 1u && van_pl_miss)   /* (a heads up is not a try) */
                    van_pl_miss--;
                van_pl_lg = 9;
                van_pl_show(van_pl_c[van_rnd(2u)]);
                return;
            }
    }
    if (van_pl_tier == 3u && van_pl_miss == 1u) {   /* tier 3 is one try: the first wrong note sets the level back one step, and the question no longer counts */
        van_missed = 1;
        set.van_prog = set.van_prog ? (uint8_t)(set.van_prog - 1u) : 0u;
        set_dirty = 1;
        van_pl_lg = 10;
        van_pl_show(van_pl_t3miss[van_rnd(3u)]);
        return;
    }
    if (van_pl_tier == 2u && van_pl_miss == VAN_PL_T2_TRIES) {   /* tier 2 out of tries: no count, he counts it out and you still find the note */
        van_missed = 1;
        van_pl_out = 1;
        van_pl_count();
        return;
    }
    if (fast)                            /* he does not talk over a player who is going fast */
        return;
    if ((van_pl_miss >= 4u || van_pl_cnt_force) && !van_pl_cnt && (van_pl_cnt_force || van_rnd(2u) == 0u)) {   /* after several misses, now and then he counts it out, the keys lighting one by one */
        van_pl_count();
        return;
    }
    d = (int32_t)k - (int32_t)tk;
    if (k < rk)
        g = 6u;
    else if (d < -4)
        g = 0u;
    else if (d < -1)
        g = 1u;
    else if (d == -1)
        g = 2u;
    else if (d == 1)
        g = 3u;
    else if (d <= 4)
        g = 4u;
    else
        g = 5u;
    r = van_pl_pick_cmt(g);
    van_pl_lg = (uint8_t)g;
    van_pl_show(van_pl_cmt[g][r]);
}

/* ---- keys and lights */
static void van_key_levels(uint32_t *bright, uint32_t *mid, uint32_t *dim)
{
    *mid = 0u;
    *dim = 0u;
    *bright = seq_on ? seq_lit : ui.keys;
    if (van_mode == VM_ASK || (van_mode == VM_CARDS && van_chips))
        *dim = van_mask(van_q_n);
    if (van_mode == VM_CHOICE)
        *dim = van_mask(van_q_n);
    if (van_chips == 3u && van_q_pick < van_q_n && !van_pl)
        *mid |= 1u << van_answer_key[van_q_pick];
    if (van_chips == 2u && !van_pl) {   /* (a Play question has no answer keys: the right one is the note you played) */
        *bright |= 1u << van_answer_key[van_q_right];
        if (van_q_pick != van_q_right && van_q_pick < van_q_n)
            *mid |= 1u << van_answer_key[van_q_pick];
    }
    if (van_mode == VM_JAM) {            /* the jam: the bottom row glows, C is home, the keys you press and the notes he plays light up */
        uint32_t i;
        *dim = van_jam_wmask;
        *mid = 1u << VAN_PL_ROOT;
        *bright = ui.keys;
        if (seq_on)
            for (i = 0; i < seq_n; i++)
                if (seq_pos >= seq_at[i] && seq_pos < (uint32_t)seq_at[i] + seq_len[i])
                    *bright |= 1u << seq_key[i];
        return;
    }
    if (van_pl && van_pl_ph) {           /* a Play question: the root stays lit; the whole keyboard glows softly while you look for the note; the target lights when you find it */
        *dim = van_pl_ph == 2u ? (1u << NKEYS) - 1u : 0u;
        *bright |= 1u << VAN_PL_ROOT;
        if (van_pl_intro && van_mode == VM_CARDS && (van_ci == 3u || van_ci == 5u) && ((((plat_ms() - van_t0) / 450u) & 1u) == 1u)) {   /* the first explanation: the root key breathes (bright, then softer) while he says it, to point at it */
            *bright &= ~(1u << VAN_PL_ROOT);
            *mid |= 1u << VAN_PL_ROOT;
        }
        if (van_pl_ph == 3u)
            *bright |= 1u << (VAN_PL_ROOT + van_q_semi);
    }
}

/* ---- a question */
static void van_question(void)
{
    const van_level_t *lv = van_level(set.van_lvl);
    uint32_t n = lv->keys, pn = lv->pn, i, j, root = set.root;
    uint8_t cand[12], cn = 0, t;
    uint32_t correct;
    van_cmp = lv->cmp;
    van_pl = 0;
    van_pl_ph = 0;
    {   /* a new interval that has no name yet (the 6ths, 7ths, half step and tritone) meets you as a bigger/smaller question, and is named after the answer: this is the first time you hear it as a gap */
        const van_level_t *pv0 = set.van_lvl > 1u ? van_level(set.van_lvl - 1u) : lv;
        uint32_t fn = pv0->cmp ? 0u : pv0->pn;
        van_ivn = 0;
        if (!lv->cmp && set.van_lvl > 1u && !pv0->cmp && pn > fn && set.van_prog < pn - fn && !((set.van_named >> lv->pool[fn + set.van_prog]) & 1u)) {
            van_ivn = lv->pool[fn + set.van_prog];
            van_cmp = 1;
        }
    }
    van_missed = 0;
    van_replayed = 0;
    if (van_cmp) {                       /* no names yet: two gaps, which is bigger (or smaller)? */
        uint32_t i1 = 0, i2 = 0, tr, un = 0, want;
        for (tr = 0; tr < pn; tr++)
            if (!((set.van_named >> lv->pool[tr]) & 1u))
                un++;
        /* an interval Van has not named yet should be the right answer of a question before the level is over: this is how you meet each name before a level asks for it.
         * Mostly (and always when the rounds left are no more than the names left plus one: the last question of a level, which is full of level-up cards, is never needed for it) a question has one in it */
        want = van_ivn ? 1u : un && (VAN_ROUNDS - set.van_prog <= un + 1u || van_rnd(3u) != 0u);
        for (tr = 0; tr < 60u; tr++) {
            int32_t d;
            i1 = lv->pool[van_rnd(pn)];
            i2 = lv->pool[van_rnd(pn)];
            d = (int32_t)i1 - (int32_t)i2;
            if (want && tr < 50u && ((set.van_named >> i1) & 1u) && ((set.van_named >> i2) & 1u))
                continue;
            if ((d < 0 ? -d : d) >= (int32_t)lv->mind && (i1 != van_q_semi || i2 != van_q_semi2))
                break;
        }
        if (van_ivn) {                   /* the new interval against a named one that is at least two semitones away */
            uint32_t o = 0, tr2;
            for (tr2 = 0; tr2 < 30u; tr2++) {
                o = lv->pool[van_rnd(pn)];
                if (o != van_ivn && ((set.van_named >> o) & 1u) && (o > van_ivn ? o - van_ivn : van_ivn - o) >= 2u)
                    break;
            }
            if (o == van_ivn)
                o = lv->pool[0];
            if (van_rnd(2u)) {
                i1 = van_ivn;
                i2 = o;
            } else {
                i1 = o;
                i2 = van_ivn;
            }
        }
        van_dir = (uint8_t)van_rnd(2u);
        if (want && !((set.van_named >> i1) & 1u))   /* the one that is not named yet is the right answer */
            van_dir = (uint8_t)(i1 > i2 ? 0u : 1u);
        else if (want && !((set.van_named >> i2) & 1u))
            van_dir = (uint8_t)(i2 > i1 ? 0u : 1u);
        if (van_ivn)                     /* (whatever else is unnamed, the new interval is the right answer) */
            van_dir = (uint8_t)(van_ivn == i1 ? (i1 > i2 ? 0u : 1u) : (i2 > i1 ? 0u : 1u));
        van_q_semi = (uint8_t)i1;
        van_q_semi2 = (uint8_t)i2;
        van_q_n = 2;
        van_lbl[0] = "FIRST";
        van_lbl[1] = "SECOND";
        van_q_right = (uint8_t)(van_dir == 0u ? (i1 > i2 ? 0u : 1u) : (i1 < i2 ? 0u : 1u));
        van_q_pick = 0xFFu;
        van_snacked = 0;
    van_reminded = 0;
        van_nbuf[2][0] = 0;
        text_cat(van_nbuf[2], van_dir ? "Which gap is smaller?" : "Which gap is bigger?");
        {
            const char *l0;
            van_lead2 = 0;
            l0 = van_lead_ov ? van_lead_ov : van_first_q ? van_radio_down : van_lead_pick();
            van_say(P_TAPE, VN_ASK, l0, van_first_q ? van_lead[0] : van_lead2 ? van_lead2 : van_nbuf[2], van_first_q ? van_lead[1] : van_lead2 ? van_nbuf[2] : 0, van_first_q ? van_nbuf[2] : 0);
        }
        van_first_q = 0;
        van_lead_ov = 0;
        (void)root;
        return;
    }
    {   /* a new level starts with its new intervals, one by one, until each is first heard and got right: they never sit unheard in a pool of eight */
        const van_level_t *pv = set.van_lvl > 1u ? van_level(set.van_lvl - 1u) : lv;
        uint32_t first_new = (pv->cmp || set.van_lvl >= VAN_LEVELS) ? 0u : pv->pn, nnew = pn > first_new ? pn - first_new : 0u;   /* (the hard level has all its intervals new: one by one, first) */
        if (van_pl_force) {              /* (a test hook asks for a Play question for one interval) */
            correct = van_pl_force;
            van_pl = 1;
        } else if (set.van_lvl > 1u && !pv->cmp && nnew > 0u && set.van_prog < nnew)
            correct = lv->pool[first_new + set.van_prog];
        else if (set.van_lvl > 1u && pv->cmp && set.van_prog < pn)   /* level 3: octave first, then fifth */
            correct = lv->pool[set.van_prog];
        else {
            uint32_t pc = van_pl_pick_semi();        /* about one question in four, from level 3: play it (an interval you have already got right) */
            if (pc) {
                correct = pc;
            } else {
                do
                    correct = lv->pool[van_rnd(pn)];
                while (correct == van_last_semi && pn > 1u && van_rnd(4u));   /* mostly not the same one twice */
            }
            van_pl = pc ? 1u : 0u;
        }
    }
    van_last_semi = (uint8_t)correct;
    van_pl_prev = van_pl;
    if (van_pl) {
        van_pl_begin(correct);
        return;
    }
    if (van_pl_back) {                   /* back to the regular kind: now and then he says so */
        van_pl_back = 0;
        if (!van_lead_ov && van_rnd(3u) == 0u)
            van_lead_ov = van_pl_d[van_pick(0u, 3u)];
    }
    for (i = 0; i < pn; i++)
        if (lv->pool[i] != correct)
            cand[cn++] = lv->pool[i];
    if (lv->close) {                     /* the wrong answers are the nearest neighbours: sort the others by distance */
        for (i = 1; i < cn; i++)
            for (j = i; j > 0; j--) {
                int32_t da = (int32_t)cand[j - 1u] - (int32_t)correct, db = (int32_t)cand[j] - (int32_t)correct;
                da = da < 0 ? -da : da;
                db = db < 0 ? -db : db;
                if (db < da) {
                    t = cand[j];
                    cand[j] = cand[j - 1u];
                    cand[j - 1u] = t;
                }
            }
    } else {                             /* any others, shuffled */
        for (i = cn; i > 1u; i--) {
            j = van_rnd(i);
            t = cand[i - 1u];
            cand[i - 1u] = cand[j];
            cand[j] = t;
        }
    }
    van_q_n = (uint8_t)n;
    van_q_semis[0] = (uint8_t)correct;
    for (i = 1; i < n; i++)
        van_q_semis[i] = cand[i - 1u];
    for (i = 1; i < n; i++)              /* the keys go from the smallest interval to the biggest */
        for (j = i; j > 0 && van_q_semis[j] < van_q_semis[j - 1u]; j--) {
            t = van_q_semis[j];
            van_q_semis[j] = van_q_semis[j - 1u];
            van_q_semis[j - 1u] = t;
        }
    for (i = 0; i < n; i++) {
        van_lbl[i] = van_iv[van_q_semis[i] - 1u].name;
        if (van_q_semis[i] == correct)
            van_q_right = (uint8_t)i;
    }
    van_q_semi = (uint8_t)correct;
    van_qroot = set.van_lvl >= VAN_LEVELS ? (uint8_t)van_hard_root(correct, van_qroot) : set.root;   /* the hard mode moves the root with every question */
    van_joke_ix = 0xFFu;
    {   /* now and then a made-up name stands in for a wrong answer; each interval's joke shows at least once, then rarely */
        const char *jn = van_joke_name((uint32_t)correct);
        uint32_t seen = (set.van_joke >> correct) & 1u, r = (uint32_t)(plat_ms() / 7u) % 100u;
        if (jn && n > 1u && (van_joke_force || (!seen && r < 50u) || (seen && r < 7u))) {
            uint32_t k = (uint32_t)(plat_ms() / 13u) % (n - 1u), c = 0;
            van_joke_force = 0;
            for (i = 0; i < n; i++)
                if (i != van_q_right) {
                    if (c == k) {
                        van_joke_ix = (uint8_t)i;
                        van_lbl[i] = jn;
                    }
                    c++;
                }
            if (!seen) {
                set.van_joke |= (uint16_t)(1u << correct);
                set_dirty = 1;
            }
        }
    }
    van_q_pick = 0xFFu;
    van_snacked = 0;
    van_reminded = 0;
    (void)root;
    {
        const char *l0;
        van_lead2 = 0;
        l0 = van_lead_ov ? van_lead_ov : van_first_q ? van_radio_down : van_lead_pick();
        van_say(P_TAPE, VN_ASK, l0, van_first_q ? van_lead[0] : van_lead2, van_first_q ? van_lead[3] : 0, 0);
    }
    van_first_q = 0;
    van_lead_ov = 0;
}

static const char *van_with_prompt(const char *nudge)   /* a line that interrupts an open question keeps the question with it, on the same card */
{
    static char b[128];
    b[0] = 0;
    text_cat(b, nudge);
    text_cat(b, "\n");
    text_cat(b, van_cmp ? (van_dir ? "Which gap is smaller?" : "Which gap is bigger?") : "Which interval is it?");
    return b;
}
static void van_ask_now(void)            /* the cards are done: the question stands, the keys are lit, the notes sound */
{
    if (van_pl) {                        /* a Play question: no answer keys; the whole keyboard is live, the root is lit, and the root and the target play first */
        van_mode = VM_ASK;
        van_chips = 0;
        van_pl_ph = 2;
        van_pl_intro = 0;
        van_ask_t0 = plat_ms();
        van_pl_key_t = van_ask_t0;
        if (!van_noplay)
            van_play_q();
        van_noplay = 0;
        ui.redraw = 1;
        return;
    }
    van_mode = VM_ASK;
    van_chips = 1;
    van_ask_t0 = plat_ms();
    if (!van_noplay)
        van_play_q();
    van_noplay = 0;
    ui.redraw = 1;
}

/* ---- the beats */
static void van_hum_start(void)
{
    van_mode = VM_HUM;
    van_hum_seen = 1;
    van_hum_done = 1;
    van_chips = 0;
    van_hum_t0 = plat_ms();
    set.van_seen |= 2u;
    set_dirty = 1;
    eo_drone_set(KEY_NOTE0 + (int32_t)ROOT_MIN - 12, 0.12f);
    eo_noise_vol = 0.062f;
    eo_noise_dark = 1;                   /* mostly muffled static (80%) with a little bright hiss, and a tube TV's hum under it */
    eo_tv_hum = 1;                       /* a tube TV: 60 Hz hum, 120 Hz harmonic, 15.7 kHz whine, under the deep rumble */
    eo_noise_on = 1;
    ui.redraw = 1;
}
static void van_fish_start(void)
{
    van_mode = VM_FISH;
    van_chips = 0;
    van_fish_t0 = plat_ms();
    van_fish_bub = 0;
    van_fish_next = 400;                 /* the first bubble sound; no hiss under it, just bubbles */
    eo_noise_on = 0;
    ui.redraw = 1;
}
static void van_fish_stop(void)
{
    eo_noise_on = 0;
    van_tv_arm = 2;                      /* these lines are said while we are still looking at the bowl */
    van_lock_req = 1;                /* a scripted event's talk: not tapped through until it has typed */
    van_say(P_TALK, VN_BEAT, "That's Simon~. She came with the hat. I guess.", "I swear sometimes it feels like she's talking to me.", "Maybe I was dreaming. I could've sworn she said something about visions of pizza... yeah.", 0);
}
static void van_fridge_start(void)       /* he stops and listens: the fridge really hums, for a few seconds, and nothing else happens */
{
    van_mode = VM_LISTEN;
    van_chips = 0;
    van_lis_t0 = plat_ms();
    eo_fridge_hum = 1;                   /* the real hum: 60 Hz and its harmonics, no hiss */
    ui.redraw = 1;
}
static void van_fridge_stop(void)
{
    eo_fridge_hum = 0;
    van_lock_req = 1;                /* a scripted event's talk: not tapped through until it has typed */
    van_say(P_IDLE, VN_BEAT, van_fridge_after[0], van_fridge_after[1], van_fridge_after[2], 0);
}
static void van_cricket(float vol)       /* one trill, this faint */
{
    eo_cricket_vol = vol;
    eo_cricket_trig++;
}
static void van_room(int32_t num, int32_t den, int32_t px, int32_t py);
static uint16_t van_devil_pal[16];
static void van_devil_init(void)       /* his greens go the red of the beanbag; his yellows (belt, eyes) go the orange of the console */
{
    uint32_t i;
    if (van_devil_pal[1] || !eo_res_ok())
        return;
    for (i = 1; i < 16u; i++) {
        uint32_t c = EO_CAST_PAL[2][i], r = ((c >> 11) & 31u) * 255u / 31u, g = ((c >> 5) & 63u) * 255u / 63u, b = (c & 31u) * 255u / 31u, k = g;
        if (g > r + 12u && g > b) {                      /* green */
            r = 175u * k / 190u; g = 62u * k / 190u; b = 78u * k / 190u;
        } else if (r > 150u && g > 150u && b < 130u) {   /* yellow */
            r = 235u * (k + 40u) / 255u; g = 120u * (k + 40u) / 255u; b = 30u * (k + 40u) / 255u;
        } else {
            van_devil_pal[i] = (uint16_t)c;
            continue;
        }
        van_devil_pal[i] = (uint16_t)(((r > 255u ? 31u : r * 31u / 255u) << 11) | ((g * 63u / 255u) << 5) | (b > 255u ? 31u : b * 31u / 255u));
    }
}
static void van_paint(uint32_t pose, int32_t ox, int32_t oy, int32_t num, int32_t den, uint32_t now, uint32_t talking);
/* ---- little moments: a few seconds of sound and picture between two topics, with a line before and a line after */
static void van_mblip(int32_t note, uint32_t soft, float glide)
{
    eo_blub_soft = (uint8_t)soft;
    eo_blub_glide = glide;
    eo_blub_note = note;
    eo_blub_trig++;
}
static void van_noise(float vol, uint32_t on)
{
    eo_noise_vol = vol;
    eo_noise_on = (uint8_t)on;
}
#define VAN_WIN_CLOSE0 7u              /* in the talk after the window, the close-up of the pane runs from this card... */
#define VAN_WIN_CLOSE1 11u             /* ...to this one, and then the wide shot comes back for the jokes at the end */
#define VAN_WIN_REFL 14                /* how faint his reflection is: percent of his own light */
typedef struct {
    uint32_t t0;                         /* when it landed (ms into the moment) */
    uint8_t x, y, a;                     /* where on the glass (0..93, 0..67) and how strong */
} van_rain_drop_t;
static van_rain_drop_t van_rain_drops[24];         /* the raindrops you can see: each is made at the same moment as its sound */
static uint8_t van_rain_dn;
static uint32_t van_rain_next;           /* when the next raindrop falls */
static void van_mom_start(uint32_t m)
{
    van_mode = VM_MOMENT;
    van_win_on = 0;
    van_mom = (uint8_t)m;
    eo_fridge_hum = m == 8u;             /* quiet time: the real fridge hum comes up under it */
    van_mom_ev = 0;
    van_rain_next = 400u;
    van_rain_dn = 0;
    {
        uint32_t di;
        for (di = 0; di < 24u; di++)
            van_rain_drops[di].t0 = 0u;
    }                                    /* (no drops yet) */
    van_scan_done = 0;
    if (m == 1u)                         /* the first scan of a visit is the whole gag; the ones after it are just the hunting whistle */
        van_mom_long = van_scan_n++ == 0u;
    van_mom_t0 = plat_ms();
    van_chips = 0;
    ui.redraw = 1;
}
static void van_mom_end(void)
{
    const char *a = van_mom_after[van_mom][0], *b = van_mom_after[van_mom][1];
    if (van_mom == 4u) {                 /* the window: the rain carries on while he talks it over (the picture and the sound stay, the cards run) */
        uint32_t i;
        van_lock_req = 1;                /* a scripted event's talk: not tapped through until it has typed */
        van_say(P_IDLE, VN_BEAT, van_win_chain[0], van_win_chain[1], van_win_chain[2], van_win_chain[3]);
        for (i = 4; i < VAN_WIN_N; i++)
            van_cd[van_cn++] = van_win_chain[i];
        van_win_on = 1;
        return;
    }
    eo_noise_on = 0;
    eo_noise_dark = 0;                   /* (the rain's soft hiss is over) */
    if (van_purr_on) {
        van_purr_on = 0;
        voice_note = -1;
        voice_fx = 0xFFu;
    }
    eo_scan_mode = 0;
    eo_rd_bend = 1.0f;
    eo_fridge_hum = 0;
    eo_fb_vol = 1.0f;
    eo_fb_send = 0.0f;
    eo_fridge_vol = 1.0f;
    if (van_mom == 8u)                   /* quiet time just ended: no dial for a while */
        van_scan_hold = 2u;
    if (van_mom == 9u) {                 /* the reading was on the picture: straight on to the next thing */
        van_next_beat();
        return;
    }
    if (van_mom == 1u) {                 /* the dial has landed: he comments on what he found, then asks */
        static const char *const ARR[4][4] = {
            {"Same station. Good vibes.", "Same station. Good reception.", "Same station. It's my favorite one.", 0},
            {"I bet this is what wallpaper sounds like.", "Woah. I feel like I'm on a cloud.", "Creamy mix. I feel like I'm surfing on a smoothie.", 0},
            {"That's a music box. Someone's winding it somewhere.", "Cozy tune. Milk and cookies energy, for sure.", "I feel like I'm in a very small box.", 0},
            {"Someone's brushing a drum. Gently. Like it might wake up.", "This one walks. Slowly.", "Somebody here knows how to take their time.", "Jazzy. Listen to that groove. Yeaaaa."}};
        uint32_t n = van_station == 3u ? 4u : 3u;
        van_cur = VAN_STQ;
        van_say(P_LOUNGE, VN_CHOICE, ARR[van_station & 3u][van_arr_ix++ % n], van_beat[VAN_STQ].c[0], 0, 0);
        return;
    }
    van_lock_req = 1;                /* a scripted event's talk: not tapped through until it has typed */
    van_say(P_IDLE, VN_BEAT, a, b, 0, 0);
}
static float van_mom_radio(uint32_t now)   /* the radio's level in each moment */
{
    uint32_t t = now - van_mom_t0;
    switch (van_mom) {
    case 0: return 0.05f;                /* the man upstairs: the radio nearly off, so every step is clear */
    case 1: return (t < 1000u || t > (van_mom_long ? 13100u : 3400u)) ? 1.0f : 0.0f;
    case 2: return 0.5f;
    case 3: return 1.0f;
    case 4: return 0.25f;
    case 5: return 0.0f;
    case 6: return 0.2f;
    case 7: return 0.4f;
    case 8: {                            /* quiet time: the music stays as it is, then drifts away towards the end: from 30% down to 4% between 18 s and 31 s */
        float u = t < 18000u ? 0.0f : t > 31000u ? 1.0f : (float)(t - 18000u) / 13000.0f;
        return 0.30f - 0.26f * u;
    }
    case 11: return 0.07f;              /* the clock: the room gently ducked, so the ticking is the loudest thing in it */
    default: return 0.4f;
    }
}
static void van_pick_station(void)       /* where the dial lands: the first scan of a visit lands on a random one of the three new stations; after that the dial always walks the same circle (bossa, ambient, and so on, back to the bossa), so the one that is on comes last and the order never changes */
{
    uint32_t k;
    if (van_stn_force < 4u) {
        van_station = van_stn_force;
        van_stn_force = 0xFFu;
        van_st_heard = 1u;               /* from now on it walks the circle */
        return;
    }
    if (van_st_heard == 0u) {            /* nothing scanned yet this visit: a random start, never the one that is on */
        k = 1u + van_rnd(3u);
        van_station = (uint8_t)k;
        van_st_heard = 1u;
        return;
    }
    van_station = (uint8_t)((van_station + 1u) & 3u);
}
static void van_rain_tick(uint32_t t)    /* the rain on the window: a few drops, then more and more, with the soft hiss of it coming in underneath (t is ms since the window was tapped; it goes on under the talk that follows) */
{
    {
        uint32_t len = 9000u, uu = (t > len ? len : t) * 1000u / len, ease = uu * uu / 1000u;   /* the rain builds over the first nine seconds, then stays heavy */   /* 0..1000, slow at first */
        eo_noise_dark = 2;               /* the softer, more filtered hiss */
        van_noise(0.05f * (float)ease / 1000.0f, 1);
        if (t >= van_rain_next) {
            uint32_t h = (van_mom_ev + 1u) * 2654435761u, gap = (1100u - 1000u * ease / 1000u + 60u) * (60u + (h >> 4) % 80u) / 100u;   /* about 1.1 s apart at first, about 60 ms at the end, never regular */
            van_mom_ev++;
            van_rain_next = t + (gap < 45u ? 45u : gap);
            eo_drop_freq = 2200.0f + (float)((h >> 9) % 2600u);
            eo_drop_amp = (0.17f + 0.15f * (float)ease / 1000.0f) * (0.6f + 0.1f * (float)((h >> 20) % 5u));
            eo_drop_trig++;
            van_rain_drops[van_rain_dn % 24u].t0 = t;                                          /* and the drop you see lands with the sound: higher notes further right, louder ones stronger */
            van_rain_drops[van_rain_dn % 24u].x = (uint8_t)(((eo_drop_freq - 2200.0f) / 2600.0f) * 90.0f + 2.0f + (float)((h >> 5) % 3u));
            van_rain_drops[van_rain_dn % 24u].y = (uint8_t)(4u + (h >> 13) % 40u);
            van_rain_drops[van_rain_dn % 24u].a = (uint8_t)(55u + (uint32_t)(eo_drop_amp * 140.0f));
            van_rain_dn++;
        }
    }
}
static void van_mom_step(uint32_t now)   /* the sounds of each moment, by time */
{
    uint32_t t = now - van_mom_t0, m = van_mom, n;
    if (t >= (m == 1u && !van_mom_long ? 5600u : (uint32_t)van_mom_ms[m])) {
        van_mom_end();
        return;
    }
    if (m == 10u) {                      /* the purr comes with each breath in, and rests on the breath out */
        uint32_t ph = t % 3200u;
        if (t >= 700u && ph < 2100u) {
            voice_fx = V_PURR;
            voice_note = KEY_NOTE0 + (int32_t)ROOT_MIN - 12;
            van_purr_on = 1;
        } else if (van_purr_on) {
            van_purr_on = 0;
            voice_note = -1;
            voice_fx = 0xFFu;
        }
    }
    switch (m) {
    case 0:                              /* eight steps upstairs, a pause, eight again */
        n = t / 380u;
        if ((n < 8u || (n >= 11u && n < 19u)) && van_mom_ev <= n) {
            van_mom_ev = (uint8_t)(n + 1u);
            van_mblip(26 + (int32_t)(n & 1u) * 2, 0, -0.5f);
            eo_step_trig++;              /* and its midrange layer, for a small speaker */
        }
        break;
    case 1: {                            /* the dial, as an AM radio being tuned: each part is slow and starts with a press on the dial (a click): static and a whistle falling toward a station, a talk show, a whistle again as it leaves, a polka, and then a station (never the one that was on) */
        static const uint16_t CK[5] = {1000, 3200, 7500, 9900, 12900}, CS[2] = {1000, 3200};
        float x;
        uint32_t md = 0, land = van_mom_long ? 13100u : 3400u;
        float vol = 0.0f, f = 0.0f, st = 0.0f;
        if (van_mom_long ? (van_mom_ev < 5u && t >= CK[van_mom_ev]) : (van_mom_ev < 2u && t >= CS[van_mom_ev])) {
            van_mom_ev++;
            eo_scan_click++;
        }
        if (t >= land && !van_scan_done) {
            van_scan_done = 1;
            van_pick_station();
            eo_radio_st = van_station;
        }
        if (t >= 1200u && t < 3200u) {   /* hunting: hiss, and a whistle falling toward a station (the whole scan, after the first time) */
            x = (float)(t - 1200u) / 2000.0f;
            md = 1;
            vol = x < 0.1f ? x * 10.0f : 1.0f;
            f = 90.0f + 3000.0f * (1.0f - x) * (1.0f - x);
            st = 0.30f - 0.14f * x;
        } else if (van_mom_long && t >= 3400u && t < 7400u) {   /* the talk show, fading a little in and out, with static under it */
            x = (float)(t - 3400u) / 4000.0f;
            md = 2;
            vol = (x < 0.12f ? x / 0.12f : x > 0.9f ? (1.0f - x) * 10.0f : 1.0f) * (0.85f + 0.15f * fm_sinf(x * 19.0f));
            st = 0.22f + 0.1f * fm_sinf(x * 31.0f);
        } else if (van_mom_long && t >= 7700u && t < 9700u) {   /* off it, and hunting again: the whistle rising now */
            x = (float)(t - 7700u) / 2000.0f;
            md = 1;
            vol = x < 0.1f ? x * 10.0f : x > 0.85f ? (1.0f - x) * 6.6f : 1.0f;
            f = 90.0f + 2600.0f * x * x;
            st = 0.25f;
        } else if (van_mom_long && t >= 10100u && t < 13500u) {   /* the polka, a bit tinny */
            x = (float)(t - 10100u) / 3400.0f;
            md = 3;
            vol = x < 0.1f ? x * 10.0f : x > 0.8f ? (1.0f - x) * 5.0f : 1.0f;
            st = 0.2f + 0.15f * x;
        }
        eo_scan_f = f;
        eo_scan_static = st;
        eo_scan_vol = vol * (md == 1u ? 0.34f : 1.3f);   /* the sweeps are the loud part: kept well under the voice and the polka */
        eo_scan_mode = (uint8_t)md;
        van_noise(0.0f, 0);
        break;
    }
    case 2:                              /* a slow snore */
        n = t / 1400u;
        if (van_mom_ev <= n && t > 600u) {
            van_mom_ev = (uint8_t)(n + 1u);
            van_mblip(38, 1, -0.4f);
        }
        break;
    case 3:                              /* the light buzzes and flickers; the radio sags and recovers */
        if (t < 2400u)
            van_noise(((t / 110u) & 1u) ? 0.0f : 0.03f, 1);
        else
            van_noise(0.0f, 0);
        n = t < 1500u ? 0u : t < 2200u ? (t - 1500u) : t < 3000u ? (3000u - t) * 7u / 8u : 0u;
        eo_rd_bend = 1.0f - 0.2f * (float)(n > 700u ? 700u : n) / 700.0f;
        break;
    case 4:
        van_rain_tick(t);
        break;
    case 5:                              /* channels: a click and a burst of static for each */
        n = t / 1000u;
        if (n > 5u)
            n = 5u;
        if (van_mom_ev <= n) {
            van_mom_ev = (uint8_t)(n + 1u);
            eo_scan_click++;             /* the knob: a short click and a low knock from the synth, not his voice */
        }
        van_noise(((t % 1000u) < 180u) ? 0.07f : (t >= 5000u ? 0.05f : 0.0f), 1);   /* a burst of static at each change, and a steady hiss on the static channel */
        break;
    case 11:                             /* the wall clock: one dry tick a second, a hair after the shot has faded up */
        n = t / 1000u;
        if (van_mom_ev <= n && t >= 700u) {
            van_mom_ev = (uint8_t)(n + 1u);
            eo_clock_trig++;
        }
        break;
    case 9:                              /* the tape: a click as it is pulled, a soft rasp while it slides, a tick at each centimetre, and a knock as the hook reaches the edge */
        if (van_mom_ev < 5u) {
            static const uint16_t TK[5] = {1500, 3150, 4800, 6900, 7000};
            if (t >= TK[van_mom_ev]) {
                van_mom_ev++;
                eo_scan_click++;
            }
        }
        van_noise((t >= 1500u && t < 7000u) ? 0.025f : 0.0f, 1);
        break;
    case 6:                              /* two knocks */
        if ((van_mom_ev == 0u && t >= 700u) || (van_mom_ev == 1u && t >= 1100u)) {
            van_mom_ev++;
            van_mblip(33, 0, -0.3f);
            eo_knock_trig++;             /* and its midrange layer, for a small speaker */
        }
        break;
    case 7:                              /* a loud bag, then crunching */
        n = t / 90u;
        if (t < 2200u) {
            van_noise((n & 1u) ? 0.0f : ((n * 7u) % 3u ? 0.05f : 0.09f), 1);
        } else {
            van_noise((((t - 2200u) % 600u) < 120u) ? 0.1f : 0.0f, 1);
        }
        break;
    case 8:                              /* nothing at all, but for four low bubbles from her bowl, each louder than the last */
        eo_fridge_vol = 0.10f + 0.90f * (float)t / (float)van_mom_ms[8];   /* the fridge comes up slowly as the room swells: barely there at first */
        {   /* four low bubbles from her bowl, each one louder than the last, into the long reverb */
            static const uint16_t BT[4] = {6500, 14000, 21500, 27500};
            static const uint8_t BN[4] = {58, 55, 60, 52};
            static const float BV[4] = {0.22f, 0.38f, 0.60f, 0.90f};
            if (van_mom_ev < 4u && t >= BT[van_mom_ev]) {
                eo_fb_vol = BV[van_mom_ev];
                eo_fb_send = 3.0f;           /* into the long reverb */
                eo_fb_note = BN[van_mom_ev];
                eo_fb_trig++;
                van_mom_ev++;
            }
        }
        break;
    default:                             /* the tape: a zip out, a snap back */
        if (van_mom_ev == 0u && t > 300u) {
            van_mom_ev = 1;
            van_mblip(44, 1, 1.2f);
        } else if (van_mom_ev == 1u && t > 1800u) {
            van_mom_ev = 2;
            van_noise(0.08f, 1);
            van_mblip(76, 0, -1.0f);
        } else if (van_mom_ev == 2u && t > 2000u) {
            van_noise(0.0f, 0);
        }
        break;
    }
}
static void van_dither(int32_t lvl)      /* darkens the picture with black rows (0 none .. 4 all) */
{
    int32_t y;
    for (y = 0; y < 144; y++)
        if ((y & 3) < lvl)
            mrect(0, y, 240, 1, C_BLACK);
}
static void van_fade(int32_t a)          /* the whole picture fades towards near-black: a of 256 (0 none, 256 is the near-black itself) */
{
    int32_t x, y;
    if (a <= 0)
        return;
    for (y = 0; y < 144; y++) {
        int32_t py = y - mv_oy;
        uint16_t *row;
        if (py < 0 || py >= mv_h)
            continue;
        row = &cv_px[(uint32_t)(py + cv_oy) * cv_w];
        for (x = 0; x < 240; x++) {
            uint32_t c = swap16(row[x]);
            int32_t r = (int32_t)((c >> 11) & 31u), g = (int32_t)((c >> 5) & 63u), b = (int32_t)(c & 31u);
            r += (1 - r) * a / 256;
            g += (2 - g) * a / 256;
            b += (2 - b) * a / 256;
            row[x] = swap16((uint16_t)((r << 11) | (g << 5) | b));
        }
    }
}
static const uint8_t van_wref_set[3] = {0, 2, 6};   /* the drawings of him the reflection swaps between, one for each dialogue card (every card is already a cut, counted in van_cut): idle, talking, snacking */
static void van_window_reflect(uint32_t t, int32_t x0, int32_t y0, int32_t w, int32_t h, int32_t amt)   /* his head and shoulders faint in the flat window glass (no feet: they would not line up with the view): no lens at all, just the rows sliding sideways a little like a sheet of water, screen-blended; amt is percent of his own light. Each drawing is measured first, so they all land the same size and in the same place when it swaps. */
{
    static int8_t bb[10][3];             /* per drawing: left, right, top of the part of him that is drawn (in its 96 x 72); -1 until measured */
    static uint8_t bbok[10];
    uint32_t wp = van_wref_set[van_cut % 3u];
    int32_t bw, dw, ox, oy, x, y;
    const void *sp;
    float ts = (float)t;
    if (!eo_res_ok() || amt <= 0)
        return;
    sp = wp < 2u ? (const void *)EO_CASTP(2, wp) : (const void *)EO_VANP(wp - 2u);
    spr_pal = EO_CAST_PAL[2];
    if (!bbok[wp]) {
        int32_t sx, sy, l = 96, r = 0, tp = 72;
        for (sy = 0; sy < 72; sy++)
            for (sx = 0; sx < 96; sx++)
                if (cast_px(sp, sx, sy) >= 0) {
                    if (sx < l)
                        l = sx;
                    if (sx > r)
                        r = sx;
                    if (sy < tp)
                        tp = sy;
                }
        bb[wp][0] = (int8_t)l;
        bb[wp][1] = (int8_t)r;
        bb[wp][2] = (int8_t)tp;
        bbok[wp] = 1;
    }
    bw = bb[wp][1] - bb[wp][0] + 1;
    if (bw < 8)
        return;
    dw = w * 86 / 100;                   /* his widest part is 86% of the glass, whichever drawing it is, and he runs down past the bottom, so he ends on the frame and not inside the glass */
    ox = x0 + w / 2 - dw / 2;
    oy = y0 + h / 12;
    for (y = y0; y < y0 + h; y++) {
        int32_t py = y - mv_oy, ry = y - y0, shear, wob, ly;
        uint16_t *row;
        if (py < 0 || py >= mv_h)
            continue;
        ly = bb[wp][2] + (y - oy) * bw / dw;
        if (y < oy)
            continue;
        row = &cv_px[(uint32_t)(py + cv_oy) * cv_w];
        shear = (int32_t)(fm_sinf(ts * 0.0007f) * (float)(ry - h / 2) * 0.12f);          /* the whole pane leans one way, then the other: a straight shear down the rows */
        wob = (int32_t)(fm_sinf((float)ry * 0.35f + ts * 0.0031f) * 1.6f);                /* each row a touch off, like water sheeting down */
        for (x = x0; x < x0 + w; x++) {
            int32_t lx = bb[wp][0] + (x - ox + shear + wob) * bw / dw, c;
            uint32_t bg, fr, fg, fb, r, g, b;
            if (lx < bb[wp][0] || lx > bb[wp][1] || ly < 0)
                continue;
            c = cast_px(sp, lx, ly);
            if (c < 0)
                continue;
            fr = (((uint32_t)c >> 11) & 31u) * 255u / 31u * (uint32_t)amt / 100u;
            fg = (((uint32_t)c >> 5) & 63u) * 255u / 63u * (uint32_t)amt / 100u;
            fb = ((uint32_t)c & 31u) * 255u / 31u * (uint32_t)amt / 100u;
            bg = swap16(row[x]);
            r = ((bg >> 11) & 31u) * 255u / 31u;
            g = ((bg >> 5) & 63u) * 255u / 63u;
            b = (bg & 31u) * 255u / 31u;
            if (y > y0 + h * 78 / 100 && r + g + b > 330u)   /* low down, the snack pile in front of the glass: he is not reflected in it */
                continue;
            r = 255u - (255u - r) * (255u - fr) / 255u;
            g = 255u - (255u - g) * (255u - fg) / 255u;
            b = 255u - (255u - b) * (255u - fb) / 255u;
            row[x] = swap16((uint32_t)(EO_RGB(r, g, b)));
        }
    }
}
static void van_rain_run(int32_t x, int32_t y, int32_t len, int32_t a, int32_t ylim)   /* a bit of rain, see-through: the rain colour mixed over what is behind it, a percent (so some drops are faint, as if further back) */
{
    int32_t k;
    if (x < 0 || x >= 240)
        return;
    for (k = 0; k < len; k++) {
        int32_t py = y + k - mv_oy;
        uint16_t *row;
        uint32_t bg, r, g, b;
        if (y + k < 0 || y + k >= 144 || py < 0 || py >= mv_h)
            continue;
        row = &cv_px[(uint32_t)(py + cv_oy) * cv_w];
        bg = swap16(row[x]);
        r = ((bg >> 11) & 31u) * 255u / 31u;
        g = ((bg >> 5) & 63u) * 255u / 63u;
        b = (bg & 31u) * 255u / 31u;
        if (y + k > ylim && r + g + b > 330u)   /* low down, the snack pile in front of the glass: no rain on it */
            continue;
        r = (r * (uint32_t)(100 - a) + 150u * (uint32_t)a) / 100u;
        g = (g * (uint32_t)(100 - a) + 185u * (uint32_t)a) / 100u;
        b = (b * (uint32_t)(100 - a) + 225u * (uint32_t)a) / 100u;
        row[x] = swap16((uint32_t)(EO_RGB(r, g, b)));
    }
}
/* ---- the wall clock (a close-up on an old round wall clock, in blocks of 4 like his own pixels) */
static void van_clk_disc(int32_t cx, int32_t cy, int32_t r, uint16_t col)
{
    int32_t y;
    for (y = -r; y < r; y += 4) {
        int32_t yy = y + 2, w = r;
        while (w > 0 && w * w + yy * yy > r * r)
            w -= 2;
        w &= ~3;
        if (w > 0)
            mrect(cx - w, cy + y, 2 * w, 4, col);
    }
}
static void van_clk_hand(int32_t cx, int32_t cy, float deg, int32_t len, int32_t th, int32_t tail, uint16_t col)
{
    float a = deg * 0.0174533f, sx = fm_sinf(a), sy = -fm_sinf(a + 1.5707963f);
    int32_t k;
    for (k = -tail; k <= len; k += 2) {
        int32_t x = cx + (int32_t)(sx * (float)k), y = cy + (int32_t)(sy * (float)k);
        mrect((x - th / 2) & ~3, (y - th / 2) & ~3, th, th, col);
    }
}
static void van_clock_scene(uint32_t t)
{
    uint32_t u = t > 9000u ? 1000u : t * 1000u / 9000u, e = u * u * (3000u - 2u * u) / 1000000u, ph = t % 1000u;
    int32_t cx = 120, cy = 84, r = 70 + (int32_t)(e * 22u / 1000u), k;   /* an extreme close-up that slowly pushes in: the rim runs off the edges of the picture */
    float off = ph < 240u ? 2.4f * fm_sinf((float)ph * 0.040f) * (1.0f - (float)ph / 240.0f) : 0.0f;   /* the second hand lands on each second and rocks back a hair */
    float sec = (float)(37u + (t >= 700u ? (t - 700u) / 1000u : 0u)) * 6.0f + off;
    mrect(0, 0, 240, 144, EO_RGB(205, 149, 115));          /* the wall: the same warm peach as in the wide shot of his room */
    van_clk_disc(cx + 4, cy + 4, r + 8, EO_RGB(164, 119, 92));   /* its shadow on the wall */
    van_clk_disc(cx, cy, r + 8, EO_RGB(86, 54, 32));             /* the rim, dark wood */
    van_clk_disc(cx, cy, r + 4, EO_RGB(60, 36, 22));
    van_clk_disc(cx, cy, r, EO_RGB(238, 226, 196));              /* the face, a little yellowed */
    van_clk_disc(cx, cy, r - 6, EO_RGB(246, 236, 208));
    for (k = 0; k < 12; k++) {                                   /* the hour marks, longer at 12, 3, 6 and 9 */
        float a = (float)k * 0.5235988f, sx = fm_sinf(a), sy = -fm_sinf(a + 1.5707963f);
        int32_t n, ln = (k % 3 == 0) ? 9 : 4;
        for (n = 0; n < ln; n += 3) {
            int32_t x = cx + (int32_t)(sx * (float)(r - 10 - n)), y = cy + (int32_t)(sy * (float)(r - 10 - n));
            mrect((x - 2) & ~3, (y - 2) & ~3, (k % 3 == 0) ? 8 : 4, (k % 3 == 0) ? 8 : 4, EO_RGB(40, 30, 24));
        }
    }
    for (k = 0; k < 60; k++) {                                   /* the minute dots */
        float a2 = (float)k * 0.1047198f, sx2 = fm_sinf(a2), sy2 = -fm_sinf(a2 + 1.5707963f);
        if (k % 5)
            mrect((cx + (int32_t)(sx2 * (float)(r - 8))) & ~3, (cy + (int32_t)(sy2 * (float)(r - 8))) & ~3, 4, 4, EO_RGB(150, 134, 110));
    }
    van_clk_hand(cx, cy, 304.0f + (float)t * 0.0006f, r - 26, 8, 0, EO_RGB(30, 24, 20));   /* the hour hand, near ten */
    van_clk_hand(cx, cy, 49.0f + (float)t * 0.0030f, r - 10, 4, 0, EO_RGB(30, 24, 20));    /* the minute hand, a slow crawl */
    van_clk_hand(cx, cy, sec, r - 8, 4, 12, EO_RGB(190, 40, 36));                         /* the second hand, red, with its tail */
    van_clk_disc(cx, cy, 8, EO_RGB(30, 24, 20));
    van_clk_disc(cx, cy, 4, EO_RGB(190, 40, 36));
    if (t < 700u)
        van_fade((int32_t)(256u - t * 256u / 700u));          /* fades up out of the dark */
}
static void van_mom_scene(uint32_t now)
{
    uint32_t t = now - van_mom_t0, m = van_mom;
    int32_t shake = 0, i;
    if (m == 4u) {                       /* the window: first the wide shot with the rain; then a hard cut to a close-up of the pane, with his faint reflection in the glass */
        int32_t sc = 128, px = 60, py = 0, vol = 0, gx0, gy0, gx1, gy1, gw, gh;
        if (van_win_on && van_ci >= VAN_WIN_CLOSE0 && van_ci <= VAN_WIN_CLOSE1) {   /* the cut: 3.1x, the pane filling most of the screen */
            sc = 196;                    /* 3.1x */
            px = 174;
            py = 9;
            vol = VAN_WIN_REFL;
        }
        gx0 = 72 * sc / 64 - px;         /* the glass itself (the inside of the frame, under the curtain rod and over the sill): 1x room x 72..120, y 10..39 */
        gy0 = 10 * sc / 64 - py;
        gx1 = 120 * sc / 64 - px;
        gy1 = 39 * sc / 64 - py;
        van_room(sc, 64, px, py);
        gw = gx1 - gx0;
        gh = gy1 - gy0;
        for (i = 0; i < 24; i++) {       /* the drops, only on the glass, see-through: each lands where and when its sound does, flashes as a bead, then runs a little way down as a streak */
            uint32_t age;
            int32_t x, y, len, a, run;
            if (!van_rain_drops[i].t0)
                continue;
            age = t >= van_rain_drops[i].t0 ? t - van_rain_drops[i].t0 : 0u;
            if (age > 1200u)
                continue;
            a = (int32_t)van_rain_drops[i].a;
            if (a > 95)
                a = 95;
            run = (int32_t)(age * 14u / 100u / 10u);   /* about 14 px a second */
            if (age < 150u) {            /* the hit: a bright bead, two wide */
                x = gx0 + (int32_t)van_rain_drops[i].x * gw / 93;
                y = gy0 + (int32_t)van_rain_drops[i].y * gh / 67;
                van_rain_run(x, y, 2 * gh / 67 + 1, 100, gy0 + gh * 78 / 100);
                van_rain_run(x + 1, y, 2 * gh / 67 + 1, 100, gy0 + gh * 78 / 100);
            } else {                     /* the run: a streak sliding down, fading */
                int32_t fade = 100 - (int32_t)((age - 150u) * 70u / 1050u);
                x = gx0 + (int32_t)van_rain_drops[i].x * gw / 93;
                y = gy0 + ((int32_t)van_rain_drops[i].y + run) * gh / 67;
                len = 5 * gh / 67 + 1;
                van_rain_run(x, y, len, a * fade / 100, gy0 + gh * 78 / 100);
            }
        }
        van_window_reflect(t, gx0 < 0 ? 0 : gx0, gy0 < 0 ? 0 : gy0, (gx1 > 240 ? 240 : gx1) - (gx0 < 0 ? 0 : gx0), (gy1 > 144 ? 144 : gy1) - (gy0 < 0 ? 0 : gy0), vol);
        return;
    }
    if (m == 5u) {                       /* the TV, changing channels: round CRT glass (bars bowed out, edges darker, a corner glow), his reflection in it, and a static channel among them */
        uint32_t ch = t < 5000u ? t / 1000u : 5u;      /* five bar channels, a second each, and then the static one, for a long time */
        static const uint16_t BAR[5][4] = {{0xF800, 0x07E0, 0x001F, 0xFFE0}, {0x07FF, 0xF81F, 0xFFFF, 0x4208}, {0x2104, 0xA514, 0x2104, 0xA514}, {0xFD20, 0x0400, 0x780F, 0x07E0}, {0x8410, 0x8410, 0x2104, 0xFFFF}};
        const int32_t gx = 32, gy = 14, gw = 176, gh = 108;
        int32_t x;
        mrect(0, 0, 240, 144, EO_RGB(22, 26, 38));
        mrect(18, 8, 204, 136, EO_RGB(64, 58, 74));
        mrect(gx, gy, gw, gh, EO_RGB(10, 14, 20));
        if (ch < 5u) {                   /* flat bars, their top and bottom edges bowed out in the middle (the row warp below bows the sides) */
            for (x = 0; x < gw; x++) {
                int32_t u = (2 * x - gw) * 1000 / gw, bow = 8 * (1000 - u * u / 1000) / 1000, bi = x * 4 / gw;
                mrect(gx + x, gy + 10 - bow, 1, gh - 20 + 2 * bow, BAR[ch][bi]);
            }
        } else {                         /* the static channel: grey blocks, changing all the time */
            for (i = 0; i < 380; i++) {
                uint32_t h = ((uint32_t)i * 2654435761u ^ (t / 50u) * 40503u) * 2246822519u, n = 40u + ((h >> 24) & 255u) * 130u / 255u;
                mrect(gx + (int32_t)((h >> 4) % 174u), gy + 4 + (int32_t)((h >> 14) % 100u), 3, 2, EO_RGB(n, n, n + 8u));
            }
        }
        if (ch < 5u && (t % 1000u) < 160u)   /* the change: a burst of static over the picture */
            for (i = 0; i < 70; i++) {
                uint32_t h = ((uint32_t)i * 2654435761u ^ (t / 40u) * 40503u) * 2246822519u;
                mrect(gx + (int32_t)((h >> 8) % 174u), gy + 4 + (int32_t)((h >> 20) % 100u), 3, 2, EO_RGB(220, 220, 230));
            }
        van_tv_reflect(now, gx, gy, gw, gh, 120, 66, 255, 135, 40);
        van_tv_vignette(gx, gy, gw, gh, 45);
        van_tv_curve(gx, gy, gw, gh, 45);
        van_tv_glare(gx, gy);
        for (i = 0; i < 4; i++) {        /* rounded glass: a stepped corner at each end */
            int32_t cx = (i & 1) ? gx + gw - 1 : gx, cy = (i & 2) ? gy + gh - 1 : gy, sx = (i & 1) ? -1 : 1, sy = (i & 2) ? -1 : 1, k;
            for (k = 0; k < 5; k++)
                mrect(sx > 0 ? cx : cx - (4 - k), sy > 0 ? cy + k : cy - k, 5 - k, 1, EO_RGB(64, 58, 74));
        }
        return;
    }
    if (m == 0u && ((t / 380u) < 8u || ((t / 380u) >= 11u && (t / 380u) < 19u)) && (t % 380u) < 70u)
        shake = 1;                       /* each step shakes the room a pixel */
    if (m == 8u) {                       /* quiet time: a very slow dolly zoom (the vertigo shot): Van stays the same size while the room swells behind him */
        uint32_t tm = t > van_mom_ms[8] ? van_mom_ms[8] : t, u = (uint32_t)((uint64_t)tm * 1000u / van_mom_ms[8]), e = u * u * (3000u - 2u * u) / 1000000u * 370u / 1000u;   /* smoothstep, but it only goes as far as the 7-second look (370 of 1000), so the whole 17 seconds is slow and smooth */
        int32_t num = 64 + (int32_t)(e * 72u / 1000u), fx = 120, fy = 80;     /* the room goes 1.0x to 2.1x about the point behind him */
        van_room(num, 64, fx * (num - 64) / 64, fy * (num - 64) / 64);
        van_paint(P_IDLE, 48, 4, 3, 2, now, 0);
        {   /* and the lens bulges as it goes: a fish-eye (each row's pixels pulled in from further out toward the edges, so the middle swells and the walls bow) */
            static uint16_t tmp[240];
            int32_t k = (int32_t)(e * 700u / 1000u), y, x;
            for (y = 0; y < 144; y++) {
                int32_t py = y - mv_oy, ry = (y - 72) * 1000 / 72, ry2 = ry * ry / 1000;
                uint16_t *row;
                if (py < 0 || py >= mv_h || k == 0)
                    continue;
                row = &cv_px[(uint32_t)(py + cv_oy) * cv_w];
                for (x = 0; x < 240; x++) {
                    int32_t dx = x - 120, rx = dx * 1000 / 120, r2 = (rx * rx / 1000 + ry2), sx = 120 + dx * (1000 + k * r2 / 1000) / (1000 + k);
                    sx = sx < 0 ? 0 : sx > 239 ? 239 : sx;
                    tmp[x] = row[sx];
                }
                for (x = 0; x < 240; x++)
                    row[x] = tmp[x];
            }
            {   /* and the whole picture goes slowly blue, the way a room does at night with the fridge the only sound */
                int32_t a = (int32_t)(u * 78u / 1000u);      /* of 256: up to about 30 percent */
                for (y = 0; y < 144; y++) {
                    int32_t py = y - mv_oy;
                    uint16_t *row;
                    if (py < 0 || py >= mv_h)
                        continue;
                    row = &cv_px[(uint32_t)(py + cv_oy) * cv_w];
                    for (x = 0; x < 240; x++) {
                        uint32_t c = swap16(row[x]);
                        int32_t r = (int32_t)((c >> 11) & 31u), g = (int32_t)((c >> 5) & 63u), b = (int32_t)(c & 31u);
                        r += (6 - r) * a / 256;
                        g += (24 - g) * a / 256;
                        b += (28 - b) * a / 256;
                        row[x] = swap16((uint16_t)((r << 11) | (g << 5) | b));
                    }
                }
            }
        }
        return;
    }
    if (m == 6u) {                       /* close on Van, not moving */
        van_room(2, 1, 40, 60);
        van_paint(P_IDLE, -24, 6, 3, 1, now, 0);
        return;
    }
    if (m == 11u) {                      /* the wall clock: a close-up, no room, no Van */
        van_clock_scene(t);
        return;
    }
    if (m == 10u) {                      /* Meow, asleep on her cushion: the room dark around her, and her belly slowly rising and falling */
        van_meow_sleep(t);
        return;
    }
    if (m == 9u) {                       /* measuring your screen: an extreme close-up on his most focused look, face only, no room; a thick tape measure slides slowly across in front of it (2.77 cm across: 1 mm is 8.66 px) */
        uint32_t u = t < 1500u ? 0u : t > 7000u ? 1000u : (t - 1500u) * 1000u / 5500u, e = u * u * (3000u - 2u * u) / 1000000u;
        int32_t ex = 10 + (int32_t)(e * 229u / 1000u), x, tyy = 88, n;
        mrect(0, 0, 240, 144, EO_RGB(8, 12, 16));
        van_fisheye(now);
        if (t >= 1500u) {                /* the blade, drawn in blocks of 4 like his own pixels: dark edge, light top, a tick for every millimetre (longer every 5 and 10) and two lines of fine print */
            int32_t ty = 60;
            mrect(0, ty, ex, 4, EO_RGB(60, 50, 20));
            mrect(0, ty + 4, ex, 4, EO_RGB(255, 232, 140));
            mrect(0, ty + 8, ex, 48, EO_RGB(244, 204, 64));
            mrect(0, ty + 56, ex, 4, EO_RGB(60, 50, 20));
            for (n = 0; n <= 27; n++) {
                x = ((int32_t)((float)n * 8.66f)) & ~3;
                if (x >= ex - 8)
                    break;
                mrect(x, ty + 8, 4, n % 10 == 0 ? 12 : n % 5 == 0 ? 8 : 4, EO_RGB(40, 30, 10));
            }
            van_tape_txt(8, ty + 16, "THE ROOT BETRAYS", ex - 8);
            van_tape_txt(8, ty + 34, "YOU. TRUST NO ONE.", ex - 8);
            mrect(ex, ty - 4, 4, 68, EO_RGB(150, 150, 160));       /* the hook */
            mrect(ex + 4, ty - 4, 4, 12, EO_RGB(150, 150, 160));
            van_hand(ex, ty, t);
        }
        return;
    }
    van_room(1, 1, 0, shake);
    van_paint(m == 2u ? P_ASLEEP : m == 7u ? P_SNACK : m == 9u ? P_TAPE : m == 1u ? P_LOUNGE : P_IDLE, 48, 4 + shake, 3, 2, now, 0);
    if (m == 2u) {                       /* the lights go down and come back up, twice (the moment is 6.5 seconds: two rounds of 3.25) */
        uint32_t p = t % 3250u, x = (p < 1625u ? p : 3250u - p) * 1000u / 1625u;   /* 0..1000..0 */
        x = x * 13u / 10u;               /* a short stay at the dark: it is the top of the curve for a moment */
        x = x > 1000u ? 1000u : x;
        van_fade((int32_t)(x * x * (3000u - 2u * x) / 1000000u * 235u / 1000u));   /* smooth, down to nearly black (235 of 256) */
    }
    if (m == 3u && t < 2400u && ((t / 110u) & 1u))   /* the flicker */
        van_dither(3);
    if (m == 8u)                         /* quiet: just a thin letterbox, the room very still */
        van_dither(0);
}

static void van_blink_start(void)
{
    van_mode = VM_BLINK;
    van_chips = 0;
    van_blink_t0 = plat_ms();
    van_blink_tk = 0;
    ui.redraw = 1;
}
static void van_blink_stop(void)
{
    van_lock_req = 1;                /* a scripted event's talk: not tapped through until it has typed */
    van_say(P_TALK, VN_BEAT, van_blink_after[0], van_blink_after[1], van_blink_after[2], 0);
}
/* ---- 10-ISH: a retro videogame on the TV. Van is the left paddle and is okay at it, you are the right one on knob 4. No stakes, no win. */
#define PG_W 176                                                     /* the field, in pixels (positions are in 1/16 px) */
#define PG_H 96
#define VAN_TEN_WIN 9u                                               /* the first to this many wins 10-ISH (nine is ten-ish) */
#define PG_PH 24                                                     /* paddle height */
static int32_t pg_bx, pg_by, pg_vx, pg_vy, pg_pp, pg_vp, pg_aim;
static int32_t pg_slice_dir;             /* which way your paddle was last moved (-1 up, 1 down) and how many clicks in a row (the slice) */
static uint32_t pg_slice_n, pg_vslice;
static uint32_t pg_ping_at;              /* a second note of a point sound, due then */
static int32_t pg_ping_note;
static uint32_t pg_hide_until, pg_hold_until;   /* after a point: the ball is gone a moment (until the first), then sits in the middle (until the second), then it goes */
#define PG_SERVE_GAP 650u                /* nothing on the field after a point */
#define PG_SERVE_SIT 550u                /* then the ball sits in the middle before it moves */
static uint32_t pg_cut, pg_ms, pg_turn_ms, pg_sp, pg_sv, pg_hint, pg_turned;
static void pg_serve(int32_t dir)
{
    pg_bx = PG_W * 8;
    pg_by = PG_H * 8;
    pg_vx = dir * 1000;
    pg_vy = ((int32_t)van_rnd(2) ? 1 : -1) * (160 + (int32_t)van_rnd(260));
    pg_aim = ((int32_t)van_rnd(21) - 10) * 16;
    pg_hide_until = plat_ms() + PG_SERVE_GAP;
    pg_hold_until = pg_hide_until + PG_SERVE_SIT;
}
static void van_next_beat(void);
static void van_ten_end(void);
static void van_ten_start(void)          /* the TV goes on and stays on; the chat goes on around it */
{
    pg_on = 1;
    pg_offers = 3;                       /* (a game is on: no more invitations) */
    van_ten_t0 = plat_ms();
    pg_sp = pg_sv = pg_hint = pg_turned = pg_run = pg_cut = 0;
    pg_over = pg_end_done = 0;
    pg_pp = pg_vp = PG_H * 8;
    pg_ms = pg_turn_ms = plat_ms();
    pg_serve(-1);
    pg_hide_until = pg_hold_until = 0;   /* (the first ball comes with the TV; the pause is for the serves after a point) */
    if (eo_res_ok()) {                   /* the TV warms up: static and a tube's hum for a second, then it clicks on */
        eo_noise_vol = 0.062f;
        eo_noise_dark = 1;
        eo_tv_hum = 1;
        eo_noise_on = 1;
        van_ten_fx = 1;
    }
    van_norm = 0;                        /* every game: two ordinary topics on the TV before any set piece (the fish, Meow...), so the first cutaway never comes right on the start */
    if (!(set.van_seen & 4u)) {          /* the first time ever */
        set.van_seen |= 4u;
        set_dirty = 1;
    }
    if (!van_rules_seen) {               /* the first game of a visit: the rules, over the game on the TV (a second game, "same rules", goes straight on) */
        van_rules_seen = 1;
        van_lock_req = 1;                /* the rules are not tapped through */
        van_say(P_LOUNGE, VN_RULES, van_ten_rules1[van_bag(5u, 5u)], van_ten_rules2, 0, 0);
        return;
    }
    van_next_beat();
}
static void van_tenish_turn(int32_t d)     /* knob 4: the right paddle; nothing else moves it */
{
    if (!pg_on)
        return;
    {
        int32_t sp = pg_vx < 0 ? -pg_vx : pg_vx;     /* the faster the ball, the further each click moves your paddle (up to twice as far), so the knob never feels weaker as the game speeds up */
        sp = clamp(sp, 1000, 2000);
        pg_pp = clamp(pg_pp + d * 72 * sp / 1000, PG_PH * 8, (PG_H - PG_PH / 2) * 16);
    }
    pg_turned = 1;
    {   /* how hard you are moving the paddle (for the slice): clicks in the same direction within a quarter second build up, a turn back starts over */
        uint32_t nowt = plat_ms();
        int32_t dir = d < 0 ? -1 : 1;
        if (dir != pg_slice_dir || nowt - pg_turn_ms > 250u)
            pg_slice_n = 0;
        pg_slice_dir = dir;
        if (pg_slice_n < 6u)
            pg_slice_n++;
    }
    pg_turn_ms = plat_ms();
}
static void pg_blip(int32_t note)
{
    eo_blub_soft = 1;
    eo_blub_glide = 0.3f;
    eo_blub_note = note;
    eo_blub_trig++;
}
#define VAN_TVQ_CYC 9000u                /* the little text in the black box while nobody talks: one showing every nine seconds */
#define VAN_TVQ_FADE 450u                /* ...and how long it takes to fade away when he is about to speak */
static uint32_t van_tvq_alpha(uint32_t now)   /* 0 to 255: nothing for a second, a slow fade in, a hold, a slow fade out, nothing again; and a quick fade out when he is about to speak */
{
    uint32_t t = now - pg_q_t0, ph = t % VAN_TVQ_CYC, a;
    if (ph < 1000u || ph >= 7400u)
        a = 0;
    else if (ph < 2200u)
        a = (ph - 1000u) * 255u / 1200u;
    else if (ph < 6200u)
        a = 255u;
    else
        a = (7400u - ph) * 255u / 1200u;
    if (van_tvq_out)
        a = now - van_tvq_out >= VAN_TVQ_FADE ? 0u : a * (VAN_TVQ_FADE - (now - van_tvq_out)) / VAN_TVQ_FADE;
    return a;
}
static uint32_t van_tvq_ready(uint32_t now)   /* may he speak now? Only when the little text is gone: if it is showing, it fades first (a fraction of a second) */
{
    uint32_t base;
    if (!pg_on)
        return 1;
    if (van_tvq_out)
        return now - van_tvq_out >= VAN_TVQ_FADE;
    base = van_tvq_alpha(now);
    if (base == 0u)
        return 1;
    van_tvq_out = now;
    return 0;
}
static uint32_t van_on_tv(uint32_t now);   /* is the shot the TV now (the game running), or a cutaway on Van (it waits)? */
static void van_tenish_step(uint32_t now)
{
    uint32_t dt = now - pg_ms;
    int32_t half = PG_PH * 8, tgt, d;
    pg_ms = now;
    if (pg_ping_at && now >= pg_ping_at) {   /* the second note of a point sound */
        pg_ping_at = 0;
        pg_blip(pg_ping_note);
    }
    if (pg_on && now - van_ten_t0 < VAN_TEN_CLICK)   /* the TV is warming up: static first, the game clicks on after it */
        return;
    if (pg_over)                         /* someone has 9: the game stays as it is, on the glass, until he says so */
        return;
    if (!van_on_tv(now)) {               /* a cutaway: the game waits, frozen, until the cut back */
        pg_cut += dt > 50u ? 50u : dt;
        return;
    }
    if (now < pg_hold_until) {           /* a serve is coming: the ball waits in the middle; he drifts back to the middle too */
        int32_t dm = clamp(PG_H * 8 - pg_vp, -(int32_t)(dt > 50u ? 50u : dt) * 800 / 1000, (int32_t)(dt > 50u ? 50u : dt) * 800 / 1000);
        pg_vp = clamp(pg_vp + dm, half, PG_H * 16 - half);
        pg_run += dt > 50u ? 50u : dt;   /* (the pause still counts as the game running, for his how-to-play hints) */
        ui.redraw = 1;
        return;
    }
    if (dt > 50u)
        dt = 50u;
    pg_run += dt;
    pg_bx += pg_vx * (int32_t)dt / 1000;
    pg_by += pg_vy * (int32_t)dt / 1000;
    if (pg_by < 48 || pg_by > PG_H * 16 - 48) {              /* a wall bounce: the ball gets a little faster, along and up and down (until the next serve) */
        pg_by = pg_by < 48 ? 48 : PG_H * 16 - 48;
        pg_vy = clamp(-pg_vy * 108 / 100, -1100, 1100);
        pg_vx = clamp(pg_vx * 104 / 100, -2800, 2800);
    }
    tgt = (pg_vx < 0 && pg_bx <= PG_W * 8 ? pg_by + pg_aim : PG_H * 8);   /* Van only starts after the ball once it is past the middle of the field, and drifts back to the middle otherwise: a fast, angled shot can catch him still on his way */
    d = clamp(tgt - pg_vp, -(int32_t)dt * 800 / 1000, (int32_t)dt * 800 / 1000);
    pg_vp = clamp(pg_vp + d, half, PG_H * 16 - half);
    if (pg_vx < 0 && pg_bx <= 14 * 16) {                     /* the left paddle */
        if (pg_by >= pg_vp - half - 40 && pg_by <= pg_vp + half + 40) {
            pg_vx = -pg_vx;
            pg_vy += (pg_by - pg_vp) * 4;
            pg_vy = clamp(pg_vy, -800, 800);
            pg_aim = ((int32_t)van_rnd(37) - 18) * 16;       /* "okay": sometimes he is off, and now and then a lot */
            if (pg_vslice || van_rnd(5u) == 0u) {            /* now and then he slices it back: a sharper angle, away from your paddle, and a little faster */
                pg_vslice = 0;
                pg_vy = clamp(pg_vy + (pg_pp > PG_H * 8 ? -1 : 1) * 460, -1100, 1100);
                pg_vx = clamp(pg_vx * 108 / 100, -2800, 2800);
                pg_blip(67);
                pg_ping_note = 74;
                pg_ping_at = now + 70u;
            } else
                pg_blip(55);
        } else if (pg_bx <= 0) {
            pg_sp++;
            pg_blip(65);                 /* your point: a small bright two-note lift */
            pg_ping_note = 72;
            pg_ping_at = now + 110u;
            if (pg_sp >= VAN_TEN_WIN)
                pg_over = 1;
            else
                pg_serve(1);
        }
    } else if (pg_vx > 0 && pg_bx >= (PG_W - 14) * 16) {      /* the right paddle: yours */
        if (pg_by >= pg_pp - half - 40 && pg_by <= pg_pp + half + 40) {
            pg_vx = -pg_vx * 112 / 100;                      /* each return of yours makes the ball faster (until the next serve) */
            if (pg_vx < -2800)
                pg_vx = -2800;
            pg_vy += (pg_by - pg_pp) * 4;
            pg_vy = clamp(pg_vy, -800, 800);
            if (pg_slice_n && now - pg_turn_ms < 220u) {     /* you were moving the paddle as it hit: a slice. The harder you were turning, the sharper the angle (in the direction you were moving), and the ball picks up a little speed */
                uint32_t sn = pg_slice_n > 5u ? 5u : pg_slice_n;
                pg_vy = clamp(pg_vy + pg_slice_dir * (int32_t)(260u + 120u * sn), -1100, 1100);
                pg_vx = clamp(pg_vx * (int32_t)(104u + 2u * sn) / 100, -2800, 2800);
                pg_blip(69);
                pg_ping_note = 76;
                pg_ping_at = now + 60u;
            } else
                pg_blip(62);
        } else if (pg_bx >= PG_W * 16) {
            pg_sv++;
            pg_blip(48);                 /* his point: a small low two-note dip */
            pg_ping_note = 41;
            pg_ping_at = now + 110u;
            if (pg_sv >= VAN_TEN_WIN)
                pg_over = 1;
            else
                pg_serve(-1);
        }
    }
    ui.redraw = 1;
}
static void van_hum_stop(void)
{
    eo_noise_on = 0;
    eo_noise_dark = 0;
    eo_tv_hum = 0;
    eo_drone_set(-1, 0.0f);
}

static const char *van_pick_link(const char *const *pool, uint32_t n, uint32_t slot) { return pool[van_bag(slot, n)]; }
static uint8_t van_estab;                /* set after the level-1 intro: the opener comes next */
static uint8_t van_force = 0xFFu;        /* the hidden shortcut: the thread to jump to */
static const uint8_t van_set_first[VAN_NSET] = {12, 2, 37, 81, 84, 86, 87, 88, 89, 90, 91, 92, 93, 94, 95, 96, 97};   /* the first beat of each set piece, in the order of the shortcut keys */
static uint32_t van_set_due(void)        /* five questions have gone by with no set piece: the next beat boundary is one (fast tapping cannot crowd them out) */
{
    return van_qs >= (uint32_t)van_set_q + 5u;
}
static uint32_t van_mid_thread(void)     /* a topic is half told: its next beat is due. Nothing else (a question, the dial, an invitation, a quiet stretch) may come in between its beats */
{
    return van_th != 0xFFu && van_tp > 0u && van_tp < 6u && van_thread[van_th][van_tp] != 255u;
}
static void van_next_beat(void)
{
    const van_beat_t *b;
    const char *cards[6] = {0, 0, 0, 0, 0, 0};
    uint32_t i, tries, nc = 0, fresh = 0, mid = van_mid_thread();   /* mid: a topic is half told, only its next beat may come */
    if (set_dirty && !seq_on)
        (void)store_now();
    if (pg_over && !pg_end_done) {       /* a nine: the game is over */
        van_ten_end();
        return;
    }
    if (van_more_due && !pg_on && !mid && van_qs >= van_more_due) {   /* a few questions after a game: more? */
        van_more_due = 0;
        van_cur = VAN_MORE;
        van_say(P_LOUNGE, VN_CHOICE, van_ten_ask, 0, 0, 0);
        return;
    }
    if (set.van_lvl == VAN_LEVELS && !(set.van_win & VAN_WIN_INTRO) && !mid) {   /* the first time on the hard level: what is new */
        van_hard_intro();
        return;
    }
    if (van_hard_due && !pg_on && !mid && !van_jam_on && van_qs >= van_hard_due && (set.van_win & VAN_WIN_WON) && set.van_lvl == VAN_FIXED) {   /* won, and said no to the hard mode: a good while later, he asks again */
        van_hard_due = 0;
        van_hard_offer_again();
        return;
    }
    if (!pg_on && !mid && !van_jam_on && van_qs >= van_jam_due && van_jam_unlocked()) {   /* late in the game: "wanna jam?" (the first time is not a question) */
        van_jam_due = (uint8_t)(van_qs + 14u);
        van_jam_offer();
        return;
    }
    if (van_estab) {                     /* right after the intro: one setup, then "That's what I do" */
        van_force = (uint8_t)(VAN_PLAIN + van_rnd(VAN_THREADS - VAN_PLAIN));   /* any of the seven, every time, the first visit too */
        van_estab = 0;
    }
    if (van_again2 && !mid) {            /* a second (or third) measurement, right after the one before (the game on the TV waits for it like for any question) */
        van_again2--;
        van_since = 0;
        van_lead_ov = van_again_lead[van_rnd(2u)];
        van_question();
        return;
    }
    van_again2 = 0;
    if (van_cur == 8u)                   /* the birthday-cake beat has been told */
        van_cake = 1;
    if (van_force != 0xFFu) {            /* the hidden shortcut (and the opener): straight into that set piece */
        van_th = van_force;
        van_force = 0xFFu;
        van_tp = 0;
        van_first_beat = 1;
        van_since = 0;
        van_resume = 0;
        goto have_beat;
    }
    if (pg_on && !mid && !pg_turned && pg_hint < 3u && pg_run > 6000u + pg_hint * 8000u) {   /* he tells you how, after a while, between two beats */
        van_lock_req = 1;                /* how to play: not tapped through */
        van_say(P_LOUNGE, VN_BEAT, van_tenish_hint[pg_hint++], 0, 0, 0);
        return;
    }
    if (!pg_on && !mid && pg_offers < 3u && van_qs >= 2u + 2u * pg_offers) {   /* two questions in: "wanna play 10-ISH?" (asked again after two more if he is turned down) */
        if (!van_hum_seen && van_hum_ok) {  /* the TV acts up first: ten seconds of static, and then he has it working (every visit on level 1, then one visit in four) */
            uint32_t h;
            for (h = 0; h < VAN_NBEATS && van_beat[h].kind != K_HUM; h++) {
            }
            if (h < VAN_NBEATS) {
                van_cur = (uint8_t)h;
                van_lock_req = 1;
                van_say(van_beat[h].pose, VN_HUM, van_beat[h].c[0], van_beat[h].c[1], van_beat[h].c[2], 0);
                return;
            }
        }
        van_cur = 85;
        van_lock_req = 1;
        if (pg_offers || !van_hum_ok)        /* turned down once this visit, or no static this visit: the short invitation */
            van_say(P_LOUNGE, VN_CHOICE, van_ten_free, 0, 0, 0);
        else
            van_say(P_LOUNGE, VN_CHOICE, van_beat[85].c[0], van_beat[85].c[1], van_beat[85].c[2], 0);
        pg_offers++;
        return;
    }
    if (!mid && van_qs >= van_scan_due) {   /* now and then he changes the station himself (even with 10-ISH on: the game waits, frozen, until he is done): sometimes he just does it, sometimes he asks first */
        if (van_scan_hold) {
            van_scan_hold--;
            van_scan_due = van_qs + 3u;
        } else {
            van_scan_due = van_qs + 15u + van_rnd(11u);
            if (!van_scan_just && van_rnd(2u) == 0u) {   /* (a test hook makes it always just do it) */
                van_cur = (uint8_t)VAN_DIFQ;
                van_say(P_LOUNGE, VN_CHOICE, van_beat[VAN_DIFQ].c[0], 0, 0, 0);
            } else {
                van_cur = 89u;
                van_mom = van_beat[89].arg;   /* (the radio dial: without this the last moment's picture played, e.g. the tape measure) */
                van_say(van_beat[89].pose, VN_MOMENT, van_beat[89].c[0], van_beat[89].c[1], 0, 0);
            }
            return;
        }
    }
    if (!pg_on && !mid && van_conv_n < 2u && van_qs >= van_conv_due) {   /* once or twice a visit: a longer conversation (a few back-and-forths) instead of a stretch of one-liners */
        uint32_t k, n = 0, c[4], pk;
        for (k = 0; k < 4u; k++)
            if (!(van_conv_used & (1u << k)))
                c[n++] = k;
        van_conv_n++;
        van_conv_due = van_conv_n < 2u ? van_qs + 10u + (plat_ms() / 13u) % 8u : 255u;   /* the clock, not the dice: the rest of the chat keeps its own order */
        if (n) {
            pk = c[(plat_ms() / 17u) % n];
            van_conv_used |= (uint8_t)(1u << pk);
            van_cur = (uint8_t)(VAN_CONV_FIRST + pk * 3u);
            b = &van_beat[van_cur];
            van_since = VAN_BEATS;       /* a question comes right after */
            van_say(b->pose, VN_CHOICE, van_pick_link(van_link_new, 16u, 6u), b->c[0], b->c[1], b->c[2]);
            return;
        }
    }
    if (!mid && van_since >= (van_rush_left && !van_set_due() ? 1u : VAN_BEATS)) {   /* (tapping through only hurries the chat: a set piece that is due is never pushed out by it) */   /* (while you are tapping through, the next question comes after every beat) */
        van_since = 0;
        if (van_rush_left)
            van_rush_left--;
        if (van_rush_ack) {              /* he notices the fast tapping, in his own way */
            van_rush_ack = 0;
            van_lead_ov = van_rush_lead[van_rnd(3u)];
        }
        van_question();
        return;
    }
    if (van_th == 0xFFu || van_thread[van_th][van_tp > 5u ? 5u : van_tp] == 255u || van_tp >= 6u) {   /* a thread is done: another one, not one of the last three */
        {   /* pacing: after two ordinary topics comes a set piece (the fish, Meow, the TV, the song, the staring contest, Mom), so the chat keeps getting broken up */
            static const uint8_t SET_FIRST[VAN_NSET] = {12, 2, 37, 81, 84, 86, 87, 88, 89, 90, 91, 92, 93, 94, 95, 96, 97};   /* the first beat of each set piece's thread: the fish, then Meow, first */
            uint32_t want = 0xFFu, k, th, pick = 0xFFu;
            if (van_norm >= 2u || van_set_due()) {   /* two ordinary topics, or five questions with no set piece: whichever comes first */
                for (k = 0; k < VAN_NSET && want == 0xFFu; k++) {
                    if (van_set_used & (1u << k))
                        continue;
                    if ((SET_FIRST[k] == 37u && VAN_TV_OUT) || SET_FIRST[k] == 89u)   /* the dial is on its own schedule now */
                        continue;
                    if (k == 0u && (!van_fish_ok || van_fish_done))   /* no fish talk this visit */
                        continue;
                    want = k;
                }
                if (want == 0xFFu) {     /* all of them have had a turn this visit: start the round again */
                    van_set_used = 0;
                    want = (van_fish_ok && !van_fish_done) ? 0u : 1u;
                }
            }
            if (want != 0xFFu) {
                if (want >= 2u) {        /* after the fish and Meow, the rest in a random order */
                    uint32_t n = 0, c[VAN_NSET];
                    for (k = 2; k < VAN_NSET; k++)
                        if (!(van_set_used & (1u << k)) && !(SET_FIRST[k] == 37u && VAN_TV_OUT) && SET_FIRST[k] != 89u)
                            c[n++] = k;
                    if (n)
                        want = c[van_rnd(n)];
                }
                for (th = 0; th < VAN_THREADS; th++)
                    if (van_thread[th][0] == SET_FIRST[want])
                        pick = th;
            }
            if (pick != 0xFFu) {
                van_th = (uint8_t)pick;
                van_set_used |= 1u << want;
                van_set_q = van_qs;
                if (want == 0u)
                    van_fish_done = 1;
                van_norm = 0;
            } else {
                for (tries = 0; tries < 2u; tries++) {   /* every ordinary topic is told once a visit before any comes round again: pick among the ones not told yet (when all have been, the round starts again) */
                    uint32_t n = 0, c[VAN_PLAIN];
                    for (th = 0; th < VAN_PLAIN; th++) {
                        uint32_t ok = 1;
                        if (van_thread[th][0] == 37u && VAN_TV_OUT)
                            ok = 0;
                        for (k = 0; k < VAN_NSET; k++)     /* the set pieces come on the schedule, not by chance */
                            if (van_thread[th][0] == SET_FIRST[k])
                                ok = 0;
                        for (i = 0; i < 3u; i++)
                            if (van_th_recent[i] == th)
                                ok = 0;
                        if (van_th_told[th >> 3] & (1u << (th & 7u)))
                            ok = 0;
                        if (ok)
                            c[n++] = th;
                    }
                    if (n) {
                        van_th = (uint8_t)c[van_rnd(n)];
                        van_th_told[van_th >> 3] |= (uint8_t)(1u << (van_th & 7u));
                        break;
                    }
                    for (k = 0; k < sizeof van_th_told; k++)   /* all told: a new round */
                        van_th_told[k] = 0;
                }
                if (van_norm < 255u)
                    van_norm++;
            }
        }
        for (i = 2; i > 0; i--)
            van_th_recent[i] = van_th_recent[i - 1u];
        van_th_recent[0] = van_th;
        van_tp = 0;
        fresh = 1;
    }
have_beat:
    van_cur = van_thread[van_th][van_tp];
    van_since++;
    b = &van_beat[van_cur];
    if (van_cur == 81u && van_song_done) {   /* the song a second time in one sitting: he skips it */
        van_tp++;
        van_first_beat = 0;
        van_resume = 0;
        van_say(P_TALK, VN_BEAT, "Once, was enough. I feel that.", 0, 0, 0);
        return;
    }
    if (van_tp == 0u && van_first_beat) {                 /* the very first beat of a visit has nobody to link from */
        van_first_beat = 0;
    } else if (van_resume) {
        cards[nc++] = van_pick_link(van_link_back, 12u, 8u);   /* after a question: back to the thread */
    } else if (fresh) {
        cards[nc++] = van_pick_link(van_link_new, 16u, 6u);
    } else if (van_rnd(4u) == 0u) {      /* between two beats of the same topic: the little "Also." / "Speaking of." only one time in four (the beats just follow each other the rest of the time) */
        cards[nc++] = van_pick_link(van_link_in, 14u, 7u);
    }
    van_first_beat = 0;
    van_resume = 0;
    van_tp++;
    for (i = 0; i < 4u && b->c[i] && nc < 6u; i++)
        cards[nc++] = b->c[i];
    if (b->kind == K_MEOW) {             /* a meow from the next room, then Van explains */
        van_stop_sound();
        mv_sfx(0, 0, 520, 14, V_CATFX);
        seq_n = 1;
        seq_end = 600;
        eo_seq_start(0, 0);
    }
    if (b->kind == K_MOM)
        van_mom = b->arg;
    if (van_cur == 87u)                  /* the dots, and then, very faintly, something */
        van_cr_once = plat_ms() + 2600u, van_cr_vol = 0.006f;
    if (b->kind == K_PHONE) {            /* a ring: one high alien chirp */
        eo_blub_soft = 1;
        eo_blub_glide = 0.2f;
        eo_blub_note = 88;
        eo_blub_trig++;
    }
    van_special_next = (b->kind == K_PHONE || b->kind == K_FRIDGE || b->kind == K_MOM || b->kind == K_BLINK || b->kind == K_HUM);
    {   /* the lead-in and the lines of a scripted event are never tapped through (a staring contest, the static, the fish, a moment): only the ordinary chat is */
        uint32_t k, is_set0 = 0;
        for (k = 0; k < VAN_NSET; k++)
            if (van_thread[van_th][0] == van_set_first[k])
                is_set0 = 1;
        if (is_set0 || (b->kind != K_SAY && b->kind != K_ASK))
            van_lock_req = 1;
    }
    van_say(b->pose, b->kind == K_ASK ? VN_CHOICE : b->kind == K_HUM ? VN_HUM : b->kind == K_FISH ? VN_FISH : b->kind == K_BLINK ? VN_BLINK : (b->kind == K_TEN && !pg_on) ? VN_TEN : b->kind == K_FRIDGE ? VN_LISTEN : b->kind == K_MOM ? VN_MOMENT : VN_BEAT, cards[0], cards[1], nc > 2u ? cards[2] : 0, nc > 3u ? cards[3] : 0);
    van_rush_ok = 0;
    van_beat_seen = 1;
    if (b->kind == K_SAY && van_th < VAN_PLAIN) {   /* an ordinary chat beat of an ordinary topic (not a set piece, a moment, a question or a conversation) */
        uint32_t k, is_set = 0;
        for (k = 0; k < VAN_NSET; k++)
            if (van_thread[van_th][0] == van_set_first[k])
                is_set = 1;
        van_rush_ok = !is_set;
    }
    for (i = 4; i < nc; i++)
        van_cd[van_cn++] = cards[i];
}

static void van_choice_now(void)         /* an ask beat: pick a reply (lit keys) */
{
    const van_beat_t *b = van_cur_beat();
    uint32_t i;
    van_mode = VM_CHOICE;
    van_chips = 0;
    van_q_n = 0;
    for (i = 0; i < 3u && b->ch[i]; i++) {
        van_lbl[i] = b->ch[i];
        van_q_n++;
    }
    van_ask_t0 = plat_ms();
    ui.redraw = 1;
}

static void van_ten_end(void)            /* someone has 9: he says so (the game stays on the glass behind him) */
{
    const char *r;
    pg_end_done = 1;
    r = pg_sv >= VAN_TEN_WIN ? van_ten_win[van_bag(6u, 3u)] : van_ten_lose[van_bag(7u, 3u)];
    van_say(P_TALK, VN_TENEND, r, 0, 0, 0);
}
static void van_done_cards(void)
{
    uint32_t a = van_after;
    if (van_pl && van_pl_done) {         /* the Play question is over (found, named): the lights go back to normal */
        van_pl = 0;
        van_pl_ph = 0;
    }
    if (pg_over && !pg_end_done && a != VN_TENEND) {   /* whatever was being said is done: now the end of the game */
        van_ten_end();
        return;
    }
    if (van_win_on) {                    /* the window talk is over: the rain stops */
        van_win_on = 0;
        eo_noise_on = 0;
        eo_noise_dark = 0;
    }
    if (a == VN_ASK)
        van_ask_now();
    else if (a == VN_CHOICE)
        van_choice_now();
    else if (a == VN_HUM)
        van_hum_start();
    else if (a == VN_FISH)
        van_fish_start();
    else if (a == VN_BLINK)
        van_blink_start();
    else if (a == VN_TEN)
        van_ten_start();
    else if (a == VN_LISTEN)
        van_fridge_start();
    else if (a == VN_MOMENT)
        van_mom_start(van_mom);
    else if (a == VN_JAM)
        van_jam_start();
    else if (a == VN_RULES) {            /* after "9 is 10-ish": five seconds of nothing but the game, to let it breathe */
        van_tvq_hold = VAN_TVQ_GAP;
        pg_q_t0 = plat_ms();
        van_tvq_out = van_tvq_play = 0;
        pg_q_pts = pg_sp + pg_sv;
        pg_q_sv = pg_sv;
        van_cd[0] = "";
        van_cn = 1;
        van_ci = 0;
        van_ln = 0;
        van_chips = 0;
        van_mode = VM_TVQ;
        ui.redraw = 1;
    }
    else if (a == VN_TENEND) {           /* the game is over: the TV goes off, and a few questions on he offers more */
        pg_on = 0;
        pg_over = 0;
        pg_offers = 3;                   /* he has shown you the TV: the "wanna see something cool?" invitation never comes again this visit */
        van_cur = (uint8_t)VAN_MORE;     /* and straight away, the offer: more? */
        van_say(P_LOUNGE, VN_CHOICE, van_ten_ask, 0, 0, 0);
    }
    else if (pg_on && a == VN_BEAT && pg_after_remark) {   /* a score remark, and then the next bit */
        pg_after_remark = 0;
        van_next_beat();
    }
    else if (pg_on && a == VN_BEAT && (van_th != 0xFFu && van_tp < 6u && van_thread[van_th][van_tp] != 255u)) {   /* a topic is half told: it goes straight on, nothing breaks into it */
        van_next_beat();
    } else if (pg_on && a == VN_BEAT && !van_quiet_force && (plat_ms() / 11u) % 4u != 0u) {   /* a topic is done: only now and then a quiet stretch (about one time in four) */
        van_next_beat();
    } else if (pg_on && a == VN_BEAT && !van_mid_thread()) {    /* 10-ISH is on: after a topic (never between its beats), now and then nobody talks until a point is scored (the game, on the TV, running on its own) */
        van_quiet_force = 0;
        pg_q_t0 = plat_ms();
        van_tvq_out = van_tvq_play = 0;
        pg_q_pts = pg_sp + pg_sv;
        pg_q_sv = pg_sv;
        van_cd[0] = "";
        van_cn = 1;
        van_ci = 0;
        van_ln = 0;                      /* no lines to draw: the box stays empty */
        van_chips = 0;
        van_mode = VM_TVQ;
        ui.redraw = 1;
    } else
        van_next_beat();
}

static void van_replay_card(void)        /* you played it again before answering: one line about that comes first, then his normal answer */
{
    uint32_t k;
    if (!van_replayed || van_cn + 1u >= VAN_CARDS)
        return;
    van_replayed = 0;
    for (k = van_cn; k > 0u; k--)
        van_cd[k] = van_cd[k - 1u];
    van_cd[0] = van_replay_say[van_bag(9u, 3u)];
    van_cn++;
    van_cut--;                           /* (the first card starts again: not a second cut) */
    van_card_start(plat_ms());
}
static void van_answer(uint32_t ix)
{
    uint32_t i, right = ix == van_q_right, rt = set.root, count = right && !van_missed;   /* only a first try counts toward the level */
    char *p;
    van_q_pick = (uint8_t)ix;
    van_stop_sound();               /* the notes in the air stop too, not just the sequencer */
    if (!right) {                        /* a wrong answer: Van says something and you try again; the first miss on a question also sets the level's progress back (so you are truly ready for the next intervals) */
        if (!van_missed) {
            set.van_prog = set.van_prog > VAN_MISS_BACK ? (uint8_t)(set.van_prog - VAN_MISS_BACK) : 0u;
            set_dirty = 1;
        }
        van_missed = 1;
        eo_blub_soft = 1;                /* a low, sliding alien "hm": his own voice, no buzzer */
        eo_blub_glide = -0.7f;
        eo_blub_note = 57;
        eo_blub_trig++;
        if (!van_cmp && ix == van_joke_ix) {   /* the joke answer: no scolding, a remark, and try again */
            uint32_t m, g = 0;
            const char *jn = van_lbl[ix];
            do
                m = van_bag(4u, 4u);
            while (++g < 12u && ((m == 2u && !van_joke_food(jn)) || (m == 3u && !van_joke_fries(jn))));
            if ((m == 2u && !van_joke_food(jn)) || (m == 3u && !van_joke_fries(jn)))
                m = 0;
            van_say(P_COOKED, VN_ASK, van_joke_say[m], van_retry[van_pick(2u, 8u)], 0, 0);
        } else
        if (!van_cmp && van_q_semi >= 10u && !van_brunched && van_rnd(2u) == 0u) {   /* wrong on a 7th: almost an octave, like brunch (once a visit) */
            van_brunched = 1;
            van_say(P_COOKED, VN_ASK, van_brunch, van_retry[van_pick(2u, 8u)], 0, 0);
        } else {
            van_say(P_COOKED, VN_ASK, van_wrong[van_pick(1u, 10u)], van_retry[van_pick(2u, 8u)], 0, 0);
        }
        van_replay_card();
        van_chips = 3;
        return;
    }
    if (van_qs < 255u)
        van_qs++;
    if (van_cr_q && --van_cr_q == 0u)
        van_cr_gone = 1;
    eo_blub_soft = 1;                    /* a happy upward alien chirp: his own voice, no bell */
    eo_blub_glide = 0.9f;
    eo_blub_note = 69;
    eo_blub_trig++;
    p = van_nbuf[0];
    p[0] = 0;
    if (van_pl) {                        /* found it: "That's the one." / "There it is." / "Yep. [Perfect fifth]. Nice." */
        uint32_t w = van_pick(1u, 3u);
        if (w < 2u) {
            text_cat(p, van_pl_ok[w]);
        } else {
            const char *nm = van_name_lc[van_q_semi - 1u];
            char c1[2];
            text_cat(p, "Yep. ");
            c1[0] = (char)(nm[0] >= 'a' && nm[0] <= 'z' ? nm[0] - 32 : nm[0]);
            c1[1] = 0;
            text_cat(p, c1);
            text_cat(p, nm + 1);
            text_cat(p, ". Nice.");
        }
    } else
    if (van_cmp) {
        text_cat(p, van_lbl[van_q_right]);
        text_cat(p, van_dir ? " was the smaller one." : " was the bigger one.");
    } else {
        text_cat(p, van_iv[van_q_semi - 1u].name);
        text_cat(p, ".");
    }
    if (count) {
        if (set.van_prog < VAN_ROUNDS)
            set.van_prog++;
        if (!van_cmp)
            van_right_set(van_q_semi);       /* got this one right as a named answer: a Play question may ask for it now */
        set_dirty = 1;
    }
    if (count && set.van_prog >= VAN_ROUNDS && set.van_lvl == VAN_FIXED && !(set.van_win & VAN_WIN_WON)) {   /* the last fixed level is done: you won */
        if (set.van_top < set.van_lvl)
            set.van_top = set.van_lvl;
        van_hard_win();
    } else if (count && set.van_prog >= VAN_ROUNDS && set.van_lvl < VAN_FIXED) {    /* the level is done */
        const van_level_t *ol = van_level(set.van_lvl), *nl = van_level(set.van_lvl + 1u);
        if (set.van_top < set.van_lvl)
            set.van_top = set.van_lvl;
        set.van_lvl++;
        set.van_prog = 0;
        set_dirty = 1;
        van_lock_names = 1;              /* the new names on the tape are read, not skipped */
        van_nbuf[1][0] = 0;
        if (nl->cmp) {
            text_cat(van_nbuf[1], "*The gaps are closer together now.");
        } else {
            text_cat(van_nbuf[1], ol->cmp ? "*They have names now: " : "*New on the tape: ");
        }
        {
            uint32_t nun = 0, ns = 0;
            for (i = nl->cmp ? nl->pn : ol->cmp ? 0u : ol->pn; i < nl->pn; i++) {
                if (!nl->cmp && !ol->cmp && !((set.van_named >> nl->pool[i]) & 1u)) {   /* a gap you have not been told the name of: it comes as a question first */
                    nun++;
                    continue;
                }
                if (ns++)
                    text_cat(van_nbuf[1], ", ");
                text_cat(van_nbuf[1], van_iv[nl->pool[i] - 1u].name);
            }
            if (nun) {                   /* gaps that have not been named yet are not listed: the card just says there is more to measure */
                if (!ns)
                    van_nbuf[1][0] = 0;
                else
                    text_cat(van_nbuf[1], ". ");
                text_cat(van_nbuf[1], ns ? "More intervals, more measurements." : "*More intervals, more measurements.");
            }
            else if (!nl->cmp)
                text_cat(van_nbuf[1], ".");
        }
        van_say(P_LAUGH, VN_BEAT, van_nbuf[0], van_right_line(), van_up[(set.van_lvl >= 2u ? set.van_lvl - 2u : 0u) % 7u], van_nbuf[1]);
    } else if (count && set.van_prog >= VAN_ROUNDS && set.van_lvl == VAN_LEVELS && !(set.van_win & VAN_WIN_MASTER)) {   /* six of the hard ones: the interval master (once) */
        set.van_win |= (uint8_t)VAN_WIN_MASTER;
        set.van_top = (uint8_t)VAN_LEVELS;
        set_dirty = 1;
        van_lock_names = 1;
        van_say(P_LAUGH, VN_BEAT, van_nbuf[0], van_hard_master[0], van_hard_master[1], van_hard_master[2]);
    } else if (count && set.van_prog >= VAN_ROUNDS) {
        if (set.van_top < set.van_lvl) {
            set.van_top = set.van_lvl;
            set_dirty = 1;
        }
        van_say(P_LAUGH, VN_BEAT, van_nbuf[0], van_pl ? 0 : van_right_line(), (van_cmp || van_pl) ? 0 : van_iv[van_q_semi - 1u].joke, 0);
    } else if (!count) {                 /* got there on a retry: it does not count toward the level, and Van says so, kindly */
        van_say(P_TALK, VN_BEAT, van_nbuf[0], (van_pl && van_pl_out) ? van_pl_outwin[van_rnd(3u)] : van_retry_ok[van_pick(4u, 4u)], 0, 0);
    } else {
        van_say(P_LAUGH, VN_BEAT, van_nbuf[0], van_pl ? 0 : van_right_line(), (van_cmp || van_pl) ? 0 : van_iv[van_q_semi - 1u].joke, 0);
    }
    if (van_cmp && count && van_cn <= 4u && !van_drop_force && ((van_q_semi == 7u || van_q_semi2 == 7u) && !van_named5)) {   /* the first fifth he has measured on the bigger/smaller levels is named, properly */
        van_named5 = 1;
        set.van_named |= (uint16_t)(1u << 7);
        set_dirty = 1;
        van_lock_names = 1;
        van_cd[van_cn++] = van_name_fifth[0];
        van_cd[van_cn++] = van_name_fifth[1];
        van_drop_force = 0;
    } else if (van_cmp && count && van_cn <= 4u && !van_drop_force && ((van_q_semi == 12u || van_q_semi2 == 12u) && !van_named8)) {
        van_named8 = 1;
        set.van_named |= (uint16_t)(1u << 12);
        set_dirty = 1;
        van_lock_names = 1;
        van_cd[van_cn++] = van_name_octave[0];
        van_cd[van_cn++] = van_name_octave[1];
        van_drop_force = 0;
    } else if (van_cmp && van_cn <= 3u && (van_drop_force || !((set.van_named >> (van_q_right ? van_q_semi2 : van_q_semi)) & 1u) || van_rnd(3u) == 0u)) {   /* the real name of the right gap, cheekily: always the first time Van names that interval to you, and after that now and then */
        static char dn[112];
        uint32_t semi = van_q_right ? van_q_semi2 : van_q_semi, t = van_pick(5u, 6u);
        set.van_named |= (uint16_t)(1u << semi);
        set_dirty = 1;
        const char *nm = van_name_lc[semi - 1u];
        dn[0] = 0;
        text_cat(dn, van_drop_pre[t]);
        if (t != 4u)
            text_cat(dn, nm[0] == 'o' ? "an " : "a ");
        text_cat(dn, nm);
        text_cat(dn, van_drop_post[t]);
        van_lock_names = 1;              /* an interval's name is told for the first time (or now and then again): not tapped through */
        van_cd[van_cn++] = dn;
        if (van_drop_force || van_rnd(2u) == 0u)
            van_cd[van_cn++] = van_vibe[semi - 1u];
        van_drops++;
        van_drop_force = 0;
    }
    if (!van_cmp && count && van_cake && van_q_semi == 2u && van_cn < 5u && van_rnd(2u) == 0u) {   /* a right Major 2nd, after the cake beat: the cake line (the Second joke stays) */
        van_cake = 0;
        van_cd[van_cn++] = van_cake_lines[van_rnd(2u)];
    }
    if (van_again_cd)
        van_again_cd--;
    if (van_qs >= 2u && !van_again2 && !van_again_cd && (van_double_n == 0u ? van_rnd(2u) == 0u : van_rnd(3u) == 0u)) {   /* a second measurement right after the first (any question that has a right and a wrong answer, however the last one went): the first of a visit is a coin flip from the third question on, then about one time in three, and one time in four a third as well (then a few ordinary questions before it can happen again) */
        van_again2 = van_rnd(4u) == 0u ? 2u : 1u;
        van_again_cd = 3;
        van_double_n++;
    }
    if (van_cr_gone) {                   /* the cricket's last question: he notices it has gone */
        van_cr_gone = 0;
        if (van_cn < 6u)
            van_cd[van_cn++] = van_cricket_bye;
    }
    van_replay_card();
    if (van_lock_names) {
        van_lock = 1;
        van_lock_names = 0;
    }
    van_chips = 2;
    van_resume = van_th != 0xFFu && van_tp > 0u && van_thread[van_th][van_tp < 6u ? van_tp : 5u] != 255u && van_tp < 6u;
}

static void van_choose(uint32_t ix)      /* an ask beat: your pick, Van's reply */
{
    const van_beat_t *b = van_cur_beat();
    if (van_cur == VAN_HARDQ) {          /* the hard-mode offer */
        van_hard_pick(ix);
        return;
    }
    if (van_cur == VAN_JAMQ) {           /* "Wanna jam?" yeah: the bed starts; nah: another time */
        van_lock_req = 1;
        if (ix == 0u) {
            van_say(P_LOUNGE, VN_JAM, van_jam_again, 0, 0, 0);
        } else {
            van_jam_due = (uint8_t)(van_qs + 10u);
            van_say(P_LOUNGE, VN_BEAT, van_jam_nah[van_rnd(2u)], 0, 0, 0);
        }
        return;
    }
    if (van_cur == VAN_STQ && ix == 1u) {   /* next: the dial again */
        van_mom = 1;
        van_lock_req = 1;                /* a scripted event's talk: not tapped through until it has typed */
        van_say(P_LOUNGE, VN_MOMENT, b->re[1], 0, 0, 0);
        return;
    }
    if (van_cur == VAN_MORE) {           /* more 10-ISH? yea: again (same rules); nah: the TV stays off, and he may ask again a good while later */
        if (ix == 0u) {
            van_say(P_LOUNGE, VN_TEN, van_ten_yea[van_rnd(2u)], 0, 0, 0);
        } else {
            if (van_more_n < 2u)
                van_more_due = (uint8_t)(van_qs + 10u);
            van_more_n++;
            van_say(P_LOUNGE, VN_BEAT, van_ten_nah[van_bag(8u, 4u)], 0, 0, 0);
        }
        return;
    }
    if (van_cur == VAN_DIFQ && ix != 1u) {   /* sure, or surprise me: the dial (the first scan of a visit is the whole gag; surprise me always gets it) */
        if (ix == 2u)
            van_scan_n = 0;
        van_mom = 1;
        van_lock_req = 1;                /* a scripted event's talk: not tapped through until it has typed */
        van_say(P_LOUNGE, VN_MOMENT, b->re[ix], 0, 0, 0);
        return;
    }
    if (van_cur == 85u && ix == 0u) {   /* yes: two lines, and the TV goes on */
        static char rb[2][80];
        const char *r = b->re[0], *bar = r;
        uint32_t k = 0;
        while (*bar && *bar != '|')
            bar++;
        for (; r + k < bar && k < 78u; k++)
            rb[0][k] = r[k];
        rb[0][k] = 0;
        for (k = 0; bar[1u + k] && k < 78u; k++)
            rb[1][k] = bar[1u + k];
        rb[1][k] = 0;
        if (!van_joked && van_rnd(2u) == 0u) {   /* the 10ish joke, now and then (once a visit) */
            van_joked = 1;
            van_say(P_LOUNGE, VN_TEN, rb[0], rb[1], van_tenjoke[0], van_tenjoke[1u + van_rnd(2u)]);
        } else {
            van_say(P_LOUNGE, VN_TEN, rb[0], rb[1], 0, 0);
        }
        return;
    }
    if (van_cur == 87u) {               /* the cricket: yes, he squints ("are you sure?"); no, it gets a little louder. Then it lives on for a couple of questions */
        static char rb[2][80];
        const char *r = b->re[ix], *bar = r;
        uint32_t k = 0;
        while (*bar && *bar != '|')
            bar++;
        for (; r + k < bar && k < 78u; k++)
            rb[0][k] = r[k];
        rb[0][k] = 0;
        for (k = 0; bar[1u + k] && k < 78u; k++)
            rb[1][k] = bar[1u + k];
        rb[1][k] = 0;
        van_say(P_COOKED, VN_BEAT, rb[0], rb[1], 0, 0);
        van_force_close = 2;
        van_cam = 2;
        van_cr_once = plat_ms() + 3000u;
        van_cr_vol = ix == 0u ? 0.01f : 0.025f;
        van_cr_q = 3;
        van_cr_next = plat_ms() + 15000u;
        return;
    }
    if (van_cur == 81u) {               /* the song: any answer, then the whole song, then "what do you think?" */
        static char rb[112];
        const char *r = b->re[ix];
        const char *cards[VAN_CARDS];
        uint32_t k = 0, n = 0, i;
        for (; r[k] && r[k] != '@' && k < 110u; k++)
            rb[k] = r[k];
        rb[k] = 0;
        cards[n++] = rb;
        for (i = 0; i < VAN_NSONG && n < VAN_CARDS - 1u; i++)
            cards[n++] = van_song[i];
        cards[n++] = van_song_yeah;
        cards[n++] = van_beat[82].c[0];
        van_cur = 82;                    /* the ask that follows */
        van_say(P_TALK, VN_CHOICE, cards[0], cards[1], cards[2], cards[3]);
        for (i = 4; i < n; i++)
            van_cd[van_cn++] = cards[i];
        return;
    }
    if (b->nx) {                        /* a longer conversation: the reply, then the next beat (a second ask, or the closing cards) */
        static char rb[2][112];
        const char *r = b->re[ix], *bar = r, *cards[8];
        const van_beat_t *nb = &van_beat[b->nx];
        uint32_t k = 0, n = 0, i;
        while (*bar && *bar != '|')
            bar++;
        for (; r + k < bar && k < 110u; k++)
            rb[0][k] = r[k];
        rb[0][k] = 0;
        cards[n++] = rb[0];
        if (*bar == '|') {
            for (k = 0; bar[1u + k] && k < 110u; k++)
                rb[1][k] = bar[1u + k];
            rb[1][k] = 0;
            cards[n++] = rb[1];
        }
        for (i = 0; i < 4u && nb->c[i]; i++)
            cards[n++] = nb->c[i];
        van_cur = b->nx;
        van_say(nb->pose, nb->kind == K_ASK ? VN_CHOICE : VN_BEAT, cards[0], cards[1], n > 2u ? cards[2] : 0, n > 3u ? cards[3] : 0);
        for (i = 4; i < n; i++)
            van_cd[van_cn++] = cards[i];
        van_stop_sound();
        return;
    }
    {
        static char rb[2][112];
        const char *r = b->re[ix], *bar = r;
        uint32_t k = 0;
        while (*bar && *bar != '|')
            bar++;
        if (*bar == '|') {              /* two cards: before the bar, then after it */
            for (; r + k < bar && k < 110u; k++)
                rb[0][k] = r[k];
            rb[0][k] = 0;
            for (k = 0; bar[1u + k] && k < 110u; k++)
                rb[1][k] = bar[1u + k];
            rb[1][k] = 0;
            van_say(P_TALK, VN_BEAT, rb[0], rb[1], 0, 0);
        } else {
            van_say(P_TALK, VN_BEAT, r, 0, 0, 0);
        }
    }
    van_stop_sound();                    /* no beep for the pick (taken out 28 Nov): Van just answers */
}

static void van_enter(void)
{
    van_stop_sound();
    van_since = 0;
    van_th = 0xFFu;
    van_tp = 0;
    van_resume = 0;
    van_first_beat = 1;
    van_first_q = 1;
    {
        uint32_t k;
        for (k = 0; k < 3u; k++)
            van_th_recent[k] = 0xFFu;
    }
    van_snacked = 0;
    van_reminded = 0;
    pg_on = 0;
    pg_offers = van_qs = van_hum_seen = van_set_q = van_double_n = 0;
    van_fish_ok = !van_fish_done;        /* Simoné: once a sitting, the first time there is a chance, whatever the level */
    van_hum_ok = set.van_lvl == 1u || (!van_hum_done && van_rnd(4u) == 0u);   /* the static: every visit on level 1; after that once a sitting at most, and then only now and then */
    pg_over = pg_end_done = van_rules_seen = van_more_n = van_more_due = 0;
    van_tvq_hold = 0;
    van_tvq_out = van_tvq_play = 0;
    van_ten_fx = 0;
    van_scan_due = 8u;
    van_scan_hold = 0;
    van_jam_due = 7u;
    van_hard_n = 0;
    van_hard_due = 0;   /* won and not in the hard mode: he asks once the visit is under way */
    van_jam_on = 0;
    van_conv_n = van_conv_used = 0;
    {
        uint32_t k;
        for (k = 0; k < sizeof van_th_told; k++)
            van_th_told[k] = 0;
    }
    van_conv_due = 6u + (plat_ms() / 11u) % 5u;
    {
        uint32_t s, k;
        for (s = 0; s < 10u; s++)
            for (k = 0; k < 48u; k++)
                van_use[s][k] = 0;
    }
    van_cr_q = 0;
    van_cr_once = 0;
    van_norm = van_set_used = 0;
    van_ev = 0;
    van_chips = 0;
    van_q_n = 0;
    {
        uint32_t i;
        for (i = 0; i < 6u; i++)
            van_recent[i] = 0xFFu;
    }
    ui.state = ST_VAN;
    ui.text = TX_READY;
    eo_voice_trim = 0.3f;                /* the interval notes sit under his voice (about 10 dB down) */
    van_mode = VM_TITLE;                 /* the title: Van, a line about the game, and the level (K1). PLAY starts the chat */
    van_cn = 0;
    ui.redraw = 1;
}
static void van_begin(void)              /* PLAY on the title: the chat starts, and the level is never shown again */
{
    van_named5 = van_named8 = 0;
    van_pl_lvl_seen = 0;
    van_pl = van_pl_ph = van_pl_prev = van_pl_back = van_pl_rem = van_pl_n = 0;   /* (a visit starts with no Play question on) */
    van_pl_held = -1;
    van_cake = van_brunched = van_joked = van_again2 = van_pl_expl = 0;
    van_rush_n = van_rush_left = van_rush_said = van_rush_ack = 0;
    van_beat_seen = 0;
    uint32_t seen = (set.van_seen & 1u) && set.van_lvl > 1u;
    if (set.van_lvl <= 1u)
        van_estab = (set.van_seen & 1u) ? 1u : 2u;   /* on level 1 he introduces himself every time */
    if (seen) {
        van_say(P_TALK, VN_BEAT, van_again, 0, 0, 0);
    } else {
        set.van_seen |= 1u;
        set_dirty = 1;
        van_say(P_IDLE, VN_BEAT, van_intro[0], van_intro[1], van_intro[2], van_intro[3]);
    }
}

static void van_end(void)
{
    van_jam_cleanup();
    if (!seq_on)
        voice_fx = 0xFFu;
    van_tvshot = 0;
    eo_noise_dark = 0;
    eo_blub_soft = 0;
    eo_noise_on = 0;
    eo_tv_hum = 0;
    eo_fridge_hum = 0;
    van_sing_stop();
    eo_radio_on = 0;
    van_station = 0;                     /* a new visit starts on the bossa again: the chosen station is not saved */
    van_scan_n = 0;
    van_st_heard = 0;
    eo_radio_st = 0;
    eo_voice_trim = 1.0f;
    van_cr_q = 0;
    van_cr_once = 0;
    eo_rd_bend = 1.0f;
    van_force_close = 0;
    eo_cricket_vol = 0.0f;
    van_stop_sound();
    van_ev = 0;
    if (set_dirty)
        (void)store_now();
    sel_enter();
    sel_cur = 3;
}

static uint32_t van_sil_t0, van_sil_cr;
static uint32_t van_silence_card(void)    /* the card "So. What do you think?" after the song: he asks, and then nothing, until the cricket, and only then the choices */
{
    return van_cur == 82u && van_mode == VM_CARDS && van_after == VN_CHOICE && van_ci + 1u == van_cn && van_cd[van_ci] == van_beat[82].c[0];
}
static void van_key(uint32_t new_keys, uint32_t new_btn)
{
    uint32_t now = plat_ms(), i;
    if (new_btn & (1u << B_HOME)) {
        van_end();
        return;
    }
    if (van_mode == VM_TITLE) {
        if (new_btn & (1u << B_PLAY))
            van_begin();
        else if (new_keys & (1u << 17)) {   /* hidden: key 18 is the wall clock */
            set.van_seen |= 1u;
            van_mom = 11;
            van_lock_req = 1;
            van_say(P_LOUNGE, VN_MOMENT, "*Van's eyes land on the clock on the wall.", "...Huh.", 0, 0);
        } else if (new_keys & (1u << 18)) {   /* hidden: key 19 starts a jam at once (no unlock needed) */
            set.van_seen |= 1u;
            van_jam_start();
        } else if (new_keys & (1u << 20)) {   /* hidden: key 21 starts a jam and he asks for a perfect fifth at once */
            set.van_seen |= 1u;
            van_jam_start();
            van_jam_do_ask(7u, plat_ms());
        } else if (new_keys & (1u << 21)) {   /* hidden: key 22 is the win, with the offer of the hard mode */
            set.van_seen |= 1u;
            set.van_lvl = (uint8_t)VAN_FIXED;
            set.van_win &= (uint8_t)~(VAN_WIN_WON | VAN_WIN_INTRO | VAN_WIN_MASTER);
            van_nbuf[0][0] = 0;
            text_cat(van_nbuf[0], "OCTAVE.");
            van_hard_win();
        } else if (new_keys & (1u << 22)) {   /* hidden: key 23 is the hard level, with its explanation first */
            set.van_seen |= 1u;
            set.van_win |= (uint8_t)VAN_WIN_WON;
            set.van_win &= (uint8_t)~VAN_WIN_INTRO;
            set.van_lvl = (uint8_t)VAN_LEVELS;
            set.van_prog = 0;
            van_next_beat();
        } else if (new_keys & (1u << 23)) {   /* hidden: key 24 starts Van over as if new (only Van's progress: the root and the other settings stay) */
            set.van_lvl = 1;
            set.van_prog = 0;
            set.van_top = 0;
            set.van_seen = 0;
            set.van_joke = set.van_named = set.van_right = set.van_played = 0;
            set.van_t0 = set.van_t1 = 0;
            set.van_hr = set.van_hp = set.van_ht0 = set.van_ht1 = set.van_win = 0;
            set_dirty = 1;
            van_pl_told = 0;
            van_enter();
        } else if (new_keys & (1u << 19)) {   /* hidden: key 20 is the jam's first offer, with its four cards */
            set.van_seen |= 1u;
            set.van_seen &= (uint8_t)~VAN_JAM_SEEN;
            van_jam_offer();
        } else {                         /* hidden: a key on the title jumps straight to a set piece (key 1 the fish, 2 Meow, then the rest in order) */
            for (i = 0; i < VAN_NSET; i++) {
                if (new_keys & (1u << i)) {
                    uint32_t th;
                    for (th = 0; th < VAN_THREADS; th++) {
                        if (van_thread[th][0] == van_set_first[i]) {
                            set.van_seen |= 1u;
                            van_force = (uint8_t)th;
                            van_next_beat();
                            break;
                        }
                    }
                    break;
                }
            }
        }
        return;
    }
    if (van_mode == VM_CARDS) {
        if (!(new_keys || new_btn))
            return;
        if (van_song_cur >= 0 && van_ci < van_cn && van_song_ix(van_cd[van_ci]) >= 0)   /* the song cannot be tapped through: it keeps the beat */
            return;
        if (van_silence_card())            /* the silence cannot be tapped through either */
            return;
        if (van_after == VN_JAM && van_ci < van_cn && now - van_t0 < van_len() * 1000u / VAN_CPS + 900u)   /* the way into the jam is not skipped: each card types out and stays a moment (the same as the Play set-up) */
            return;
        if (van_lock && van_ci < van_cn && van_typed(now) < van_len())   /* teaching lines (how to play, an interval's name) and scripted events: a tap does nothing until the card has typed out */
            return;
        if (van_pl && van_pl_intro && van_ci < van_cn && (van_typed(now) < van_len() || now < van_pl_hold_until))   /* the first explanation of Play That Interval cannot be skipped: each card types out and plays its notes and lights first, then a tap goes on */
            return;
        {   /* are you skipping the talk? a tap on a longish line (30 letters or more) before 30% of it has typed is a skip; waiting for a line to finish by itself and then tapping is reading. Taps on short lines, and the second tap on a card, are neither. */
            uint32_t l = van_len(), ty = van_typed(now);
            if (ty < l) {
                if (!van_lock && (van_qs >= 1u || van_beat_seen) && l >= 20u && ty * 10u < l * 4u && !van_card_fin) {   /* any line that is not locked counts: chat, chains, replies that teach nothing */
                    if (van_rush_n < 255u)
                        van_rush_n++;
                    if (van_rush_n >= VAN_RUSH_TAPS && !van_rush_left) {   /* enough skips in a row: the measurements come faster for a while (and now and then he says so) */
                        van_rush_left = 4;
                        van_rush_n = 0;
                        if (van_rush_said < 3u) {
                            van_rush_said++;
                            van_rush_ack = 1;
                        }
                    }
                }
                van_card_fin = 1;
            } else {
                if (!van_card_fin && !van_lock)
                    van_rush_n = 0;      /* it typed out by itself and then you tapped: you were reading */
                van_card_fin = 1;
            }
        }
        if (van_typed(now) < van_len()) {
            van_t0 = now - 60000u;       /* finish the line */
        } else if (van_ci + 1u < van_cn) {
            van_ci++;
            van_card_start(now);
        } else {
            van_done_cards();
        }
    } else if (van_mode == VM_ASK) {
        if (new_btn & (1u << B_PLAY)) {
            van_play_q();
            if (!van_pl)
                van_replayed = 1;        /* he will say something about it when you answer */
            van_ev = 0;
            return;
        }
        if (van_pl) {                    /* a Play question: any key is a note */
            for (i = 0; i < NKEYS; i++)
                if (new_keys & (1u << i))
                    van_pl_note(i, now);
            return;
        }
        for (i = 0; i < van_q_n; i++)
            if (new_keys & (1u << van_answer_key[i]))
                van_answer(i);
    } else if (van_mode == VM_CHOICE) {
        for (i = 0; i < van_q_n; i++)
            if (new_keys & (1u << van_answer_key[i])) {
                van_choose(i);
                return;
            }
    } else if (van_mode == VM_JAM) {     /* the jam: any bottom-row key is a note; PLAY says that is enough */
        if (new_btn & (1u << B_PLAY)) {
            van_jam_wind(1, now);
            return;
        }
        for (i = 0; i < NKEYS; i++)
            if (new_keys & (1u << i))
                van_jam_note(i, now);
    } else if (van_mode == VM_TVQ) {
        if ((new_btn & (1u << B_PLAY)) && !van_tvq_hold)     /* impatient: PLAY brings him back (not during the five-second breather: a second tap on the rules must not skip it), once the little text has faded */
            van_tvq_play = 1;
    } else if (van_mode == VM_BLINK) {
        (void)new_keys;                  /* a staring contest: you cannot skip it (HOME leaves) */
    } else if (van_mode == VM_MOMENT) {
        (void)new_keys;                  /* a moment: no skipping (HOME leaves) */
    } else if (van_mode == VM_LISTEN) {
        (void)new_keys;                  /* listening: no skipping (HOME leaves) */
    } else if (van_mode == VM_FISH) {
        (void)new_keys;                  /* a long look: no skipping (HOME leaves) */
    } else if (van_mode == VM_HUM) {
        (void)new_keys;                  /* ten seconds of it, whatever you press: that is the gag (HOME still leaves) */
    }
}

static void van_key_up(uint32_t rel)     /* keys let go: a Play question's note stops with its key */
{
    if (van_jam_on && van_jam_held >= 0 && (rel & (1u << (uint32_t)van_jam_held)) && !seq_on && voice_note == KEY_NOTE0 + (int32_t)van_jam_held) {
        voice_note = -1;
        van_jam_held = -1;
        voice_fx = 0xFFu;
    }
    if (van_pl && van_pl_held >= 0 && (rel & (1u << (uint32_t)van_pl_held)) && !seq_on && voice_note == KEY_NOTE0 + (int32_t)van_pl_held) {
        voice_note = -1;
        van_pl_held = -1;
        voice_fx = 0xFFu;
    }
}
static void van_level_step(int32_t d)    /* K1, on the title only: another level, up to three above the highest you have completed */
{
    int32_t m = (int32_t)set.van_top + (int32_t)EO_UNLOCK, l;
    if (van_mode != VM_TITLE)
        return;
    if (set.pad & 1u)
        m = VAN_LEVELS;
    if (m > (int32_t)VAN_LEVELS)
        m = VAN_LEVELS;
    if (m > (int32_t)VAN_FIXED && !(set.van_win & VAN_WIN_WON))   /* the hard level opens with the win */
        m = VAN_FIXED;
    l = clamp((int32_t)set.van_lvl + d, 1, m);
    if (l == (int32_t)set.van_lvl)
        return;
    set.van_lvl = (uint8_t)l;
    set.van_prog = 0;
    set_dirty = 1;
    ui.redraw = 1;
}

static void van_vol_nudge(uint32_t now)   /* the volume moved: if he is in the middle of the song, he stops and asks why */
{
    if (van_song_cur < 0 || van_mode != VM_CARDS || van_ci >= van_cn || van_song_ix(van_cd[van_ci]) < 0 || now >= van_song_end[12])
        return;
    van_vol_last = now;
    if (!van_song_paused) {
        van_song_paused = 1;
        van_pause_prev = now;
        eo_sing_ms = 0;                  /* whatever note was sounding stops */
        eo_sing_trig++;
    }
}
static void van_tick(uint32_t now)
{
    {   /* the radio plays in the next room: quiet; turned down (never off) before every question, and off only for the long gags */
        uint32_t gag = van_mode == VM_JAM || (van_mode == VM_CARDS && van_after == VN_JAM && van_ci + 1u >= van_cn) || van_mode == VM_HUM || van_mode == VM_FISH || van_mode == VM_BLINK || van_mode == VM_LISTEN || (van_mode == VM_CARDS && van_ci < van_cn && van_song_ix(van_cd[van_ci]) >= 0);
        uint32_t ask = van_mode == VM_ASK || van_chips || (van_mode == VM_CARDS && van_after == VN_ASK);
        uint32_t ceil = van_cur == 87u && (van_mode == VM_CARDS || van_mode == VM_CHOICE);   /* the man upstairs: nearly off, so the thuds are heard */
        uint32_t foot = van_cur == 88u && van_mode == VM_CARDS && van_ci >= 1u;             /* "Hold on. Let me turn down the radio.": it goes nearly off as he says it, and comes back after the footsteps */
        eo_radio_vol = van_mode == VM_MOMENT ? van_mom_radio(now) : gag ? 0.0f : (ceil || foot) ? 0.06f : ask ? 0.30f : (pg_on && van_on_tv(now)) ? 0.3f : 1.0f;   /* ducked under the game while it plays, not gone */
        eo_radio_duck = (ask && !gag) || ceil || foot ? 1.0f : 0.0f;
        {   /* quiet time: the music eases down slowly (about 3 seconds), from the first line of it to the silence itself */
            static uint32_t qt_last;
            static float qv = 1.0f;
            uint32_t dt = now - qt_last;
            qt_last = now;
            if (dt > 100u)
                dt = 100u;
            if (van_cur == 96u && (van_mode == VM_CARDS || van_mode == VM_MOMENT)) {
                float tg = van_mode == VM_MOMENT ? van_mom_radio(now) : 0.30f;
                qv -= 0.00023f * (float)dt;
                if (qv < tg)
                    qv = tg;
                eo_radio_vol = qv;
            } else {
                qv = eo_radio_vol;
            }
        }
        eo_radio_on = 1;
        if (van_mode == VM_MOMENT && van_mom == 8u) {     /* quiet time: the music washes away into the long reverb, duller and duller */
            uint32_t tw = now - van_mom_t0;
            eo_radio_wash = tw < 17000u ? 0.0f : tw > 30000u ? 1.0f : (float)(tw - 17000u) / 13000.0f;
        } else {
            eo_radio_wash = 0.0f;
        }
    }
    eo_tin_vol = 0.0f;
    if (van_mode == VM_BLINK && now - van_blink_t0 >= 6000u && now - van_blink_t0 + 250u < VAN_BLINK_MS) {   /* silent for the first part, then rising to loud */
        float u = (float)(now - van_blink_t0 - 6000u) / 18000.0f;
        eo_tin_vol = u > 1.0f ? 1.0f : u * u;
    }
    if (van_mode == VM_BLINK) {
        if (now - van_blink_t0 >= VAN_BLINK_MS) {
            van_blink_stop();
        } else if (now - van_blink_t0 >= van_blink_tk * 1000u + 800u && van_blink_tk < 5u) {   /* a quiet tick each second */
            van_blink_tk++;
            eo_blub_soft = 0;
            eo_blub_note = 48;
            eo_blub_trig++;
        }
    }
    if (van_mode == VM_JAM)
        van_jam_step(now);
    if (pg_on)
        van_tenish_step(now);
    if (van_mode == VM_TVQ && van_tvq_hold) {   /* the breather: exactly that long, whatever happens on the glass */
        if ((!pg_on || now - pg_q_t0 >= van_tvq_hold) && van_tvq_ready(now)) {
            van_tvq_hold = 0;
            van_tvq_out = 0;
            van_next_beat();
        }
    } else if (van_mode == VM_TVQ && (!pg_on || van_tvq_play || pg_sp + pg_sv != pg_q_pts || now - pg_q_t0 > 25000u) && van_tvq_ready(now)) {   /* a point (or a long wait): he speaks again, once the little text has faded away */
        van_tvq_play = 0;
        van_tvq_out = 0;
        if (pg_on && pg_sp + pg_sv != pg_q_pts && van_score_remark_now()) {   /* now and then (about one point in four), a word about who scored (only while the game is on the TV), and then the next bit */
            const char *r = pg_sv != pg_q_sv ? van_score_van[van_bag(1u, 4u)] : van_score_you[van_bag(2u, 4u)];
            pg_after_remark = 1;
            van_say(P_TALK, VN_BEAT, r, 0, 0, 0);
        } else {
            van_next_beat();
        }
    }
    if (van_mode == VM_MOMENT)
        van_mom_step(now);
    else if (van_win_on && van_mode == VM_CARDS)
        van_rain_tick(now - van_mom_t0);
    if (van_mode == VM_LISTEN && now - van_lis_t0 > 5500u)
        van_fridge_stop();
    if (van_cr_once && now >= van_cr_once) {
        van_cr_once = 0;
        van_cricket(van_cr_vol);
    } else if (van_cr_q && now >= van_cr_next && !seq_on && (van_mode == VM_CARDS || van_mode == VM_ASK)) {   /* it lives on, now and then, for a couple of questions */
        van_cr_next = now + 12000u + van_rnd(9000u);
        van_cricket(0.007f);
    }
    if (van_song_paused) {               /* you are touching the volume: the song waits (every clock of it is pushed on, so it picks up exactly where it was) */
        uint32_t d = now - van_pause_prev, i;
        van_pause_prev = now;
        van_song_t0 += d;
        for (i = 0; i < VAN_NSONG; i++)
            van_song_end[i] += d;
        van_sing_t0 += d;
        van_sing_onset += d;
        van_t0 += d;
        if (van_song_cur < 0 || van_mode != VM_CARDS || now - van_vol_last >= 1300u) {
            van_song_paused = 0;
            ui.redraw = 1;
        } else {
            ui.redraw = 1;
        }
    } else {
        van_sing_tick(now);
    }
    if (van_silence_card() && van_typed(now) >= van_len()) {   /* three and a half seconds of nothing; a cricket; the pause lingers; a second cricket; then the choices */
        if (!van_sil_t0) {
            van_sil_t0 = now;
            van_sil_cr = 0;
        }
        if (van_sil_cr == 0u && now - van_sil_t0 >= 3500u) {
            van_sil_cr = 1;
            van_cricket(0.03f);
        } else if (van_sil_cr == 1u && now - van_sil_t0 >= 5600u) {
            van_sil_cr = 2;
            van_cricket(0.02f);
        } else if (van_sil_cr == 2u && now - van_sil_t0 >= 8000u) {
            van_sil_t0 = 0;
            van_done_cards();
        }
    } else if (!van_silence_card()) {
        van_sil_t0 = 0;
    }
    if (van_mode == VM_CARDS && van_song_cur >= 0 && van_ci < van_cn && van_song_ix(van_cd[van_ci]) == van_song_cur && now >= van_song_end[van_song_cur]) {   /* the song's cards change by themselves, on the beat */
        if (van_ci + 1u < van_cn) {
            van_ci++;
            van_card_start(now);
        } else {
            van_sing_stop();
            van_done_cards();
        }
    }
    if (van_mode == VM_CARDS) {
        uint32_t n = van_typed(now);
        if (n != van_typed_last) {
            if (n > van_typed_last && van_kind(van_cd[van_ci]) != 2u && van_song_ix(van_cd[van_ci]) < 0 && van_text(van_cd[van_ci])[n - 1u] != ' ')
                van_blip(n);
            van_typed_last = n;
        }
    }
    if (van_ev && now >= van_ev_at) {
        van_ev = 0;
        van_play_q();
    }
    if (van_pl && van_mode == VM_ASK && !seq_on) {
        if (van_pl_fi < van_pl_fn && (!van_pl_shown || now - van_pl_cmt_t > van_pl_hold)) {   /* after the count: the next follow-up card, held long enough to read */
            van_pl_show(van_pl_fb[van_pl_fi++]);
            van_pl_hold = (uint16_t)(van_len() * 1000u / VAN_CPS + 2600u);   /* the time to type it, and then time to read it */
        } else if (van_pl_shown && now - van_pl_cmt_t > van_pl_hold && van_pl_qcard) {   /* the comment has had its time: the instruction comes back */
            van_pl_shown = 0;
            van_cd[0] = van_pl_qcard;
            van_cn = 1;
            van_ci = 0;
            van_card_start(now);
        } else if (!van_pl_shown && !van_pl_rem && now - van_ask_t0 > VAN_PL_IDLE_MS) {   /* a long pause: the keyboard reminder, once a visit */
            van_pl_rem = 1;
            van_pl_lg = 9;
            van_pl_show(van_pl_c[van_rnd(2u)]);
        }
    }
    if (van_mode == VM_ASK && !van_pl && !van_reminded && !van_snacked && now - van_ask_t0 > 10000u && !seq_on) {   /* ten seconds with no answer: he says how to hear it again */
        van_reminded = 1;
        van_ev = 0;
        van_noplay = 1;
        van_cd[0] = van_with_prompt(van_remind);
        van_cn = 1;
        van_ci = 0;
        van_mode = VM_CARDS;
        van_after = VN_ASK;
        van_chips = 1;
        van_card_start(now);
    }
    if (van_mode == VM_ASK && !van_snacked && now - van_ask_t0 > VAN_SNACK_MS && !seq_on) {
        van_snacked = 1;
        van_ev = 0;
        van_cd[0] = van_with_prompt(van_snack);
        van_cn = 1;
        van_ci = 0;
        van_mode = VM_CARDS;
        van_after = VN_ASK;
        van_chips = 1;
        van_card_start(now);
    }
    if (van_mode == VM_FISH || (van_tvshot == 2u && van_mode == VM_CARDS)) {     /* the bubbles go on under the words he says about her */
        if (van_mode == VM_FISH && now - van_fish_t0 > VAN_FISH_MS) {
            van_fish_stop();
        } else if (now - van_fish_t0 >= van_fish_next) {     /* a bubble comes up now and then: a small plip, never on a beat */
            eo_fb_note = van_rnd(3u) != 0u ? 55 + (int32_t)van_rnd(10u) : 72 + (int32_t)van_rnd(13u);   /* two in three are low plops, one in three a high blip */   /* her bubbles have their own voice: they sound under his typing */
            eo_fb_trig++;
            van_fish_bub++;
            van_fish_next = (now - van_fish_t0) + 450u + van_rnd(1200u);
        }
    }
    if (van_ten_fx && (!pg_on || now - van_ten_t0 >= VAN_TEN_CLICK)) {   /* the click: the static stops, a soft blip, and the game is on */
        van_ten_fx = 0;
        eo_noise_on = 0;
        eo_noise_dark = 0;
        eo_tv_hum = 0;
        if (pg_on)
            pg_blip(52);
    }
    if (van_mode == VM_HUM && now - van_hum_t0 > VAN_HUM_MS) {
        eo_drone_set(-1, 0.0f);          /* the drone goes; the static's picture and hiss stay under the next two cards (\"...\" and the drawl) */
        van_tv_arm = 1;
        van_lock_req = 1;                /* a scripted event's talk: not tapped through until it has typed */
        van_say(P_IDLE, VN_BEAT, van_hum_after[0], van_hum_after[1], van_hum_after[2], 0);
    }
}

/* ---- the screen */
static uint16_t van_screen(uint16_t p, uint16_t c, int32_t a)   /* a colour screened over a pixel, a of 256: the light adds, never darkens */
{
    int32_t pr = (p >> 11) & 31, pg = (p >> 5) & 63, pb = p & 31, cr = (c >> 11) & 31, cg = (c >> 5) & 63, cb = c & 31;
    pr = 31 - ((31 - pr) * (256 - cr * a / 31) >> 8);
    pg = 63 - ((63 - pg) * (256 - cg * a / 63) >> 8);
    pb = 31 - ((31 - pb) * (256 - cb * a / 31) >> 8);
    return (uint16_t)((pr << 11) | (pg << 5) | pb);
}
static void van_light(int32_t x, int32_t y, int32_t w, int32_t h, uint16_t c, int32_t a)   /* a see-through rectangle of light */
{
    int32_t j, i;
    for (j = 0; j < h; j++) {
        int32_t py = y + j - mv_oy;
        uint16_t *row;
        if (py < 0 || py >= mv_h || y + j < 0 || y + j >= 144)
            continue;
        row = &cv_px[(uint32_t)(py + cv_oy) * cv_w];
        for (i = 0; i < w; i++)
            if (x + i >= 0 && x + i < 240)
                row[x + i] = swap16(van_screen(swap16(row[x + i]), c, a));
    }
}
static const uint16_t VAN_COL[5] = {EO_RGB(255, 80, 200), EO_RGB(80, 230, 255), EO_RGB(255, 230, 90), EO_RGB(120, 255, 130), EO_RGB(255, 255, 255)};
/* Mode-7 on the whole picture (the scene, not the words): each row is resampled with its own width and sideways shift, so the room leans, swells like a floor in perspective and ripples,
 * and the beat's colour washes over everything as light. Used for the two dutch angles before the finale (a lean) and in the finale itself. Row by row, so it never needs another row. */
static void van_scene_fx(uint32_t now)
{
    uint32_t tm, ph;
    int32_t lean = 0, persp = 0, wave = 0, ta = 0, y;
    uint16_t tc = 0;
    static uint16_t tmp[240];
    if (van_mode != VM_CARDS || van_song_cur < 0 || now < van_song_t0)
        return;
    tm = now - van_song_t0;
    ph = tm % (4u * VAN_UNIT_MS);
    if (van_song_cur == 6) {      /* the first dutch angle: the cut into the second verse is tilted and from low down, held still until the cut away. The moment the room asks why this is happening. When the tritone leaves, the whole picture trembles */
        uint32_t st = van_song_end[5];
        int32_t e = 1000;
        if (!van_nightmare(now))
            return;
        if (now - st < 100u)
            e = (int32_t)((now - st) * 10u);               /* it lands on the cut, almost at once */
        lean = e * 500 / 1000;
        persp = e * 320 / 1000;                           /* looking up at him: the floor swells, the ceiling shrinks away */
    } else if (van_song_cur >= 7 && van_song_cur <= 9) {      /* the two dutch angles: the bridge leans one way, the second half of the verse after it the other */
        uint32_t st, en;
        int32_t u, sgn = 1;
        if (van_song_cur == 8) {
            st = van_song_end[7];
            en = van_song_end[8];
        } else if (van_song_cur == 9) {
            st = (van_song_end[8] + van_song_end[9]) / 2u;
            en = van_song_end[9];
            sgn = -1;
        } else {
            return;
        }
        if (now < st || now >= en)
            return;
        u = (int32_t)((now - st) * 1000u / (en - st));
        lean = sgn * (int32_t)(320.0f * fm_sinf(3.1415927f * (float)u * 0.001f));   /* eased in and back out */
    } else if (van_song_cur == 10 || van_song_cur == 11) {   /* the finale */
        uint32_t st = van_song_end[9], en = van_song_end[11];
        int32_t e = 1000, pulse;
        float t = (float)tm;
        if (now - st < 500u)
            e = (int32_t)((now - st) * 2u);
        if (en - now < 700u && now < en)
            e = e < (int32_t)((en - now) * 1000u / 700u) ? e : (int32_t)((en - now) * 1000u / 700u);
        if (now >= en)
            return;
        pulse = ph < 260u ? (int32_t)(1000u - ph * 1000u / 260u) : 0;
        persp = (int32_t)((float)e * 0.35f * fm_sinf(t * 0.0012f));
        lean = (int32_t)((float)e * 0.12f * fm_sinf(t * 0.0009f + 1.0f));
        wave = e * 7 / 1000;
        ta = (e * (30 + pulse * 100 / 1000)) / 1000;     /* of 256 */
        tc = VAN_COL[(tm / (4u * VAN_UNIT_MS)) % 5u];
        if (van_meow_cut(now))              /* Meow's shot is a steady, slow push-in: the light still shifts over her, but nothing wobbles */
            persp = lean = wave = 0;
    } else {
        return;
    }
    for (y = 0; y < 144; y++) {
        int32_t py = y - mv_oy, s1000 = 1000 + persp * (y - 72) / 72, shift, x;
        uint16_t *row;
        float wv;
        if (py < 0 || py >= mv_h)
            continue;
        row = &cv_px[(uint32_t)(py + cv_oy) * cv_w];
        wv = (float)wave * fm_sinf((float)y * 0.08f + (float)tm * 0.005f);
        shift = lean * (y - 72) / 1000 + (int32_t)wv;
        if (s1000 != 1000 || shift != 0) {
            for (x = 0; x < 240; x++) {
                int32_t sx = 120 + (x - 120) * 1000 / s1000 - shift;
                sx = sx < 0 ? 0 : sx > 239 ? 239 : sx;
                tmp[x] = row[sx];
            }
            for (x = 0; x < 240; x++)
                row[x] = tmp[x];
        }
        if (ta > 0)
            for (x = 0; x < 240; x++)
                row[x] = swap16(van_screen(swap16(row[x]), tc, ta));
    }
}
/* The song's finale (the "Doot doo doo" build-up and the long note): a disco ball and a mode-7 floor of coloured light, spots on a rotating plane in perspective, floor and ceiling, pulsing on the bass. */
static void van_disco(uint32_t now)
{
#define COL VAN_COL
    uint32_t i, ph, tm;
    int32_t pulse, by;
    if (van_mode != VM_CARDS || (van_song_cur != 10 && van_song_cur != 11) || van_song_t0 == 0u)
        return;
    tm = now - van_song_t0;
    ph = tm % (4u * VAN_UNIT_MS);
    pulse = ph < 200u ? (int32_t)(200u - ph) / 50 : 0;                 /* 0 to 4: a flash of size on the beat */
    for (i = 0; i < 6u; i++) {           /* beams from the ball, swinging, in stippled colour so the room shows through */
        float an = 1.5707963f + 0.95f * fm_sinf((float)tm * 0.0011f + (float)i * 1.05f), cs = fm_sinf(an + 1.5707963f), sn = fm_sinf(an);
        int32_t d, off, half;
        for (d = 14; d < 170; d += 3) {
            half = d / 14;
            for (off = -half; off <= half; off += 4) {
                int32_t px = 120 + (int32_t)(cs * (float)d - sn * (float)off), py = 6 + (int32_t)(sn * (float)d + cs * (float)off);
                if ((((d / 3) + (off / 4) + (int32_t)i) & 1) == 0 && px >= 0 && px < 238 && py >= 0 && py < 142)
                    van_light(px, py + mv_oy * 0, 2, 2, COL[i % 5u], 150);
            }
        }
    }
    for (i = 0; i < 36u; i++) {
        float th = (float)i * 0.1745329f + (float)tm * 0.00075f + (float)tm * 0.00075f;       /* the plane turns */
        float rr = 1.15f + 0.9f * (float)(i % 3u) * 0.5f;
        float xw = rr * fm_sinf(th + 1.5707963f), zw = 2.3f + rr * fm_sinf(th);   /* world x and depth */
        int32_t sx, sf, sc, sz;
        if (zw < 0.7f)
            continue;
        sx = 120 + (int32_t)(xw * 96.0f / zw);
        sf = 70 + (int32_t)(54.0f / zw);                               /* the floor, nearer = lower */
        sc = 70 - (int32_t)(54.0f / zw);                               /* the ceiling, the same mirrored */
        sz = 3 + (int32_t)(11.0f / zw) + (int32_t)(i % 5u == (tm / (VAN_UNIT_MS * 4u)) % 5u ? pulse : 0);
        if (sx < -8 || sx > 248)
            continue;
        if (sf >= 0 && sf + sz < 144)
            van_light(sx - sz / 2, sf, sz, (sz + 1) / 2, COL[i % 5u], 190);
        if (sc >= 0 && sc + sz < 144 && (i & 1u))
            van_light(sx - sz / 2, sc, sz, (sz + 1) / 2, COL[(i + 2u) % 5u], 190);
    }
    by = 2 + (pulse > 2 ? 1 : 0);                                      /* the ball, hanging from the top, turning */
    mrect(119, 0, 2, by + 6, EO_RGB(150, 150, 170));
    for (i = 0; i < 11u; i++) {
        int32_t yy = by + 6 + (int32_t)i * 2, hw = (int32_t)(5.0f * fm_sinf(0.2856f * (float)(i + 1u) * 1.0f) * 2.2f);
        uint32_t k;
        if (hw < 2)
            hw = 2;
        if (hw > 11)
            hw = 11;
        for (k = 0; k < (uint32_t)hw * 2u; k += 3u) {
            uint32_t chk = (k / 3u + i + tm / 140u) & 1u;
            mrect(120 - hw + (int32_t)k, yy, 3, 2, chk ? EO_RGB(235, 240, 255) : EO_RGB(120, 130, 160));
        }
    }
}
#undef COL
static void van_slant(int32_t y, int32_t h)   /* italics, by a shear: the top of the line leans right (the font has no italic) */
{
    int32_t j, x;
    for (j = 0; j < h; j++) {
        int32_t py = y + j - mv_oy, sh = (h - 1 - j) * 3 / h;
        uint16_t *row;
        if (py < 0 || py >= mv_h)
            continue;
        row = &cv_px[(uint32_t)(py + cv_oy) * cv_w];
        for (x = 239; x >= sh; x--)
            row[x] = row[x - sh];
        for (x = 0; x < sh; x++)
            row[x] = 0;
    }
}
static void van_gibber(int32_t y, uint32_t n, uint32_t now)   /* Van's own symbols: little glyphs, shifting */
{
    uint32_t i, r, k;
    for (i = 0; i < n && i < 26u; i++) {
        uint32_t h = (i * 2654435761u + (now / 140u) * 40503u) | 1u;
        for (k = 0; k < 9u; k++) {
            r = (h >> (k * 3u)) & 7u;
            if (r > 3u)
                mrect(10 + (int32_t)i * 8 + (int32_t)(k % 3u) * 2, y + (int32_t)(k / 3u) * 3, 2, 2, C_AMB);
        }
    }
}
static uint16_t van_tint[16];
static int32_t van_tint_px(const void *s, int32_t x, int32_t y)
{
    uint32_t i = (uint32_t)y * EO_CAST_W + (uint32_t)x, b = ((const uint8_t *)s)[i >> 1], v = (i & 1u) ? b & 15u : b >> 4;
    return v ? (int32_t)van_tint[v] : -1;
}
static void van_song_squish(uint32_t now, int32_t *kx, int32_t *ky)   /* on each bass note he squashes (wider, shorter) and springs back a little past, like jelly: scales in thousandths */
{
    uint32_t ph;
    int32_t u;
    *kx = *ky = 1000;
    if (van_song_cur < 0 || now < van_song_t0)
        return;
    if (van_song_cur >= 11) {            /* the long note and the last word: he squashes to his own singing (the bass has stopped), not to the beat */
        if (van_song_cur == 11) {        /* one held note: a slow soft breathing in time with its wobble */
            float s = fm_sinf(6.2831853f * 4.6f * (float)(now - van_sing_onset) * 0.001f);
            *kx = 1000 + (int32_t)(28.0f * s);
            *ky = 1000 - (int32_t)(40.0f * s);
            return;
        }
        if (now < van_sing_onset)
            return;
        ph = now - van_sing_onset;
    } else {
        ph = (now - van_song_t0) % (4u * VAN_UNIT_MS);
    }
    if (ph >= 360u)
        return;
    if (ph < 60u)                        /* squash in, fast */
        u = (int32_t)(ph * 1000u / 60u);
    else if (ph < 210u)                  /* spring back out */
        u = 1000 - (int32_t)((ph - 60u) * 1000u / 150u);
    else                                 /* a small stretch past upright, settling */
        u = -220 + (int32_t)((ph - 210u) * 220u / 150u);
    *kx = 1000 + u * 90 / 1000;
    *ky = 1000 - u * 120 / 1000;
}
static void van_paint(uint32_t pose, int32_t ox, int32_t oy, int32_t num, int32_t den, uint32_t now, uint32_t talking)
{
    uint32_t alt = talking && ((now / 140u) & 1u);
    if (!eo_res_ok())
        return;
    spr_pal = EO_CAST_PAL[2];
    if (van_nightmare(now)) {
        van_devil_init();
        spr_pal = van_devil_pal;
    }
    if (van_mode == VM_BLINK && now - van_blink_t0 > VAN_BLINK_STRAIN0) {   /* the staring contest, straining: his green slowly goes the red of the song's second verse */
        uint32_t el = now - van_blink_t0 - VAN_BLINK_STRAIN0, f = el >= VAN_BLINK_STRAIN ? 1000u : el * 1000u / VAN_BLINK_STRAIN, i;
        static uint16_t bp[16];
        van_devil_init();
        for (i = 0; i < 16u; i++) {
            uint32_t a = EO_CAST_PAL[2][i], d = van_devil_pal[i];
            uint32_t r = (((a >> 11) & 31u) * (1000u - f) + ((d >> 11) & 31u) * f) / 1000u, g = (((a >> 5) & 63u) * (1000u - f) + ((d >> 5) & 63u) * f) / 1000u, b = ((a & 31u) * (1000u - f) + (d & 31u) * f) / 1000u;
            bp[i] = (uint16_t)((r << 11) | (g << 5) | b);
        }
        spr_pal = bp;
    }
    {
        int32_t kx, ky, w0 = EO_CAST_W * num / den, h0 = EO_CAST_H * num / den;
        const void *sp = (pose == P_IDLE || pose == P_LOUNGE || pose == P_FISH) ? (const void *)EO_CASTP(2, pose == P_LOUNGE ? 1u : alt ? 1u : 0u) : (const void *)EO_VANP(pose - P_TALK);
        van_song_squish(now, &kx, &ky);
        spr_jit = 0;
        if (van_mode == VM_BLINK && now - van_blink_t0 > VAN_BLINK_STRAIN0) {   /* and he shivers, the way he does at the end of the song, more and more, like he is holding his eyes open */
            uint32_t el = now - van_blink_t0 - VAN_BLINK_STRAIN0, f = el >= VAN_BLINK_STRAIN ? 1000u : el * 1000u / VAN_BLINK_STRAIN;
            spr_jit = 6 + (int32_t)(f * 26u / 1000u);
            spr_jit_t = (float)now;
        }
        if (van_nightmare(now) && now >= van_song_end[5] + 34u * VAN_UNIT_MS) {     /* from the last line's "potatoes": only Van shivers, and slowly goes flat, running out of air */
            uint32_t el = now - (van_song_end[5] + 34u * VAN_UNIT_MS), full = van_song_end[6] - (van_song_end[5] + 34u * VAN_UNIT_MS);
            int32_t ramp = el < 250u ? (int32_t)(el * 1000u / 250u) : 1000;
            spr_jit = 20 + 10 * ramp / 1000;
            spr_jit_t = (float)now;
            ky -= (int32_t)(el * 70u / (full ? full : 1u));      /* deflating: a little shorter by the end */
            kx += (int32_t)(el * 30u / (full ? full : 1u));
        }
        spr_paint2(cast_px, sp, EO_CAST_W, EO_CAST_H, ox + w0 * (1000 - kx) / 2000, oy + h0 * (1000 - ky) / 1000, num * kx, den * 1000, num * ky, den * 1000);   /* squashed from the feet up, in the middle */
        spr_jit = 0;
    }
}
static uint8_t van_room_ix[240 * 144] PLAT_POOL;   /* the room as palette numbers, so the warps can look any pixel up (34 KB: kept in the big-buffer pool so it does not use the 96 KB of ordinary RAM) */
static uint8_t van_room_ix_ok;
static void van_room_ix_build(void)
{
    uint8_t *to = van_room_ix, *p = van_room_ix + sizeof van_room_ix - EO_RAW_ROOM_RLE, *e = van_room_ix + sizeof van_room_ix;
    if (van_room_ix_ok || !eo_res_ok() || !eo_still(EO_ST_ROOM, p))      /* its colour runs at the end of the room's own buffer ... */
        return;
    while (p < e) {                      /* ... and rolled out from its start: never past the runs still to be read (gen_res.py check_room) */
        uint32_t n = p[1];
        uint8_t v = p[0];
        p += 2;
        while (n--)
            *to++ = v;
    }
    van_room_ix_ok = 1;
}
static float van_atan2f(float y, float x)   /* good to about a third of a degree */
{
    float ax = x < 0.0f ? -x : x, ay = y < 0.0f ? -y : y, mn = ax < ay ? ax : ay, mx = ax < ay ? ay : ax, a, s;
    if (mx < 0.0001f)
        return 0.0f;
    a = mn / mx;
    s = a * a;
    a = ((-0.0464964749f * s + 0.15931422f) * s - 0.327622764f) * s * a + a;
    if (ay > ax)
        a = 1.5707963f - a;
    if (x < 0.0f)
        a = 3.1415927f - a;
    return y < 0.0f ? -a : a;
}
static int32_t van_pp(float v, int32_t len)   /* a position folded back and forth into 0..len-1 (mirrored tiling) */
{
    int32_t i = (int32_t)v, m = 2 * len;
    i %= m;
    if (i < 0)
        i += m;
    return i < len ? i : m - 1 - i;
}
static void van_room_warp(uint32_t mode, uint32_t t, float u, int32_t z, int32_t px, int32_t py)   /* the room bent: 1 a tunnel rushing at his face, 2 the room rolling, 3 the floor stretched out like a mode-7 ground */
{
    const uint16_t *pal = EO_ROOM_PAL;
    int32_t x, y;
    float zf = (float)z / 1000.0f, th = u * (0.25f + 0.3f * fm_sinf((float)t / 900.0f)), cs = fm_sinf(th + 1.5707963f), sn = fm_sinf(th), r0 = 130.0f - 95.0f * u, yh = 144.0f - 110.0f * u, ts = (float)t;
    van_room_ix_build();
    if (!van_room_ix_ok)
        return;
    for (y = 0; y < 144; y++) {
        int32_t dy = y - mv_oy, run = 0, rs = 0, rc = -1;
        if (dy < 0 || dy >= mv_h)
            continue;
        for (x = 0; x <= 240; x++) {
            int32_t c = -1;
            if (x < 240) {
                float wx = ((float)(x + px)) / zf, wy = ((float)(y + py)) / zf;
                if (mode == 1u) {
                    float ddx = (float)x - 120.0f, ddy = (float)y - 66.0f, r = fm_sqrtf(ddx * ddx + ddy * ddy);
                    if (r > r0) {
                        float a = van_atan2f(ddy, ddx);
                        wx = (a + 3.1415927f) * 76.4f;
                        wy = 2600.0f / (r + 6.0f) - ts * 0.03f;
                    }
                } else if (mode == 2u) {
                    float ddx = (float)x - 120.0f, ddy = (float)y - 66.0f, xr = ddx * cs - ddy * sn + 120.0f, yr = ddx * sn + ddy * cs + 66.0f;
                    wx = (xr + (float)px) / zf;
                    wy = (yr + (float)py) / zf;
                } else if (mode == 3u && (float)y > yh) {
                    float k = 28.0f / ((float)y - yh + 3.0f);
                    wx = 120.0f + ((float)x - 120.0f) * k;
                    wy = ts * 0.02f + 150.0f * k;
                }
                c = van_room_ix[van_pp(wy, 144) * 240 + van_pp(wx, 240)];
                c = c ? (int32_t)pal[c] : (int32_t)C_BLACK;
            }
            if (x == 0) {
                rs = 0;
                rc = c;
                run = 1;
                continue;
            }
            if (c == rc && x < 240) {
                run++;
                continue;
            }
            cv_rect(rs, dy, run, 1, (uint16_t)rc);
            rs = x;
            rc = c;
            run = 1;
        }
    }
}
static void van_eye_spirals(uint32_t t, int32_t z, int32_t sx, int32_t sy)   /* a slow spiral over each eye that wakes up, turns, and spins faster the longer it goes */
{
    int32_t side, n;
    float u = t < 8000u ? 0.0f : (float)(t - 8000u) / 16000.0f, ph = (float)t * (0.002f + 0.006f * u * u), rad = (11.0f + 8.0f * u) * (float)z / 2100.0f;
    if (u > 1.0f)
        u = 1.0f;
    for (side = 0; side < 2; side++) {
        int32_t cx = sx + (side ? 31 : -31) * z / 3400, cy = sy;
        for (n = 0; n < 2; n++) {
            float th;
            for (th = 0.0f; th < 18.0f; th += 0.07f) {
                float r = th * rad / 18.0f, a = th + ph + (float)n * 3.1415927f;
                int32_t x = cx + (int32_t)(r * fm_sinf(a + 1.5707963f)), y = cy + (int32_t)(r * fm_sinf(a)), w = 2, xx, yy;
                for (yy = y; yy < y + w; yy++) {
                    int32_t py = yy - mv_oy;
                    if (yy < 0 || yy >= 144 || py < 0 || py >= mv_h)
                        continue;
                    for (xx = x; xx < x + w; xx++)
                        if (xx >= 0 && xx < 240)
                            cv_rect(xx, py, 1, 1, n ? EO_RGB(250, 250, 250) : EO_RGB(30, 20, 50));
                }
            }
        }
    }
}
static void van_meow_sleep(uint32_t t)   /* she is at 2x, curled on her cushion; only her body (the round of her back and belly, a little above the tail) swells on each breath in and settles on the breath out; the head, headphones and bed stay put */
{
    float br = 0.5f - 0.5f * fm_sinf(6.2831853f * (float)t / 3200.0f + 1.5707963f);   /* 0 .. 1 .. 0 every 3.2 seconds */
    int32_t x, y, ox = 24, oy = 2;
    mrect(0, 0, 240, 144, EO_RGB(12, 16, 38));
    if (!eo_res_ok())
        return;
    spr_pal = EO_CAST_PAL[10];
    const void *mx0 = EO_MEOWXP(0);       /* (unpacked once, not for each pixel) */
    for (y = 0; y < 144; y++) {
        int32_t py = y - mv_oy, run = 0, rs = 0, rc = -1;
        float fy = ((float)(y - oy)) * 0.5f;
        if (py < 0 || py >= mv_h || y < oy || fy >= (float)EO_CAST_H)
            continue;
        for (x = 0; x <= 240; x++) {
            int32_t c = -1;
            if (x < 240 && x >= ox) {
                float fx = ((float)(x - ox)) * 0.5f, sx = fx, sy = fy, ex = (fx - 68.0f) / 14.0f, ey = (fy - 37.0f) / 12.0f, r2 = ex * ex + ey * ey;
                if (r2 < 1.0f) {
                    float k = 1.0f + 0.13f * br * (1.0f - r2);
                    sx = 68.0f + (fx - 68.0f) / k;
                    sy = 37.0f + (fy - 37.0f) / k;
                }
                if (sx >= 0.0f && (int32_t)sx < (int32_t)EO_CAST_W && sy >= 0.0f && (int32_t)sy < (int32_t)EO_CAST_H)
                    c = cast_px(mx0, (int32_t)sx, (int32_t)sy);
                if (c >= 0) {                /* the dark room: everything pulled down and washed blue, like she is in another room with the lights off */
                    uint32_t q = (uint32_t)c, rr = ((q >> 11) & 31u) * 255u / 31u, gg = ((q >> 5) & 63u) * 255u / 63u, bb = (q & 31u) * 255u / 31u;
                    rr = rr * 40u / 100u + 8u;
                    gg = gg * 50u / 100u + 16u;
                    bb = bb * 70u / 100u + 56u;
                    c = (int32_t)EO_RGB(rr > 255u ? 255u : rr, gg > 255u ? 255u : gg, bb > 255u ? 255u : bb);
                }
            }
            if (x == 0) {
                rs = 0;
                rc = c;
                run = 1;
                continue;
            }
            if (c == rc && x < 240) {
                run++;
                continue;
            }
            if (rc >= 0)
                cv_rect(rs, py, run, 1, (uint16_t)rc);
            rs = x;
            rc = c;
            run = 1;
        }
    }
}
static uint32_t van_hash(uint32_t n)
{
    n ^= n >> 15;
    n *= 0x2C1B3C6Du;
    n ^= n >> 12;
    n *= 0x297A2D39u;
    n ^= n >> 15;
    return n;
}
static void van_speedlines(uint32_t t, float u)   /* anime speed lines from every edge in towards his face, half see-through, redrawn a dozen times a second so they flicker */
{
    int32_t n;
    uint32_t step = t / 80u;
    for (n = 0; n < 44; n++) {
        uint32_t h = van_hash(step * 64u + (uint32_t)n);
        float a = 6.2831853f * ((float)n + (float)(h & 255u) / 512.0f) / 44.0f, ca = fm_sinf(a + 1.5707963f), sa = fm_sinf(a);
        float r0 = 165.0f - 75.0f * u - (float)((h >> 8) & 31u), r;
        for (r = r0; r < 190.0f; r += 1.0f) {
            int32_t x = 120 + (int32_t)(ca * r), y = 66 + (int32_t)(sa * r), w = 1 + (int32_t)((r - r0) / 22.0f), xx, yy;
            for (yy = y; yy < y + w; yy++) {
                int32_t py = yy - mv_oy;
                uint16_t *row;
                if (yy < 0 || yy >= 144 || py < 0 || py >= mv_h)
                    continue;
                row = &cv_px[(uint32_t)(py + cv_oy) * cv_w];
                for (xx = x; xx < x + w; xx++) {
                    uint32_t bg, rr, gg, bb;
                    if (xx < 0 || xx >= 240)
                        continue;
                    bg = swap16(row[xx]);
                    rr = ((bg >> 11) & 31u) * 255u / 31u;
                    gg = ((bg >> 5) & 63u) * 255u / 63u;
                    bb = (bg & 31u) * 255u / 31u;
                    rr += (240u - rr) * 170u / 255u;
                    gg += (244u - gg) * 170u / 255u;
                    bb += (255u - bb) * 170u / 255u;
                    row[xx] = swap16((uint32_t)(EO_RGB(rr, gg, bb)));
                }
            }
        }
    }
}
static void van_fisheye(uint32_t now)   /* his face through a fish-eye lens: the middle bulges out and the edges curl away (sprite at 4x, bulged up to about 6x in the middle) */
{
    const void *sp;
    int32_t x, y, ox = -68 + (int32_t)((now / 700u) & 1u), oy = -34;
    if (!eo_res_ok())
        return;
    spr_pal = EO_CAST_PAL[2];
    sp = (const void *)EO_CASTP(2, 0);
    for (y = 0; y < 144; y++) {
        int32_t py = y - mv_oy, run = 0, rs = 0, rc = -1;
        float fy = ((float)y - 72.0f) / 72.0f;
        if (py < 0 || py >= mv_h)
            continue;
        for (x = 0; x <= 240; x++) {
            int32_t c = -1;
            if (x < 240) {
                float fx = ((float)x - 120.0f) / 120.0f, r2 = fx * fx + fy * fy, g = r2 >= 1.0f ? 1.0f : 0.5f + 0.5f * r2;
                int32_t sx = (int32_t)(((120.0f + ((float)x - 120.0f) * g) - (float)ox) / 4.0f), sy = (int32_t)(((72.0f + ((float)y - 72.0f) * g) - (float)oy) / 4.0f);
                if (sx >= 0 && sx < (int32_t)EO_CAST_W && sy >= 0 && sy < (int32_t)EO_CAST_H)
                    c = cast_px(sp, sx, sy);
            }
            if (x == 0) {
                rs = 0;
                rc = c;
                run = 1;
                continue;
            }
            if (c == rc && x < 240) {
                run++;
                continue;
            }
            if (rc >= 0)
                cv_rect(rs, py, run, 1, (uint16_t)rc);
            rs = x;
            rc = c;
            run = 1;
        }
    }
}
static void van_tape_txt(int32_t x, int32_t y, const char *str, int32_t xmax)   /* fine print on the tape: 3 by 5 letters in blocks of 3, only where the tape has come out as far as the letter */
{
    static const char *const G[] = {          /* T H E R O B A Y S U N . */
        "ooo.o..o..o..o.", "o.oo.ooo.oo.o.o.o", "ooo", 0};
    static const struct { char c; const char *g; } F[] = {
        {'T', "ooo.o..o..o..o."}, {'H', "o.oo.ooooo.oo.o"}, {'E', "oooo..oo.o..ooo"}, {'R', "oo.o.ooo.o.oo.o"}, {'O', "oooo.oo.oo.oooo"}, {'B', "oo.o.ooo.o.ooo."}, {'A', ".o.o.ooooo.oo.o"}, {'Y', "o.oo.o.o..o..o."}, {'S', ".ooo...o...ooo."}, {'U', "o.oo.oo.oo.oooo"}, {'N', "o.oooooooo.oo.o"}, {'.', ".............o."}};
    (void)G;
    for (; *str; str++) {
        uint32_t k;
        if (*str != ' ')
            for (k = 0; k < sizeof F / sizeof F[0]; k++)
                if (F[k].c == *str && x + 9 <= xmax) {
                    int32_t r, c;
                    for (r = 0; r < 5; r++)
                        for (c = 0; c < 3; c++)
                            if (F[k].g[r * 3 + c] == 'o')
                                mrect(x + c * 3, y + r * 3, 3, 3, EO_RGB(40, 30, 10));
                }
        x += *str == ' ' ? 6 : 12;
    }
}
static void van_hand(int32_t ex, int32_t ty, uint32_t t)   /* his hand comes up from the bottom of the picture, grips the hook and pulls the tape across; built from blocks of 4 like the rest of him */
{
    static const char *const H[] = {"..oo.oo.oo..", ".oggoggoggo.", ".oggoggoggo.", "oggggggggggo", "ogghgggggggo", ".oggggggggo.", "..oghggggo.."};
    uint16_t cl[4] = {0, EO_RGB(30, 48, 16), EO_RGB(131, 190, 74), EO_RGB(168, 218, 104)};
    int32_t hx = (ex - 28) & ~3, hy = ty + 40 + (int32_t)(((t / 200u) & 1u) * 4u), r, c, rise = t < 2100u ? (int32_t)((2100u - t) / 10u) & ~3 : 0;
    for (r = 0; r < 12; r++) {
        const char *row = H[r < 6 ? r : 6];
        for (c = 0; c < 12; c++) {
            char ch = row[c];
            if (ch != '.')
                mrect(hx + c * 4, hy + r * 4 + rise, 4, 4, cl[ch == 'o' ? 1 : ch == 'h' ? 3 : 2]);
        }
    }
}
static void van_room(int32_t num, int32_t den, int32_t px, int32_t py)   /* the room, punched in: scale num/den, window starts at px,py */
{
    int32_t y;
    const uint16_t *pal = EO_ROOM_PAL;
    if (!eo_res_ok())
        return;
    van_room_ix_build();                 /* (once: it stays unpacked while his game is open) */
    if (!van_room_ix_ok)
        return;
    for (y = 0; y < 144; y++) {
        int32_t sy = (y + py) * den / num, dy = y - mv_oy, x = 0;
        const uint8_t *p;
        if (dy < 0 || dy >= mv_h || sy < 0 || sy >= (int32_t)EO_ROOM_ROWS)
            continue;
        p = van_room_ix + sy * 240;
        while (x < 240) {
            int32_t n = 1;
            while (x + n < 240 && p[x + n] == p[x])
                n++;
            if (p[x]) {
                int32_t x0 = x * num / den - px, x1 = (x + n) * num / den - px;
                if (x1 > 240)
                    x1 = 240;
                if (x0 < 0)
                    x0 = 0;
                if (x1 > x0)
                    cv_rect(x0, dy, x1 - x0, 1, pal[p[x]]);
            }
            x += n;
        }
    }
}
static void van_chip_row(uint32_t now)
{
    uint32_t i, n = van_q_n;
    int32_t w = n ? (232 - (int32_t)(n - 1u) * 4) / (int32_t)n : 0;
    for (i = 0; i < n; i++) {
        int32_t x = 4 + (int32_t)i * (w + 4), tw;
        uint16_t bg = EO_RGB(30, 30, 50), fg = C_WHITE, ed = EO_RGB(120, 120, 160);
        if (van_chips == 3u) {
            if (i == van_q_pick) {
                bg = EO_RGB(100, 40, 40);
                ed = EO_RGB(220, 120, 120);
            }
        } else if (van_chips == 2u) {
            if (i == van_q_right) {
                bg = EO_RGB(30, 110, 60);
                ed = EO_RGB(120, 230, 150);
            } else if (i == van_q_pick) {
                bg = EO_RGB(100, 40, 40);
                ed = EO_RGB(220, 120, 120);
            }
        } else if (((now / 500u) & 1u) && van_mode == VM_ASK && seq_on) {
            ed = EO_RGB(200, 200, 230);
        }
        mrect(x, 114, w, 28, ed);
        mrect(x + 1, 115, w - 2, 26, bg);
        tw = text_w(&FONT_S, van_lbl[i]);
        if (tw > w - 6)
            tw = text_w(&FONT_XS, van_lbl[i]);
        if (text_w(&FONT_XS, van_lbl[i]) > w - 6) {   /* too long even small: two lines, split at the space nearest the middle */
            static char l1[24], l2[24];
            const char *t = van_lbl[i];
            uint32_t len = 0, sp = 0, k, best = 99;
            while (t[len] && len < 40u)
                len++;
            for (k = 0; k < len; k++)
                if (t[k] == ' ' && (k * 2u > len ? k * 2u - len : len - k * 2u) < best) {
                    best = k * 2u > len ? k * 2u - len : len - k * 2u;
                    sp = k;
                }
            for (k = 0; k < sp && k < 22u; k++)
                l1[k] = t[k];
            l1[k] = 0;
            for (k = 0; t[sp + 1u + k] && k < 22u; k++)
                l2[k] = t[sp + 1u + k];
            l2[k] = 0;
            mtext(x + (w - text_w(&FONT_XS, l1)) / 2, 117, &FONT_XS, l1, fg);
            mtext(x + (w - text_w(&FONT_XS, l2)) / 2, 128, &FONT_XS, l2, fg);
            continue;
        }
        mtext(x + (w - tw) / 2, 120, tw > w - 6 || text_w(&FONT_S, van_lbl[i]) > w - 6 ? &FONT_XS : &FONT_S, van_lbl[i], fg);
    }
}
static void van_lens(int32_t fx, int32_t fy, int32_t R, int32_t sc, int32_t blk, int32_t m, int32_t dim, int32_t dark, int32_t clip);
static void van_tv_curve(int32_t x0, int32_t y0, int32_t w, int32_t h, int32_t amt)   /* the glass is a little round: every row is a little wider in the middle of the picture than at the top and bottom (amt in thousandths) */
{
    static uint16_t tmp[240];
    int32_t y, x, cx = x0 + w / 2;
    for (y = y0; y < y0 + h; y++) {
        int32_t py = y - mv_oy, d = (2 * (y - y0 - h / 2)) * 1000 / h, a;
        uint16_t *row;
        if (py < 0 || py >= mv_h)
            continue;
        row = &cv_px[(uint32_t)(py + cv_oy) * cv_w];
        a = amt * (1000 - d * d / 1000) / 1000;
        for (x = x0; x < x0 + w; x++) {
            int32_t sx = cx + (x - cx) * (1000 - a) / 1000;
            tmp[x] = row[sx < x0 ? x0 : sx >= x0 + w ? x0 + w - 1 : sx];
        }
        for (x = x0; x < x0 + w; x++)
            row[x] = tmp[x];
    }
}
static void van_tv_glare(int32_t x0, int32_t y0)   /* light on the glass in one (the top left) corner: a soft glow, blended over what is there */
{
    int32_t x, y;
    for (y = 0; y < 60; y++) {
        int32_t py = y0 + y - mv_oy;
        uint16_t *row;
        if (py < 0 || py >= mv_h)
            continue;
        row = &cv_px[(uint32_t)(py + cv_oy) * cv_w];
        for (x = 0; x < 70; x++) {
            int32_t dx = x - 4, dy = y - 4;
            float d = fm_sqrtf((float)(dx * dx + dy * dy));
            float a = d < 60.0f ? 0.26f * (1.0f - d / 60.0f) * (1.0f - d / 60.0f) + 0.06f * (1.0f - d / 60.0f) : 0.0f;   /* a soft glow that falls off smoothly */
            uint32_t bg, r, g, b, ai;
            if (a <= 0.01f)
                continue;
            ai = (uint32_t)(a * 255.0f);
            bg = swap16(row[x0 + x]);
            r = ((bg >> 11) & 31u) * 255u / 31u;
            g = ((bg >> 5) & 63u) * 255u / 63u;
            b = (bg & 31u) * 255u / 31u;
            r += (235u - r) * ai / 255u;
            g += (245u - g) * ai / 255u;
            b += (255u - b) * ai / 255u;
            row[x0 + x] = swap16((uint32_t)(EO_RGB(r, g, b)));
        }
    }
}
static void van_tv_reflect(uint32_t now, int32_t x0, int32_t y0, int32_t w, int32_t h, int32_t cx, int32_t cy, int32_t sc0, int32_t R, int32_t blend)   /* his face in the glass, screen-blended over whatever is there (blend in percent of his own light), bulged by the lens and breathing */
{
    float br = fm_sinf((float)(now % 10472u) * 0.0006f);
    int32_t sc = sc0 + (int32_t)((float)sc0 * 0.03f * br), fw = 68 * sc / 100, fh = 66 * sc / 100, ox = cx - fw / 2, oy = cy - fh * 4 / 10, R2 = R * R, x, y;
    if (!eo_res_ok())
        return;
    spr_pal = EO_CAST_PAL[2];
    const void *vn0 = EO_VANP(0);         /* (unpacked once, not for each pixel) */
    for (y = y0; y < y0 + h; y++) {
        int32_t py = y - mv_oy;
        uint16_t *row;
        if (py < 0 || py >= mv_h)
            continue;
        row = &cv_px[(uint32_t)(py + cv_oy) * cv_w];
        for (x = x0; x < x0 + w; x++) {
            int32_t dx = x - cx, dy = y - cy, r2 = dx * dx + dy * dy, k = r2 < R2 ? 300 + 700 * r2 / R2 : 1000, lx = cx + dx * k / 1000 - ox, ly = cy + dy * k / 1000 - oy, c;
            uint32_t bg, fr, fg, fb, r, g, b;
            if (lx < 0 || ly < 0 || lx * 68 / fw >= 68 || ly * 66 / fh >= 66)
                continue;
            c = cast_px(vn0, 95 - (14 + lx * 68 / fw), ly * 66 / fh);
            if (c < 0)
                continue;
            fr = (((uint32_t)c >> 11) & 31u) * 255u / 31u * (uint32_t)blend / 100u;
            fg = (((uint32_t)c >> 5) & 63u) * 255u / 63u * (uint32_t)blend / 100u;
            fb = ((uint32_t)c & 31u) * 255u / 31u * (uint32_t)blend / 100u;
            bg = swap16(row[x]);
            r = ((bg >> 11) & 31u) * 255u / 31u;
            g = ((bg >> 5) & 63u) * 255u / 63u;
            b = (bg & 31u) * 255u / 31u;
            r = 255u - (255u - r) * (255u - fr) / 255u;
            g = 255u - (255u - g) * (255u - fg) / 255u;
            b = 255u - (255u - b) * (255u - fb) / 255u;
            row[x] = swap16((uint32_t)(EO_RGB(r, g, b)));
        }
    }
}
static void van_tv_vignette(int32_t x0, int32_t y0, int32_t w, int32_t h, int32_t amt)   /* the glass darkens toward its edges (amt in percent at the corners), so it reads as round */
{
    int32_t x, y;
    for (y = y0; y < y0 + h; y++) {
        int32_t py = y - mv_oy, ey = (2 * (y - y0) - h) * 1000 / h;
        uint16_t *row;
        if (py < 0 || py >= mv_h)
            continue;
        row = &cv_px[(uint32_t)(py + cv_oy) * cv_w];
        for (x = x0; x < x0 + w; x++) {
            int32_t ex = (2 * (x - x0) - w) * 1000 / w, r2 = (ex * ex + ey * ey) / 1000, f = 1000 - amt * 10 * r2 / 2000;   /* r2 reaches 2000 at a corner */
            uint32_t bg = swap16(row[x]), r = ((bg >> 11) & 31u) * 255u / 31u, g = ((bg >> 5) & 63u) * 255u / 63u, b = (bg & 31u) * 255u / 31u;
            if (f > 1000)
                f = 1000;
            row[x] = swap16((uint32_t)(EO_RGB(r * (uint32_t)f / 1000u, g * (uint32_t)f / 1000u, b * (uint32_t)f / 1000u)));
        }
    }
}
static int32_t tv_static_lit = 18;       /* percent of the static's blocks that are lit */
static int32_t tv_kmin = 450;            /* the TV glass lens's strength at its centre (450 = the static shot; lower bulges more) */
static int32_t van_lens_px(int32_t fx, int32_t fy, int32_t R, int32_t sc, int32_t x, int32_t y);
/* The TV's glass, pixel by pixel (the approved preview): the dark glass (18, 24, 36), his face in it as 55% of his own light (screen blend), his face bulged by a lens
 * (a fisheye, strongest in the middle), a dimmer scanline on every even row, then the static (5 px blocks, 18% of them lit, grey 30 to 90, never darkening anything,
 * so it shows on his skin too) and a roll bar. He sways a little and breathes (his size changes). Drawn as runs of one colour along each row. */
static void van_tv_glass(uint32_t now, int32_t fy, uint32_t f, int32_t sc0, int32_t R, int32_t blend, int32_t flags)   /* flags: 1 the static, 2 the roll bar */
{
    uint32_t tm = now - van_hum_t0;
    int32_t fx = 120 + (int32_t)(4.0f * fm_sinf((float)(tm % 12566u) * 0.0005f)), sc = sc0 + (int32_t)((float)sc0 * 0.03f * fm_sinf((float)(tm % 10472u) * 0.0006f));
    int32_t w = 68 * sc / 100, h = 66 * sc / 100, ox = fx - w / 2, oy = fy - h * 4 / 10, R2 = R * R, bar = (int32_t)((tm * 140u / 1000u) % 300u) - 30, x, y;
    int32_t face = eo_res_ok();
    if (face)
        spr_pal = EO_CAST_PAL[2];
    const void *vn0b = EO_VANP(0);        /* (unpacked once, not for each pixel) */
    for (y = 0; y < 240; y++) {
        int32_t runx = 0;
        uint32_t runc = 0xFFFFFFFFu;
        if (y < mv_oy || y >= mv_oy + mv_h)
            continue;
        for (x = 0; x <= 240; x++) {
            uint32_t col = 0;
            if (x < 240) {
                uint32_t r = 18, g = 24, b = 36, h5;
                int32_t c = -1;
                if (face) {
                    int32_t dx = x - fx, dy = y - fy, r2 = dx * dx + dy * dy, k = r2 < R2 ? tv_kmin + (1000 - tv_kmin) * r2 / R2 : 1000;
                    int32_t lx = fx + dx * k / 1000 - ox, ly = fy + dy * k / 1000 - oy;
                    if (lx >= 0 && ly >= 0 && lx * 68 / w < 68 && ly * 66 / h < 66)
                        c = cast_px(vn0b, 95 - (14 + lx * 68 / w), ly * 66 / h);
                }
                if (c >= 0) {
                    uint32_t cr = (((uint32_t)c >> 11) & 31u) * 255u / 31u * (uint32_t)blend / 100u, cg = (((uint32_t)c >> 5) & 63u) * 255u / 63u * (uint32_t)blend / 100u, cb = ((uint32_t)c & 31u) * 255u / 31u * (uint32_t)blend / 100u;
                    r = 255u - (255u - 18u) * (255u - cr) / 255u;
                    g = 255u - (255u - 24u) * (255u - cg) / 255u;
                    b = 255u - (255u - 36u) * (255u - cb) / 255u;
                }
                if (!(y & 1)) {          /* the scanlines */
                    r = r * 80u / 100u;
                    g = g * 80u / 100u;
                    b = b * 80u / 100u;
                }
                h5 = ((((uint32_t)(x / 5) * 73856093u) ^ ((uint32_t)(y / 5) * 19349663u) ^ (f * 83492791u)) * 2654435761u);
                if ((flags & 1) && (h5 >> 8) % 100u >= (uint32_t)(100 - tv_static_lit)) {       /* a lit static block: grey, only ever lighter than what is there */
                    uint32_t n = 30u + ((h5 >> 24) & 255u) * 60u / 255u;
                    r = r > n ? r : n;
                    g = g > n ? g : n;
                    b = b > n ? b : n;
                }
                if ((flags & 2) && y >= bar && y < bar + 3) {      /* the roll bar */
                    r = r > 60u ? r : 60u;
                    g = g > 70u ? g : 70u;
                    b = b > 90u ? b : 90u;
                }
                col = EO_RGB(r, g, b);
            }
            if (col != runc) {
                if (runc != 0xFFFFFFFFu && x > runx)
                    mrect(runx, y, x - runx, 1, (uint16_t)runc);
                runx = x;
                runc = col;
            }
        }
    }
}
static void van_hum_scene(uint32_t now)   /* the TV's glass: white noise with Van's face showing through it, like a reflection */
{
    uint32_t i;
    int32_t f = (int32_t)(now / 60u), fyv = van_mode == VM_HUM ? 112 : 66;     /* under the cards the glass is only the top of the screen: his face sits higher */
    if (!van_tint[1]) {                  /* Van's colours washed toward the screen's blue, once */
        for (i = 1; i < 16u && eo_res_ok(); i++) {
            uint32_t c = EO_CAST_PAL[2][i], r = (c >> 11) & 31u, g = (c >> 5) & 63u, b = c & 31u;
            r = r * 6u / 10u;
            g = g * 7u / 10u + 6u;
            b = b * 8u / 10u + 10u;
            van_tint[i] = (uint16_t)((r << 11) | ((g > 63u ? 63u : g) << 5) | (b > 31u ? 31u : b));
        }
    }
    van_tv_glass(now, fyv, (uint32_t)f, 500, 150, 55, 3);
    for (i = 0; i < 26u; i++) {          /* the rounded corners of the glass */
        int32_t w = 0;
        while ((26 - w) * (26 - w) + (26 - (int32_t)i) * (26 - (int32_t)i) > 26 * 26 && w < 26)
            w++;
        mrect(0, (int32_t)i, w, 1, EO_RGB(8, 8, 12));
        mrect(240 - w, (int32_t)i, w, 1, EO_RGB(8, 8, 12));
        mrect(0, 239 - (int32_t)i, w, 1, EO_RGB(8, 8, 12));
        mrect(240 - w, 239 - (int32_t)i, w, 1, EO_RGB(8, 8, 12));
    }
}

static int32_t van_ghost_px(const void *s, int32_t x, int32_t y)    /* Van's face as a see-through reflection: every other pixel, washed pale */
{
    int32_t c = van_tint_px(s, x, y);
    if (c < 0 || ((x + y) & 1))
        return -1;
    return (int32_t)(uint16_t)((((uint32_t)c >> 1) & 0x7BEFu) + 0x2104u * 3u);
}
static int32_t van_glass_px(const void *s, int32_t x, int32_t y)   /* the static gag's face (solid, tinted) but dimmed, with scanlines: for the 10-ISH glass */
{
    int32_t c = van_tint_px(s, x, y);
    uint32_t k = (y & 1) ? 2u : 3u, r, g, b;      /* every other row darker: the scanlines */
    if (c < 0)
        return -1;
    r = (((uint32_t)c >> 11) & 31u) * k / 8u + 1u;
    g = (((uint32_t)c >> 5) & 63u) * k / 8u + 3u;
    b = ((uint32_t)c & 31u) * k / 8u + 2u;
    return (int32_t)(uint16_t)((r << 11) | (g << 5) | b);
}
static void van_tint_init(void)
{
    uint32_t i;
    if (van_tint[1] || !eo_res_ok())
        return;
    for (i = 1; i < 16u; i++) {
        uint32_t c = EO_CAST_PAL[2][i], r = (c >> 11) & 31u, g = (c >> 5) & 63u, b = c & 31u;
        r = r * 6u / 10u;
        g = g * 7u / 10u + 6u;
        b = b * 8u / 10u + 10u;
        van_tint[i] = (uint16_t)((r << 11) | ((g > 63u ? 63u : g) << 5) | (b > 31u ? 31u : b));
    }
}
/* Van's face as a reflection in a curved glass: he is close, so the middle of his face is blown up (a fisheye) and it eases to normal at the lens edge.
 * (fx, fy) the face centre, R the lens radius, sc his size in tenths, blk the block size in pixels, m: draw one block in m (1 solid, 2 checker, 3 sparse, so you see through),
 * dim: brightness in eighths, dark: 1 = his dark lines let no light through (skipped), clip: 1 = only inside the fish bowl's round, mx/my the bowl's centre-offset */
static int32_t van_lens_px(int32_t fx, int32_t fy, int32_t R, int32_t sc, int32_t x, int32_t y)   /* the face's colour seen at the screen point (x, y) through the lens, or -1 */
{
    int32_t dx = x - fx, dy = y - fy, r2 = dx * dx + dy * dy, k = 1000, sx, sy, X, Y, R2 = R * R;
    if (r2 < R2)
        k = fz_kmin + (1000 - fz_kmin) * r2 / R2;         /* strongest magnification at the centre, easing to none at the lens edge */
    X = fx + dx * k / 1000 - (fx - 34 * sc / 10);        /* in his picture, in screen pixels from its left */
    Y = fy + dy * k / 1000 - (fy - 264 * sc / 100);
    if (X < 0 || Y < 0)
        return -1;
    sx = X * 10 / sc;
    sy = Y * 10 / sc;
    if (sx >= 68 || sy >= 66)
        return -1;
    return cast_px(EO_VANP(0), 95 - (sx + 14), sy);    /* mirrored: a reflection */
}
static void van_lens(int32_t fx, int32_t fy, int32_t R, int32_t sc, int32_t blk, int32_t m, int32_t dim, int32_t dark, int32_t clip)
{
    int32_t x, y, bh = dark == 2 ? 2 : blk;     /* dark 2: the old TV's glass: his light added to the dark screen, in scanlines */
    if (!eo_res_ok())
        return;
    spr_pal = EO_CAST_PAL[2];
    for (y = 0; y < 240; y += bh) {
        if (y + bh <= mv_oy || y >= mv_oy + mv_h)
            continue;
        for (x = 0; x < 240; x += blk) {
            int32_t c;
            if (((x / blk + y / bh) % m) != 0 && dark != 2)
                continue;
            if (clip) {
                int32_t ex = x - fz_cx, ey = y - fz_cy, rx = 26 * fz_s * fz_zoom / 1000, ry = 22 * fz_s * fz_zoom / 1000;
                if (ex * ex * ry * ry + ey * ey * rx * rx >= rx * rx * ry * ry)    /* only inside the bowl's round */
                    continue;
            }
            c = van_lens_px(fx, fy, R, sc, x, y);
            if (c < 0 || (dark == 1 && ((c >> 5) & 63) < 16))     /* dark lines let no light through */
                continue;
            if (dark == 2) {             /* screen blend over the glass (18, 24, 36), 55% of his light, every other row a little dimmer */
                uint32_t r = (((uint32_t)c >> 11) & 31u) * 255u / 31u * 55u / 100u, g = (((uint32_t)c >> 5) & 63u) * 255u / 63u * 55u / 100u, b = ((uint32_t)c & 31u) * 255u / 31u * 55u / 100u;
                uint32_t k = ((y / bh) & 1) ? 80u : 100u;
                r = (255u - (255u - 18u) * (255u - r) / 255u) * k / 100u;
                g = (255u - (255u - 24u) * (255u - g) / 255u) * k / 100u;
                b = (255u - (255u - 36u) * (255u - b) / 255u) * k / 100u;
                mrect(x, y, blk, bh, EO_RGB(r, g, b));
                continue;
            }
            if (dim < 8)
                c = (int32_t)((((uint32_t)c >> 11) & 31u) * (uint32_t)dim / 8u << 11 | ((((uint32_t)c >> 5) & 63u) * (uint32_t)dim / 8u) << 5 | (((uint32_t)c & 31u) * (uint32_t)dim / 8u));
            mrect(x, y, blk, blk, (uint16_t)c);
        }
    }
}
static void van_fish_reflect(uint32_t now)   /* Van at the bowl: his face, fisheyed by the round glass, blended softly over Simone~ (she stays the main picture) */
{
    int32_t zs = fz_s * fz_zoom, x, y;
    int32_t fx = fz_cx - 13 * zs / 1000 + (int32_t)((now / 90u) % 20u > 10u ? 1 : 0) * 2, fy = fz_cy - 7 * zs / 1000;
    int32_t zr = 1000 + (fz_zoom - 1000) * 40 / 100, und = (int32_t)((float)fz_und * fm_sinf((float)(now - van_fish_t0) * 0.0021f)), zq = zr * (1000 + und) / 1000;
    int32_t R = 26 * fz_s * zq * 95 / 100000, sc = 27 * fz_s * zq / 4000, R2 = R * R;    /* his face: its own size (it comes in less steeply than the bowl) and it breathes closer and further */
    int32_t rx = 26 * zs / 1000, ry = 22 * zs / 1000, base = 40 + 45 * (fz_zoom - 1000) / 1500;
    if (base < 40)
        base = 40;
    if (!eo_res_ok())
        return;
    spr_pal = EO_CAST_PAL[2];
    for (y = 0; y < 240; y++) {
        int32_t py = y - mv_oy;
        uint16_t *row;
        if (py < 0 || py >= mv_h)
            continue;
        row = &cv_px[(uint32_t)(py + cv_oy) * cv_w];
        for (x = 0; x < 240; x++) {
            int32_t ex = x - fz_cx, ey = y - fz_cy, dx = x - fx, dy = y - fy, r2 = dx * dx + dy * dy, c, a;
            uint32_t bg, r, g, b;
            if ((float)ex * (float)ex / ((float)rx * (float)rx) + (float)ey * (float)ey / ((float)ry * (float)ry) >= 1.0f)    /* only inside the bowl's round (in floats: the squares overflow when we are zoomed in) */
                continue;
            c = van_lens_px(fx, fy, R, sc, x, y);
            if (c < 0)
                continue;
            {   /* his dark outline (and its grey-blue edge pixels) is left out so Simone~'s outline stays clean and no flecks land on the shine */
                int32_t cr = ((c >> 11) & 31) * 255 / 31, cg = ((c >> 5) & 63) * 255 / 63, cb = (c & 31) * 255 / 31, cm = cr > cg ? cr : cg;
                cm = cb > cm ? cb : cm;
                if (cm < 120)
                    continue;
            }
            a = r2 < R2 ? base : 0;                  /* Van in the middle: 60% at the start of the pull-out, easing to 40% ... */
            a = a * (R2 * 2 - (r2 < R2 ? r2 : R2)) / (R2 * 2);    /* ... fading to about half of that at the lens edge */
            if (a <= 0)
                continue;
            bg = swap16(row[x]);
            {   /* the glass's whitish shine stays on top of him: where what is underneath is near white, he is let through less (120 and under: not at all, 170 and up: fully) */
                int32_t lo = (int32_t)(((bg >> 11) & 31u) * 255u / 31u), mg = (int32_t)(((bg >> 5) & 63u) * 255u / 63u), mb = (int32_t)((bg & 31u) * 255u / 31u), wh;
                lo = mg < lo ? mg : lo;
                lo = mb < lo ? mb : lo;
                wh = lo <= 120 ? 0 : lo >= 170 ? 100 : (lo - 120) * 100 / 50;
                a = a * (100 - wh) / 100;
                if (a <= 0)
                    continue;
            }
            r = ((((uint32_t)c >> 11) & 31u) * (uint32_t)a + ((bg >> 11) & 31u) * (uint32_t)(100 - a)) / 100u;
            g = ((((uint32_t)c >> 5) & 63u) * (uint32_t)a + ((bg >> 5) & 63u) * (uint32_t)(100 - a)) / 100u;
            b = (((uint32_t)c & 31u) * (uint32_t)a + (bg & 31u) * (uint32_t)(100 - a)) / 100u;
            row[x] = swap16((r << 11) | (g << 5) | b);
        }
    }
}
static void van_fish_scene(uint32_t now)   /* the room behind (soft, out of focus), then Simon~'s bowl right up close, bubbles inside it, Van's face on the glass */
{
    uint32_t i, t = now - van_fish_t0;
    int32_t y, cx = fz_cx, cy = fz_cy, zs = fz_s * fz_zoom, rx = 26 * zs / 1000, ry = 22 * zs / 1000, zm = fz_zoom;
    for (y = 0; y < 240; y += 8)         /* a dim wall and a sill */
        mrect(0, y, 240, 8, EO_RGB(46 + (uint32_t)y / 14u, 56 + (uint32_t)y / 16u, 80 + (uint32_t)y / 18u));
    mrect(150, 18, 76, 92, EO_RGB(120, 150, 185));     /* the window, a soft glow */
    mrect(0, cy + 82 * zm / 1000, 240, 240, EO_RGB(86, 62, 48));
    mrect(0, cy + 78 * zm / 1000, 240, 6, EO_RGB(120, 90, 66));
    mdisc(cx, cy + 110 * zm / 1000, 70 * zm / 1000, EO_RGB(50, 38, 32));       /* her shadow on the sill */
    if (eo_res_ok()) {                   /* her bowl, big */
        spr_pal = EO_CAST_PAL[0];
        spr_paint(cast_px, EO_CASTP(0, ((now / 900u) & 1u) ? 1u : 0u), EO_CAST_W, EO_CAST_H, cx - 475 * zs / 10000, cy - 47 * zs / 1000 + (int32_t)((now / 700u) & 1u) * 2, zs, 1000);
    }
    for (i = 0; i < 9u; i++) {           /* bubbles inside the bowl only */
        uint32_t h = (i + 1u) * 2654435761u;
        int32_t r = 2 + (int32_t)((h >> 20) % 4u) * zs / 4000, bx = cx + ((int32_t)((h >> 8) % 150u) - 75) * zs / 4000 + (int32_t)((t / 160u + i * 3u) % 6u) - 3;
        int32_t by = cy + ry - (int32_t)(((t * (14u + (h >> 12) % 16u)) / 100u + (h >> 4) % 180u * (uint32_t)zs / 4000u) % (uint32_t)(2 * ry + 14)), ex = bx - cx, ey = by - cy;
        int32_t ax = rx - 4, ay = ry - 4;
        if ((float)ex * (float)ex / ((float)ax * (float)ax) + (float)ey * (float)ey / ((float)ay * (float)ay) >= 1.0f)
            continue;
        mdisc(bx, by, r, EO_RGB(150, 210, 240));
        mdisc(bx, by, r - 1 > 0 ? r - 1 : 1, EO_RGB(90, 165, 215));
        mrect(bx - r / 2, by - r / 2, 2, 2, EO_RGB(235, 250, 255));
    }
    van_fish_reflect(now);
    mrect(cx - 82 * zs / 4000, cy - 70 * zs / 4000, 4, 14, EO_RGB(235, 250, 255));       /* a glint on the glass */
    mrect(cx - 76 * zs / 4000, cy - 78 * zs / 4000, 10, 3, EO_RGB(235, 250, 255));
}

static void van_bands(uint32_t now)      /* the room and the box under it (no header: the words are the game); the TV gag takes the whole glass */
{
    static const uint8_t HY[3] = {0, 80, 160}, NY[2] = {0, 144}, NH[2] = {144, 96};
    uint32_t i;
    if (van_mode == VM_HUM || van_mode == VM_FISH || van_mode == VM_BLINK || van_mode == VM_TITLE) {
        for (i = 0; i < 3u; i++) {
            mv_oy = HY[i];
            mv_h = 80;
            cv_begin(240, 80, C_BLACK);
            van_scene(now);
            cv_blit(0, HY[i]);
        }
        return;
    }
    for (i = 0; i < 2u; i++) {
        mv_oy = NY[i];
        mv_h = NH[i];
        cv_begin(240, NH[i], C_BLACK);
        van_scene(now);
        cv_blit(0, NY[i]);
    }
}

static uint32_t van_on_tv(uint32_t now)   /* the TV shot: the game runs. Any other shot is a cutaway on Van and the game waits */
{
    (void)now;
    if (van_mode == VM_CARDS && (van_tvshot || van_win_on))   /* the picture is the bowl, the static or the window (not the TV): the game waits, whatever the camera says */
        return 0;
    return (pg_on && (van_chips || van_mode == VM_ASK || van_mode == VM_CHOICE || (van_mode == VM_CARDS && van_cam == 3u))) || (pg_on && van_mode == VM_TVQ);
}
#define VAN_TRAIL 7u
static int16_t van_trx[VAN_TRAIL], van_try[VAN_TRAIL];
static uint32_t van_trt[VAN_TRAIL], van_trn;
static void van_glow_box(int32_t x, int32_t y, int32_t w, int32_t h, int32_t pad, int32_t amax, uint16_t col, int32_t fx, int32_t fy)   /* light added to the screen around (and on) a box, soft at the edge: amax is percent at the box itself; kept inside the glass (fx, fy, PG_W x PG_H) */
{
    int32_t px, py, cr = (col >> 11) & 31, cg = (col >> 5) & 63, cb = col & 31;
    cr = cr * 255 / 31;
    cg = cg * 255 / 63;
    cb = cb * 255 / 31;
    for (py = y - pad; py < y + h + pad; py++) {
        int32_t sy = py - mv_oy;
        uint16_t *row;
        if (py < fy || py >= fy + PG_H || sy < 0 || sy >= mv_h)
            continue;
        row = &cv_px[(uint32_t)(sy + cv_oy) * cv_w];
        for (px = x - pad; px < x + w + pad; px++) {
            int32_t dx = px < x ? x - px : (px >= x + w ? px - (x + w - 1) : 0);
            int32_t dy = py < y ? y - py : (py >= y + h ? py - (y + h - 1) : 0);
            int32_t d = dx > dy ? dx : dy, a;
            uint32_t bg, r, g, b;
            if (px < fx || px >= fx + PG_W || d > pad)
                continue;
            a = amax * (pad + 1 - d) * (pad + 1 - d) / ((pad + 1) * (pad + 1));
            if (a <= 0)
                continue;
            bg = swap16(row[px]);
            r = ((bg >> 11) & 31u) * 255u / 31u;
            g = ((bg >> 5) & 63u) * 255u / 63u;
            b = (bg & 31u) * 255u / 31u;
            r += (uint32_t)((cr - (int32_t)r) * a / 100);
            g += (uint32_t)((cg - (int32_t)g) * a / 100);
            b += (uint32_t)((cb - (int32_t)b) * a / 100);
            row[px] = swap16((uint32_t)(EO_RGB(r, g, b)));
        }
    }
}
static void van_tenish_draw(uint32_t now)   /* the TV in close-up: the glass with Van's face faint in it (like the static), then the game on top */
{
    const int32_t fx = 32, fy = 16, bz = 6;
    uint16_t lit = EO_RGB(150, 230, 150), dim = EO_RGB(46, 92, 62), frame = EO_RGB(64, 58, 74);
    int32_t y, i;
    uint32_t tt = now - van_ten_t0;       /* since the TV went on */
    char sc[8];
    mrect(0, 0, 240, 144, EO_RGB(22, 26, 38));
    mrect(fx - bz, fy - bz, PG_W + 2 * bz, PG_H + 2 * bz, EO_RGB(14, 22, 30));
    if (eo_res_ok()) {
        van_tint_init();
        {   /* his reflection in the curved glass: a big swell, its opacity breathing (the most opaque is 20%), and the distance undulating: from further back (185) to nearer (230) and back, ten seconds each way.
             * When the TV comes on: a second of static with his face big and strong in it, then the face eases back (smoothly, over 1.5 s) to where it rests, the static thins away and the game clicks on. */
            float cs = fm_sinf((float)((now - van_ten_t0) % 20000u) * 0.000314159f + 1.5707963f);
            int32_t sc0 = 185 + (int32_t)(45.0f * (0.5f - 0.5f * cs));
            int32_t R0 = 135 * sc0 / 230, bl = 20 - (int32_t)(9.0f * (0.5f - 0.5f * fm_sinf((float)(now % 12566u) * 0.0007f)));
            int32_t kmin = 210, fl = 0;
            if (tt < VAN_TEN_CLICK + VAN_TEN_RETRACT) {
                uint32_t pr = tt < VAN_TEN_CLICK ? 0u : (tt - VAN_TEN_CLICK) * 1000u / VAN_TEN_RETRACT, e = pr * pr * (3000u - 2u * pr) / 1000000u;   /* smoothstep, 0 to 1000 */
                sc0 = 420 + (sc0 - 420) * (int32_t)e / 1000;
                R0 = 150 + (R0 - 150) * (int32_t)e / 1000;
                bl = 55 + (bl - 55) * (int32_t)e / 1000;
                kmin = 450 + (210 - 450) * (int32_t)e / 1000;
                tv_static_lit = 18 - 18 * (int32_t)e / 1000;
                fl = 1;
            }
            tv_kmin = kmin;
            van_tv_glass(now, 66, fl ? now / 60u : 0u, sc0, R0, bl, fl);
            tv_static_lit = 18;
        }
    }
    tv_kmin = 450;
    mrect(0, 0, 240, 8, EO_RGB(22, 26, 38));                                /* nothing of his reflection (the antennae) outside the TV */
    mrect(0, 0, 18, 144, EO_RGB(22, 26, 38));
    mrect(222, 0, 18, 144, EO_RGB(22, 26, 38));
    mrect(18, 8, 204, fy - bz - 8, frame);                                  /* the bezel, over anything that spilled */
    mrect(18, fy + PG_H + bz, 204, 144 - (fy + PG_H + bz), frame);      /* the frame goes all the way down to the text box, so none of his reflection shows below it */
    mrect(18, 8, fx - bz - 18, 136, frame);
    mrect(fx + PG_W + bz, 8, 222 - (fx + PG_W + bz), 136, frame);
    for (i = 0; i < 4; i++) {            /* rounded glass: a stepped corner at each end */
        int32_t cx = (i & 1) ? fx + PG_W + bz - 1 : fx - bz, cy = (i & 2) ? fy + PG_H + bz - 1 : fy - bz;
        int32_t sx = (i & 1) ? -1 : 1, sy = (i & 2) ? -1 : 1, k;
        for (k = 0; k < 4; k++)
            mrect(sx > 0 ? cx : cx - (3 - k), sy > 0 ? cy + k : cy - k, 4 - k, 1, frame);
    }
    if (tt >= VAN_TEN_CLICK)
    for (y = 0; y < PG_H; y += 8)        /* the dashed line down the middle */
        mrect(fx + PG_W / 2 - 1, fy + y, 2, 4, dim);
    if (tt >= VAN_TEN_CLICK) {   /* a phosphor tv: the paddles and the ball bloom a little (a soft halo, hot white core), and the ball drags a short fading trail */
        int32_t vx0 = fx + 6, vy0 = fy + pg_vp / 16 - PG_PH / 2, px0 = fx + PG_W - 10, py0 = fy + pg_pp / 16 - PG_PH / 2;
        int32_t bx = fx + pg_bx / 16, by = fy + pg_by / 16, k;
        uint16_t hot = EO_RGB(214, 255, 214);
        /* the trail: where the ball was, every 30 ms, for about 150 ms (nothing is kept while the game waits on another shot: those samples are too old to draw) */
        if (now < pg_hide_until)
            van_trn = 0;                 /* (no ball on the field: no trail) */
        if (now >= pg_hide_until && (van_trn == 0u || now - van_trt[(van_trn - 1u) % VAN_TRAIL] >= 30u)) {
            if (van_trn > 0u) {
                int32_t lx = van_trx[(van_trn - 1u) % VAN_TRAIL], ly = van_try[(van_trn - 1u) % VAN_TRAIL];
                if ((bx - lx) * (bx - lx) + (by - ly) * (by - ly) > 30 * 30)
                    van_trn = 0;           /* a serve: the ball jumped, so no streak across the field */
            }
            van_trx[van_trn % VAN_TRAIL] = (int16_t)bx;
            van_try[van_trn % VAN_TRAIL] = (int16_t)by;
            van_trt[van_trn % VAN_TRAIL] = now;
            van_trn++;
        }
        van_glow_box(vx0, vy0, 4, PG_PH, 3, 42, lit, fx, fy);
        van_glow_box(px0, py0, 4, PG_PH, 3, 42, lit, fx, fy);
        for (k = 0; k < (int32_t)(van_trn < VAN_TRAIL ? van_trn : VAN_TRAIL) - 1; k++) {   /* oldest first, the newest (the ball itself) is drawn after */
            uint32_t ix = (van_trn - (van_trn < VAN_TRAIL ? van_trn : VAN_TRAIL) + (uint32_t)k) % VAN_TRAIL;
            uint32_t age = now - van_trt[ix];
            int32_t a = 34 - (int32_t)(age * 34u / 150u), sz = age > 75u ? 3 : 5;
            if (age >= 150u || a <= 3)
                continue;
            van_glow_box(van_trx[ix] - sz / 2, van_try[ix] - sz / 2, sz, sz, 0, a, lit, fx, fy);
        }
        if (now >= pg_hide_until)
            van_glow_box(bx - 2, by - 2, 5, 5, 3, 48, lit, fx, fy);
        mrect(vx0, vy0, 4, PG_PH, lit);                                         /* Van's */
        mrect(px0, py0, 4, PG_PH, lit);                                         /* yours */
        mrect(vx0 + 1, vy0, 2, PG_PH, hot);
        mrect(px0 + 1, py0, 2, PG_PH, hot);
        if (now >= pg_hide_until) {
            mrect(bx - 2, by - 2, 5, 5, lit);
            mrect(bx - 1, by - 1, 3, 3, hot);
        }
    }
    van_tv_curve(fx - bz + 2, fy - bz + 2, PG_W + 2 * bz - 4, PG_H + 2 * bz - 4, 45);    /* the glass is a little round, and catches a light in its corner */
    van_tv_glare(fx - bz + 2, fy - bz + 2);
    if (tt < VAN_TEN_CLICK)              /* (no score until the game clicks on) */
        return;
    sc[0] = (char)('0' + (pg_sv > 9u ? 9u : pg_sv));
    sc[1] = 0;
    mtext(fx + PG_W / 2 - 20, fy - 2, &FONT_XS, sc, EO_RGB(120, 205, 132));    /* the score, a little brighter than the rest of the quiet lines: Van's, then yours */
    sc[0] = (char)('0' + (pg_sp > 9u ? 9u : pg_sp));
    mtext(fx + PG_W / 2 + 14, fy - 2, &FONT_XS, sc, EO_RGB(120, 205, 132));
}

static void van_title_scene(uint32_t now)   /* before the chat: Van on his couch, what the game is, and the level to start at (K1) */
{
    char lv[48];
    const char *nm = van_level_name[(set.van_lvl >= 1u && set.van_lvl <= VAN_LEVELS ? set.van_lvl : 1u) - 1u];
    mrect(0, 0, 240, 240, C_BLACK);
    van_room(1, 1, 0, 0);
    van_paint(P_LOUNGE, 48, 4, 3, 2, now, 0);
    mrect(0, 0, 240, 16, EO_RGB(10, 16, 24));
    mtext(8, 0, &FONT_S, "NAME THAT INTERVAL", EO_RGB(110, 200, 90));
    mtext(232 - text_w(&FONT_XS, EO_VERSION), 3, &FONT_XS, EO_VERSION, C_GRAY);   /* which build this is */
    mrect(0, 144, 240, 96, C_BLACK);
    mrect(0, 144, 240, 2, EO_RGB(110, 200, 90));
    mtext(8, 148, &FONT_S, "A game about nothing...", C_WHITE);
    mtext(8, 164, &FONT_S, "besides intervals...", C_WHITE);
    mtext(8, 180, &FONT_S, "and maybe life...", C_WHITE);
    mtext(8, 196, &FONT_S, "and snacks.", C_WHITE);
    lv[0] = 0;
    text_cat(lv, "LEVEL ");
    {
        char d[2] = {(char)('0' + set.van_lvl), 0};
        text_cat(lv, d);
    }
    text_cat(lv, "  ");
    text_cat(lv, nm);
    mtext(8, 216, &FONT_XS, lv, C_AMB);
    mtext(8, 228, &FONT_XS, "K1 LEVEL      PLAY START", C_GRAY);
}

/* quiet time, after his words are gone: a big, faint "...R.E.L.A.X..." comes up one letter at a time in the black box, each letter bobbing on its own slow sine, and the whole band swaying sideways row by row like a mode-7 floor: dreamlike */
static void van_relax(uint32_t t)
{
    static const char TXT[] = "...R.E.L.A.X...";
    static uint16_t tmp[240];
    const felucca_font_t *ft = &FONT_L;
    uint32_t i, n = (uint32_t)sizeof(TXT) - 1u, any = 0;
    int32_t y, x, x0, g = 1000;
    if (t < 14500u)
        return;
    if (text_w(ft, TXT) > 226)
        ft = &FONT_M;
    x0 = (240 - text_w(ft, TXT)) / 2;
    if (t > 28000u)
        g = t >= 32000u ? 0 : (int32_t)((32000u - t) / 4u);      /* all of it fades away over the last 4 seconds */
    for (i = 0; i < n; i++) {
        char pre[24], one[2];
        uint32_t st = 14500u + i * 700u;
        int32_t a, bob, lum;
        uint32_t k;
        if (t < st || g <= 0)
            continue;
        a = t - st >= 1800u ? 1000 : (int32_t)((t - st) * 1000u / 1800u);
        a = a * (800 + (int32_t)(200.0f * fm_sinf((float)t * 0.0015f + (float)i * 0.8f))) / 1000 * g / 1000;       /* a slow breath in each letter's glow */
        lum = a;
        for (k = 0; k < i; k++)
            pre[k] = TXT[k];
        pre[k] = 0;
        one[0] = TXT[i];
        one[1] = 0;
        bob = (int32_t)(9.0f * fm_sinf((float)t * 0.0017f + (float)i * 0.75f));
        mtext(x0 + text_w(ft, pre), 178 + bob - (ft == &FONT_L ? 0 : 4), ft, one, EO_RGB(78 * lum / 1000, 104 * lum / 1000, 176 * lum / 1000));
        any = 1;
    }
    if (!any)
        return;
    for (y = 146; y < 240; y++) {          /* the whole band sways sideways, a different amount on every row: a sine floor */
        int32_t py = y - mv_oy, sh;
        uint16_t *row;
        if (py < 0 || py >= mv_h)
            continue;
        row = &cv_px[(uint32_t)(py + cv_oy) * cv_w];
        sh = (int32_t)(7.0f * fm_sinf((float)y * 0.11f + (float)t * 0.0014f));
        if (sh == 0)
            continue;
        for (x = 0; x < 240; x++) {
            int32_t sx = x - sh;
            sx = sx < 0 ? 0 : sx > 239 ? 239 : sx;
            tmp[x] = row[sx];
        }
        for (x = 0; x < 240; x++)
            row[x] = tmp[x];
    }
}
static void van_scene0(uint32_t now);
static void van_scene(uint32_t now)
{
    van_scene0(now);
    if (van_song_paused) {               /* the song is on hold: he asks */
        mrect(0, 144, 240, 96, C_BLACK);
        mrect(0, 144, 240, 2, EO_RGB(110, 200, 90));
        mtext(8, 150, &FONT_S, "Hey, why are you doing that?", C_WHITE);
    }
}
static void van_scene0(uint32_t now)
{
    uint32_t i;
    const char *c = van_cd[van_ci];
    int32_t bob = ((now / 600u) & 1u) ? 1 : 0;
    if (van_mode == VM_TITLE) {
        van_title_scene(now);
        return;
    }
    if (van_mode == VM_MOMENT) {
        van_mom_scene(now);
        mrect(0, 144, 240, 96, C_BLACK);
        mrect(0, 144, 240, 2, EO_RGB(110, 200, 90));
        if (van_cn) {
            uint32_t tt = now - van_mom_t0;
            int32_t lum = 255;
            if (van_mom == 8u)           /* quiet time: his words slowly fade away (from 8 s, gone by 14 s) */
                lum = tt < 8000u ? 255 : tt >= 14000u ? 0 : (int32_t)(255u - (tt - 8000u) * 255u / 6000u);
            if (van_mom == 9u && tt >= 7500u) {   /* the reading, and what it is about as long as */
                mtext(8, 150, &FONT_S, "2.77 centimeters across. Good screen.", C_WHITE);
                if (tt >= 9300u) {
                    mtext(8, 166, &FONT_S, "That's about one-third of a", C_WHITE);
                    mtext(8, 182, &FONT_S, "breadstick. Yum.", C_WHITE);
                }
                return;
            }
            if (van_mom == 1u && van_mom_long && tt >= 3400u) {   /* the dial passes things, and he talks about them: the talk show ("Talk radio...", a small pause, his line), then the polka */
                const char *l1 = 0, *l2 = 0;
                if (tt < 4000u)
                    l1 = "Talk radio...";
                else if (tt >= 4300u && tt < 7200u) {
                    l1 = "That man sounds very sure of themself,";
                    l2 = "huh? Next...";
                } else if (tt >= 10300u && tt < 12900u) {
                    l1 = "Polka! Somebody in there";
                    l2 = "is having a great time.";
                }
                if (l1) {
                    mtext(8, 150, &FONT_S, l1, C_WHITE);
                    if (l2)
                        mtext(8, 166, &FONT_S, l2, C_WHITE);
                }
                return;
            }
            if (lum > 0)
                mtext(8, 150, &FONT_S, van_text(van_cd[van_ci]), van_kind(van_cd[van_ci]) == 1u ? EO_RGB(150 * lum / 255, 190 * lum / 255, 235 * lum / 255) : EO_RGB(lum, lum, lum));
        }
        if (van_mom == 8u)
            van_relax(now - van_mom_t0);
        return;
    }
    if (van_mode == VM_LISTEN) {          /* the room punched in on the fridge, trembling a pixel with the hum */
        van_room(2, 1, 200, 40 + (int32_t)((now / 90u) & 1u));
        mrect(0, 144, 240, 96, C_BLACK);
        mrect(0, 144, 240, 2, EO_RGB(110, 200, 90));
        mtext(8, 150, &FONT_S, van_text(van_cd[van_ci]), C_WHITE);
        return;
    }
    if (van_mode == VM_HUM) {
        van_hum_scene(now);
        return;
    }
    if (van_mode == VM_FISH) {
        uint32_t tf = now - van_fish_t0;     /* the opening: very close on his face in the glass, the bowl cropped and the lens bulging hard, then a slow pull out to the shot as it was (3.6 s) */
        int32_t w = 0;                       /* 1000 = at the start, 0 = pulled out */
        if (tf < 3600u) {
            uint32_t u = tf * 1000u / 3600u, e = u * u * (3000u - 2u * u) / 1000000u;
            w = (int32_t)(1000u - e);
        }
        fz_s = 4;
        fz_zoom = 1000 + 1500 * w / 1000;
        fz_kmin = 450 - 130 * w / 1000;
        fz_und = 30 + 50 * (1000 - w) / 1000;               /* the breathing grows as the shot settles on the fish */
        fz_cx = 120 + 13 * 4 * fz_zoom / 1000 * w / 1000;      /* his face sits in the middle of the screen at the start */
        fz_cy = 122 + 7 * 4 * fz_zoom / 1000 * w / 1000;
        van_fish_scene(now);
        fz_zoom = 1000;
        fz_kmin = 450;
        fz_und = 0;
        return;
    }
    if (van_mode == VM_BLINK) {          /* the staring contest: his room, wide, then a very slow push in on a face that does not blink; after ten seconds speed lines, a shake, and a ring in your ears */
        uint32_t t = now - van_blink_t0;
        float u = t > VAN_BLINK_STRAIN0 ? (float)(t - VAN_BLINK_STRAIN0) / (float)VAN_BLINK_STRAIN : 0.0f, k = (float)t / (float)(VAN_BLINK_MS - 2000u), e;
        int32_t z, px, py, sx, sy, shx = 0, shy = 0;
        if (u > 1.0f)
            u = 1.0f;
        if (k > 1.0f)
            k = 1.0f;
        e = k * k * (3.0f - 2.0f * k);
        if (t >= VAN_BLINK_STRAIN0) {
            int32_t amp = 1 + (int32_t)(u * 2.5f);
            shx = (int32_t)(van_hash(t / 45u) % (uint32_t)(2 * amp + 1)) - amp;
            shy = (int32_t)(van_hash(t / 45u + 77u) % (uint32_t)(2 * amp + 1)) - amp;
        }
        z = 1000 + (int32_t)(e * 1100.0f);
        sx = 118 + (int32_t)(e * 2.0f);
        sy = 40 + (int32_t)(e * 22.0f);
        px = 118 * z / 1000 - sx + shx;
        py = 40 * z / 1000 - sy + shy;
        if (van_blink_fx >= 1u && van_blink_fx <= 3u && t >= VAN_BLINK_STRAIN0)
            van_room_warp(van_blink_fx, t, u, z, px, py);
        else
            van_room(z, 1000, px, py);
        van_paint(P_TALK, 48 * z / 1000 - px, 4 * z / 1000 - py, 3 * z, 2000, now, 0);
        if (van_blink_fx == 4u && t >= 8000u)
            van_eye_spirals(t, z, sx, sy);
        if (t >= VAN_BLINK_STRAIN0)
            van_speedlines(t, u);
        mrect(0, 144, 240, 96, C_BLACK);
        mrect(0, 144, 240, 2, EO_RGB(110, 200, 90));
        if (t + 220u >= VAN_BLINK_MS)    /* the blink: the whole screen goes dark for a moment */
            mrect(0, 0, 240, 240, C_BLACK);
        return;
    }
    if (van_tvshot == 2u && van_mode == VM_CARDS) {
        fz_s = 3;                        /* still the bowl, a size smaller so all of it shows above the words */
        fz_cx = 120;
        fz_cy = 74;
        van_fish_scene(now);
    } else if (van_tvshot && van_mode == VM_CARDS) {
        van_hum_scene(now);              /* still the TV: the static, his face on the glass */
    } else if (van_win_on && van_mode == VM_CARDS) {
        van_mom_scene(now);              /* the window, with the rain, and his reflection */
    } else if (van_on_tv(now)) {
        van_tenish_draw(now);
        if (van_chips || van_mode == VM_CHOICE)
            van_chip_row(now);
    }
    else {
        int32_t big = van_chips || van_mode == VM_CHOICE;
        uint32_t talk = van_mode == VM_CARDS && van_typed(now) < van_len();
        uint32_t yeah = van_mode == VM_CARDS && van_ci < van_cn && van_cd[van_ci] == van_song_yeah;   /* "Yeaaaaah. Duuuuude.": he is lounging on the beanbag with a martini, in the wide shot */
        uint32_t cam = (van_chips || van_mode == VM_CHOICE || van_meow_cut(now) || yeah) ? 0u : van_cam;   /* the chips need the wide shot; so does Meow's cutaway; so does the martini */
        spr_flip = cam && van_flip && van_pose != P_FISH;
        if (cam == 1u) {                 /* medium: the room punched in 1.5x, Van from the chest up at 2x */
            van_room(3, 2, van_flip ? 90 : 30, 40);
            van_paint(van_pose, van_flip ? 20 : 32, -2, 2, 1, now, talk);   /* medium: head and antennae whole, from the chest up */
        } else if (cam == 2u) {          /* close-up: the wall 2x behind, his face 3x */
            van_room(2, 1, van_flip ? 200 : 40, 60);
            van_paint(van_pose, -24 + (van_flip ? 12 : 0), 6, 3, 1, now, talk);
        } else {                         /* wide: the whole room, Van on the couch */
            if (van_meow_cut(now) && eo_res_ok()) {      /* the cutaway: Meow, sitting, deadpan. A slow, steady push in on her face over the four beats; the disco light still washes over her */
                uint32_t st = van_song_end[9] + 14u * VAN_UNIT_MS;
                int32_t z = 1000 + (int32_t)((now - st) * 420u / (16u * VAN_UNIT_MS)), px = 120 * z / 1000 - 120, py = 52 * z / 1000 - 52;   /* 1.0x to 1.42x, about her face */
                van_room(z, 1000, px, py);
                spr_pal = EO_CAST_PAL[10];
                spr_paint(cast_px, EO_MEOWXP(3), EO_CAST_W, EO_CAST_H, 48 * z / 1000 - px, 4 * z / 1000 - py, 3 * z, 2000);
            } else if (van_jam_on && van_jam_act == VJA_FISH && eo_res_ok()) {   /* the jam: cut away to Simone, and the room sounds as it does in her bowl */
                uint32_t i;
                mrect(0, 0, 240, 144, EO_RGB(16, 46, 96));
                mrect(0, 0, 240, 36, EO_RGB(26, 70, 130));
                mrect(0, 36, 240, 36, EO_RGB(20, 58, 112));
                for (i = 0; i < 7u; i++) {   /* bubbles, rising and wobbling */
                    int32_t by = 150 - (int32_t)((now / 14u + i * 41u) % 170u), bx2 = 14 + (int32_t)i * 35 + (int32_t)((now / 120u + i * 3u) % 3u) * 2;
                    mrect(bx2, by, 4, 4, EO_RGB(150, 200, 235));
                    mrect(bx2 + 1, by + 1, 2, 2, EO_RGB(220, 240, 255));
                }
                spr_pal = EO_CAST_PAL[0];
                spr_paint(cast_px, EO_CASTP(0, ((now / 700u) & 1u) ? 1u : 0u), EO_CAST_W, EO_CAST_H, 48, 26 + ((now / 400u) & 1u ? 2 : 0), 3, 2);
            } else if (van_jam_on && van_jam_act == VJA_MEOW && van_jam_st == VJ_VAN && eo_res_ok()) {   /* the jam: Meow has the stage, singing */
                uint32_t beat = now / 175u, i;
                int32_t sway = (beat & 1u) ? 2 : 0;
                van_room(1, 1, 0, 0);
                mrect(0, 0, 240, 144, EO_RGB(30, 12, 40));
                for (i = 0; i < 6u; i++)       /* the lights on the wall */
                    mrect((int32_t)i * 40 + (int32_t)((now / 20u) % 40u) - 40, 0, 20, 144, ((i + beat / 3u) & 1u) ? EO_RGB(52, 20, 66) : EO_RGB(36, 14, 50));
                spr_pal = EO_CAST_PAL[10];
                uint32_t sing = 0, q;
                for (q = 0; q < seq_n && q < SEQ_MAX; q++)   /* he sings for as long as a note sounds, and a little after (250 ms); the sitting look is only the moment between */
                    if (seq_on && seq_pos >= seq_at[q] && seq_pos < (uint32_t)seq_at[q] + seq_len[q] + 250u)
                        sing = 1;
                if (!seq_on && van_jam_st == VJ_VAN)
                    sing = 1;
                spr_paint(cast_px, EO_MEOWXP(sing ? 1u : 3u), EO_CAST_W, EO_CAST_H, 34, 6 + sway, 9, 5);
            } else {
                van_room(1, 1, 0, 0);
                van_paint(yeah ? P_LOUNGE : van_pose, big ? 56 : 48, big ? 12 : 4, big ? 4 : 3, big ? 3 : 2, now, talk);
            }
        }
        spr_flip = 0;
        if (van_pose == P_FISH) {        /* Simone, in her bowl, on the sill (her sprite from her own game) */
            mrect(176, 84, 60, 50, EO_RGB(150, 200, 230));
            mrect(178, 86, 56, 46, EO_RGB(40, 90, 150));
            if (eo_res_ok()) {
                spr_pal = EO_CAST_PAL[0];
                spr_paint(cast_px, EO_CASTP(0, ((now / 700u) & 1u) ? 1u : 0u), EO_CAST_W, EO_CAST_H, 186, 92 + bob * 2, 1, 2);
            }
        }
        if (van_chips || van_mode == VM_CHOICE)
            van_chip_row(now);
    }
    van_disco(now);
    van_scene_fx(now);
    /* the dialogue box: five lines of the bigger font */
    mrect(0, 144, 240, 96, C_BLACK);
    mrect(0, 144, 240, 2, EO_RGB(110, 200, 90));
    if (van_mode == VM_TVQ && pg_on) {   /* nobody is talking while the game runs: a quiet blue note in the middle of the black box, so it does not look broken */
        static const char *const TQ[3] = {"Van is concentrating. Somewhat.", "Van is locked in.", "Van is trying to score a point."};
        uint32_t a = van_tvq_alpha(now), cyc = (now - pg_q_t0) / VAN_TVQ_CYC;
        if (a) {
            const char *t = TQ[cyc == 0u ? 0u : van_hash(cyc + pg_q_t0 / 1000u) % 3u];
            const felucca_font_t *ft = text_w(&FONT_V, t) > 224 ? &FONT_S : &FONT_V;
            mtext((240 - text_w(ft, t)) / 2, 176, ft, t, EO_RGB(150u * a / 255u, 190u * a / 255u, 235u * a / 255u));
        }
    }
    if (van_mode != VM_TVQ) {
        uint32_t n = van_typed(now), k, kind = van_kind(c), li = 0, ws;
        int32_t ty = 146;
        const char *s = van_text(c);
        uint16_t col = kind == 1u ? EO_RGB(150, 190, 235) : kind == 5u ? EO_RGB(176, 178, 190) : C_WHITE;
        if (kind == 2u) {
            van_gibber(158, n, now);
        } else if (kind == 3u) {         /* a drawl: one line, big, a letter at a time, in the middle of the box */
            char buf[64];
            uint32_t m = 0, j, len = eo_strlen(s);
            const felucca_font_t *ft = &FONT_L;
            for (j = 0; j < len && j < n && m < 62u; j++)
                buf[m++] = s[j];
            buf[m] = 0;
            if (text_w(ft, s) > 228)
                ft = &FONT_M;
            mtext((240 - text_w(ft, s)) / 2, 172, ft, buf, col);
        } else {
            for (k = 0; k < van_ln; k++)
                if (n >= van_ls[k])
                    li = k;
            ws = li >= 5u ? li - 4u : 0u;     /* five lines show; more lines scroll up as he types */
            ty = van_ln <= 4u ? 152 : 146;    /* breathing room above the words, unless the card fills all five lines */
            for (k = 0; k < 5u && ws + k < van_ln; k++) {
                char buf[64];
                uint32_t st = van_ls[ws + k], len = van_ll[ws + k], m = 0, j;
                if (n <= st)
                    break;
                if (n - st < len)
                    len = n - st;
                for (j = 0; j < len && m < 62u; j++)
                    buf[m++] = s[st + j] == '~' ? 'e' : s[st + j];
                buf[m] = 0;
                mtext(8, ty + (int32_t)k * 19 + (kind == 5u ? 2 : 0), kind == 5u ? &FONT_S : &FONT_V, buf, col);
                if (kind == 1u)
                    van_slant(ty + (int32_t)k * 19, 19);
                for (j = 0; j < len; j++)        /* the e-acute: an e with its accent drawn by hand */
                    if (s[st + j] == '~') {
                        char pre[64];
                        uint32_t q;
                        for (q = 0; q < j; q++)
                            pre[q] = buf[q];
                        pre[q] = 0;
                        mrect(8 + text_w(&FONT_V, pre) + text_w(&FONT_V, "e") / 2, ty + (int32_t)k * 19, 3, 2, col);
                        mrect(8 + text_w(&FONT_V, pre) + text_w(&FONT_V, "e") / 2- 2, ty + 2 + (int32_t)k * 19, 3, 2, col);
                    }
            }
        }
        (void)i;
        if (van_mode == VM_CARDS && n >= van_len() && ((now / 450u) & 1u)) {
            int32_t r;
            for (r = 0; r < 5; r++)
                mrect(226 + r, 230 + r, 10 - 2 * r, 1, C_AMB);
        }
    }
}

static uint32_t van_check_lines(void)    /* a test hook: the most lines any card takes (the box holds four) */
{
    uint32_t b, k, mx = 0;
    uint8_t ls[VAN_LINES], ll[VAN_LINES];
    for (b = 0; b < VAN_NBEATS; b++)
        for (k = 0; k < 4u; k++)
            if (van_beat[b].c[k]) {
                uint32_t n = van_wrap_into(van_text(van_beat[b].c[k]), ls, ll);
                mx = n > mx ? n : mx;
            }
    for (b = 0; b < VAN_NBEATS; b++)
        for (k = 0; k < 3u; k++)
            if (van_beat[b].kind == K_ASK && van_beat[b].re[k]) {
                uint32_t n = van_wrap_into(van_beat[b].re[k], ls, ll);
                mx = n > mx ? n : mx;
            }
    {   /* the stand-alone lines: the cake, brunch, 10ish joke, second measurement and nudge lines */
        const char *ex[12];
        uint32_t q;
        ex[0] = van_cake_lines[0];
        ex[1] = van_cake_lines[1];
        ex[2] = van_brunch;
        ex[3] = van_tenjoke[0];
        ex[4] = van_tenjoke[1];
        ex[5] = van_tenjoke[2];
        ex[6] = van_again_lead[0];
        ex[7] = van_again_lead[1];
        ex[8] = van_remind;
        ex[9] = van_rush_lead[0];
        ex[10] = van_rush_lead[1];
        ex[11] = van_rush_lead[2];
        for (q = 0; q < 12u; q++) {
            uint32_t n = van_wrap_into(ex[q], ls, ll);
            mx = n > mx ? n : mx;
        }
    }
    van_maxlines = (uint8_t)mx;
    return mx;
}
