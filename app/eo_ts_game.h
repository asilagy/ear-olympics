/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 asilagy */
/* Tweet Sheet: the birds' game (THE ENSEMBLE). Included into app.c (one unity build) after Chord Detective, before the
 * select's "go". Sight reading: a phrase of little birds sits on the telephone wires, which are a treble staff, and you
 * play the notes left to right. Untimed. First the root of the phrase's key sounds, so every phrase is heard from its
 * root. A right note chirps in that bird's voice; a wrong one plays, then the right one plays and its key glows until you
 * press it (every mistake plays the right answer). At the end the three birds sing the whole phrase back. Only a phrase
 * read with no miss counts toward the level. The levels and the phrases: eo_tweetsheet.h. The dialogue sheet:
 * docs/TWEET-SHEET-LINES.md (all lines are drafts).
 * The trio: three birds who are sure they are a dog, a fish and a horse. Their rule (draft): each bird explains everything
 * through the animal it is sure it is, with total confidence, and the other two always back it up. Nobody corrects anybody. */
#include "eo_tweetsheet.h"

enum { TW_TITLE, TW_TUNE, TW_READ, TW_TEACH, TW_SING, TW_RIGHT, TW_MEMO, TW_UP, TW_DONE };
enum { TB_DOG, TB_FISH, TB_HORSE };
#define TS_BIRDS 7u                      /* the birds in the cast pictures (app/res/eo_cast.h) */
#define TS_TOP set.gx[3]                 /* the saved progress: levels passed (0 to 10), in the newer games' bytes of the settings record */
#define TS_SEG_MS 1700u                  /* a line stays this long, plus a little for each letter, before the next one (or the next round) */
#define TS_TUNE_GAP 350u                 /* after the root, before you may read */
#define TS_IDLE_MS 12000u                /* reading this long without a key: one of them says something kind, once a phrase */
#define TS_STAFF_Y(st) (120 - 6 * (int32_t)(st))   /* a step's height: C4 on the ledger line at 120, the wires at 108 (E4) to 60 (F5) */
#define TS_NOTE_X0 64                    /* the first note's x; the last is at most at TS_NOTE_X1 */
#define TS_NOTE_X1 226
enum { TB_PIGEON = 3 };                  /* a guest: a real pigeon, who lands in the phrase now and then (the trio finds HIM strange) */
static const uint8_t TS_VOICE[4] = {V_SQUARE, V_BELL, V_WARM, V_TRI};   /* the dog barks a square, the fish rings, the horse is warm, the pigeon coos */
static const char TS_WHO[4] = {'D', 'F', 'H', 'P'};
static const char *const TS_NAME[4] = {"DOG", "FISH", "HORSE", "PIGEON"};   /* what each one says it is */
static const char *const TS_NOISE[4] = {"WOOF!", "BLUB", "NEIGH!", "COO?"};  /* what a bird says on your wrong wire */
static uint8_t ts_force_card;            /* a test hook: 1 = the next clean round may not show a card */
static uint8_t ts_force_pg, ts_force_swap;   /* test hooks: the next phrase has the pigeon / a seat swap */
#define TS_HOP_TO 220u                   /* a wrong key: the bird hops to your wire (this long), */
#define TS_HOP_BACK 800u                 /* says its animal noise there, then hops home */
#define TS_HOP_HOME 1000u                /* and sings the right note */
#define TS_SWAP_MS 520u                  /* two birds change seats mid-phrase: the flight, and no keys meanwhile */

static PLAT_POOL struct {
    ts_phrase_t p;
    uint8_t ph, lvl, num, prog, cur, miss, hint, playing, visits, said_n, card, pose, idle_said, last_key, sq_n;
    uint8_t pg_n, swap_at, swap_a, swaps, hop_bird;   /* the pigeon's visits (kept between visits); the seat swap: after which note, which seats, how many */
    int8_t hop_step;                     /* a wrong key: the step the bird hops to */
    uint8_t wrong_key;                   /* the key you pressed by mistake (shown as a ghost on the wires while the teaching plays) */
    uint8_t sq_idx[SEQ_MAX];             /* each sequenced note: which note of the phrase (0xFF: not one) */
    uint8_t last_line[16];                /* per line set: the last one said, so none repeats back to back */
    uint32_t t0, seg_t0, key_t0, miss_t0, swap_t0;
    const char *seg;                     /* the segment showing now (starts with D:, F: or H:) */
    const char *rest;                    /* what follows it ('|' between segments), 0 when none */
    char buf[80];                        /* a segment with the level filled in */
} ts;

/* ---- their lines (DRAFTS, for Andrew to shape). Each segment starts with who says it: D: the dog, F: the fish, H: the
 * horse; '|' passes the line to the next one. '#' is the level. The IDs are in docs/TWEET-SHEET-LINES.md. */
static const char *const TS_L_HELLO = "D:Welcome to the wires! I'm a dog. I guard the music.|F:I'm a fish. The wires are my river.|H:Horse. I pull the notes along. Left to right.";
static const char *const TS_L_BACK[] = {
    "D:You came back! Good human. Best human.|H:I'd have waited all day. I'm built for it.",
    "F:Oh, it's you! I forgave you for leaving before you left.",
    "H:Saddle up. Five wires today. Same as always.",
};
static const char *const TS_L_ASK[] = {
    "D:Read them left to right. That's how I sniff a fence.",
    "F:Play what you see. I'll swim alongside.",
    "H:One note at a time. Same as hooves.",
    "D:Lines and spaces. Like a fence, and the gaps you dig under.",
    "F:Every wire is a current. Pick the right one.",
};
static const char *const TS_L_RIGHT[] = {
    "D:Who's a good reader? You are! You are!",
    "F:Beautiful. I felt that in my gills.",
    "H:Clean round. Not one stumble.",
    "D:Fetched every note. I'm so proud I could bury something.|F:Bury it somewhere nice.",
    "H:That's a full gallop. All the way through.",
    "F:Every note in the net. Then I let them go. That's the best part.",
};
static const char *const TS_L_ALMOST[] = {   /* the phrase is done, with a miss: it does not count yet */
    "F:Done! The wobbly ones are forgiven. Once more clean, and it counts.",
    "H:We got there. Next one, no stops.",
    "D:Finished! Still wagging. Let's do one clean.",
};
/* a wrong key: the bird whose note it was flies to YOUR wire, says its animal noise at your pitch, hops home and sings the
 * right one. Nobody is wrong: the bird went where it was sent, proudly. A set for each bird. */
static const char *const TS_L_WRONG_D[] = {
    "D:Woof! That was your note, barked. I went where you sent me. Now the one on the sheet.",
    "D:I'd go anywhere you point. I just went there. It's this one, though.",
    "D:Barked it! Very brave of us both. Here's mine.",
};
static const char *const TS_L_WRONG_F[] = {
    "F:Blub. I swam over to your note. Lovely spot. This one's mine.",
    "F:I tried your note on. It didn't fit me. I forgive it. Here's mine.",
    "F:Blub blub. That's just bubbles saying no hard feelings. This one.",
};
static const char *const TS_L_WRONG_H[] = {
    "H:Neigh. Jumped the fence to your wire. Back to my own now.",
    "H:Ran to your note. Horses do that. This is mine.",
    "H:Stumbled onto your wire. Got up. This one.",
};
static const char *const TS_L_WRONG_P[] = {
    "D:The new guy went to your wire! He's keen. It's this one.|P:Coo.",
    "F:The pigeon tried your note. Bless him. This one.",
};
/* two birds change seats in the middle of the phrase: the music changes, read it again. Who moved into the next seat says why */
static const char *const TS_L_SWAP[4][2] = {
    {"D:Swapped seats! I needed to guard that spot. Read it again!", "D:I go first. That's my rule. Read it again!"},
    {"F:We swapped. I wanted to be nearer the current. Read it again.", "F:I gave the horse my seat. Then took it back. Read it again."},
    {"H:Changed lanes. Happens on a long run. Read it fresh.", "H:I like the view from here. Read it again."},
    {"D:The pigeon wanted my seat. I said yes. I'm a good dog. Read it again!", "F:The pigeon moved. We let him. Read it again."},
};
/* the pigeon: he lands in a phrase now and then (from level 2). The trio is sure HE is the strange one; it gets warmer each time */
static const char *const TS_L_PIGEON[] = {
    "D:Who's that?|H:Some kind of bird, I think.|F:Weird. Nice, though.",
    "F:The pigeon's back.|D:He thinks he's a bird.|H:We don't judge.",
    "D:Pigeon! I'll guard you. I'd guard anybody. You especially.",
    "H:He keeps landing in our song.|F:Then he's in the song now. That's how songs work.",
    "D:Should we tell him?|F:Tell him what?|D:That we like him.",
    "F:I gave the pigeon a worm.|H:Did he say thanks?|F:He said coo. Same thing.",
};
static const char *const TS_L_IDLE[] = {
    "H:Take your time. I'm built for long days.",
    "D:I'll wait. Waiting is my best trick.",
    "F:No rush. The river's patient.",
};
static const char *const TS_L_UP[] = {
    "D:Level #! I'd jump in a lake for you. I'd jump in a lake anyway.|F:Lakes are lovely.",
    "H:Level #. Longer track. I've got the legs. Two of them. Strong ones.",
    "F:Level #! Have a worm. Have two. Have all my worms.",
    "D:Level #. I'm a very brave dog, and even I'm impressed.",
};
/* before a level that brings something new: shown on its own card, before its first phrase */
static const struct { uint8_t lvl; const char *line; } TS_MEMO_L[] = {
    {4, "H:The wire's sagging. Read the wires, not the sky.|D:I'll hold my end. Dogs don't let go."},
    {5, "F:Higher up the river now. A, B, and the next C.|H:Same wires. Just more of them to cross."},
    {7, "D:All the way to the top wire today. I'm not scared of heights.|F:Nobody's scared of heights."},
    {8, "F:New home: G. See the little cross? Every F is a bit higher now.|H:Same wires. New starting post."},
    {9, "D:Key of F now. That little b makes every B a bit lower. I'm not scared of it.|F:Nobody's scared of a b."},
    {10, "H:Wind's up. The wire swings. We hold on.|F:Together it's easy.|D:Together it's brave."},
};
/* the quiet ones: after a clean phrase, at `at` phrases into level `lvl`, in place of the usual line (each bird's ideal, never named) */
#define TS_NOCARD 0xFFu
static const struct { uint8_t lvl, at; const char *line; } TS_CARD[] = {
    {2, 2, "D:If the wire ever snaps, I go first. That's the rule. I made the rule."},
    {3, 3, "F:Somebody sat on my tail once. I gave them my best worm. It felt like swimming."},
    {5, 2, "H:Some fences are too tall. So I go round again. That counts too.|D:It always counts."},
    {6, 3, "F:When a note goes wrong, I don't hold on to it. Rivers don't hold on to things."},
    {7, 2, "D:Someone asked me once what I really am.|H:What did you say?|D:Brave. That was the whole answer."},
    {9, 4, "H:They say horses can't fly. I don't argue. I just keep running.|F:One day that'll be the same thing."},
    {10, 3, "F:On my own I'm a little out of tune.|D:Me too. A little.|H:Together, it's a chord."},
};
static const char *const TS_L_DONE = "D:All ten levels!|F:Three animals. One song.|H:We sound better together. Who knew?|D:We knew. We're very smart animals.";
#define TS_NL(a) (sizeof(a) / sizeof(a[0]))
enum { TL_BACK, TL_ASK, TL_RIGHT, TL_ALMOST, TL_WRONG, TL_IDLE, TL_UP, TL_WD = TL_WRONG, TL_WF = 7, TL_WH, TL_WP };

static void ts_seg_set(const char *s)    /* show one segment ('#' filled in); remember what follows */
{
    uint32_t i, n = 0;
    for (i = 0; s[i] && s[i] != '|' && n < sizeof ts.buf - 4u; i++) {
        if (s[i] == '#') {
            if (ts.num >= 10u)
                ts.buf[n++] = (char)('0' + ts.num / 10u);
            ts.buf[n++] = (char)('0' + ts.num % 10u);
        } else
            ts.buf[n++] = s[i];
    }
    ts.buf[n] = 0;
    while (s[i] && s[i] != '|')
        i++;
    ts.rest = s[i] == '|' ? s + i + 1 : 0;
    ts.seg = ts.buf;
    ts.seg_t0 = plat_ms();
    ts.said_n++;
    ui.redraw = 1;
}
static void ts_say(const char *s) { ts.num = ts.lvl; ts_seg_set(s); }
static const char *ts_pick(uint32_t set_ix, const char *const *l, uint32_t n)   /* one of the set, not the one said last */
{
    uint32_t i = n > 1u ? eo_rng(&eo_seed) % n : 0u;
    if (n > 1u && i == ts.last_line[set_ix])
        i = (i + 1u) % n;
    ts.last_line[set_ix] = (uint8_t)i;
    return l[i];
}
static uint32_t ts_seg_ms(void)          /* how long the segment showing stays */
{
    return TS_SEG_MS + (ts.seg ? eo_strlen(ts.seg) * 30u : 0u);
}
static uint32_t ts_speaker(void)         /* who is talking: 0 dog, 1 fish, 2 horse, 3 the pigeon */
{
    uint32_t b;
    for (b = 0; ts.seg && b < 4u; b++)
        if (ts.seg[0] == TS_WHO[b])
            return b;
    return 0;
}

static uint32_t ts_open(void)            /* the highest level you may pick */
{
    uint32_t top = TS_TOP;
    if (set.pad & 1u)
        return TS_LEVELS;
    return top + 1u > TS_LEVELS ? TS_LEVELS : top + 1u;
}

static uint32_t ts_note_key(uint32_t i) { return ts_step_key(ts.p.key, ts.p.step[i]); }
static uint32_t ts_root_key(void) { return ts_step_key(ts.p.key, TS_TONIC[ts.p.key]); }

static void ts_start_seq(uint32_t n, uint32_t end)
{
    seq_on = 0;
    seq_n = n;
    seq_end = end;
    ts.sq_n = (uint8_t)n;
    eo_seq_start(0, 0);
    ts.playing = 1;
}
static void ts_note(uint32_t *i, uint32_t at, uint32_t len, uint32_t key, uint8_t vo, uint32_t idx)
{
    mv_sfx(*i, at, len, key, vo);
    ts.sq_idx[*i] = (uint8_t)idx;
    (*i)++;
}

static void ts_play_root(void)           /* the phrase's root, alone (softer light: ts_key_levels) */
{
    uint32_t i = 0;
    ts_note(&i, 0, 700, ts_root_key(), V_TRI, 0xFFu);
    ts_start_seq(i, 700u + TS_TUNE_GAP);
}

static void ts_round(void)
{
    eo_seed_once();
    ts_generate(ts.lvl, &eo_seed, ts.last_key, &ts.p);
    ts.last_key = ts.p.key;
    ts.cur = 0;
    ts.miss = 0;
    ts.hint = 0;
    ts.idle_said = 0;
    ts.wrong_key = 0xFFu;
    ts.pose = 0;
    ts.ph = TW_TUNE;
    ts.t0 = plat_ms();
    ts.swap_at = 0;
    ts.swap_t0 = 0;
    if (ts.p.n >= 5u && (ts_force_swap || (ts.lvl >= 3u && eo_rng(&eo_seed) % 3u == 0u)))
        ts.swap_at = (uint8_t)(1u + eo_rng(&eo_seed) % (ts.p.n - 3u));   /* after this many notes, the next two change seats */
    ts_force_swap = 0;
    if (ts_force_pg || (ts.lvl >= 2u && eo_rng(&eo_seed) % 4u == 0u)) {  /* the pigeon lands, never first in line */
        uint32_t at = 1u + eo_rng(&eo_seed) % (ts.p.n - 1u);
        ts.p.bird[at] = TB_PIGEON;
        ts_say(TS_L_PIGEON[ts.pg_n < TS_NL(TS_L_PIGEON) ? ts.pg_n : 2u + ts.pg_n % (TS_NL(TS_L_PIGEON) - 2u)]);
        ts.pg_n = (uint8_t)(ts.pg_n < 250u ? ts.pg_n + 1u : 250u);
    } else
        ts_say(ts_pick(TL_ASK, TS_L_ASK, TS_NL(TS_L_ASK)));
    ts_force_pg = 0;
    ts_play_root();
    app_say("ROOT", TS_KEY_NAME[ts.p.key]);
}

static void ts_title(void)
{
    ts.ph = TW_TITLE;
    ts.playing = 0;
    ts.pose = 0;
    if (ts.visits <= 1u)
        ts_say(TS_L_HELLO);
    else
        ts_say(ts_pick(TL_BACK, TS_L_BACK, TS_NL(TS_L_BACK)));
}

static void ts_enter(void)
{
    uint32_t v = ts.visits, pg = ts.pg_n, k;
    for (k = 0; k < sizeof ts; k++)
        ((uint8_t *)&ts)[k] = 0;
    ts.pg_n = (uint8_t)pg;
    for (k = 0; k < sizeof ts.last_line; k++)
        ts.last_line[k] = 0xFFu;
    ts.card = TS_NOCARD;
    ts.last_key = 0xFFu;
    ts.visits = (uint8_t)(v < 99u ? v + 1u : v);
    if (TS_TOP > TS_LEVELS) {            /* not a real record */
        TS_TOP = 0;
        set_dirty = 1;
    }
    ts.lvl = (uint8_t)ts_open();
    ui.state = ST_TS;
    ui.text = TX_READY;
    eo_drone_set(-1, 0.0f);
    ts_title();
    app_say("TWEET SHEET", "");
}

static void ts_end(void)
{
    seq_on = 0;
    seq_lit = 0;
    voice_note = -1;
    ts.playing = 0;
    if (set_dirty && !bu_held)
        store_now();
    sel_enter();
    sel_cur = (uint8_t)(SEL_N - 1u);     /* back on their page of the select (the last) */
}

static void ts_level_step(int32_t d)     /* K1 on the title: the level, among the open ones */
{
    int32_t l = clamp((int32_t)ts.lvl + d, 1, (int32_t)ts_open());
    if (ts.ph != TW_TITLE || l == (int32_t)ts.lvl)
        return;
    ts.lvl = (uint8_t)l;
    ts.prog = 0;
    ui.redraw = 1;
}

static void ts_begin_level(void)         /* a level that brings something new: its card first */
{
    uint32_t i;
    ts.prog = 0;
    for (i = 0; i < TS_NL(TS_MEMO_L); i++)
        if (TS_MEMO_L[i].lvl == ts.lvl) {
            ts.ph = TW_MEMO;
            ts.p.n = 0;
            ts.pose = 0;
            ts_say(TS_MEMO_L[i].line);
            return;
        }
    ts_round();
}

static void ts_sing(void)                /* the phrase is read: the three of them sing it back, each note in its bird's voice */
{
    uint32_t i = 0, k, at = 250u, u = eo_spd(420u);
    if (u > 700u)
        u = 700u;
    for (k = 0; k < ts.p.n; k++) {
        ts_note(&i, at, u * 85u / 100u, ts_note_key(k), TS_VOICE[ts.p.bird[k]], k);
        at += u;
    }
    ts_note(&i, at + u / 2u, u * 2u, ts_root_key(), V_TRI, 0xFFu);   /* and land on the root */
    ts_start_seq(i, at + u / 2u + u * 2u + 100u);
    ts.ph = TW_SING;
    ts.pose = 1;
    app_say("THE BIRDS", "SING IT");
}

static void ts_after_sing(void)          /* the singing is over: their line */
{
    uint32_t c;
    ts.ph = TW_RIGHT;
    ts.t0 = plat_ms();
    ts.card = TS_NOCARD;
    ts.pose = 0;
    if (!ts.miss) {
        ts.prog++;
        if (!ts_force_card)
            for (c = 0; c < TS_NL(TS_CARD); c++)
                if (TS_CARD[c].lvl == ts.lvl && TS_CARD[c].at == ts.prog) {
                    ts.card = (uint8_t)c;
                    ts_say(TS_CARD[c].line);
                    app_say("CLEAN", "");
                    return;
                }
        ts_say(ts_pick(TL_RIGHT, TS_L_RIGHT, TS_NL(TS_L_RIGHT)));
        app_say("CLEAN", "");
    } else {
        ts_say(ts_pick(TL_ALMOST, TS_L_ALMOST, TS_NL(TS_L_ALMOST)));
        app_say("DONE", "WITH A MISS");
    }
}

static void ts_after(void)               /* their line is done: the next phrase, or the level is passed */
{
    ts.card = TS_NOCARD;
    if (ts.prog >= ts_level(ts.lvl)->rounds) {
        if (TS_TOP < ts.lvl) {           /* a level passed is kept, now, in the quiet */
            TS_TOP = ts.lvl;
            set_dirty = 1;
            store_now();
        }
        ts.pose = 1;
        if (ts.lvl >= TS_LEVELS) {
            ts.ph = TW_DONE;
            ts_say(TS_L_DONE);
            app_say("ALL LEVELS", "COMPLETE");
        } else {
            uint32_t i = 0, r = 12u;     /* three voices, three notes of the chord: root, third, fifth, then all of them again, closer */
            ts.ph = TW_UP;
            ts_note(&i, 0, 260, r, TS_VOICE[0], 0xFFu);
            ts_note(&i, 280, 260, r + 4u, TS_VOICE[1], 0xFFu);
            ts_note(&i, 560, 260, r + 7u, TS_VOICE[2], 0xFFu);
            ts_note(&i, 900, 120, r, TS_VOICE[0], 0xFFu);
            ts_note(&i, 1020, 120, r + 4u, TS_VOICE[1], 0xFFu);
            ts_note(&i, 1140, 520, r + 7u, TS_VOICE[2], 0xFFu);
            ts_start_seq(i, 1760);
            ts.num = (uint8_t)(ts.lvl + 1u);  /* ('#' is the new level) */
            ts_seg_set(ts_pick(TL_UP, TS_L_UP, TS_NL(TS_L_UP)));
            app_say("LEVEL UP", "");
        }
        return;
    }
    ts_round();
}

static int32_t ts_key_step(uint32_t key, uint32_t k);
static void ts_noise(uint32_t *i, uint32_t at, uint32_t k, uint32_t b)   /* a bird's animal noise, at your key's pitch */
{
    static const int8_t NEIGH[5] = {0, -1, -2, -1, -3};
    uint32_t j;
    switch (b) {
    case TB_DOG:                         /* woof: two short barks */
        ts_note(i, at, 70, k, V_SQUARE, 0xFFu);
        ts_note(i, at + 140u, 120, k, V_SQUARE, 0xFFu);
        break;
    case TB_FISH:                        /* blub blub blub */
        for (j = 0; j < 3u; j++)
            ts_note(i, at + j * 95u, 50, k, V_BELL, 0xFFu);
        break;
    case TB_HORSE:                       /* a whinny, falling */
        for (j = 0; j < 5u; j++)
            ts_note(i, at + j * 55u, j == 4u ? 180u : 50u, (uint32_t)((int32_t)k + NEIGH[j] < 0 ? 0 : (int32_t)k + NEIGH[j]), V_WARM, 0xFFu);
        break;
    default:                             /* coo... coo? */
        ts_note(i, at, 200, k, V_TRI, 0xFFu);
        ts_note(i, at + 280u, 220, k, V_TRI, 0xFFu);
        break;
    }
}

static void ts_swap(void)                /* the next two birds change seats (and so the music changes): read it again */
{
    uint32_t a, n = ts.p.n;
    ts.swap_at = 0;
    for (a = ts.cur; a + 2u < n; a++) {  /* (never the last note: the phrase still ends on its chord) */
        int8_t t;
        if (ts.p.step[a] == ts.p.step[a + 1u])
            continue;
        if ((a > 0u && ts.p.step[a - 1u] == ts.p.step[a + 1u]) || ts.p.step[a] == ts.p.step[a + 2u])
            continue;                    /* (no note twice in a row after the swap) */
        t = ts.p.step[a]; ts.p.step[a] = ts.p.step[a + 1u]; ts.p.step[a + 1u] = t;
        t = (int8_t)ts.p.bird[a]; ts.p.bird[a] = ts.p.bird[a + 1u]; ts.p.bird[a + 1u] = (uint8_t)t;
        ts.swap_a = (uint8_t)a;
        ts.swap_t0 = plat_ms();
        if (!ts.swap_t0)
            ts.swap_t0 = 1u;
        ts_say(TS_L_SWAP[ts.p.bird[a]][ts.swaps & 1u]);
        ts.swaps++;
        app_say("SWAPPED SEATS", "READ AGAIN");
        return;
    }
}

static void ts_key_hit(uint32_t k)       /* a key while reading */
{
    uint32_t i = 0, want = ts_note_key(ts.cur);
    ts.key_t0 = plat_ms();
    if (k == want) {                     /* the bird sings its note */
        ts_note(&i, 0, 380, k, TS_VOICE[ts.p.bird[ts.cur]], ts.cur);
        ts_start_seq(i, 400);
        ts.playing = 0;                  /* (a chirp: you may read on while it sounds) */
        ts.cur++;
        ts.hint = 0;
        ts.wrong_key = 0xFFu;
        ui.redraw = 1;
        if (ts.swap_at && ts.cur == ts.swap_at)
            ts_swap();
        if (ts.cur >= ts.p.n) {
            ts.t0 = plat_ms();
            ts.ph = TW_SING;             /* (the singing starts once the chirp is done: ts_tick) */
            ts.pose = 1;
            ts.playing = 2;
        }
        return;
    }
    ts.miss++;                           /* the bird flies to your wire and says its animal noise at your pitch, then hops home and sings the right one, which stays lit until you play it */
    ts.wrong_key = (uint8_t)k;
    ts.hop_bird = ts.p.bird[ts.cur];
    {
        int32_t st = ts_key_step(ts.p.key, k);
        ts.hop_step = (int8_t)(st < -2 ? -2 : st > 13 ? 13 : st);
    }
    ts_noise(&i, TS_HOP_TO, k, ts.hop_bird);
    ts_note(&i, TS_HOP_HOME, 650, want, TS_VOICE[ts.hop_bird], ts.cur);
    ts_start_seq(i, TS_HOP_HOME + 700u);
    ts.miss_t0 = plat_ms();
    ts.hint = 1;
    ts.ph = TW_TEACH;
    switch (ts.hop_bird) {
    case TB_DOG: ts_say(ts_pick(TL_WD, TS_L_WRONG_D, TS_NL(TS_L_WRONG_D))); break;
    case TB_FISH: ts_say(ts_pick(TL_WF, TS_L_WRONG_F, TS_NL(TS_L_WRONG_F))); break;
    case TB_HORSE: ts_say(ts_pick(TL_WH, TS_L_WRONG_H, TS_NL(TS_L_WRONG_H))); break;
    default: ts_say(ts_pick(TL_WP, TS_L_WRONG_P, TS_NL(TS_L_WRONG_P))); break;
    }
    app_say(TS_NOISE[ts.hop_bird], "THIS ONE");
}

static void ts_press(uint32_t new_keys, uint32_t new_btn)
{
    uint32_t k;
    if (new_btn & (1u << B_HOME)) {
        ts_end();
        return;
    }
    switch (ts.ph) {
    case TW_TITLE:
        if (new_btn & (1u << B_PLAY))
            ts_begin_level();
        return;
    case TW_TUNE:
    case TW_TEACH:
    case TW_SING:
        return;                          /* (listening) */
    case TW_READ:
        if (new_btn & (1u << B_PLAY)) {  /* the root again: a reference, never a hint */
            ts_play_root();
            ts.playing = 0;
            return;
        }
        if (ts.swap_t0 && plat_ms() - ts.swap_t0 < TS_SWAP_MS)
            return;                      /* (they are still changing seats) */
        for (k = 0; k <= 26u; k++)
            if (new_keys & (1u << k)) {
                ts_key_hit(k);
                return;
            }
        return;
    case TW_RIGHT:
        if (new_keys || (new_btn & (1u << B_PLAY))) {
            if (ts.rest)
                ts_seg_set(ts.rest);     /* the next one has something to add */
            else
                ts_after();
        }
        return;
    case TW_MEMO:
        if (new_keys || (new_btn & (1u << B_PLAY)))
            ts_round();
        return;
    case TW_UP:
        if (!seq_on && (new_btn & (1u << B_PLAY))) {
            ts.lvl++;
            ts_begin_level();
        }
        return;
    case TW_DONE:
        if (new_btn & (1u << B_PLAY))
            ts_title();
        return;
    }
}

static int32_t ts_sounding(void)         /* the sequenced note sounding now (-1: none) */
{
    uint32_t i, p = seq_pos;
    if (!seq_on)
        return -1;
    for (i = 0; i < ts.sq_n; i++)
        if (p >= seq_at[i] && p < (uint32_t)seq_at[i] + seq_len[i])
            return (int32_t)i;
    return -1;
}

static void ts_tick(uint32_t now)
{
    static int32_t last_s = -2;
    int32_t s = ts_sounding();
    if (s != last_s) {
        last_s = s;
        ui.redraw = 1;
    }
    if (ts.ph == TW_SING && ts.playing == 2u && !seq_on)
        ts_sing();                       /* the last chirp is done: now all of it */
    else if (ts.playing == 1u && !seq_on) {   /* a sequence is over */
        ts.playing = 0;
        if (ts.ph == TW_TUNE || ts.ph == TW_TEACH) {
            ts.ph = TW_READ;
            ts.key_t0 = now;
            if (ts.cur == 0u && !ts.miss)
                app_say("READ", "THE WIRES");
        } else if (ts.ph == TW_SING)
            ts_after_sing();
        ui.redraw = 1;
    }
    if (ts.seg && ts.rest && now - ts.seg_t0 >= ts_seg_ms())
        ts_seg_set(ts.rest);             /* the next one chimes in (while you read, too) */
    if (ts.ph == TW_RIGHT && !ts.rest && now - ts.seg_t0 >= ts_seg_ms() + 600u)
        ts_after();
    if (ts.ph == TW_READ && !ts.idle_said && now - ts.key_t0 >= TS_IDLE_MS) {
        ts.idle_said = 1;
        ts_say(ts_pick(TL_IDLE, TS_L_IDLE, TS_NL(TS_L_IDLE)));
    }
    if ((ts.ph == TW_TEACH && now - ts.miss_t0 < TS_HOP_HOME + 60u) || (ts.swap_t0 && now - ts.swap_t0 < TS_SWAP_MS + 60u)) {   /* a bird in flight */
        static uint32_t last_f;
        if (now / 33u != last_f) {
            last_f = now / 33u;
            ui.redraw = 1;
        }
    }
    if (ts_level(ts.lvl)->sag == 2u && ts.ph != TW_TITLE) {   /* the wind: the wire swings, about ten pictures a second */
        static uint32_t last_w;
        if (now / 100u != last_w) {
            last_w = now / 100u;
            ui.redraw = 1;
        }
    }
}

static void ts_key_levels(uint32_t *bright, uint32_t *mid, uint32_t *dim)
{
    int32_t s = ts_sounding();
    *bright = ui.keys;
    *mid = 0u;
    *dim = 0u;
    if (s >= 0) {
        if (ts.sq_idx[s] == 0xFFu && (ts.ph == TW_TUNE || ts.ph == TW_READ))
            *mid = 1u << seq_key[s];     /* the root, softer */
        else
            *bright |= 1u << seq_key[s];
    }
    if ((ts.ph == TW_READ || ts.ph == TW_TEACH) && ts.hint && ts.cur < ts.p.n)
        *dim |= 1u << ts_note_key(ts.cur);   /* after a miss: the right key glows until you play it (only then) */
}

/* ---- the screen: an evening sky, the poles and the wires (the staff), the birds on them, the trio on the lower wire */
#define TS_SKY EO_RGB(34, 44, 76)
#define TS_WIRE EO_RGB(150, 150, 165)
static const uint16_t TS_CLEF[32] = {24, 36, 36, 36, 40, 48, 32, 32, 96, 64, 192, 160, 288, 288, 572, 614, 674, 673, 657, 593, 561, 529, 274, 276, 152, 112, 16, 16, 16, 144, 144, 96};
static int32_t ts_sag_amt(uint32_t now)  /* how far the wire hangs in the middle now */
{
    uint32_t sg = ts.ph == TW_TITLE ? 0u : ts_level(ts.lvl)->sag;
    if (sg == 1u)
        return 12;
    if (sg == 2u) {                      /* swinging: 4 to 16 pixels and back, every 2.4 seconds */
        uint32_t t = now % 2400u;
        return 4 + (int32_t)(t < 1200u ? t : 2400u - t) * 12 / 1200;
    }
    return 0;
}
static uint16_t ts_bird_col(uint32_t b, uint32_t dim)
{
    static const uint16_t C[4] = {EO_RGB(236, 206, 150), EO_RGB(90, 150, 235), EO_RGB(246, 176, 60), EO_RGB(150, 150, 160)};
    return dim ? mv_scale(C[b], 5u) : C[b];
}
static void ts_bird(int32_t x, int32_t y, uint32_t b, uint32_t dim, uint32_t ring)   /* a little bird as a notehead, centred at x, y, facing right */
{
    static const uint8_t W[9] = {5, 9, 11, 11, 11, 11, 11, 9, 5};
    uint16_t c = ts_bird_col(b, dim), dark = EO_RGB(30, 26, 22);
    int32_t r;
    if (ring)                            /* the note to play: a white ring */
        for (r = -1; r < 10; r++) {
            int32_t w = (r < 0 || r > 8) ? 5 : W[r] + 4;
            mrect(x - w / 2, y - 5 + r, w, 1, C_WHITE);
        }
    if (b == TB_DOG) {                   /* floppy ears */
        mrect(x - 5, y - 3, 2, 5, dim ? mv_scale(EO_RGB(120, 70, 40), 5u) : EO_RGB(120, 70, 40));
    } else if (b == TB_FISH) {           /* a fin */
        mrect(x - 1, y - 7, 3, 2, dim ? mv_scale(EO_RGB(60, 110, 200), 5u) : EO_RGB(60, 110, 200));
    }
    for (r = 0; r < 9; r++)
        mrect(x - W[r] / 2, y - 4 + r, W[r], 1, c);
    if (b == TB_DOG)
        mrect(x - 5, y - 3, 2, 4, dim ? mv_scale(EO_RGB(120, 70, 40), 5u) : EO_RGB(120, 70, 40));
    if (b == TB_PIGEON) {                /* a pigeon: a dark head and a green and purple neck */
        mrect(x + 1, y - 4, 4, 3, dim ? mv_scale(EO_RGB(80, 80, 96), 5u) : EO_RGB(80, 80, 96));
        mrect(x, y - 1, 5, 1, dim ? mv_scale(EO_RGB(70, 160, 110), 5u) : EO_RGB(70, 160, 110));
        mrect(x, y, 5, 1, dim ? mv_scale(EO_RGB(140, 90, 170), 5u) : EO_RGB(140, 90, 170));
    }
    if (b == TB_HORSE)                   /* a little saddle */
        mrect(x - 3, y - 4, 4, 2, dim ? mv_scale(EO_RGB(110, 60, 30), 5u) : EO_RGB(110, 60, 30));
    mrect(x + 1, y - 2, 2, 2, dark);     /* the eye */
    mrect(x + 5, y - 1, 3, 2, dim ? mv_scale(EO_RGB(250, 140, 40), 5u) : EO_RGB(250, 140, 40));   /* the beak */
}
static void ts_ghost(int32_t x, int32_t y)   /* where the key you pressed would sit: a hollow red circle */
{
    uint16_t c = EO_RGB(230, 70, 60);
    mrect(x - 3, y - 5, 7, 1, c);
    mrect(x - 3, y + 5, 7, 1, c);
    mrect(x - 6, y - 2, 1, 5, c);
    mrect(x + 6, y - 2, 1, 5, c);
    mrect(x - 5, y - 4, 2, 1, c); mrect(x + 4, y - 4, 2, 1, c);
    mrect(x - 5, y + 4, 2, 1, c); mrect(x + 4, y + 4, 2, 1, c);
}
static int32_t ts_key_step(uint32_t key, uint32_t k)   /* the step a key sits on in this key (a key off the scale: the step below) */
{
    int32_t s;
    for (s = TS_STEP_MAX; s > -3; s--)
        if (ts_step_key(key, s) <= k)
            return s;
    return -3;
}
static int32_t ts_note_x(uint32_t i)
{
    int32_t n = ts.p.n, sp = n > 1 ? (TS_NOTE_X1 - TS_NOTE_X0) / (n - 1) : 0;
    if (sp > 30)
        sp = 30;
    return TS_NOTE_X0 + (int32_t)i * sp;
}
static void ts_sig(int32_t x, int32_t y, int32_t sharp)   /* a sharp or a flat, centred on y */
{
    if (sharp) {
        mrect(x + 1, y - 6, 1, 12, C_WHITE);
        mrect(x + 4, y - 7, 1, 12, C_WHITE);
        mrect(x - 1, y - 3, 8, 2, C_WHITE);
        mrect(x - 1, y + 2, 8, 2, C_WHITE);
    } else {
        mrect(x, y - 10, 1, 14, C_WHITE);
        mrect(x + 1, y - 1, 3, 1, C_WHITE);
        mrect(x + 4, y, 1, 3, C_WHITE);
        mrect(x + 1, y + 3, 3, 1, C_WHITE);
    }
}

static void ts_wires(uint32_t now, int32_t staff)   /* the poles, the five wires and the bench wire below */
{
    int32_t amt = staff ? ts_sag_amt(now) : 0, l, x;
    mrect(0, 26, 240, 214, TS_SKY);
    mrect(0, 150, 240, 24, EO_RGB(28, 36, 62));          /* a darker band behind the trio */
    mrect(2, 40, 5, 134, EO_RGB(90, 66, 44));            /* the poles */
    mrect(233, 40, 5, 134, EO_RGB(90, 66, 44));
    mrect(0, 44, 10, 3, EO_RGB(110, 82, 56));
    mrect(230, 44, 10, 3, EO_RGB(110, 82, 56));
    for (l = 0; l < 5; l++)                              /* the wires: E4 G4 B4 D5 F5, in short pieces so the sag can bend them */
        for (x = 6; x < 234; x += 4)
            mrect(x, 108 - l * 12 + ts_sag_at(x + 2, amt), 4, 1, TS_WIRE);
    mrect(6, 170, 228, 1, TS_WIRE);                      /* the bench wire, where the trio sits */
    if (staff) {                                         /* the clef, drawn twice its size, its curl on G4 */
        int32_t r, b, sy = ts_sag_at(18, amt);
        for (r = 0; r < 32; r++)
            for (b = 0; b < 10; b++)
                if (TS_CLEF[r] & (0x200u >> b))
                    mrect(10 + 2 * b, 58 + 2 * r + sy, 2, 2, C_WHITE);
    }
}

static void ts_staff(uint32_t now)       /* the key signature and the phrase's birds */
{
    int32_t amt = ts_sag_amt(now), x = 36, s = ts_sounding(), i;
    uint32_t key = ts.p.key;
    if (TS_SIG[key][3] > 0) {            /* F# on the top wire, then C# */
        ts_sig(x, TS_STAFF_Y(10) + ts_sag_at(x, amt), 1);
        x += 10;
    }
    if (TS_SIG[key][0] > 0) {
        ts_sig(x, TS_STAFF_Y(7) + ts_sag_at(x, amt), 1);
        x += 10;
    }
    if (TS_SIG[key][6] < 0)              /* Bb on the middle wire */
        ts_sig(x, TS_STAFF_Y(6) + ts_sag_at(x, amt), 0);
    for (i = 0; i < (int32_t)ts.p.n; i++) {
        int32_t nx = ts_note_x((uint32_t)i), ny = TS_STAFF_Y(ts.p.step[i]) + ts_sag_at(nx, amt);
        uint32_t sing = s >= 0 && ts.sq_idx[s] == (uint8_t)i;
        int32_t bx = nx, by = ny - (sing && ts.ph == TW_SING ? 2 : 0);
        if (ts.p.step[i] == 0)           /* C4: its own little ledger wire */
            mrect(nx - 9, ny, 19, 1, TS_WIRE);
        if (ts.swap_t0 && now - ts.swap_t0 < TS_SWAP_MS && (i == ts.swap_a || i == ts.swap_a + 1)) {   /* changing seats: from the other seat, in an arc */
            int32_t u = (int32_t)((now - ts.swap_t0) * 256u / TS_SWAP_MS), ox = ts_note_x(i == ts.swap_a ? ts.swap_a + 1u : ts.swap_a);
            bx = ox + (nx - ox) * u / 256;
            by = ny - (i == ts.swap_a ? 18 : 9) * u * (256 - u) / 16384;
        }
        if (ts.ph == TW_TEACH && (uint32_t)i == ts.cur && now - ts.miss_t0 < TS_HOP_HOME) {   /* gone to your wire, and back */
            uint32_t t = now - ts.miss_t0;
            int32_t wy = TS_STAFF_Y(ts.hop_step) + ts_sag_at(nx + 14, amt), u;
            bx = nx + 14;
            if (t < TS_HOP_TO) {
                u = (int32_t)(t * 256u / TS_HOP_TO);
                bx = nx + 14 * u / 256;
                by = ny + (wy - ny) * u / 256 - 10 * u * (256 - u) / 16384;
            } else if (t < TS_HOP_BACK) {
                by = wy;
                if (ts.hop_step <= 0)
                    mrect(bx - 9, TS_STAFF_Y(0) + ts_sag_at(bx, amt), 19, 1, TS_WIRE);
            } else {
                u = (int32_t)((t - TS_HOP_BACK) * 256u / (TS_HOP_HOME - TS_HOP_BACK));
                bx = nx + 14 - 14 * u / 256;
                by = wy + (ny - wy) * u / 256 - 10 * u * (256 - u) / 16384;
            }
            ts_bird(bx, by, ts.p.bird[i], 0, 0);
            if (t >= TS_HOP_TO && t < TS_HOP_BACK + 100u) {   /* what it says there */
                const char *w = TS_NOISE[ts.hop_bird];
                int32_t tw = text_w(&FONT_XS, w) + 6, qx = bx + 6, qy = by - 22;
                if (qx + tw > 236)
                    qx = 236 - tw;
                if (qy < 28)
                    qy = by + 9;
                mrect(qx, qy, tw, 13, C_WHITE);
                mrect(bx + 3, qy + (qy < by ? 13 : -2), 3, 2, C_WHITE);
                mtext(qx + 3, qy + 1, &FONT_XS, w, C_BLACK);
            }
            continue;
        }
        ts_bird(bx, by, ts.p.bird[i], (uint32_t)i < ts.cur && !sing && ts.ph != TW_SING && ts.ph != TW_RIGHT, ts.ph == TW_READ && (uint32_t)i == ts.cur && !(ts.swap_t0 && now - ts.swap_t0 < TS_SWAP_MS));
    }
    if (ts.ph == TW_READ && ts.wrong_key != 0xFFu && ts.cur < ts.p.n) {   /* your key, as it would sit on the wires */
        int32_t nx = ts_note_x(ts.cur), st = ts_key_step(key, ts.wrong_key), gy;
        if (st >= -2) {
            gy = TS_STAFF_Y(st) + ts_sag_at(nx, amt);
            nx += 14;                    /* beside the note, so both show */
            gy = TS_STAFF_Y(st) + ts_sag_at(nx, amt);
            if (st <= 0)
                mrect(nx - 9, TS_STAFF_Y(0) + ts_sag_at(nx, amt), 19, 1, TS_WIRE);
            ts_ghost(nx, gy);
        }
    }
    if (ts.ph == TW_READ && ts.cur < ts.p.n) {           /* an arrow over the note to play, above the wires */
        int32_t nx = ts_note_x(ts.cur), ay = 34 + ts_sag_at(nx, amt) / 2;
        mrect(nx - 1, ay, 3, 6, C_WHITE);
        mrect(nx - 3, ay + 6, 7, 2, C_WHITE);
        mrect(nx - 2, ay + 8, 5, 2, C_WHITE);
        mrect(nx - 1, ay + 10, 3, 2, C_WHITE);
    }
}

static void ts_trio(int32_t ox, int32_t oy, int32_t scale)
{
    if (!eo_res_ok())
        return;
    spr_pal = EO_CAST_PAL[TS_BIRDS];
    spr_paint(cast_px, EO_CASTP(TS_BIRDS, ts.pose ? 1u : 0u), EO_CAST_W, EO_CAST_H, ox, oy, scale, 1);
}

static void ts_says(void)                /* the line: who says it, in their colour, and what */
{
    uint32_t b = ts_speaker();
    mrect(0, 174, 240, 66, EO_RGB(16, 18, 30));
    mrect(0, 174, 240, 1, ts_bird_col(b, 0));
    if (!ts.seg)
        return;
    mtext(10, 177, &FONT_XS, TS_NAME[b], ts_bird_col(b, 0));
    pp_wrap(10, 189, 220, &FONT_S, ts.seg + 2, C_WHITE, 16, 0);
}

static void ts_scene(uint32_t now)
{
    char lb[24];
    uint32_t i, title = ts.ph == TW_TITLE || ts.ph == TW_MEMO || ts.ph == TW_UP || ts.ph == TW_DONE;
    ts_wires(now, !title);
    mrect(0, 0, 240, 26, C_BLACK);
    mgame(4, &FONT_B, "TWEET SHEET", EO_RGB(90, 160, 230));
    lb[0] = 'L'; lb[1] = 'V'; lb[2] = ' ';
    if (ts.lvl >= 10u) { lb[3] = (char)('0' + ts.lvl / 10u); lb[4] = (char)('0' + ts.lvl % 10u); lb[5] = 0; }
    else { lb[3] = (char)('0' + ts.lvl); lb[4] = 0; }
    mtext(4, 8, &FONT_XS, lb, C_GRAY);
    if (title) {                         /* the three of them, big, on the middle wire */
        const char *h = ts.ph == TW_TITLE ? "PLAY: BEGIN" : ts.ph == TW_MEMO ? "ANY KEY: GO" : ts.ph == TW_UP ? "PLAY: NEXT LEVEL" : "PLAY: AGAIN";
        ts_trio(24, 84 - 76, 2);
        mtext(120 - text_w(&FONT_S, h) / 2, 150, &FONT_S, h, C_WHITE);
        if (ts.ph == TW_TITLE)
            mtext(232 - text_w(&FONT_XS, "K1: LEVEL"), 8, &FONT_XS, "K1: LEVEL", C_GRAY);
        ts_says();
        return;
    }
    ts_staff(now);
    {                                    /* the rounds toward the level: small birds' worth of squares */
        uint32_t r = ts_level(ts.lvl)->rounds;
        for (i = 0; i < r; i++)
            mrect(236 - (int32_t)(r - i) * 6, 10, 4, 6, i < ts.prog ? EO_RGB(90, 160, 230) : EO_RGB(60, 64, 80));
    }
    ts_trio(4, 170 - 71, 1);
    if (ts.seg && ts_speaker() < 3u) {   /* a small mark over the one talking (the pigeon talks from the wire) */
        static const uint8_t BX[3] = {21, 50, 81};
        int32_t bx = 4 + BX[ts_speaker()];
        mrect(bx - 3, 132, 7, 2, ts_bird_col(ts_speaker(), 0));
        mrect(bx - 2, 134, 5, 2, ts_bird_col(ts_speaker(), 0));
        mrect(bx - 1, 136, 3, 2, ts_bird_col(ts_speaker(), 0));
    }
    {                                    /* what is going on, on the right of the bench */
        const char *h = "", *t = "";
        char nb[12] = "NOTE 0 / 0";
        switch (ts.ph) {
        case TW_TUNE: h = "THE ROOT"; t = TS_KEY_NAME[ts.p.key]; break;
        case TW_TEACH: h = "THIS ONE"; t = ""; break;
        case TW_READ:
            if (ts.swap_t0 && now - ts.swap_t0 < 2500u) { h = "SWAPPED!"; t = "READ AGAIN"; break; }
            nb[5] = (char)('1' + ts.cur); nb[9] = (char)('0' + ts.p.n); h = nb; t = "PLAY: ROOT"; break;
        case TW_SING: h = ts.playing == 2u ? "" : "ALL TOGETHER"; t = ""; break;
        case TW_RIGHT: h = ts.miss ? "DONE" : "CLEAN"; t = ts.miss ? "NOT COUNTED" : ""; break;
        }
        mtext(232 - text_w(&FONT_S, h), 140, &FONT_S, h, ts.ph == TW_RIGHT && !ts.miss ? EO_RGB(120, 220, 130) : C_WHITE);
        if (ts.ph == TW_TUNE) {
            mtext(232 - text_w(&FONT_XS, "KEY OF ") - text_w(&FONT_XS, t), 158, &FONT_XS, "KEY OF ", C_GRAY);
            mtext(232 - text_w(&FONT_XS, t), 158, &FONT_XS, t, C_GRAY);
        } else
            mtext(232 - text_w(&FONT_XS, t), 158, &FONT_XS, t, C_GRAY);
    }
    ts_says();
}

static void ts_bands(uint32_t now)
{
    static const uint8_t HY[3] = {0, 80, 160};
    uint32_t i;
    for (i = 0; i < 3u; i++) {
        mv_oy = HY[i];
        mv_h = 80;
        cv_begin(240, 80, C_BLACK);
        ts_scene(now);
        cv_blit(0, HY[i]);
    }
}
