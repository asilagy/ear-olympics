/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 asilagy */
/* Wrong Note: the hedgehog inspector's game. Included into app.c (one unity build) after Van, before the select's "go".
 * A melody plays, then plays again with something changed. You press the number of what changed: a note, or on the long
 * melodies a bar (1 to 8 are the white keys C4 to C5; ALL CLEAR is the key after the last number). A miss plays both
 * versions again with the answer marked, so every mistake is a lesson. Untimed. The levels and the puzzles are in
 * eo_wrongnote.h; this is the round, the screen and his lines (the dialogue sheet: docs/WRONG-NOTE-LINES.md, a draft).
 * His voice: a by-the-books accountant who writes like a stiff business email. Some people say he's boring; he says he's
 * consistent, and he isn't quite sure (owner, 25 Dec). He introduces himself, and he talks before some of the melodies. */
#include "eo_wrongnote.h"
#include "eo_wn_poses.h"

enum { WN_TITLE, WN_LISTEN, WN_SPOT, WN_RIGHT = 4, WN_TEACH, WN_NEXT, WN_UP, WN_DONE, WN_ASK };
#define WN_HEDGEHOG 6u                   /* the hedgehog in the cast pictures (app/res/eo_cast.h) */
#define WN_SAVE set.van_hx[2]            /* the settings record's last spare byte: the levels passed (0 to 12), and WN_MET */
#define WN_MET 0x80u                     /* he has introduced himself */
#define WN_TOP (WN_SAVE & 0x0Fu)
#define WN_RIGHT_MS 2600u                /* a right answer: his line, then the next round by itself (any key goes on sooner) */
#define WN_ROOT_NOTE_MS 900u             /* the root alone, only before a second play on a moved root */
#define WN_GAP_MS 700u                   /* between the two plays */
#define WN_ALL 0xFFu                     /* every bar */
#define WN_MEL(pl) ((pl) == 1u || (pl) == 2u)   /* a melody note (not the root or the thud) */

struct wn_talk { const char *line; uint8_t shot; };   /* a card before a melody: what he says, and the shot */

/* the camera: at his desk while there is something to hear or answer; now and then a right answer cuts to another shot */
enum { WC_DESK, WC_FULL, WC_WIDE, WC_PUSH, WC_BOARD, WC_TILT, WC_EYES, WC_BACK, WC_N, WC_CLIP = WC_N, WC_LUNCH, WC_YESNO, WC_QUIZ };   /* (up to WC_N: any answer may get them; after it: only the lines that ask for them) */
enum { WP_IDLE, WP_THUMB, WP_CLIP, WP_BACK, WP_LUNCH };   /* his poses: the first two are his cast portrait, the others are code (eo_wn_poses.h) */
#define WN_CREEP_AT 7000u                /* thinking this long: he starts to lean in, very slowly */
#define WN_CREEP_MS 24000u               /* and is as close as he gets after this much longer */
static uint8_t wn_force_shot;            /* a test hook: the next right answer's shot */

static PLAT_POOL struct {
    wn_puzzle_t p;
    uint8_t ph, lvl, prog, pick, found, tries, playing, slip_ago, visits, said_n, sq_n, shot, shot_last, card, tag;
    uint8_t q_n, q_i, q_memo, chat, chat_ago;    /* his cards before a melody: how many, which one, the level's memo comes after them; the next chat, and answers since the last */
    const struct wn_talk *q;
    uint8_t pose, blink, row_y, row_pose, run_left, run_col, row[96];   /* the pose painter: the row it last unpacked */
    int8_t look;                                 /* his eyes, in pixels to the side */
    uint16_t run_at;
    uint8_t sq_play[SEQ_CAP], sq_box[SEQ_CAP];   /* each sequenced note: which play (0 the root, 1, 2) and which box */
    uint8_t last_line[12];                       /* per line set: the last one said, so none repeats back to back */
    uint32_t t0;
    const char *line;                            /* what he is saying now */
    char buf[96];                                /* a line with the position or level filled in */
} wn;

/* ---- his lines (the approved drafts; '#' is the position or the level) */
static const char *const WN_L_HELLO[] = {"Hello. I'll be inspecting today. Please hold all questions until the end of the melody."};
static const char *const WN_L_BACK[] = {"You came back. Noted.", "Did you have a nice weekend. I reorganized my folders.", "You came back. I wasn't keeping track. Visit #."};
static const char *const WN_L_ASK[] = {"Hope this finds you well. Please see the attached melody.", "Per procedure, I will play it twice. This is the standard number.", "Gentle reminder: one note has been changed."};   /* (the last: only when that is so) */
static const char *const WN_L_AGAIN[] = {"Just circling back on the melody."};
/* your turn, by what there is to find */
#define WN_T_NOTE "Which position has changed. Please press its number."
#define WN_T_TWO "Two notes have changed. Please press both numbers."
#define WN_T_SWAP "Two notes traded places. Please press both numbers."
#define WN_T_TIME "Which note came early or late. Please press its number."
#define WN_T_BAR "Which line item has the discrepancy. Please press its number."
#define WN_T_BARS "Two line items have a discrepancy. Please press both numbers."
#define WN_T_CLEAR "Please press the line item. Or ALL CLEAR, if everything is in order."
#define WN_T_MORE "Correct. That is one. There is another."
static const char *const WN_L_RIGHT[] = {"Position #. Correct. I'll make a note of it.", "That is accurate. Filed.", "Good. That matches my records.", "Thank you for your prompt response. Position # is correct.", "Confirmed. I have updated the records accordingly."};
static const char *const WN_L_WRONG[] = {"That is not the position. Here are both versions, for your reference.", "Incorrect. It happens. I have it in a spreadsheet.", "Per my last melody, that is not the position.", "Please find both versions below for your reference.", "Apologies for any confusion. Please advise."};
static const char *const WN_L_WRONG_BAR[] = {"That line item is in order. This is the one that isn't.", "Incorrect. It happens. I have it in a spreadsheet.", "Apologies for any confusion. Please advise."};
#define WN_W_FALSE "Nothing was wrong there. Here it is twice. I also look for problems when it's going well."
#define WN_W_MISSED "It was not all clear. It rarely is."
static const char *const WN_L_RIGHT_BAR[] = {"Confirmed. There is a discrepancy in line item #.", "That is accurate. Filed.", "Line item #. Correct. You read the whole thing. People skim."};
static const char *const WN_L_RIGHT_TWO[] = {"Both correct. I'll make two notes of it.", "Both of them. That matches my records.", "Correct, twice. I only prepared one congratulations."};
static const char *const WN_L_RIGHT_TIME[] = {"Note #. It was off by an eighth. I felt it too.", "Correct. Note # was not on time. I've asked it for a reason."};
static const char *const WN_L_RIGHT_CLEAR[] = {"Nothing was wrong. This is the best day I've had in some time.", "All clear. I'm going to sit with that for a moment."};
static const char *const WN_L_UP[] = {"You have advanced one level. Paperwork to follow.", "Congratulations. There is no cake. Cake was not approved.", "Pleased to inform you of your promotion to level #.", "Please review the updated terms. Best regards."};
/* he introduces himself: before the first melody ever, and whenever you start level 1 (0.55.298: the owner's idea and some of his words) */
static const struct wn_talk WN_INTRO[] = {
    {"Hello. I run this game. It's called Wrong Note.", WC_DESK},
    {"There's a right way and a wrong way to do things. I follow the steps I was given. In order.", WC_BOARD},
    {"Some people say I'm boring.", WC_FULL},
    {"I say I'm consistent.", WC_PUSH},
    {"I practiced saying that in the mirror. The mirror also seemed tired.", WC_EYES},
    {"The cat has a theme song. I have a clipboard. It's a good clipboard.", WC_BOARD},
    {"This is usually when people leave. I'll look at the wall so it isn't awkward.", WC_BACK},
    {"You're still here. Okay. Good. I didn't plan this far.", WC_EYES},
    {"I'll play a melody twice. The second time, one note is wrong. Tell me which one.", WC_DESK},
};
/* a level's news, before its first melody: what is new, and then he keeps talking */
static const struct wn_talk WN_MEMO[WN_LEVELS - 1u][2] = {   /* from level 2 */
    {{"I wrote the next melodies myself. Please be honest.", WC_DESK}, {"Not completely honest.", WC_EYES}},
    {{"There will be two wrong notes this time. Please find both.", WC_DESK}, {"I know it's a lot. I believe in you. Professionally.", WC_FULL}},
    {{"Two notes have traded places. Please find both.", WC_DESK}, {"Nobody has ever asked to trade places with me. I did check.", WC_WIDE}},
    {{"This one is longer. It has four line items. Tell me which line item is wrong.", WC_DESK}, {"I was told people like long songs. I was told that by a long person.", WC_EYES}},
    {{"Sometimes nothing will be wrong. If so, press ALL CLEAR.", WC_DESK}, {"I've always wanted to press it.", WC_PUSH}},
    {{"The notes will all be correct. But one will come early, or late.", WC_DESK}, {"I've been late once. 2009. I still send them a card.", WC_BOARD}},
    {{"Eight line items. About thirty notes. One is wrong.", WC_DESK}, {"I had to get permission for this one. I gave it to myself. I was very firm.", WC_TILT}},
    {{"Eight line items. Two are wrong. Please find both.", WC_DESK}, {"If it gets to be too much, I'm right here. I'm always right here.", WC_WIDE}},
    {{"Note: the root will move between the two plays. A note is only wrong relative to the root.", WC_DESK}, {"I think about that more than I should.", WC_PUSH}},
    {{"A longer melody, and the root will move. Tell me which line item is wrong.", WC_DESK}, {"Everything can move and still be right. I find that comforting. Or I'm trying to.", WC_BACK}},
    {{"This is the final inspection. It has some of everything. I'll say which.", WC_DESK}, {"I'm not nervous. This is how I stand.", WC_FULL}},
};
/* the final inspection: which rule this round plays (by its level), said while it plays */
static const char *const WN_L_RULE[WN_LEVELS] = {0, 0, "Two notes will be wrong.", "Two notes will trade places.", 0, "One line item is wrong. Or none.", "One note will come early, or late.", 0, "Two line items will be wrong.", "The root will move. One note will be wrong.", "The root will move. One line item will be wrong.", 0};
/* he talks before a melody: a setup and a second thought. In order, so none repeats until all have been said; from is the first level */
static const struct { uint8_t from; struct wn_talk t[2]; } WN_CHAT[] = {
    {2, {{"I've been working on my confidence.", WC_DESK}, {"Is that okay?", WC_PUSH}}},
    {2, {{"I was told to open with a joke.", WC_DESK}, {"I've submitted one for approval.", WC_BOARD}}},
    {2, {{"Someone waved at me this morning.", WC_FULL}, {"It was for the person behind me. I waved anyway. It felt good.", WC_WIDE}}},
    {2, {{"I made you a name tag. It says PLAYER.", WC_DESK}, {"I didn't want to assume we were close.", WC_EYES}}},
    {2, {{"I was picked last for kickball.", WC_FULL}, {"There were two of us.", WC_PUSH}}},
    {3, {{"My mother says I have a calming voice.", WC_DESK}, {"She falls asleep when I call. So it's working.", WC_FULL}}},
    {3, {{"I brought a cake for the break room. Vanilla.", WC_LUNCH}, {"There's quite a lot left. If you'd like some.", WC_WIDE}}},
    {3, {{"I went to a party once. I stood by the coats.", WC_WIDE}, {"I know a lot about coats now.", WC_FULL}}},
    {3, {{"I took a personality test.", WC_BOARD}, {"It came back blank. They said that can happen.", WC_EYES}}},
    {4, {{"People say I should loosen up. So I undid a button.", WC_FULL}, {"It's on the inside.", WC_EYES}}},
    {4, {{"You're doing well. I'm very excited for you.", WC_DESK}, {"This is what that looks like.", WC_PUSH}}},
    {5, {{"I saved you a seat.", WC_DESK}, {"There's only ever been one seat. But I saved it.", WC_WIDE}}},
    {6, {{"The cat asked me my name yesterday.", WC_FULL}, {"I said it. The cat said, \"Sorry, who?\"", WC_BACK}}},
    {7, {{"You could be playing any of the other games right now.", WC_DESK}, {"I'm not going to make it weird. Thank you.", WC_BACK}}},
    {8, {{"I rehearsed this next part in the car.", WC_DESK}, {"\"Here is the melody.\" That was the part.", WC_TILT}}},
};
/* the slips, by how far into the game: faint (levels 3 to 6), more (7 to 9), most (10 to 12) */
static const char *const WN_L_SLIP1[] = {"Weather's been fine. I eat lunch at my desk. Next melody.", "It's my birthday. Not relevant to the melody. Proceeding.", "Thanks for stopping by. Most people don't. Kind regards.", "I updated my name tag. In case anyone looks. They won't. Proceeding."};
static const char *const WN_L_SLIP2[] = {"Nobody asked how my week was. Which is fine. It's not a meeting item.", "I've been very busy lately. With my game. Only with my game.", "The cat gets an audience. I get a clipboard. Both are acceptable.", "Out of office: never. No one would notice.", "Please don't hesitate to reach out. Anyone. At all."};
static const char *const WN_L_SLIP3[] = {"Players reached my game 212 times this month. The cat's: 4,000. I'm not counting. I'm an inspector.", "You can call me by my name. You don't know it. That's fine. Nobody does.", "Correct. Nobody usually gets that far. Into my game, I mean.", "Inspection complete. Inspection of the melody. Not of me.", "It's fine. It's fine. It's a good game, I think. Next.", "Did you notice the wrong note? Please confirm receipt."};
static const char *const WN_L_DONE[] = {"All twelve levels are complete. Thank you for your time."};   /* then "Sincerely," and a blank where his name goes */
#define WN_NL(a) (sizeof(a) / sizeof(a[0]))
enum { WS_BACK, WS_ASK, WS_RIGHT, WS_WRONG, WS_UP, WS_SLIP1, WS_SLIP2, WS_SLIP3, WS_CLEAR, WS_TWO, WS_BAR, WS_TIME, WS_N };   /* the sets that rotate */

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
    {5, 1, WC_FULL, "Tuesday. The stapler was empty. I went to the supply closet. I opened the door, and"},
    {5, 2, WC_PUSH, "there were staples."},
    {5, 4, WC_BOARD, "I signed for one box. It was a confident signature. I've thought about it since."},
    {8, 1, WC_FULL, "I was in an elevator with someone once. They said, \"Nice day.\" And I said,"},
    {8, 2, WC_PUSH, "\"Yes.\""},
    {8, 3, WC_BACK, "I've come up with several better answers since."},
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

static uint32_t wn_count(uint32_t m)      /* how many boxes are in a set */
{
    uint32_t n = 0;
    for (m &= 0xFFu; m; m >>= 1)
        n += m & 1u;
    return n;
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

static void wn_note(uint32_t *i, uint32_t at, uint32_t len, uint32_t key, uint32_t play, uint32_t box)
{
    if (*i >= SEQ_CAP)
        return;
    mv_sfx(*i, at, len, key, V_EPIANO);  /* his voice is the office's electric piano */
    wn.sq_play[*i] = (uint8_t)play;
    wn.sq_box[*i] = (uint8_t)box;
    (*i)++;
}

static uint32_t wn_add_play(uint32_t *i, uint32_t at, uint32_t play, uint32_t bar)   /* the melody, or one bar of it (when the root moved: the new root alone first, before the second play): -> the time after it */
{
    uint32_t tick = wn_unit() / 2u, k, t0 = bar == WN_ALL ? 0u : bar * WN_BAR, end = 0;
    if (play == 2u && wn.p.root2 != wn.p.root1) {
        wn_note(i, at, WN_ROOT_NOTE_MS - 150u, wn.p.root2, 0u, 0u);
        at += WN_ROOT_NOTE_MS;
    }
    for (k = 0; k < wn.p.n; k++) {
        uint32_t t = wn_at(&wn.p, play, k), len = wn_len(&wn.p, play, k);
        if (bar != WN_ALL && wn_box(&wn.p, k) != bar)
            continue;
        wn_note(i, at + (t - t0) * tick, len * tick * 85u / 100u, wn_key(&wn.p, play, k), play, wn_box(&wn.p, k));
        end = t - t0 + len;
    }
    return at + end * tick;
}

static void wn_start_seq(uint32_t n, uint32_t end)
{
    seq_on = 0;
    seq_n = n;
    seq_end = end;
    wn.sq_n = (uint8_t)n;
    eo_seq_start(0, 0);                  /* (his own lights: each note's answer key, as it sounds: wn_key_levels) */
    wn.playing = 1;
}

static void wn_play_both(void)           /* the original, then the changed one */
{
    uint32_t i = 0, at = wn_add_play(&i, 0, 1u, WN_ALL) + WN_GAP_MS;
    at = wn_add_play(&i, at, 2u, WN_ALL);
    wn_start_seq(i, at + 100u);
}

static void wn_play_lesson(void)         /* a miss: a low, dull thud, then both versions: all of a short melody; of a long one, only the bars that were wrong (or, if none was, the bar you pressed) */
{
    uint32_t i = 0, at = 450u, b, m = wn.p.bad ? wn.p.bad : 1u << wn.pick;
    wn_note(&i, 0, 160, 0, 0xFFu, 0);
    if (!wn.p.bybar) {
        at = wn_add_play(&i, at, 1u, WN_ALL) + WN_GAP_MS;
        at = wn_add_play(&i, at, 2u, WN_ALL);
    } else
        for (b = 0; b < wn.p.nbox; b++)
            if (m >> b & 1u) {
                at = wn_add_play(&i, at, 1u, b) + WN_GAP_MS;
                at = wn_add_play(&i, at, 2u, b) + WN_GAP_MS;
            }
    wn_start_seq(i, at + 100u);
}

static const wn_level_t *wn_rule(void)   /* the rule of this round (on level 12, one of the others') */
{
    return wn_level(wn.p.row);
}

static const char *wn_task(void)         /* your turn: what to look for */
{
    const wn_level_t *r = wn_rule();
    if (wn.found)
        return WN_T_MORE;
    if (wn.p.bybar)
        return r->clear ? WN_T_CLEAR : r->wrong > 1u ? WN_T_BARS : WN_T_BAR;
    return r->change == WN_CH_SWAP ? WN_T_SWAP : r->change == WN_CH_TIME ? WN_T_TIME : r->wrong > 1u ? WN_T_TWO : WN_T_NOTE;
}

static void wn_round(void)
{
    const wn_level_t *r;
    eo_seed_once();
    wn_generate(wn.lvl, set.root, &eo_seed, &wn.p);
    r = wn_rule();
    wn.tries = 0;
    wn.found = 0;
    wn.pick = 0xFFu;
    wn.ph = WN_LISTEN;
    if (wn.lvl >= WN_LEVELS)
        wn_say(WN_L_RULE[wn.p.row - 1u], 0);
    else
        wn_say(wn_pick(WS_ASK, WN_L_ASK, r->wrong == 1u && !r->clear && r->change != WN_CH_TIME ? 3u : 2u), 0);
    wn_play_both();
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
    uint32_t v = wn.visits, chat = wn.chat, k;
    for (k = 0; k < sizeof wn; k++)
        ((uint8_t *)&wn)[k] = 0;
    for (k = 0; k < sizeof wn.last_line; k++)
        wn.last_line[k] = 0xFFu;
    wn.p.tune = 0xFFu;
    wn.card = WN_NOCARD;
    wn.row_y = 0xFFu;
    wn.visits = (uint8_t)(v < 99u ? v + 1u : v);
    wn.chat = (uint8_t)chat;             /* (he goes on with what he hasn't told you yet) */
    if (WN_TOP > WN_LEVELS || (WN_SAVE & 0x70u)) {   /* not a real record */
        WN_SAVE = 0;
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

static void wn_talk_card(void)           /* one of his cards before a melody */
{
    wn.ph = WN_NEXT;
    wn.t0 = plat_ms();
    wn.tag = 0;
    wn.shot = wn.q[wn.q_i].shot;
    wn_say(wn.q[wn.q_i].line, 0);
}
static void wn_talk_start(const struct wn_talk *q, uint32_t n)
{
    wn.q = q;
    wn.q_n = (uint8_t)n;
    wn.q_i = 0;
    wn_talk_card();
}
static void wn_talk_next(uint32_t skip)  /* the next card (or none of the rest), then the level's news if it is still to come, then the melody */
{
    if (!skip && ++wn.q_i < wn.q_n) {
        wn_talk_card();
        return;
    }
    if (wn.q_memo) {
        wn.q_memo = 0;
        wn_talk_start(WN_MEMO[wn.lvl - 2u], 2u);
        return;
    }
    wn_round();
}

static uint32_t wn_chat(void)            /* before a melody he may have something to say: the next chat this level is ready for */
{
    uint32_t k;
    for (k = 0; k < WN_NL(WN_CHAT); k++) {
        uint32_t c = (wn.chat + k) % WN_NL(WN_CHAT);
        if (wn.lvl >= WN_CHAT[c].from) {
            wn.chat = (uint8_t)((c + 1u) % WN_NL(WN_CHAT));
            wn_talk_start(WN_CHAT[c].t, 2u);
            return 1;
        }
    }
    return 0;
}

static void wn_begin_level(void)
{
    wn.prog = 0;
    wn.p.n = 0;
    wn.chat_ago = 0;
    wn.q_memo = wn.lvl > 1u;
    if (wn.lvl == 1u || !(WN_SAVE & WN_MET)) {   /* he introduces himself: the first time, and on level 1 */
        if (!(WN_SAVE & WN_MET)) {
            WN_SAVE |= WN_MET;
            set_dirty = 1;
        }
        wn_talk_start(WN_INTRO, WN_NL(WN_INTRO));
        return;
    }
    wn_talk_next(1);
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
    uint32_t slip = 0, pos = 1;
    const wn_level_t *r = wn_rule();
    while (pos < WN_MAX_BOX && !(wn.p.bad >> (pos - 1u) & 1u))
        pos++;                           /* the (first) box that was wrong */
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
    } else if (!wn.p.bad)
        wn_say(wn_pick(WS_CLEAR, WN_L_RIGHT_CLEAR, WN_NL(WN_L_RIGHT_CLEAR)), 0);
    else if (r->wrong > 1u)
        wn_say(wn_pick(WS_TWO, WN_L_RIGHT_TWO, WN_NL(WN_L_RIGHT_TWO)), 0);
    else if (wn.p.bybar)
        wn_say(wn_pick(WS_BAR, WN_L_RIGHT_BAR, WN_NL(WN_L_RIGHT_BAR)), pos);
    else if (r->change == WN_CH_TIME)
        wn_say(wn_pick(WS_TIME, WN_L_RIGHT_TIME, WN_NL(WN_L_RIGHT_TIME)), pos);
    else
        wn_say(wn_pick(WS_RIGHT, WN_L_RIGHT, WN_NL(WN_L_RIGHT)), pos);
}

static void wn_wrong(void)               /* both versions again, the answer marked */
{
    wn.ph = WN_TEACH;
    wn.tries++;
    if (!wn.p.bad)
        wn_say(WN_W_FALSE, 0);
    else if (wn.pick >= wn.p.nbox)
        wn_say(WN_W_MISSED, 0);
    else if (wn.p.bybar)
        wn_say(wn_rule()->wrong > 1u ? wn_pick(WS_WRONG, WN_L_WRONG_BAR + 1, WN_NL(WN_L_WRONG_BAR) - 1u) : wn_pick(WS_WRONG, WN_L_WRONG_BAR, WN_NL(WN_L_WRONG_BAR)), 0);
    else
        wn_say(wn_pick(WS_WRONG, WN_L_WRONG, WN_NL(WN_L_WRONG)), 0);
    wn_play_lesson();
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
    wn.chat_ago = (uint8_t)(c == WN_NOCARD ? wn.chat_ago + 1u : 0u);   /* (a story just now: no chat on top of it) */
    if (wn.prog >= wn_level(wn.lvl)->rounds) {
        if (WN_TOP < wn.lvl) {           /* a level passed is kept, now, in the quiet */
            WN_SAVE = (uint8_t)((WN_SAVE & WN_MET) | wn.lvl);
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
    if (wn.chat_ago && wn.tag) {         /* about every other melody: he has something on his mind (not right after a question he asked) */
        wn.chat_ago = 0xFFu;             /* (the next one goes without) */
        if (wn_chat())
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
            wn_play_both();
            return;
        }
        for (k = 0; k <= (uint32_t)WN_KEY_MAX; k++) {
            int box;
            if (!(new_keys & (1u << k)))
                continue;
            box = wn_box_of_key(&wn.p, k);
            if (box < 0 || (wn.found >> box & 1u))
                continue;                /* not an answer key, or one already found: nothing */
            wn.pick = (uint8_t)box;
            if (!(wn.p.bad ? wn.p.bad >> box & 1u : (uint32_t)box == wn.p.nbox)) {
                wn_wrong();
                return;
            }
            if ((uint32_t)box < wn.p.nbox)
                wn.found |= (uint8_t)(1u << box);
            if (wn.found == wn.p.bad)
                wn_right();
            else {                       /* one of two */
                wn.t0 = plat_ms();
                seq_on = 0;
                mv_sfx(0, 0, 110, 19, V_TRI);
                seq_n = 1;
                seq_end = 140;
                eo_seq_start(0, 0);
                wn_say(WN_T_MORE, 0);
                app_say("CORRECT", "ONE MORE");
            }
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
    case WN_NEXT:                        /* a key: his next card; PLAY: enough talking */
        if (new_btn & (1u << B_PLAY))
            wn_talk_next(1);
        else if (new_keys)
            wn_talk_next(0);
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
        if (p >= seq_at[i] && (p < (uint32_t)seq_at[i] + seq_len[i] || (wn.p.bybar && WN_MEL(wn.sq_play[i]) && i + 1u < wn.sq_n && p < seq_at[i + 1u] && wn.sq_play[i + 1u] == wn.sq_play[i] && wn.sq_box[i + 1u] == wn.sq_box[i]))) {   /* (a bar's light stays on between its notes) */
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
        if (wn.ph == WN_LISTEN) {
            wn.ph = WN_SPOT;
            wn.t0 = now;
            wn_say(wn_task(), 0);
            app_say(wn.p.bybar ? "WHICH LINE ITEM" : "WHICH POSITION", "");
        }
        ui.redraw = 1;
    }
    if ((wn.ph == WN_SPOT && now - wn.t0 >= WN_CREEP_AT && now - wn.t0 < WN_CREEP_AT + WN_CREEP_MS + 200u) || ((wn.ph == WN_RIGHT || wn.ph == WN_NEXT) && (wn.shot == WC_PUSH || wn.shot == WC_FULL || wn.shot == WC_WIDE || wn.shot == WC_EYES))) {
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
    else if (wn.ph == WN_NEXT && now - wn.t0 >= 2200u + (uint32_t)eo_strlen(wn.line) * 40u)
        wn_talk_next(0);
}

static uint32_t wn_answer(void)          /* the boxes that are the answer: the wrong ones, or ALL CLEAR */
{
    return wn.p.bad ? wn.p.bad : 1u << wn.p.nbox;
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
    if (wn.ph == WN_LISTEN || wn.ph == WN_TEACH) {     /* the answer keys glow, and each lights as its note sounds: the first note is key 1, the second key 2 (never the pitch: that would give the change away) */
        *dim = wn_answer_keys(&wn.p);
        if (s >= 0 && WN_MEL(pl))
            *bright |= 1u << WN_POS_KEY[wn.sq_box[s]];
    }
    if (wn.ph == WN_ASK) {
        uint32_t k;
        for (k = 0; k < wn_choices(); k++)
            *dim |= 1u << WN_POS_KEY[k];
        return;
    }
    if (wn.ph == WN_SPOT) {              /* the answer keys glow; one you found already stays brighter */
        *dim = wn_answer_keys(&wn.p);
        *mid = wn_box_keys(wn.found);
    }
    if (wn.ph == WN_TEACH || wn.ph == WN_RIGHT)
        *mid = wn_box_keys(wn_answer());   /* the answer, brighter than the rest */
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
    char st[16] = "CORRECT:";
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
    if (wn.tag) {                        /* the answer still shows, in words */
        uint32_t i, k = 8;
        for (i = 0; i < wn.p.nbox && k < 13u; i++)
            if (wn.p.bad >> i & 1u) {
                st[k++] = ' ';
                st[k++] = (char)('1' + i);
            }
        st[k] = 0;
        if (!wn.p.bad) {
            static const char AC[] = "ALL CLEAR";
            for (i = 0; i < sizeof AC; i++)
                st[i] = AC[i];
        }
        mrect(4, 4, text_w(&FONT_XS, st) + 10, 19, EO_RGB(60, 150, 70));
        mtext(9, 7, &FONT_XS, st, C_WHITE);
    }
    wn_says();
    if (wn.line)
        pp_wrap(10, 164, 220, &FONT_S, wn.line, C_WHITE, 17, 0);
}

static void wn_scene(uint32_t now)
{
    static const char *const PL[9] = {"C", "D", "E", "F", "G", "A", "B", "C", "D"};
    uint32_t pl = 0, i, n = wn.p.n ? wn.p.nbox : 0u, clear = n && wn_rule()->clear;
    int32_t s = wn_sounding(&pl), x0, y;
    char lb[24];
    if ((wn.ph == WN_RIGHT || wn.ph == WN_NEXT) && wn.shot) {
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
        case WN_SPOT:
            h = wn.found ? "AND WHICH" : wn.p.bybar ? wn_rule()->wrong > 1u ? "WHICH LINES" : "WHICH LINE" : wn_rule()->wrong > 1u ? "WHICH TWO" : "WHICH ONE";
            t = wn.found ? "OTHER ONE?" : wn.p.bybar ? wn_rule()->wrong > 1u ? "ARE WRONG?" : "IS WRONG?" : wn_rule()->change == WN_CH_SWAP ? "TRADED PLACES?" : wn_rule()->change == WN_CH_TIME ? "WAS OFF TIME?" : "CHANGED?";
            break;
        case WN_RIGHT: h = "CORRECT"; t = "FILED"; tc = EO_RGB(40, 110, 50); break;
        case WN_TEACH: h = "INCORRECT"; t = wn.playing ? "FOR REFERENCE" : "ANY KEY: NEXT"; tc = EO_RGB(150, 40, 40); break;
        case WN_NEXT: h = wn.q == WN_INTRO ? "HELLO" : wn.lvl > 1u && wn.q == WN_MEMO[wn.lvl - 2u] ? "MEMO" : "UNRELATED"; t = "ANY KEY: NEXT"; break;
        case WN_UP: h = "PROMOTION"; t = "PLAY: NEXT LEVEL"; tc = EO_RGB(40, 110, 50); break;
        case WN_ASK: h = "A QUESTION"; t = "PRESS ONE"; break;
        case WN_DONE: h = "COMPLETE"; t = "PLAY: AGAIN"; break;
        }
        mtext(184 - text_w(&FONT_S, h) / 2, 46, &FONT_S, h, EO_RGB(30, 30, 30));
        mrect(138, 66, 92, 1, EO_RGB(170, 170, 160));
        mtext(184 - text_w(&FONT_XS, t) / 2, 74, &FONT_XS, t, tc);
        if (wn.ph == WN_NEXT) {
            mtext(184 - text_w(&FONT_XS, "PLAY: SKIP") / 2, 88, &FONT_XS, "PLAY: SKIP", EO_RGB(110, 110, 100));
        } else if (wn.ph == WN_TITLE) {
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
        x0 = (240 - (int32_t)n * 28 + 4 - (clear ? 76 : 0)) / 2;
        mrect(0, 116, 240, 42, EO_RGB(34, 33, 30));        /* his desk, in front of him: the positions lie on it */
        mrect(0, 116, 240, 2, EO_RGB(96, 88, 72));
        if (n <= 6u && !clear) {                                     /* room for his things: the mug (grey), one paperclip, the stapler */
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
            if (s >= 0 && WN_MEL(pl) && wn.sq_box[s] == i) {
                bg = pl == 1u ? C_WHITE : C_AMB;           /* the note sounding now: white in the first play, amber in the second */
                fg = C_BLACK;
            }
            if (wn.ph == WN_RIGHT || wn.ph == WN_SPOT ? wn.found >> i & 1u : 0u) {
                bg = EO_RGB(60, 150, 70);
                fg = C_WHITE;
            }
            if (wn.ph == WN_TEACH && (wn.p.bad >> i & 1u) && !(s >= 0 && WN_MEL(pl) && wn.sq_box[s] == i)) {
                bg = EO_RGB(190, 60, 50);
                fg = C_WHITE;
            }
            if (wn.ph == WN_TEACH && wn.pick == i) {
                mrect(x - 2, 119, 28, 26, EO_RGB(120, 120, 120));
            }
            mrect(x, 121, 24, 22, bg);
            mtext(x + 12 - text_w(&FONT_S, num) / 2, 122, &FONT_S, num, fg);
            mtext(x + 12 - text_w(&FONT_XS, PL[i]) / 2, 145, &FONT_XS, PL[i], C_GRAY);
        }
        if (clear) {                                       /* and the one he has always wanted to press */
            int32_t x = x0 + (int32_t)n * 28;
            uint32_t on = !wn.p.bad && (wn.ph == WN_RIGHT || wn.ph == WN_TEACH);
            if (wn.ph == WN_TEACH && wn.pick == n)
                mrect(x - 2, 119, 76, 26, EO_RGB(120, 120, 120));
            mrect(x, 121, 72, 22, !on ? EO_RGB(70, 68, 60) : wn.ph == WN_RIGHT ? EO_RGB(60, 150, 70) : EO_RGB(190, 60, 50));
            mtext(x + 36 - text_w(&FONT_XS, "ALL CLEAR") / 2, 126, &FONT_XS, "ALL CLEAR", C_WHITE);
            mtext(x + 36 - text_w(&FONT_XS, PL[n]) / 2, 145, &FONT_XS, PL[n], C_GRAY);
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
