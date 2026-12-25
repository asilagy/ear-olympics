/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 asilagy */
/* Wrong Note: the hedgehog inspector's game. Included into app.c (one unity build) after Van, before the select's "go".
 * A melody plays, then plays again with one note changed. You press the numbered key of the position that changed
 * (positions 1 to 8 are the white keys C4 to C5); on the later levels you then play the note it became. A miss plays both
 * versions again with the changed note lit, so every mistake is a lesson. Untimed. The levels and the puzzles are in
 * eo_wrongnote.h; this is the round, the screen and his lines (the dialogue sheet: docs/WRONG-NOTE-LINES.md, a draft).
 * His voice: a by-the-books accountant who writes like a stiff business email, with now and then a slip where wanting to
 * be seen leaks through. The slips are rare and grow across the levels (none on levels 1 and 2). */
#include "eo_wrongnote.h"
#include "eo_wn_poses.h"

enum { WN_TITLE, WN_LISTEN, WN_SPOT, WN_NAME, WN_RIGHT, WN_TEACH, WN_NEXT, WN_UP, WN_DONE, WN_ASK };
#define WN_HEDGEHOG 6u                   /* the hedgehog in the cast pictures (app/res/eo_cast.h) */
#define WN_TOP set.van_hx[2]             /* the saved progress: levels passed (0 to 12), in the settings record's last spare byte */
#define WN_RIGHT_MS 2600u                /* a right answer: his line, then the next round by itself (any key goes on sooner) */
#define WN_ROOT_NOTE_MS 900u             /* the root alone, only before a second play on a moved root */
#define WN_GAP_MS 700u                   /* between the two plays */
#define WN_MEL(pl) ((pl) == 1u || (pl) == 2u)   /* a melody note (not the root or the thud) */

/* the camera: at his desk while there is something to hear or answer; now and then a right answer cuts to another shot */
enum { WC_DESK, WC_FULL, WC_WIDE, WC_PUSH, WC_BOARD, WC_TILT, WC_EYES, WC_BACK, WC_N, WC_CLIP = WC_N, WC_LUNCH, WC_YESNO, WC_QUIZ };   /* (up to WC_N: any answer may get them; after it: only the lines that ask for them) */
enum { WP_IDLE, WP_THUMB, WP_CLIP, WP_BACK, WP_LUNCH };   /* his poses: the first two are his cast portrait, the others are code (eo_wn_poses.h) */
#define WN_CREEP_AT 7000u                /* thinking this long: he starts to lean in, very slowly */
#define WN_CREEP_MS 24000u               /* and is as close as he gets after this much longer */
static uint8_t wn_force_shot;            /* a test hook: the next right answer's shot */

static PLAT_POOL struct {
    wn_puzzle_t p;
    uint8_t ph, lvl, prog, pick, tries, playing, teach, slip_ago, visits, said_n, sq_n, shot, shot_last, card, tag;
    uint8_t pose, blink, row_y, row_pose, run_left, run_col, row[96];   /* the pose painter: the row it last unpacked */
    int8_t look;                                 /* his eyes, in pixels to the side */
    uint16_t run_at;
    uint8_t sq_play[SEQ_MAX], sq_idx[SEQ_MAX];   /* each sequenced note: which play (0 the root, 1, 2) and which position */
    uint8_t last_line[8];                        /* per line set: the last one said, so none repeats back to back */
    int8_t played;                               /* the note you played on a name question (-1: none) */
    uint32_t t0;
    const char *line;                            /* what he is saying now */
    char buf[96];                                /* a line with the position or level filled in */
} wn;

/* ---- his lines (the approved drafts; '#' is the position or the level) */
static const char *const WN_L_HELLO[] = {"Hello. I'll be inspecting today. Please hold all questions until the end of the melody."};
static const char *const WN_L_BACK[] = {"You came back. Noted.", "Did you have a nice weekend. I reorganized my folders.", "You came back. I wasn't keeping track. Visit #."};
static const char *const WN_L_ASK[] = {"Hope this finds you well. Please see the attached melody.", "Per procedure, I will play it twice. This is the standard number.", "Gentle reminder: one note has been changed."};
static const char *const WN_L_AGAIN[] = {"Just circling back on the melody."};
static const char *const WN_L_SPOT[] = {"Which position has changed. Please press its number."};
static const char *const WN_L_NAME[] = {"Position # is correct. Please play the note it became."};
static const char *const WN_L_RIGHT[] = {"Position #. Correct. I'll make a note of it.", "That is accurate. Filed.", "Good. That matches my records.", "Thank you for your prompt response. Position # is correct.", "Confirmed. I have updated the records accordingly."};
static const char *const WN_L_WRONG[] = {"That is not the position. Here are both versions, for your reference.", "Incorrect. It happens. I have it in a spreadsheet.", "Per my last melody, that is not the position.", "Please find both versions below for your reference.", "Apologies for any confusion. Please advise."};
static const char *const WN_L_WRONG_NOTE[] = {"That is not the note. Here are both versions, for your reference.", "Incorrect. It happens. I have it in a spreadsheet.", "Apologies for any confusion. Please advise."};
static const char *const WN_L_UP[] = {"You have advanced one level. Paperwork to follow.", "Congratulations. There is no cake. Cake was not approved.", "Pleased to inform you of your promotion to level #.", "Please review the updated terms. Best regards."};
static const char *const WN_L_SHIFT[] = {"Note: the root will move between the two plays. A note is only wrong relative to the root."};
/* the slips, by how far into the game: faint (levels 3 to 6), more (7 to 9), most (10 to 12) */
static const char *const WN_L_SLIP1[] = {"Weather's been fine. I eat lunch at my desk. Next melody.", "It's my birthday. Not relevant to the melody. Proceeding.", "Thanks for stopping by. Most people don't. Kind regards.", "I updated my name tag. In case anyone looks. They won't. Proceeding."};
static const char *const WN_L_SLIP2[] = {"Nobody asked how my week was. Which is fine. It's not a meeting item.", "I've been very busy lately. With my game. Only with my game.", "The cat gets an audience. I get a clipboard. Both are acceptable.", "Out of office: never. No one would notice.", "Please don't hesitate to reach out. Anyone. At all."};
static const char *const WN_L_SLIP3[] = {"Players reached my game 212 times this month. The cat's: 4,000. I'm not counting. I'm an inspector.", "You can call me by my name. You don't know it. That's fine. Nobody does.", "Position #. Correct. Nobody usually gets that far. Into my game, I mean.", "Inspection complete. Inspection of the melody. Not of me.", "It's fine. It's fine. It's a good game, I think. Next.", "Did you notice the wrong note? Please confirm receipt."};
static const char *const WN_L_DONE[] = {"All twelve levels are complete. Thank you for your time."};   /* then "Sincerely," and a blank where his name goes */
#define WN_NL(a) (sizeof(a) / sizeof(a[0]))
enum { WS_BACK, WS_ASK, WS_RIGHT, WS_WRONG, WS_UP, WS_SLIP1, WS_SLIP2, WS_SLIP3 };   /* the sets that rotate */

/* the stories: a card after the round that takes you to `at` in level `lvl`; two cards with the same place follow each other. The
 * melody interrupts him; he goes on as if nothing had happened. (0.55.292: "mild", "grey" and the phone are the owner's, the rest are drafts) */
#define WN_NOCARD 0xFFu
static const struct { uint8_t lvl, at, shot; const char *line; } WN_CARD[] = {
    {1, 1, WC_CLIP, "I have a paperclip collection. I don't tell everyone that."},
    {1, 2, WC_PUSH, "There are two sizes. I'll let that sink in."},
    {1, 3, WC_EYES, "Could you kindly stop looking at your phone. I'm almost at the good part."},
    {1, 4, WC_PUSH, "So I open the drawer. And they're all there."},
    {1, 4, WC_WIDE, "That was the good part."},
    {1, 5, WC_YESNO, "Should I start over? Were you listening?"},
    {2, 1, WC_LUNCH, "Whenever I eat out, I always go for mild level spice."},
    {2, 3, WC_FULL, "The waiter asked if I was sure. I was."},
    {2, 5, WC_BACK, "Once they brought me medium. I finished it. I don't discuss that evening."},
    {3, 1, WC_FULL, "My favorite color is grey."},
    {3, 3, WC_EYES, "Nobody has asked which grey. But I have an answer ready."},
    {3, 5, WC_QUIZ, "A brief quiz. What is my favorite color?"},
    {4, 2, WC_WIDE, "About the grey. It's the middle one."},
};
static const char *const WN_CH_YN[] = {"YES", "NO"}, *const WN_CH_GREY[] = {"GREY", "GREY", "GREY (LIGHT)"};

static uint8_t wn_force_slip;            /* a test hook: the next right answer is a slip */

static void wn_say(const char *s, uint32_t num)   /* he says it: '#' becomes num */
{
    uint32_t i, n = 0;
    for (i = 0; s[i] && n < sizeof wn.buf - 4u; i++) {
        if (s[i] == '#') {
            if (num >= 10u)
                wn.buf[n++] = (char)('0' + num / 10u);
            wn.buf[n++] = (char)('0' + num % 10u);
        } else
            wn.buf[n++] = s[i];
    }
    wn.buf[n] = 0;
    wn.line = wn.buf;
    wn.said_n++;
    ui.redraw = 1;
}
static const char *wn_pick(uint32_t set_ix, const char *const *l, uint32_t n)   /* one of the set, not the one said last */
{
    uint32_t i = n > 1u ? eo_rng(&eo_seed) % n : 0u;
    if (n > 1u && i == wn.last_line[set_ix])
        i = (i + 1u) % n;
    wn.last_line[set_ix] = (uint8_t)i;
    return l[i];
}

static uint32_t wn_open(void)            /* the highest level you may pick */
{
    uint32_t top = WN_TOP;
    if (set.pad & 1u)
        return WN_LEVELS;
    return top + 1u > WN_LEVELS ? WN_LEVELS : top + 1u;
}

static uint32_t wn_unit(void)            /* a beat, at the chosen speed (kept short enough for the sequencer's clock) */
{
    uint32_t u = eo_spd(480u);
    return u > 900u ? 900u : u;
}

static void wn_note(uint32_t *i, uint32_t at, uint32_t len, uint32_t key, uint32_t play, uint32_t idx)
{
    mv_sfx(*i, at, len, key, V_EPIANO);  /* his voice is the office's electric piano */
    wn.sq_play[*i] = (uint8_t)play;
    wn.sq_idx[*i] = (uint8_t)idx;
    (*i)++;
}

static uint32_t wn_add_play(uint32_t *i, uint32_t at, uint32_t play)   /* the melody (levels 10 to 12: the new root alone first, before the second play): -> the time after it */
{
    uint32_t u = wn_unit(), k;
    if (play == 2u && wn.p.root2 != wn.p.root1) {
        wn_note(i, at, WN_ROOT_NOTE_MS - 150u, wn.p.root2, 0u, 0u);
        at += WN_ROOT_NOTE_MS;
    }
    for (k = 0; k < wn.p.n; k++) {
        uint32_t len = u * wn.p.dur[k];
        wn_note(i, at, len * 85u / 100u, wn_key(&wn.p, play, k), play, k);
        at += len;
    }
    return at;
}

static void wn_start_seq(uint32_t n, uint32_t end)
{
    seq_on = 0;
    seq_n = n;
    seq_end = end;
    wn.sq_n = (uint8_t)n;
    eo_seq_start(0, 0);                  /* (his own lights: each note's key, as it sounds: wn_key_levels) */
    wn.playing = 1;
}

static void wn_play_both(uint32_t teach)  /* the original, then the changed one */
{
    uint32_t i = 0, at = 0;
    if (teach) {                         /* a miss: a low, dull thud first */
        wn_note(&i, 0, 160, 0, 0xFFu, 0);
        at = 450u;
    }
    at = wn_add_play(&i, at, 1u) + WN_GAP_MS;
    at = wn_add_play(&i, at, 2u);
    wn.teach = (uint8_t)teach;
    wn_start_seq(i, at + 100u);
}

static void wn_play_one(uint32_t play)   /* one version alone (PLAY on a name question replays the changed one) */
{
    uint32_t i = 0, at = wn_add_play(&i, 0, play);
    wn.teach = 0;
    wn_start_seq(i, at + 100u);
}

static void wn_round(void)
{
    eo_seed_once();
    wn_generate(wn.lvl, set.root, &eo_seed, wn.p.tune, &wn.p);
    wn.tries = 0;
    wn.pick = 0xFFu;
    wn.played = -1;
    wn.ph = WN_LISTEN;
    wn_say(wn_pick(WS_ASK, WN_L_ASK, WN_NL(WN_L_ASK)), 0);
    wn_play_both(0);
    app_say("LISTEN", "");
}

static void wn_title(void)
{
    wn.ph = WN_TITLE;
    wn.playing = 0;
    if (wn.visits <= 1u)
        wn_say(WN_L_HELLO[0], 0);
    else
        wn_say(wn.visits >= 3u ? WN_L_BACK[2] : wn_pick(WS_BACK, WN_L_BACK, 2u), wn.visits);
}

static void wn_enter(void)
{
    uint32_t v = wn.visits, k;
    for (k = 0; k < sizeof wn; k++)
        ((uint8_t *)&wn)[k] = 0;
    for (k = 0; k < sizeof wn.last_line; k++)
        wn.last_line[k] = 0xFFu;
    wn.p.tune = 0xFFu;
    wn.card = WN_NOCARD;
    wn.row_y = 0xFFu;
    wn.visits = (uint8_t)(v < 99u ? v + 1u : v);
    if (WN_TOP > WN_LEVELS) {            /* not a real record */
        WN_TOP = 0;
        set_dirty = 1;
    }
    wn.lvl = (uint8_t)wn_open();
    wn.slip_ago = 9;
    ui.state = ST_WN;
    ui.text = TX_READY;
    eo_drone_set(-1, 0.0f);
    wn_title();
    app_say("WRONG NOTE", "");
}

static void wn_end(void)
{
    seq_on = 0;
    seq_lit = 0;
    voice_note = -1;
    wn.playing = 0;
    if (set_dirty && !bu_held)
        store_now();
    sel_enter();
    sel_cur = 5;                         /* back on his page of the select */
}

static void wn_level_step(int32_t d)     /* K1 on the title: the level, among the open ones */
{
    int32_t l = clamp((int32_t)wn.lvl + d, 1, (int32_t)wn_open());
    if (wn.ph != WN_TITLE || l == (int32_t)wn.lvl)
        return;
    wn.lvl = (uint8_t)l;
    wn.prog = 0;
    ui.redraw = 1;
}

static void wn_begin_level(void)
{
    wn.prog = 0;
    if (wn_level(wn.lvl)->shift && !wn_level(wn.lvl > 1u ? wn.lvl - 1u : 1u)->shift) {   /* the first level where the root moves: he says so first */
        wn.ph = WN_NEXT;
        wn.p.n = 0;
        wn_say(WN_L_SHIFT[0], 0);
        return;
    }
    wn_round();
}

static void wn_pick_shot(void)           /* about two right answers in five cut away from the desk, never the same shot twice running */
{
    wn.shot = WC_DESK;
    if (wn_force_shot)
        wn.shot = wn_force_shot;
    else if (eo_rng(&eo_seed) % 5u < 2u) {
        wn.shot = (uint8_t)(1u + eo_rng(&eo_seed) % ((uint32_t)WC_N - 1u));
        if (wn.shot == wn.shot_last)
            wn.shot = (uint8_t)(wn.shot + 1u < (uint32_t)WC_N ? wn.shot + 1u : 1u);
    }
    wn_force_shot = 0;
    if (wn.shot)
        wn.shot_last = wn.shot;
}

static void wn_card_show(uint32_t c)     /* a story card, or the question it ends on */
{
    wn.card = (uint8_t)c;
    wn.t0 = plat_ms();
    wn.shot = WN_CARD[c].shot;
    wn_say(WN_CARD[c].line, 0);
    if (wn.shot == WC_YESNO || wn.shot == WC_QUIZ) {
        wn.ph = WN_ASK;
        app_say(wn.shot == WC_YESNO ? "WERE YOU LISTENING" : "FAVORITE COLOR", wn.shot == WC_YESNO ? "YES OR NO" : "GREY OR GREY");
    }
}

static uint32_t wn_story(void)           /* is there a card for this place? shows it */
{
    uint32_t c;
    for (c = 0; c < WN_NL(WN_CARD); c++)
        if (WN_CARD[c].lvl == wn.lvl && WN_CARD[c].at == wn.prog) {
            wn_card_show(c);
            return 1;
        }
    return 0;
}

static uint32_t wn_choices(void)
{
    return wn.shot == WC_QUIZ ? 3u : 2u;
}

static void wn_reply(uint32_t k)         /* the question is answered: yes and no both start him over */
{
    uint32_t quiz = wn.shot == WC_QUIZ;
    wn.ph = WN_RIGHT;
    wn.card = WN_NOCARD;
    wn.tag = 0;
    wn.t0 = plat_ms();
    if (quiz) {
        wn.shot = k == 2u ? WC_EYES : WC_FULL;
        wn_say(k == 2u ? "That's my second favorite. Close." : "You were listening.", 0);
    } else {
        wn.shot = WC_CLIP;
        wn_say(k == 0u ? "Very good. I'll start over. I have a paperclip collection." : "Understood. I'll start over. I have a paperclip collection.", 0);
    }
}

static void wn_right(void)               /* found first try or not: a right answer; only a first try counts */
{
    uint32_t slip = 0, pos = (uint32_t)wn.p.pos + 1u;
    wn.ph = WN_RIGHT;
    wn.t0 = plat_ms();
    wn.card = WN_NOCARD;
    wn.tag = 1;
    seq_on = 0;
    mv_sfx(0, 0, 110, 19, V_TRI);        /* filed: one soft blip */
    seq_n = 1;
    seq_end = 140;
    eo_seq_start(0, 0);
    wn.playing = 0;
    if (!wn.tries)
        wn.prog++;
    app_say("CORRECT", "");
    if (!wn_force_shot && !wn_force_slip && !wn.tries && wn_story())
        return;                          /* a piece of his story, in place of the usual line */
    wn_pick_shot();
    wn.slip_ago = (uint8_t)(wn.slip_ago < 99u ? wn.slip_ago + 1u : 99u);
    if (wn.lvl >= 3u && (wn_force_slip || (wn.slip_ago >= 3u && eo_rng(&eo_seed) % 5u == 0u)))
        slip = 1;
    wn_force_slip = 0;
    if (slip) {
        wn.slip_ago = 0;
        if (wn.lvl >= 10u)
            wn_say(wn_pick(WS_SLIP3, WN_L_SLIP3, WN_NL(WN_L_SLIP3)), pos);
        else if (wn.lvl >= 7u)
            wn_say(wn_pick(WS_SLIP2, WN_L_SLIP2, WN_NL(WN_L_SLIP2)), pos);
        else {
            wn_say(wn_pick(WS_SLIP1, WN_L_SLIP1, WN_NL(WN_L_SLIP1)), pos);
            if (wn.last_line[WS_SLIP1] == 0u)
                wn.shot = WC_LUNCH;      /* lunch at his desk */
        }
    } else
        wn_say(wn_pick(WS_RIGHT, WN_L_RIGHT, WN_NL(WN_L_RIGHT)), pos);
}

static void wn_wrong(uint32_t name)      /* both versions again, the changed note lit */
{
    wn.ph = WN_TEACH;
    wn.tries++;
    if (name)
        wn_say(wn_pick(WS_WRONG, WN_L_WRONG_NOTE, WN_NL(WN_L_WRONG_NOTE)), 0);
    else
        wn_say(wn_pick(WS_WRONG, WN_L_WRONG, WN_NL(WN_L_WRONG)), 0);
    wn_play_both(1);
    app_say("INCORRECT", "");
}

static void wn_after(void)               /* a right answer's line is done: the next round, or the level is passed */
{
    uint32_t c = wn.card;
    if (c != WN_NOCARD && c + 1u < WN_NL(WN_CARD) && WN_CARD[c + 1u].lvl == WN_CARD[c].lvl && WN_CARD[c + 1u].at == WN_CARD[c].at) {
        wn.tag = 0;
        wn_card_show(c + 1u);            /* he isn't finished */
        return;
    }
    wn.card = WN_NOCARD;
    if (wn.prog >= wn_level(wn.lvl)->rounds) {
        if (WN_TOP < wn.lvl) {           /* a level passed is kept, now, in the quiet */
            WN_TOP = wn.lvl;
            set_dirty = 1;
            store_now();
        }
        if (wn.lvl >= WN_LEVELS) {
            wn.ph = WN_DONE;
            wn_say(WN_L_DONE[0], 0);
            app_say("ALL LEVELS", "COMPLETE");
        } else {
            wn.ph = WN_UP;
            seq_on = 0;                  /* three flat notes, the same pitch: a celebration, by procedure */
            mv_sfx(0, 0, 150, 14, V_TRI);
            mv_sfx(1, 260, 150, 14, V_TRI);
            mv_sfx(2, 520, 260, 14, V_TRI);
            seq_n = 3;
            seq_end = 800;
            eo_seq_start(0, 0);
            wn_say(wn_pick(WS_UP, WN_L_UP, WN_NL(WN_L_UP)), wn.lvl + 1u);
            app_say("LEVEL UP", "");
        }
        return;
    }
    wn_round();
}

static void wn_press(uint32_t new_keys, uint32_t new_btn)
{
    uint32_t k;
    if (new_btn & (1u << B_HOME)) {
        wn_end();
        return;
    }
    switch (wn.ph) {
    case WN_TITLE:
        if (new_btn & (1u << B_PLAY))
            wn_begin_level();
        return;
    case WN_LISTEN:
        return;                          /* (it is playing: a key now would be a guess before the second play) */
    case WN_SPOT:
        if (new_btn & (1u << B_PLAY)) {
            wn_say(WN_L_AGAIN[0], 0);
            wn.ph = WN_LISTEN;
            wn_play_both(0);
            return;
        }
        for (k = 0; k <= (uint32_t)WN_KEY_MAX; k++) {
            int pos;
            if (!(new_keys & (1u << k)))
                continue;
            pos = wn_pos_of_key(k, wn.p.n);
            if (pos < 0)
                continue;                /* not a position key: nothing */
            wn.pick = (uint8_t)pos;
            if (pos == (int)wn.p.pos) {
                if (wn_level(wn.lvl)->name) {
                    wn.ph = WN_NAME;
                    wn_say(WN_L_NAME[0], (uint32_t)wn.p.pos + 1u);
                    app_say("PLAY THE NOTE", "IT BECAME");
                } else
                    wn_right();
            } else
                wn_wrong(0);
            return;
        }
        return;
    case WN_NAME:
        if (new_btn & (1u << B_PLAY)) {
            wn_say(WN_L_AGAIN[0], 0);
            wn_play_one(2u);
            return;
        }
        for (k = 0; k <= (uint32_t)WN_KEY_MAX; k++)
            if (new_keys & (1u << k)) {
                wn.played = (int8_t)k;
                if (k == wn_key(&wn.p, 2u, wn.p.pos))
                    wn_right();
                else
                    wn_wrong(1);
                return;
            }
        return;
    case WN_RIGHT:
        if (new_keys || (new_btn & (1u << B_PLAY)))
            wn_after();
        return;
    case WN_ASK:
        for (k = 0; k < wn_choices(); k++)
            if (new_keys & (1u << WN_POS_KEY[k])) {
                wn_reply(k);
                return;
            }
        return;
    case WN_TEACH:
        if (!wn.playing && (new_keys || (new_btn & (1u << B_PLAY))))
            wn_round();                  /* a new melody: the missed one does not count */
        return;
    case WN_NEXT:
        if (new_keys || (new_btn & (1u << B_PLAY)))
            wn_round();
        return;
    case WN_UP:
        if (!seq_on && (new_btn & (1u << B_PLAY))) {
            wn.lvl++;
            wn_begin_level();
        }
        return;
    case WN_DONE:
        if (new_btn & (1u << B_PLAY))
            wn_title();
        return;
    }
}

static int32_t wn_sounding(uint32_t *play)   /* the sequenced note sounding now (-1: none), and its play */
{
    uint32_t i, p = seq_pos;
    if (!seq_on || !wn.playing)
        return -1;
    for (i = 0; i < wn.sq_n; i++)
        if (p >= seq_at[i] && p < (uint32_t)seq_at[i] + seq_len[i]) {
            *play = wn.sq_play[i];
            return (int32_t)i;
        }
    return -1;
}

static void wn_tick(uint32_t now)
{
    static int32_t last_s = -2;
    uint32_t pl = 0;
    int32_t s = wn_sounding(&pl);
    if (s != last_s) {                   /* a note starts or stops: the boxes follow it */
        last_s = s;
        ui.redraw = 1;
    }
    if (wn.playing && !seq_on) {         /* the plays are over */
        wn.playing = 0;
        if (wn.ph == WN_LISTEN) {        /* (a replay on a name question stays a name question: it never leaves WN_NAME) */
            wn.ph = WN_SPOT;
            wn.t0 = now;
            wn_say(WN_L_SPOT[0], 0);
            app_say("WHICH POSITION", "");
        }
        ui.redraw = 1;
    }
    if ((wn.ph == WN_SPOT && now - wn.t0 >= WN_CREEP_AT && now - wn.t0 < WN_CREEP_AT + WN_CREEP_MS + 200u) || (wn.ph == WN_RIGHT && (wn.shot == WC_PUSH || wn.shot == WC_FULL || wn.shot == WC_WIDE || wn.shot == WC_EYES))) {
        static uint32_t last_cam;        /* a moving camera: about ten pictures a second */
        if (now / 100u != last_cam) {
            last_cam = now / 100u;
            ui.redraw = 1;
        }
    }
    {                                    /* at his desk he blinks, now and then */
        uint8_t b = (uint8_t)((wn.ph == WN_TITLE || wn.ph == WN_SPOT || wn.ph == WN_ASK) && now % 8000u < 160u);
        if (b != wn.blink) {
            wn.blink = b;
            ui.redraw = 1;
        }
    }
    if (wn.ph == WN_DONE) {              /* the blank's cursor blinks */
        static uint32_t last_bl;
        if (now / 700u != last_bl) {
            last_bl = now / 700u;
            ui.redraw = 1;
        }
    }
    if (wn.ph == WN_RIGHT && now - wn.t0 >= WN_RIGHT_MS + (uint32_t)eo_strlen(wn.line) * 25u)
        wn_after();
}

static void wn_key_levels(uint32_t *bright, uint32_t *mid, uint32_t *dim)
{
    uint32_t pl = 0;
    int32_t s;
    *bright = ui.keys;
    *mid = 0u;
    *dim = 0u;
    if (wn.ph == WN_TITLE || wn.ph == WN_UP || wn.ph == WN_DONE || wn.ph == WN_NEXT)
        return;
    s = wn_sounding(&pl);
    if (s >= 0 && pl == 0u)
        *mid = 1u << seq_key[s];         /* the root, while it sounds alone: a softer light than the melody's */
    if (s >= 0 && WN_MEL(pl) && !(wn.ph == WN_NAME && wn.sq_idx[s] == wn.p.pos))
        *bright |= 1u << seq_key[s];     /* every melody note lights its key as it sounds, in both plays (only a replay on a name question leaves the changed note dark: that key is the answer) */
    if (wn.ph == WN_ASK) {
        uint32_t k;
        for (k = 0; k < wn_choices(); k++)
            *dim |= 1u << WN_POS_KEY[k];
        return;
    }
    if (wn.ph == WN_SPOT)
        *dim = wn_pos_mask(wn.p.n);      /* the position keys glow: press the number that changed */
    if (wn.ph == WN_NAME)
        *mid = 1u << wn.p.root2;         /* the root of the changed play, steady: play the note it became */
    if (wn.ph == WN_TEACH && !wn.playing)
        *dim = 1u << WN_POS_KEY[wn.p.pos];   /* the position that changed, once the plays are over (during them the keys show the notes, and the screen marks the position) */
    if (wn.ph == WN_RIGHT)
        *mid = 1u << WN_POS_KEY[wn.p.pos];
}

/* ---- the screen: graph paper, the inspector, his clipboard, the numbered positions, and what he says */
#define WN_INK EO_RGB(185, 175, 155)
static int32_t wn_px(const void *s, int32_t x, int32_t y)   /* one pixel of him: the pose, his portrait's head, and his eyes when they move */
{
    static const uint8_t *const RUNS[3] = {WN_POSE_CLIP, WN_POSE_BACK, WN_POSE_LUNCH};
    if ((wn.look || wn.blink) && wn.pose != WP_BACK && y >= 18 && y <= 25) {
        int32_t e, c;
        for (e = 0; e < 2; e++) {
            c = e ? 57 : 38;             /* the pupil is c and c + 1 wide, on rows 21 and 22 */
            if (x < c - 3 || x > c + 4)
                continue;
            if (wn.blink)
                return spr_pal[y == 22 ? 14u : 5u];
            if (x >= c - 2 && x <= c + 3 && y >= 19 && y <= 24 && !((x == c - 2 || x == c + 3) && (y == 19 || y == 24)))
                return spr_pal[(x == c + wn.look || x == c + 1 + wn.look) && (y == 21 || y == 22) ? 14u : 1u];
        }
    }
    if (wn.pose <= WP_THUMB || (y < 33 && ((wn.pose == WP_CLIP && x >= 29) || (wn.pose == WP_LUNCH && x >= 15))))
        return cast_px(s, x, y);
    if (wn.row_pose != wn.pose || y < wn.row_y || wn.row_y == 0xFFu) {   /* from the top of the picture */
        wn.row_pose = wn.pose;
        wn.row_y = 0xFFu;
        wn.run_at = 0;
        wn.run_left = 0;
    }
    while (wn.row_y != (uint8_t)y) {     /* unpack rows up to this one */
        uint32_t i;
        for (i = 0; i < 96u; i++) {
            if (!wn.run_left) {
                uint8_t b = RUNS[wn.pose - WP_CLIP][wn.run_at++];
                wn.run_left = (uint8_t)((b & 31u) + 1u);
                wn.run_col = WN_POSE_COL[b >> 5];
            }
            wn.run_left--;
            wn.row[i] = wn.run_col;
        }
        wn.row_y++;
    }
    return wn.row[x] ? (int32_t)spr_pal[wn.row[x]] : -1;
}

static void wn_paint(uint32_t pose, int32_t ox, int32_t oy, int32_t num, int32_t den)
{
    if (!eo_res_ok())
        return;
    wn.pose = (uint8_t)pose;
    spr_pal = EO_CAST_PAL[WN_HEDGEHOG];
    spr_paint(wn_px, EO_CASTP(WN_HEDGEHOG, pose == WP_THUMB ? 1u : 0u), EO_CAST_W, EO_CAST_H, ox, oy, num, den);
}

static void wn_says(void)                /* what he says: in a plain box, no typing, no flourish */
{
    mrect(0, 158, 240, 82, EO_RGB(46, 46, 42));            /* (covers whatever of him hangs below the desk) */
    mrect(4, 158, 232, 78, EO_RGB(20, 20, 18));
    mrect(4, 158, 232, 1, WN_INK);
}

static void wn_shot(uint32_t now)        /* the cutaways: the whole picture above his line, no clipboard and no boxes */
{
    uint32_t t = now - wn.t0;
    char st[12] = "CORRECT: 0";
    mrect(0, 0, 240, 158, EO_RGB(58, 59, 54));
    switch (wn.shot) {
    case WC_FULL:                        /* all of him, feet included, with nothing around him */
        mrect(0, 136, 240, 22, EO_RGB(44, 42, 38));
        wn_paint(t < 900u ? WP_IDLE : WP_THUMB, 24, 10, 2, 1);      /* a thumbs up, after some thought */
        break;
    case WC_WIDE:                        /* very far away, alone at the water cooler */
        mrect(0, 118, 240, 40, EO_RGB(44, 42, 38));
        mrect(0, 116, 240, 2, EO_RGB(34, 33, 30));
        mrect(22, 24, 58, 46, EO_RGB(84, 86, 80));              /* a window; the blinds are shut */
        { int32_t i; for (i = 0; i < 9; i++) mrect(24, 26 + i * 5, 54, 3, EO_RGB(112, 113, 104)); }
        mrect(170, 74, 20, 26, EO_RGB(120, 150, 165));          /* the bottle */
        mrect(173, 70, 14, 4, EO_RGB(120, 150, 165));
        mrect(173, 78, 3, 18, EO_RGB(165, 190, 200));
        mrect(167, 100, 26, 34, EO_RGB(196, 194, 184));         /* the cooler */
        mrect(174, 106, 4, 4, EO_RGB(70, 90, 150));
        mrect(182, 106, 4, 4, EO_RGB(150, 70, 60));
        wn_paint(t < 1500u ? WP_IDLE : WP_THUMB, 90, 66, 1, 1);
        break;
    case WC_PUSH: {                      /* a slow, dramatic push in on a face that does nothing */
        int32_t z = 512 + (int32_t)((t < 3600u ? t : 3600u) * 640u / 3600u);
        wn.blink = t >= 2000u && t < 2300u;                         /* one blink, at the wrong moment */
        wn_paint(WP_IDLE, 120 - 48 * z / 256, 80 - 22 * z / 256, z, 256);
        wn.blink = 0;
        break;
    }
    case WC_EYES:                        /* very close: only his eyes move, to the clipboard and back */
        wn.look = t >= 900u && t < 1900u ? 2 : 0;
        wn_paint(WP_IDLE, 120 - 48 * 5, 80 - 24 * 5, 5, 1);
        wn.look = 0;
        break;
    case WC_BACK:                        /* he has turned away */
        mrect(0, 136, 240, 22, EO_RGB(44, 42, 38));
        wn_paint(WP_BACK, 24, 10, 2, 1);
        break;
    case WC_CLIP:                        /* he shows you one */
        wn_paint(WP_CLIP, 24, 14, 2, 1);
        break;
    case WC_LUNCH:
        wn_paint(WP_LUNCH, 24, 14, 2, 1);
        break;
    case WC_BOARD:                       /* the clipboard, as if it mattered */
        wn_paint(WP_IDLE, 120 - 62 * 5, 80 - 48 * 5, 5, 1);
        break;
    default:                             /* the thriller angle */
        spr_rc = 248;
        spr_rs = 64;
        spr_rx = 120;
        spr_ry = 80;
        if (eo_res_ok()) {
            spr_pal = EO_CAST_PAL[WN_HEDGEHOG];
            spr_paint_rot(cast_px, EO_CASTP(WN_HEDGEHOG, 1u), EO_CAST_W, EO_CAST_H, 120 - 48 * 3, 80 - 26 * 3, 3, 1);
        }
        spr_rc = 256;
        spr_rs = 0;
        break;
    }
    st[9] = (char)('1' + wn.p.pos);      /* the answer still shows, in words */
    if (wn.tag) {
        mrect(4, 4, text_w(&FONT_XS, st) + 10, 19, EO_RGB(60, 150, 70));
        mtext(9, 7, &FONT_XS, st, C_WHITE);
    }
    wn_says();
    if (wn.line)
        pp_wrap(10, 164, 220, &FONT_S, wn.line, C_WHITE, 17, 0);
}

static void wn_scene(uint32_t now)
{
    static const char *const PL[8] = {"C", "D", "E", "F", "G", "A", "B", "C"};
    uint32_t pl = 0, i, n = wn.p.n;
    int32_t s = wn_sounding(&pl), x0, y;
    char lb[24];
    if (wn.ph == WN_RIGHT && wn.shot) {
        wn_shot(now);
        return;
    }
    mrect(0, 0, 240, 240, EO_RGB(46, 46, 42));             /* the office: grey, and graph paper, because of course */
    for (i = 0; i < 20u; i++) {
        mrect((int32_t)i * 12, 28, 1, 212, EO_RGB(56, 57, 52));
        mrect(0, 28 + (int32_t)i * 12, 240, 1, EO_RGB(56, 57, 52));
    }
    {                                    /* the inspector, up close (his other pose only for a right answer); the desk or his line's box covers the rest of him. Think for long and he leans in, very slowly, about his eyes */
        int32_t z = 512;
        if (wn.ph == WN_SPOT && now - wn.t0 > WN_CREEP_AT) {
            uint32_t c = now - wn.t0 - WN_CREEP_AT;
            z += (int32_t)((c < WN_CREEP_MS ? c : WN_CREEP_MS) * 330u / WN_CREEP_MS);
        }
        wn_paint(wn.ph == WN_RIGHT || wn.ph == WN_UP ? WP_THUMB : WP_IDLE, 62 - 48 * z / 256, 72 - 22 * z / 256, z, 256);
    }
    mrect(0, 0, 240, 26, C_BLACK);
    mgame(4, &FONT_B, "WRONG NOTE", WN_INK);
    lb[0] = 'L'; lb[1] = 'V'; lb[2] = ' ';
    if (wn.lvl >= 10u) { lb[3] = (char)('0' + wn.lvl / 10u); lb[4] = (char)('0' + wn.lvl % 10u); lb[5] = 0; }
    else { lb[3] = (char)('0' + wn.lvl); lb[4] = 0; }
    mtext(4, 8, &FONT_XS, lb, C_GRAY);
    if (wn.ph != WN_TITLE) {                               /* the rounds toward the level: small squares, filed */
        uint32_t r = wn_level(wn.lvl)->rounds;
        for (i = 0; i < r; i++)
            mrect(236 - (int32_t)(r - i) * 6, 10, 4, 6, i < wn.prog ? WN_INK : EO_RGB(70, 68, 60));
    }
    /* the clipboard */
    mrect(130, 34, 108, 76, EO_RGB(120, 92, 60));
    mrect(133, 37, 102, 70, EO_RGB(232, 228, 214));
    mrect(168, 31, 32, 8, EO_RGB(150, 150, 150));
    {
        const char *h = "INSPECTION", *t = "";
        uint16_t tc = EO_RGB(60, 60, 60);
        switch (wn.ph) {
        case WN_TITLE: h = "INSPECTION"; t = "PLAY: BEGIN"; break;
        case WN_LISTEN: h = s >= 0 && pl == 2u ? "PLAY 2 OF 2" : s >= 0 && pl == 1u ? "PLAY 1 OF 2" : "LISTEN"; t = "LISTENING"; break;
        case WN_SPOT: h = "WHICH ONE"; t = "CHANGED?"; break;
        case WN_NAME: h = "PLAY THE NOTE"; t = "IT BECAME"; break;
        case WN_RIGHT: h = "CORRECT"; t = "FILED"; tc = EO_RGB(40, 110, 50); break;
        case WN_TEACH: h = "INCORRECT"; t = wn.playing ? "FOR REFERENCE" : "ANY KEY: NEXT"; tc = EO_RGB(150, 40, 40); break;
        case WN_NEXT: h = "MEMO"; t = "ANY KEY: NEXT"; break;
        case WN_UP: h = "PROMOTION"; t = "PLAY: NEXT LEVEL"; tc = EO_RGB(40, 110, 50); break;
        case WN_ASK: h = "A QUESTION"; t = "PRESS ONE"; break;
        case WN_DONE: h = "COMPLETE"; t = "PLAY: AGAIN"; break;
        }
        mtext(184 - text_w(&FONT_S, h) / 2, 46, &FONT_S, h, EO_RGB(30, 30, 30));
        mrect(138, 66, 92, 1, EO_RGB(170, 170, 160));
        mtext(184 - text_w(&FONT_XS, t) / 2, 74, &FONT_XS, t, tc);
        if (wn.ph == WN_TITLE) {
            mtext(184 - text_w(&FONT_XS, "K1: LEVEL") / 2, 88, &FONT_XS, "K1: LEVEL", EO_RGB(110, 110, 100));
        } else if (wn.p.tune != 0xFFu && n && wn.ph != WN_NEXT && wn.ph != WN_UP && wn.ph != WN_DONE && wn.ph != WN_ASK) {
            const char *tn = WN_TUNE[wn.p.tune].name;  /* the tune's name, smallest print */
            mtext(184 - text_w(&FONT_XS, tn) / 2, 88, &FONT_XS, tn, EO_RGB(110, 110, 100));
        }
    }
    if (wn.ph == WN_ASK) {               /* his question's answers, on the desk, over their keys */
        uint32_t c = wn_choices();
        const char *const *w = c == 3u ? WN_CH_GREY : WN_CH_YN;
        mrect(0, 116, 240, 42, EO_RGB(34, 33, 30));
        mrect(0, 116, 240, 2, EO_RGB(96, 88, 72));
        x0 = (240 - (int32_t)c * 76 + 4) / 2;
        for (i = 0; i < c; i++) {
            int32_t x = x0 + (int32_t)i * 76;
            mrect(x, 121, 72, 22, c == 3u ? i == 2u ? EO_RGB(160, 160, 160) : EO_RGB(110, 110, 110) : EO_RGB(70, 68, 60));
            mtext(x + 36 - text_w(&FONT_XS, w[i]) / 2, 126, &FONT_XS, w[i], c == 3u && i == 2u ? C_BLACK : C_WHITE);
            mtext(x + 36 - text_w(&FONT_XS, PL[i]) / 2, 145, &FONT_XS, PL[i], C_GRAY);
        }
    }
    /* the numbered positions, over the keys they stand for */
    if (n && wn.ph != WN_ASK && wn.ph != WN_TITLE && wn.ph != WN_UP && wn.ph != WN_DONE && wn.ph != WN_NEXT) {
        x0 = (240 - (int32_t)n * 28 + 4) / 2;
        mrect(0, 116, 240, 42, EO_RGB(34, 33, 30));        /* his desk, in front of him: the positions lie on it */
        mrect(0, 116, 240, 2, EO_RGB(96, 88, 72));
        if (n <= 6u) {                                     /* room for his things: the mug (grey), one paperclip, the stapler */
            mrect(6, 127, 15, 17, C_BLACK);
            mrect(20, 130, 5, 9, C_BLACK);
            mrect(20, 132, 3, 5, EO_RGB(34, 33, 30));
            mrect(7, 128, 13, 15, EO_RGB(140, 140, 138));
            mrect(9, 130, 2, 10, EO_RGB(172, 172, 168));
            mrect(29, 131, 6, 12, EO_RGB(190, 190, 184));
            mrect(30, 132, 4, 10, EO_RGB(34, 33, 30));
            mrect(31, 134, 2, 7, EO_RGB(190, 190, 184));
            mrect(207, 139, 28, 5, C_BLACK);
            mrect(209, 129, 25, 8, C_BLACK);
            mrect(228, 135, 6, 6, C_BLACK);
            mrect(210, 130, 23, 5, EO_RGB(131, 117, 106));
            mrect(208, 140, 26, 3, EO_RGB(98, 89, 74));
        }
        for (i = 0; i < n; i++) {
            int32_t x = x0 + (int32_t)i * 28;
            uint16_t bg = EO_RGB(70, 68, 60), fg = C_WHITE;
            char num[2] = {(char)('1' + i), 0};
            if (s >= 0 && WN_MEL(pl) && wn.sq_idx[s] == i) {
                bg = pl == 1u ? C_WHITE : C_AMB;           /* the note sounding now: white in the first play, amber in the second */
                fg = C_BLACK;
            }
            if ((wn.ph == WN_RIGHT || wn.ph == WN_NAME) && i == wn.p.pos) {
                bg = EO_RGB(60, 150, 70);
                fg = C_WHITE;
            }
            if (wn.ph == WN_TEACH && i == wn.p.pos && !(s >= 0 && WN_MEL(pl) && wn.sq_idx[s] == i)) {
                bg = EO_RGB(190, 60, 50);
                fg = C_WHITE;
            }
            if (wn.ph == WN_TEACH && wn.pick == i && i != wn.p.pos) {
                mrect(x - 2, 119, 28, 26, EO_RGB(120, 120, 120));
            }
            mrect(x, 121, 24, 22, bg);
            mtext(x + 12 - text_w(&FONT_S, num) / 2, 122, &FONT_S, num, fg);
            mtext(x + 12 - text_w(&FONT_XS, PL[i]) / 2, 145, &FONT_XS, PL[i], C_GRAY);
        }
    }
    wn_says();
    y = 164;
    if (wn.line)
        y = pp_wrap(10, y, 220, &FONT_S, wn.line, C_WHITE, 17, 0);
    if (wn.ph == WN_DONE) {              /* the sign-off, and where his name would go: a blank line, waiting */
        mtext(10, y + 4, &FONT_S, "Sincerely,", C_WHITE);
        mrect(10, y + 38, 90, 1, C_GRAY);
        if ((now / 700u) & 1u)
            mrect(10, y + 25, 2, 12, C_GRAY);
    }
}

static void wn_bands(uint32_t now)
{
    static const uint8_t HY[3] = {0, 80, 160};
    uint32_t i;
    for (i = 0; i < 3u; i++) {
        mv_oy = HY[i];
        mv_h = 80;
        cv_begin(240, 80, C_BLACK);
        wn_scene(now);
        cv_blit(0, HY[i]);
    }
}
