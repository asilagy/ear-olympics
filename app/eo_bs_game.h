/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 asilagy */
/* Beep Sweep: the crab beachcomber's game. Included into app.c (one unity build) after Chord Detective, before the select's
 * "go". His detector sounds the treasure tone (its key lit), then he sweeps the beach: a stream of beeps, a glide or a run of
 * quick random steps goes by, and the treasure tone comes back once. Dig (any key) while it sounds. A wrong dig, or none,
 * replays the whole sweep with the treasure lit where it was, so every mistake is a lesson. This is the one game where the
 * moment you press is the mechanic. The levels and the sweeps are in eo_beepsweep.h; this is the round, the beach and his
 * lines (the dialogue sheet: docs/BEEP-SWEEP-LINES.md, a draft).
 * His voice (a draft rule, to be shaped): everything is a gift from the universe, especially the things that clearly aren't;
 * and the nearer something comes to the divorce he never mentions, the harder he reframes it. */
#include "eo_beepsweep.h"

enum { BS_TITLE, BS_LISTEN, BS_RIGHT, BS_TEACH, BS_NEXT, BS_UP, BS_DONE };
#define BS_CRAB 4u                       /* the crab in the cast pictures (app/res/eo_cast.h) */
#define BS_TOP set.gx[2]                 /* the saved progress: levels passed (0 to 8), in the newer games' bytes */
#define BS_REF_MS 1100u                  /* the treasure tone, alone, with its key lit */
#define BS_SWEEP0 1800u                  /* the sweep starts this long after the treasure tone does */
#define BS_TEACH0 500u                   /* a miss: a dull clunk first, then the whole thing again */
#define BS_RIGHT_MS 2400u                /* a find: his line, then the next sweep by itself (any key goes on sooner) */
enum { BX_NONE, BX_COIN, BX_SHELL, BX_FORK, BX_CAP, BX_FLIP, BX_KEY, BX_FORK440, BX_BOTTLE, BX_GARY, BX_JETSKI, BX_JELLY, BX_CHEST };   /* what the dig turns up */
enum { BW_HIT, BW_FALSE, BW_NEAR, BW_MISSED, BW_HUNCH };   /* how a sweep ended (BW_HUNCH: you dug where he shouted) */

static PLAT_POOL struct {
    bs_sweep_t s;
    uint8_t ph, lvl, prog, playing, swept, how, item, visits, said_n, slip_done, slip_ago, near_past, dug;
    uint8_t hunch_said, hunch_seen, beaten, streak, jackpot, chain, hole_x;   /* his hunches (shouted this sweep; met this visit; ignored rightly), the streak, the dig ladder */
    uint8_t last_line[12];               /* per line set: the last one said, so none repeats back to back */
    uint16_t dig_t;                      /* when the dig was, in ms into the sweep */
    uint32_t t0, s0;                     /* when the phase began; where the sweep starts in the sequence (ms) */
    const char *line;
    char buf[160];                       /* a line with the level filled in (the longest line is about 120 characters) */
} bs;
static uint8_t bs_force_slip;            /* a test hook: the next find is a near slip */
static uint8_t bs_force_hunch;           /* a test hook: 1 the next sweep has a hunch, 2 it has none */

/* ---- his lines (all DRAFT, for Andrew to shape; '#' is the level) */
static const char *const BS_L_HELLO[] = {"Namaste, friend. The beach has a frequency today. I'll tune in the treasure tone. You dig when it comes back."};
static const char *const BS_L_BACK[] = {"You came back. The universe told me. Also I saw you walking up.", "Welcome back. The sand missed you. I asked it."};
static const char *const BS_L_TUNE[] = {"This is the treasure tone. Hold it in your heart. Or your ears. Ears are better.", "Listen. That's the one. Everything else is just sand.", "Tuning in. Breathe with the tone. Okay, that's enough breathing."};
static const char *const BS_L_SWEEP[] = {"Sweeping... dig when it sings it back.", "Sweeping. Trust your ears, man.", "Here we go. Let the beach talk."};
static const char *const BS_L_RIGHT[] = {"You found it! The beach was ready to give.", "Treasure. I knew it was there. I didn't know where, but I knew.", "Wow. Your ears are, like, so open right now.", "That's the frequency. Feel that? That's alignment.", "Another gift from the sand. The sand is so generous."};
static const char *const BS_L_FALSE[] = {"A bottle cap. Which is also treasure, if you think about it. Don't think about it. Listen again.", "That wasn't the tone. But hey, the universe redirects. Here's where it really was.", "A flip-flop! Somebody's journey. Not ours. Here's the treasure tone again.", "An old key. To nothing. That's freedom, man. Here's where the tone was."};
static const char *const BS_L_MISSED[] = {"It went right by us. That's okay. Everything passes. Here's where it was.", "We let that one go. Letting go is a gift. Listen for where it was.", "The tone came and went, like a wave. Here it is again."};
static const char *const BS_L_NEAR[] = {"You dug my good-energy spot. It's a little off. But off is just on, from somewhere else. Here's the real one.", "Thirty-two cents off. That's the 432 spot, man. Close. Here's the true tone."};
static const char *const BS_L_PAST[] = {"You walked right past my good-energy spot. Respect. It'll be there for me later.", "The detector pinged at the off one and you didn't even flinch. Your ears are, like, sober."};
static const char *const BS_L_UP[] = {"Level #! Your vibration went up, man. I can feel it in my claws.", "New level. New beach. Same sun. I love it here.", "Level #. Growth is just change you say yes to."};
/* his musings: now and then a find gets one in place of the usual line (432 and "it's all relative" are the design doc's) */
static const char *const BS_L_MUSE[] = {"I tune to 432. It's the frequency of the universe. The FM-1 says 440. We're working on it.", "It's all relative, man.", "I don't own a watch. Time is a wave. Also the tide took my watch.", "I'm thriving. I wrote it in the sand this morning. The tide took it. Which is also thriving."};
/* the near slips: the bible has the divorce almost slip once in his whole arc; these are candidates, rare (one a visit at most, from level 3) */
static const char *const BS_L_SLIP[] = {"My ex... cellent detector. My excellent detector. Let's go.", "I'm here every other weekend. I mean every day. Every day. It's a figure of speech.", "Some things you bury on purpose, man. Anyway! Sweeping!", "She used to say I only hear what I want to hear. The sea. The sea said that. Next."};
/* his hunches (0.55.303): mid-sweep he is sure, out loud, and wrong. Your ear is how you catch him */
static const char *const BS_L_HUNCH[] = {"Ooh. Ooh! THIS one. I can feel it in my shell!", "Wait wait wait. Here! It's here! Trust me!", "My claws are tingling. That means treasure. Usually. Sometimes."};
static const char *const BS_L_TRUSTED[] = {"You trusted my hunch! Nobody trusts my hunch. It's a jellyfish. It's not happy. Here's where the tone really was.", "We dug where I felt it. A jellyfish. It feels betrayed. So do I. Here's the real spot."};
static const char *const BS_L_BEATEN[] = {"You ignored my hunch. And you were right. I'm going to journal about that.", "My hunch was wrong again. So my hunches are consistent. That's a skill.", "Zero for three on hunches. I'm going to start hunching the other way.", "My gut says that was luck. My gut has been wrong all day."};
/* the streak: he gets more and more impressed (index: the streak; 0 none); five in a row is a jackpot */
static const char *const BS_L_STREAK[] = {0, 0, "Two in a row. The sand is starting to talk to you.", "Three in a row! You're like a dolphin.", "Four. You're like a dolphin with a degree.",
                                          "FIVE IN A ROW. A treasure chest! The universe says that counts twice. I don't make the rules.", "Six. I've run out of animals. You're like... you.",
                                          "Seven. I need to sit down. I'm a crab. I'm always sitting down."};
static const char *const BS_L_JACKPOT2[] = {"TEN. Another chest. I'm crying, but it's beach water. It counts twice too."};
static const char *const BS_L_LOST[] = {"The dolphin has left the beach. That's okay. Dolphins come back. Here's where it was."};
/* the dig ladder (0.55.303): every wrong dig in a visit turns up something stranger than the last, then the old ones come round */
static const struct { uint8_t item; const char *line; } BS_CHAIN[] = {
    {BX_CAP, "A bottle cap. Which is also treasure, if you think about it. Don't think about it. Listen again."},
    {BX_FLIP, "A flip-flop! Somebody's journey. Not ours. Here's the treasure tone again."},
    {BX_FORK440, "A tuning fork. Tuned to 440. Ugh. Bury it. Deeper. Here's the real tone."},
    {BX_BOTTLE, "A message in a bottle. It's in my handwriting. I don't remember writing it. Rebury it. Here's the tone."},
    {BX_GARY, "Oh. Hey, Gary. Gary's my cousin. He lives down there. Sorry, Gary. Here's where the tone was."},
    {BX_JETSKI, "A whole jet ski. How. HOW did you dig up a jet ski. Here's the tone again."},
};
#define BS_CHAIN_BOTTLE 3u                /* (the bottle is his near slip: it counts as the visit's one) */
static const char *const BS_L_MEMO4[] = {"My detector found a spot with really good energy. It pings there. It's a tiny bit off. Off is fine. Off is a vibe."};
static const char *const BS_L_MEMO5[] = {"New thing. The tone slides around now, like a seagull. Dig when it lands on the treasure tone."};
static const char *const BS_L_MEMO6[] = {"Sample and hold, man. The beeps jump around fast, like thoughts. Let them go by. Dig on the one."};
static const char *const BS_L_DONE[] = {"Every grain on this beach is a treasure, man. You just found the ones that beep."};
#define BS_NL(a) (sizeof(a) / sizeof(a[0]))
enum { BL_BACK, BL_TUNE, BL_SWEEP, BL_RIGHT, BL_FALSE, BL_MISSED, BL_UP, BL_MUSE, BL_SLIP, BL_NEAR, BL_HUNCH, BL_TRUSTED };

static void bs_say(const char *s, uint32_t num)   /* he says it: '#' becomes num */
{
    uint32_t i, n = 0;
    for (i = 0; s[i] && n < sizeof bs.buf - 4u; i++) {
        if (s[i] == '#') {
            if (num >= 10u)
                bs.buf[n++] = (char)('0' + num / 10u);
            bs.buf[n++] = (char)('0' + num % 10u);
        } else
            bs.buf[n++] = s[i];
    }
    bs.buf[n] = 0;
    bs.line = bs.buf;
    bs.said_n++;
    ui.redraw = 1;
}
static const char *bs_pick(uint32_t set_ix, const char *const *l, uint32_t n)   /* one of the set, not the one said last */
{
    uint32_t i = n > 1u ? eo_rng(&eo_seed) % n : 0u;
    if (n > 1u && i == bs.last_line[set_ix])
        i = (i + 1u) % n;
    bs.last_line[set_ix] = (uint8_t)i;
    return l[i];
}

static uint32_t bs_open(void)            /* the highest level you may pick */
{
    if (set.pad & 1u)
        return BS_LEVELS;
    return BS_TOP + 1u > BS_LEVELS ? BS_LEVELS : BS_TOP + 1u;
}

/* ---- the sound: the treasure tone, then the sweep, in the sequencer (the detunes and glides through seq_c0 and seq_c1) */
static void bs_load(uint32_t teach)      /* the treasure tone and the sweep (teach: a clunk first) */
{
    uint32_t i, n = 0, at = 0;
    seq_on = 0;
    if (teach) {
        mv_sfx(n, 0, 140, 0, V_TRI);     /* a low, dull clunk: the shovel hits nothing */
        seq_c0[n] = seq_c1[n] = 0;
        n++;
        at = BS_TEACH0;
    }
    mv_sfx(n, at, BS_REF_MS, bs.s.ref, V_TRI);
    seq_c0[n] = seq_c1[n] = 0;
    n++;
    bs.s0 = at + BS_SWEEP0;
    for (i = 0; i < bs.s.n; i++, n++) {
        mv_sfx(n, bs.s0 + bs.s.at[i], bs.s.len[i], bs.s.key[i], V_TRI);
        seq_c0[n] = bs.s.c0[i];
        seq_c1[n] = bs.s.c1[i];
    }
    seq_n = n;
    seq_end = bs.s0 + bs.s.end;
    seq_fine_stage = 1;
    eo_seq_start(0, 0);                  /* (the lights are its own: bs_key_levels) */
    bs.playing = 1;
    bs.swept = 0;
}

static int32_t bs_now_step(void)         /* the sweep's step sounding now (-1: none, or not in the sweep) */
{
    if (!seq_on || !bs.playing || seq_pos < bs.s0)
        return -1;
    return bs_step_at(&bs.s, seq_pos - bs.s0);
}
static int bs_ref_sounding(void)
{
    return seq_on && bs.playing && seq_pos >= bs.s0 - BS_SWEEP0 && seq_pos < bs.s0 - BS_SWEEP0 + BS_REF_MS;
}
static int bs_in_window(void)            /* the treasure tone is sounding (a glide: within BS_HIT_CENTS of it) */
{
    uint32_t t;
    if (!seq_on || !bs.playing || seq_pos < bs.s0)
        return 0;
    t = seq_pos - bs.s0;
    if (bs.s.kind == BS_BEND)
        return t >= bs.s.hit_a && t + BS_GRACE_MS <= bs.s.hit_b;
    return bs_step_at(&bs.s, t) == (int32_t)bs.s.hit;
}
static int bs_ping(void)                 /* the detector pings: the good-energy spot is sounding, on the levels where it pings */
{
    int32_t k = bs_now_step();
    return k >= 0 && bs.s.near != 0xFFu && k == (int32_t)bs.s.near && bs_level(bs.lvl)->near == 1u;
}

static void bs_round(void)
{
    eo_seed_once();
    bs_generate(bs.lvl, 0xFFu, &eo_seed, &bs.s);
    if (bs_force_hunch == 1u || (bs_force_hunch == 0u && bs.lvl >= 2u && bs.lvl != 4u && (!bs.hunch_seen || eo_rng(&eo_seed) % 5u < 2u)))
        bs_add_hunch(&bs.s, &eo_seed);   /* from level 2 (not on 4, where the detector's ping is the joke): about two sweeps in five, and the first one of a visit */
    bs_force_hunch = 0;
    if (bs.s.hunch != 0xFFu)
        bs.hunch_seen = 1;
    bs.hunch_said = 0;
    bs.jackpot = 0;
    bs.ph = BS_LISTEN;
    bs.how = BW_HIT;
    bs.item = BX_NONE;
    bs.near_past = 0;
    bs.dug = 0xFFu;
    bs.t0 = plat_ms();
    bs_say(bs_pick(BL_TUNE, BS_L_TUNE, BS_NL(BS_L_TUNE)), 0);
    bs_load(0);
    app_say("LISTEN", "THE TREASURE TONE");
}

static void bs_title(void)
{
    bs.ph = BS_TITLE;
    bs.playing = 0;
    if (bs.visits <= 1u)
        bs_say(BS_L_HELLO[0], 0);
    else
        bs_say(bs_pick(BL_BACK, BS_L_BACK, BS_NL(BS_L_BACK)), 0);
}

static void bs_enter(void)
{
    uint32_t v = bs.visits, k;
    for (k = 0; k < sizeof bs; k++)
        ((uint8_t *)&bs)[k] = 0;
    for (k = 0; k < sizeof bs.last_line; k++)
        bs.last_line[k] = 0xFFu;
    bs.visits = (uint8_t)(v < 99u ? v + 1u : v);
    if (BS_TOP > BS_LEVELS) {            /* not a real record */
        BS_TOP = 0;
        set_dirty = 1;
    }
    bs.lvl = (uint8_t)bs_open();
    bs.slip_ago = 9;
    ui.state = ST_BS;
    ui.text = TX_READY;
    eo_drone_set(-1, 0.0f);
    bs_title();
    app_say("BEEP SWEEP", "");
}

static void bs_end(void)
{
    seq_on = 0;
    seq_lit = 0;
    voice_note = -1;
    eo_fine = 1.0f;
    bs.playing = 0;
    if (set_dirty && !bu_held)
        store_now();
    sel_enter();
    sel_cur = 8;                         /* back on his page of the select */
}

static void bs_level_step(int32_t d)     /* K1 on the title: the level, among the open ones */
{
    int32_t l = clamp((int32_t)bs.lvl + d, 1, (int32_t)bs_open());
    if (bs.ph != BS_TITLE || l == (int32_t)bs.lvl)
        return;
    bs.lvl = (uint8_t)l;
    bs.prog = 0;
    ui.redraw = 1;
}

static void bs_begin_level(void)         /* a level with something new: he says so first */
{
    const char *m = bs.lvl == 4u ? BS_L_MEMO4[0] : bs.lvl == 5u ? BS_L_MEMO5[0] : bs.lvl == 6u ? BS_L_MEMO6[0] : 0;
    bs.prog = 0;
    if (m) {
        bs.ph = BS_NEXT;
        bs.s.n = 0;
        bs_say(m, 0);
        return;
    }
    bs_round();
}

static void bs_chime(uint32_t up)        /* a find: a bright little rise; a level up: a longer one; 2: a jackpot, a run up the keys */
{
    seq_on = 0;
    if (up == 2u) {
        static const uint8_t RUN[7] = {7, 11, 14, 19, 23, 26, 26};
        uint32_t i;
        for (i = 0; i < 7u; i++)
            mv_sfx(i, i * 90u, i == 6u ? 600u : 80u, RUN[i], V_BELL);
        seq_n = 7;
        seq_end = 1200;
        eo_seq_start(0, 0);
        bs.playing = 0;
        return;
    }
    mv_sfx(0, 0, 110, 19, V_BELL);
    mv_sfx(1, 110, 110, 23, V_BELL);
    mv_sfx(2, 220, up ? 160u : 240u, 26, V_BELL);
    seq_n = 3;
    seq_end = up ? 300u : 480u;
    if (up) {
        mv_sfx(3, 400, 140, 19, V_BELL);
        mv_sfx(4, 540, 140, 23, V_BELL);
        mv_sfx(5, 680, 400, 26, V_BELL);
        seq_n = 6;
        seq_end = 1100;
    }
    eo_seq_start(0, 0);
    bs.playing = 0;
}

static void bs_found(void)               /* the dig found the treasure */
{
    const bs_level_t *lv = bs_level(bs.lvl);
    uint32_t r = eo_rng(&eo_seed);
    bs.ph = BS_RIGHT;
    bs.t0 = plat_ms();
    bs.how = BW_HIT;
    bs.item = (uint8_t)(BX_COIN + r % 3u);
    bs.near_past = (uint8_t)(bs.s.near != 0xFFu && lv->near == 1u && bs.s.near < bs.s.hit);
    bs.streak = (uint8_t)(bs.streak < 99u ? bs.streak + 1u : 99u);
    bs.jackpot = (uint8_t)(bs.streak % 5u == 0u);
    bs_chime(bs.jackpot ? 2u : 0u);
    bs.prog = (uint8_t)(bs.prog + (bs.jackpot ? 2u : 1u));   /* a chest counts twice */
    app_say(bs.jackpot ? "JACKPOT" : "FOUND IT", "");
    bs.slip_ago = (uint8_t)(bs.slip_ago < 99u ? bs.slip_ago + 1u : 99u);
    if (bs.jackpot) {
        bs.item = BX_CHEST;
        bs_say(bs.streak == 5u ? BS_L_STREAK[5] : BS_L_JACKPOT2[0], 0);
    } else if (bs.s.hunch != 0xFFu) {    /* he shouted at the wrong one, and you didn't listen to him */
        bs.beaten = (uint8_t)(bs.beaten < 99u ? bs.beaten + 1u : 99u);
        bs_say(BS_L_BEATEN[bs.beaten <= 3u ? bs.beaten - 1u : 3u], 0);
    } else if (bs.streak >= 2u && bs.streak <= 7u && (bs.streak >= 3u || r % 2u == 0u))
        bs_say(BS_L_STREAK[bs.streak], 0);
    else if (bs_force_slip || (bs.lvl >= 3u && !bs.slip_done && bs.slip_ago >= 3u && r / 7u % 6u == 0u)) {   /* (one a visit at most) */
        bs_force_slip = 0;
        bs.slip_done = 1;
        bs.slip_ago = 0;
        bs_say(bs_pick(BL_SLIP, BS_L_SLIP, BS_NL(BS_L_SLIP)), 0);
    } else if (bs.near_past && r / 11u % 2u == 0u)
        bs_say(bs_pick(BL_NEAR, BS_L_PAST, BS_NL(BS_L_PAST)), 0);
    else if (bs.lvl >= 2u && r / 13u % 5u == 0u)
        bs_say(bs_pick(BL_MUSE, BS_L_MUSE, BS_NL(BS_L_MUSE)), 0);
    else
        bs_say(bs_pick(BL_RIGHT, BS_L_RIGHT, BS_NL(BS_L_RIGHT)), 0);
}

static void bs_miss(uint32_t how, int32_t dug)   /* a wrong dig, or none: the whole thing again, the treasure lit where it was */
{
    bs.ph = BS_TEACH;
    bs.how = (uint8_t)how;
    bs.dug = (uint8_t)(dug >= 0 ? dug : 0xFF);
    bs.t0 = plat_ms();
    if (bs.prog)
        bs.prog--;                       /* a miss costs one find (no guessing your way through) */
    bs.item = BX_NONE;
    if (how == BW_HUNCH) {               /* you trusted him */
        bs.item = BX_JELLY;
        bs_say(bs_pick(BL_TRUSTED, BS_L_TRUSTED, BS_NL(BS_L_TRUSTED)), 0);
    } else if (bs.streak >= 3u && how != BW_NEAR)
        bs_say(BS_L_LOST[0], 0);
    else if (how == BW_NEAR)
        bs_say(bs_pick(BL_NEAR, BS_L_NEAR, BS_NL(BS_L_NEAR)), 0);
    else if (how == BW_MISSED)
        bs_say(bs_pick(BL_MISSED, BS_L_MISSED, BS_NL(BS_L_MISSED)), 0);
    else if (bs.chain < BS_NL(BS_CHAIN)) {   /* the dig ladder: each wrong dig of a visit turns up something stranger */
        bs.item = BS_CHAIN[bs.chain].item;
        if (bs.chain == BS_CHAIN_BOTTLE)
            bs.slip_done = 1;
        bs_say(BS_CHAIN[bs.chain].line, 0);
        bs.chain++;
    } else {
        const char *l = bs_pick(BL_FALSE, BS_L_FALSE, BS_NL(BS_L_FALSE));
        static const uint8_t IT[4] = {BX_CAP, BX_NONE, BX_FLIP, BX_KEY};
        bs.item = IT[bs.last_line[BL_FALSE] & 3u];
        bs_say(l, 0);
    }
    bs.streak = 0;
    bs_load(1);
    app_say(how == BW_MISSED ? "MISSED IT" : how == BW_HUNCH ? "HE WAS WRONG" : "NOT THE TONE", "LISTEN AGAIN");
}

static void bs_dig(void)                 /* any key, during the sweep */
{
    uint32_t t;
    int32_t k;
    if (!seq_on || seq_pos < bs.s0)
        return;                          /* (before the sweep starts, a key does nothing) */
    t = seq_pos - bs.s0;
    bs.dig_t = (uint16_t)t;
    seq_on = 0;
    voice_note = -1;
    bs.playing = 0;
    if (bs_dig_ok(&bs.s, t)) {
        bs_found();
        return;
    }
    k = bs_dug_step(&bs.s, t);
    bs_miss(k >= 0 && k == (int32_t)bs.s.near ? BW_NEAR : bs.s.hunch != 0xFFu && t >= bs.s.hunch_a && t <= bs.s.hunch_b ? BW_HUNCH : BW_FALSE, k);
}

static void bs_after(void)               /* a find's line is done: the next sweep, or the level is passed */
{
    if (bs.prog >= bs_level(bs.lvl)->rounds) {
        if (BS_TOP < bs.lvl) {           /* a level passed is kept, now, in the quiet */
            BS_TOP = bs.lvl;
            set_dirty = 1;
            store_now();
        }
        if (bs.lvl >= BS_LEVELS) {
            bs.ph = BS_DONE;
            bs_say(BS_L_DONE[0], 0);
            app_say("ALL LEVELS", "COMPLETE");
        } else {
            bs.ph = BS_UP;
            bs_chime(1);
            bs_say(bs_pick(BL_UP, BS_L_UP, BS_NL(BS_L_UP)), bs.lvl + 1u);
            app_say("LEVEL UP", "");
        }
        return;
    }
    bs_round();
}

static void bs_press(uint32_t new_keys, uint32_t new_btn)
{
    if (new_btn & (1u << B_HOME)) {
        bs_end();
        return;
    }
    switch (bs.ph) {
    case BS_TITLE:
        if (new_btn & (1u << B_PLAY))
            bs_begin_level();
        return;
    case BS_LISTEN:
        if (new_keys)
            bs_dig();
        return;
    case BS_RIGHT:
        if (new_keys || (new_btn & (1u << B_PLAY)))
            bs_after();
        return;
    case BS_TEACH:
        if (!bs.playing && (new_keys || (new_btn & (1u << B_PLAY))))
            bs_round();                  /* a new sweep */
        return;
    case BS_NEXT:
        if (new_keys || (new_btn & (1u << B_PLAY)))
            bs_round();
        return;
    case BS_UP:
        if (!seq_on && (new_btn & (1u << B_PLAY))) {
            bs.lvl++;
            bs_begin_level();
        }
        return;
    case BS_DONE:
        if (new_btn & (1u << B_PLAY))
            bs_title();
        return;
    }
}

static void bs_tick(uint32_t now)
{
    static int32_t last_s = -2;
    static uint32_t last_fr;
    int32_t s = bs_now_step();
    if (s != last_s) {
        last_s = s;
        ui.redraw = 1;
    }
    if (bs.ph == BS_LISTEN && bs.playing && seq_on && seq_pos >= bs.s0 && !bs.swept) {
        bs.swept = 1;
        bs_say(bs_pick(BL_SWEEP, BS_L_SWEEP, BS_NL(BS_L_SWEEP)), 0);   /* the sweep begins */
        app_say("SWEEPING", "DIG WHEN YOU HEAR IT");
    }
    if (bs.ph == BS_LISTEN && bs.playing && seq_on && !bs.hunch_said && bs.s.hunch != 0xFFu && seq_pos >= bs.s0 + bs.s.hunch_a) {
        bs.hunch_said = 1;               /* he is sure. He is wrong */
        bs_say(bs_pick(BL_HUNCH, BS_L_HUNCH, BS_NL(BS_L_HUNCH)), 0);
        app_say("THIS ONE", "HE SAYS");
    }
    if (bs.playing && !seq_on) {         /* the sequence is over */
        bs.playing = 0;
        if (bs.ph == BS_LISTEN)          /* the whole sweep went by and nobody dug */
            bs_miss(BW_MISSED, -1);
        ui.redraw = 1;
    }
    if ((bs.ph == BS_LISTEN || bs.ph == BS_TEACH || bs.ph == BS_RIGHT || bs.ph == BS_TITLE) && now / 66u != last_fr) {
        last_fr = now / 66u;             /* the sea and the sweep move: about fifteen pictures a second */
        ui.redraw = 1;
    }
    if (bs.ph == BS_RIGHT && now - bs.t0 >= BS_RIGHT_MS + (uint32_t)eo_strlen(bs.line) * 25u)
        bs_after();
}

static void bs_key_levels(uint32_t *bright, uint32_t *mid, uint32_t *dim)
{
    *bright = ui.keys;
    *mid = 0u;
    *dim = 0u;
    if (bs.ph == BS_LISTEN || bs.ph == BS_TEACH) {
        if (bs_ref_sounding())
            *mid = 1u << bs.s.ref;       /* the treasure tone's key, while it sounds alone (the sweep itself is dark: ears only) */
        if (bs.ph == BS_TEACH && bs_in_window())
            *bright |= 1u << bs.s.ref;   /* the lesson: the treasure, lit where it was */
    }
    if (bs.ph == BS_RIGHT)
        *mid = 1u << bs.s.ref;
}

/* ---- the beach: the sky, the sea, the sand, the crab sweeping left to right, what he digs up, and what he says */
#define BS_INK EO_RGB(240, 110, 70)
#define BS_SAND EO_RGB(214, 190, 140)
static int bs_hunching(void)             /* he is shouting his hunch now (about a second, from the moment it starts) */
{
    uint32_t t;
    if (bs.ph != BS_LISTEN || bs.s.hunch == 0xFFu || !seq_on || !bs.playing || seq_pos < bs.s0)
        return 0;
    t = seq_pos - bs.s0;
    return t >= bs.s.hunch_a && t < bs.s.hunch_a + 1000u;
}
static uint32_t bs_sweep_ms(void)        /* how far into the sweep the sequence is (0 before it) */
{
    if (!seq_on || !bs.playing || seq_pos < bs.s0)
        return 0;
    return seq_pos - bs.s0;
}

static void bs_item(uint32_t it, int32_t x, int32_t y)   /* a found thing, drawn small at x, y (its centre) */
{
    switch (it) {
    case BX_COIN:
        mdisc(x, y, 9, EO_RGB(160, 120, 20));
        mdisc(x, y, 7, EO_RGB(250, 205, 60));
        mrect(x - 1, y - 4, 2, 8, EO_RGB(200, 150, 30));
        break;
    case BX_SHELL:
        mdisc(x, y, 9, EO_RGB(240, 170, 160));
        mrect(x - 9, y, 19, 10, BS_SAND);
        mrect(x - 6, y - 7, 1, 7, EO_RGB(200, 120, 110));
        mrect(x, y - 9, 1, 9, EO_RGB(200, 120, 110));
        mrect(x + 6, y - 7, 1, 7, EO_RGB(200, 120, 110));
        break;
    case BX_FORK:                        /* a tuning fork (tuned to 432, he says) */
        mrect(x - 6, y - 12, 3, 14, EO_RGB(200, 200, 210));
        mrect(x + 3, y - 12, 3, 14, EO_RGB(200, 200, 210));
        mrect(x - 6, y + 1, 12, 3, EO_RGB(200, 200, 210));
        mrect(x - 1, y + 3, 3, 10, EO_RGB(170, 170, 180));
        break;
    case BX_CAP:
        mdisc(x, y, 7, EO_RGB(170, 40, 40));
        mdisc(x, y, 4, EO_RGB(220, 70, 60));
        break;
    case BX_FLIP:
        mrect(x - 10, y - 4, 20, 9, EO_RGB(60, 140, 200));
        mrect(x - 4, y - 8, 2, 6, EO_RGB(240, 240, 240));
        mrect(x + 2, y - 8, 2, 6, EO_RGB(240, 240, 240));
        break;
    case BX_KEY:
        mdisc(x - 6, y, 5, EO_RGB(150, 110, 70));
        mdisc(x - 6, y, 2, BS_SAND);
        mrect(x - 2, y - 1, 13, 3, EO_RGB(150, 110, 70));
        mrect(x + 8, y + 2, 2, 3, EO_RGB(150, 110, 70));
        break;
    case BX_FORK440:                     /* the wrong tuning fork, labelled */
        mrect(x - 6, y - 12, 3, 14, EO_RGB(160, 160, 170));
        mrect(x + 3, y - 12, 3, 14, EO_RGB(160, 160, 170));
        mrect(x - 6, y + 1, 12, 3, EO_RGB(160, 160, 170));
        mrect(x - 1, y + 3, 3, 10, EO_RGB(140, 140, 150));
        mtext(x + 9, y - 6, &FONT_XS, "440", EO_RGB(150, 40, 40));
        break;
    case BX_BOTTLE:                      /* a message in a bottle */
        mrect(x - 12, y - 5, 20, 11, EO_RGB(60, 140, 90));
        mrect(x + 8, y - 2, 6, 5, EO_RGB(60, 140, 90));
        mrect(x + 14, y - 2, 2, 5, EO_RGB(150, 110, 70));
        mrect(x - 8, y - 3, 11, 6, EO_RGB(240, 230, 200));
        break;
    case BX_GARY:                        /* his cousin, half his size, with a smaller detector */
        cast_paint(BS_CRAB, 0u, x - 24, y - 26, 1, 2);
        break;
    case BX_JETSKI:
        mrect(x - 22, y - 2, 40, 9, EO_RGB(230, 230, 235));
        mrect(x - 18, y + 4, 36, 4, EO_RGB(200, 40, 40));
        mrect(x - 4, y - 10, 10, 8, EO_RGB(40, 40, 50));
        mrect(x + 4, y - 14, 3, 6, EO_RGB(40, 40, 50));
        mrect(x + 18, y, 6, 5, EO_RGB(230, 230, 235));
        break;
    case BX_JELLY: {                     /* a jellyfish, and it is not happy */
        int32_t i;
        mdisc(x, y, 10, EO_RGB(230, 130, 200));
        mrect(x - 10, y + 1, 21, 10, BS_SAND);
        for (i = -7; i <= 7; i += 4)
            mrect(x + i, y + 1, 2, 9 + ((i + 7) / 4 % 2) * 3, EO_RGB(230, 130, 200));
        mrect(x - 5, y - 5, 3, 1, C_BLACK);  /* the eyebrows: cross */
        mrect(x + 2, y - 5, 3, 1, C_BLACK);
        mrect(x - 4, y - 3, 2, 2, C_BLACK);
        mrect(x + 3, y - 3, 2, 2, C_BLACK);
        break;
    }
    case BX_CHEST:                       /* the jackpot: a chest, open, gold inside */
        mrect(x - 16, y - 4, 32, 16, EO_RGB(130, 80, 40));
        mrect(x - 16, y - 4, 32, 3, EO_RGB(90, 55, 25));
        mrect(x - 16, y - 14, 32, 8, EO_RGB(150, 95, 50));
        mrect(x - 12, y - 8, 24, 5, EO_RGB(250, 205, 60));
        mrect(x - 2, y, 4, 5, EO_RGB(250, 205, 60));
        break;
    }
}

static void bs_scene(uint32_t now)
{
    const bs_level_t *lv = bs_level(bs.lvl);
    uint32_t i, sw = bs_sweep_ms(), span = bs.s.end > BS_GRACE_MS ? bs.s.end - BS_GRACE_MS : 1u;
    int32_t cx, y, wave = (int32_t)(now / 90u % 24u);
    char lb[8];
    /* the sky, the sun, the sea, the sand */
    mrect(0, 0, 240, 158, EO_RGB(120, 190, 230));
    mrect(0, 40, 240, 24, EO_RGB(150, 205, 235));
    mdisc(200, 52, 14, EO_RGB(255, 225, 120));
    mrect(0, 64, 240, 22, EO_RGB(40, 120, 170));
    for (i = 0; i < 12u; i++) {          /* the waves roll in */
        mrect((int32_t)i * 24 - wave, 70, 12, 2, EO_RGB(120, 190, 220));
        mrect((int32_t)i * 24 + 10 - wave / 2, 78, 10, 2, EO_RGB(90, 160, 200));
    }
    mrect(0, 86, 240, 4, EO_RGB(240, 240, 230));   /* the foam */
    mrect(0, 90, 240, 68, BS_SAND);
    /* where he is: at the left while he tunes, walking to the right as the sweep goes by (the time, never the answer) */
    cx = 8;
    if (bs.ph == BS_LISTEN || bs.ph == BS_TEACH) {
        if (seq_on && bs.playing && seq_pos >= bs.s0)
            cx = 8 + (int32_t)((sw < span ? sw : span) * 136u / span);
    } else if (bs.ph == BS_RIGHT)
        cx = 8 + (int32_t)((bs.dig_t < span ? bs.dig_t : span) * 136u / span);
    else if (bs.ph != BS_TITLE)
        cx = 72;
    for (i = 0; i + 14u < (uint32_t)cx && (bs.ph == BS_LISTEN || bs.ph == BS_TEACH || bs.ph == BS_RIGHT); i += 14u)
        mrect((int32_t)i + 30, 150 - (int32_t)((i / 14u) & 1u) * 4, 4, 2, EO_RGB(180, 155, 110));   /* his footprints */
    {                                    /* where the dig was: the hole stays there, even while the replay walks him past it */
        int32_t hx = 8 + (int32_t)((bs.dig_t < span ? bs.dig_t : span) * 136u / span) + 70;
        bs.hole_x = (uint8_t)(hx < 40 ? 40 : hx > 214 ? 214 : hx);
    }
    if (bs.ph == BS_RIGHT || (bs.ph == BS_TEACH && bs.how != BW_MISSED))
        mdisc(bs.hole_x, 148, 10, EO_RGB(150, 120, 80));
    {
        int32_t hop = bs_hunching() ? (int32_t)((now / 90u) & 1u) * 6 : 0;   /* his hunch: he hops on the spot */
        if (eo_res_ok())
            cast_paint(BS_CRAB, bs.ph == BS_RIGHT || bs.ph == BS_UP || bs.ph == BS_DONE || hop ? 1u : 0u, cx, 82 - (int32_t)((now / 300u) & 1u) - hop, 1, 1);
        if ((bs.ph == BS_RIGHT || (bs.ph == BS_TEACH && bs.how != BW_MISSED)) && bs.item)   /* what came out of the hole: in front of him */
            bs_item(bs.item, bs.hole_x, 124 - (int32_t)((now - bs.t0) < 400u ? (400u - (now - bs.t0)) / 40u : 0u));
        if (hop || bs_hunching()) {      /* and says so, in a bubble */
            int32_t bx = cx + 52 > 150 ? 150 : cx + 52;
            mrect(bx, 94, 86, 22, C_WHITE);
            mrect(bx - 4, 110, 6, 4, C_WHITE);
            mtext(bx + 43 - text_w(&FONT_S, "THIS ONE!") / 2, 96, &FONT_S, "THIS ONE!", C_BLACK);
        }
    }
    if (bs_ping()) {                     /* the detector pings at the good-energy spot */
        int32_t r;
        for (r = 0; r < 3; r++) {
            int32_t rr = 10 + r * 8 + (int32_t)(now / 60u % 8u);
            mrect(cx + 70 - rr, 140 - rr / 2, 2 * rr, 1, EO_RGB(255, 255, 255));
        }
        mtext(cx + 54, 104, &FONT_S, "PING!", EO_RGB(255, 255, 255));
    }
    if (bs.ph == BS_TEACH && bs_in_window()) {   /* the lesson: there it was */
        mrect(cx + 40, 100, 66, 20, EO_RGB(250, 205, 60));
        mtext(cx + 73 - text_w(&FONT_S, "THERE!") / 2, 101, &FONT_S, "THERE!", C_BLACK);
    }
    if (bs.ph == BS_TEACH && bs.how != BW_MISSED && bs.dug != 0xFFu && bs_now_step() == (int32_t)bs.dug) {
        mrect(cx + 40, 100, 66, 20, EO_RGB(60, 60, 60));
        mtext(cx + 73 - text_w(&FONT_XS, "YOU DUG") / 2, 104, &FONT_XS, "YOU DUG", C_WHITE);
    }
    /* the header */
    mrect(0, 0, 240, 26, C_BLACK);
    mgame(4, &FONT_B, "BEEP SWEEP", BS_INK);
    lb[0] = 'L'; lb[1] = 'V'; lb[2] = ' '; lb[3] = (char)('0' + bs.lvl); lb[4] = 0;
    mtext(4, 8, &FONT_XS, lb, C_GRAY);
    if (bs.ph != BS_TITLE)               /* the finds toward the level: little shells */
        for (i = 0; i < lv->rounds; i++)
            mrect(236 - (int32_t)(lv->rounds - i) * 6, 10, 4, 6, i < bs.prog ? BS_INK : EO_RGB(70, 60, 55));
    {                                    /* the detector's readout */
        const char *h = "", *t = "";
        uint16_t hc = EO_RGB(150, 230, 150);
        switch (bs.ph) {
        case BS_TITLE: h = "READY"; t = "PLAY: BEGIN  K1: LEVEL"; break;
        case BS_LISTEN: h = bs_ref_sounding() ? "TUNING" : seq_on && seq_pos >= bs.s0 ? "SWEEPING" : "TUNED"; t = seq_on && seq_pos >= bs.s0 ? "ANY KEY: DIG" : "THE TREASURE TONE"; break;
        case BS_RIGHT: {
            static char st[12] = "STREAK 00";
            h = bs.jackpot ? "JACKPOT!" : "FOUND";
            if (bs.jackpot)
                hc = EO_RGB(250, 205, 60);
            if (bs.streak >= 2u) {       /* the streak, once there is one */
                uint32_t k = 7;
                if (bs.streak >= 10u)
                    st[k++] = (char)('0' + bs.streak / 10u % 10u);
                st[k++] = (char)('0' + bs.streak % 10u);
                st[k] = 0;
                t = st;
            }
            break;
        }
        case BS_TEACH: h = bs.how == BW_MISSED ? "MISSED" : bs.how == BW_HUNCH ? "HE WAS WRONG" : "NOT IT"; t = bs.playing ? "LISTEN AGAIN" : "ANY KEY: NEXT"; hc = EO_RGB(240, 150, 120); break;
        case BS_NEXT: h = "NEW"; t = "ANY KEY: NEXT"; break;
        case BS_UP: h = "LEVEL UP"; t = "PLAY: NEXT LEVEL"; break;
        case BS_DONE: h = "COMPLETE"; t = "PLAY: AGAIN"; break;
        }
        mrect(4, 30, 140, 30, EO_RGB(30, 40, 35));
        mrect(6, 32, 136, 26, EO_RGB(20, 28, 24));
        mtext(10, 33, &FONT_S, h, hc);
        mtext(10, 48, &FONT_XS, t, EO_RGB(120, 170, 120));
    }
    /* what he says */
    mrect(0, 158, 240, 82, EO_RGB(60, 45, 35));
    mrect(4, 158, 232, 78, EO_RGB(24, 20, 18));
    mrect(4, 158, 232, 1, BS_INK);
    y = 164;
    if (bs.line)
        pp_wrap(10, y, 220, &FONT_S, bs.line, C_WHITE, 17, 0);
}

static void bs_bands(uint32_t now)
{
    static const uint8_t HY[3] = {0, 80, 160};
    uint32_t i;
    for (i = 0; i < 3u; i++) {
        mv_oy = HY[i];
        mv_h = 80;
        cv_begin(240, 80, C_BLACK);
        bs_scene(now);
        cv_blit(0, HY[i]);
    }
}

#ifdef PLAT_HOST
/* ---- the tests: his lines fit the box (four lines at most), and the hooks */
static uint32_t bs_lines(const char *s)  /* how many lines pp_wrap makes of s in the words' box (its own loop, without the drawing) */
{
    char line[80];
    uint32_t lines = 0;
    while (*s == ' ')
        s++;
    while (*s) {
        uint32_t len = 0;
        for (;;) {
            char cand[80];
            uint32_t m = 0, k;
            const char *e = s, *start = s;
            while (*e && *e != ' ')
                e++;
            for (k = 0; k < len; k++)
                cand[m++] = line[k];
            if (len)
                cand[m++] = ' ';
            for (; s < e && m < 78u; s++)
                cand[m++] = *s;
            cand[m] = 0;
            if (len && text_w(&FONT_S, cand) > 220) {
                s = start;
                break;
            }
            for (k = 0; k <= m; k++)
                line[k] = cand[k];
            len = m;
            while (*s == ' ')
                s++;
            if (!*s)
                break;
        }
        lines++;
    }
    return lines;
}
static uint32_t bs_fit_max(void)
{
    static const char *const *const SETS[] = {BS_L_HELLO, BS_L_BACK, BS_L_TUNE, BS_L_SWEEP, BS_L_RIGHT, BS_L_FALSE, BS_L_MISSED, BS_L_NEAR, BS_L_PAST,
                                                BS_L_UP, BS_L_MUSE, BS_L_SLIP, BS_L_MEMO4, BS_L_MEMO5, BS_L_MEMO6, BS_L_DONE, BS_L_HUNCH, BS_L_TRUSTED,
                                                BS_L_BEATEN, BS_L_STREAK + 2, BS_L_JACKPOT2, BS_L_LOST};
    static const uint8_t NS[] = {BS_NL(BS_L_HELLO), BS_NL(BS_L_BACK), BS_NL(BS_L_TUNE), BS_NL(BS_L_SWEEP), BS_NL(BS_L_RIGHT), BS_NL(BS_L_FALSE), BS_NL(BS_L_MISSED),
                                 BS_NL(BS_L_NEAR), BS_NL(BS_L_PAST), BS_NL(BS_L_UP), BS_NL(BS_L_MUSE), BS_NL(BS_L_SLIP), 1, 1, 1, 1, BS_NL(BS_L_HUNCH),
                                 BS_NL(BS_L_TRUSTED), BS_NL(BS_L_BEATEN), BS_NL(BS_L_STREAK) - 2, 1, 1};
    uint32_t a, b, mx = 0;
    for (b = 0; b < BS_NL(BS_CHAIN); b++) {
        uint32_t n = bs_lines(BS_CHAIN[b].line);
        if (n > mx)
            mx = n;
    }
    for (a = 0; a < sizeof NS; a++)
        for (b = 0; b < NS[a]; b++) {
            uint32_t n = bs_lines(SETS[a][b]);
            if (eo_strlen(SETS[a][b]) + 4u > sizeof bs.buf)
                n = 99u;                 /* (too long for his buffer: it would be cut) */
            if (n > mx)
                mx = n;
        }
    return mx;
}

static int bs_expect(const char *what, int *got)
{
    if (strncmp(what, "bs", 2))
        return 0;
    if (!strcmp(what, "bsph"))           /* the phase: 0 title, 1 listen (tone and sweep), 2 found, 3 teach, 4 memo, 5 level up, 6 done */
        *got = (int)bs.ph;
    else if (!strcmp(what, "bslvl"))
        *got = (int)bs.lvl;
    else if (!strcmp(what, "bsprog"))        /* finds toward the level */
        *got = (int)bs.prog;
    else if (!strcmp(what, "bstop"))         /* levels passed (saved) */
        *got = (int)BS_TOP;
    else if (!strcmp(what, "bskind"))        /* this sweep: 0 beeps, 1 a bend, 2 sample and hold */
        *got = (int)bs.s.kind;
    else if (!strcmp(what, "bsref"))         /* the treasure tone's key */
        *got = (int)bs.s.ref;
    else if (!strcmp(what, "bshow"))         /* how the last sweep ended: 0 found, 1 a wrong dig, 2 the good-energy spot, 3 nobody dug */
        *got = (int)bs.how;
    else if (!strcmp(what, "bsnear"))        /* the good-energy step (255: none) */
        *got = (int)bs.s.near;
    else if (!strcmp(what, "bssweep"))       /* 1: the sweep is sounding now (past the treasure tone) */
        *got = seq_on && bs.playing && seq_pos >= bs.s0;
    else if (!strcmp(what, "bsping"))        /* 1: the detector pings now */
        *got = bs_ping();
    else if (!strcmp(what, "bsthere"))       /* 1: the lesson lights the treasure now */
        *got = bs.ph == BS_TEACH && bs_in_window();
    else if (!strcmp(what, "bscents"))       /* the melody voice's detune now, cents */
        *got = (int)seq_cents_now;
    else if (!strcmp(what, "bssaid"))
        *got = (int)bs.said_n;
    else if (!strcmp(what, "bsfit"))         /* the most lines any of his lines takes in the box */
        *got = (int)bs_fit_max();
    else if (!strcmp(what, "bsfitok"))       /* 1: every line fits the box (four lines) */
        *got = bs_fit_max() <= 4u;
    else if (!strcmp(what, "bsslip")) {      /* a test hook: the next find is a near slip */
        bs_force_slip = 1;
        *got = 1;
    } else if (!strncmp(what, "bstopset", 8)) {   /* "bstopsetN": the levels passed are N */
        BS_TOP = (uint8_t)(what[8] - '0');
        *got = (int)BS_TOP;
    } else if (!strncmp(what, "bsprogset", 9)) {  /* "bsprogsetN": N finds already at this level */
        bs.prog = (uint8_t)(what[9] - '0');
        *got = (int)bs.prog;
    } else if (!strncmp(what, "bsjump", 6) && what[6] >= '0' && what[6] <= '9') {     /* "bsjumpN": the sweep jumps to step N (a few ms in), as if time had passed */
        uint32_t k = (uint32_t)(what[6] - '0');
        if (what[7])
            k = k * 10u + (uint32_t)(what[7] - '0');
        if (seq_on && k < bs.s.n)
            seq_pos = bs.s0 + bs.s.at[k] + 20u;
        *got = (int)k;
    } else if (!strcmp(what, "bsjumphit")) {      /* the sweep (or the lesson's replay) jumps to the treasure */
        if (seq_on)
            seq_pos = bs.s0 + (bs.s.kind == BS_BEND ? bs.s.hit_a + 20u : bs.s.at[bs.s.hit] + 20u);
        *got = 1;
    } else if (!strcmp(what, "bsjumpnear")) {     /* the sweep jumps to the good-energy spot (1: there is one) */
        if (seq_on && bs.s.near != 0xFFu)
            seq_pos = bs.s0 + bs.s.at[bs.s.near] + 20u;
        *got = bs.s.near != 0xFFu;
    } else if (!strcmp(what, "bshunch"))          /* his hunch's step this sweep (255: none) */
        *got = (int)bs.s.hunch;
    else if (!strcmp(what, "bshunching"))         /* 1: he is shouting it now */
        *got = bs_hunching();
    else if (!strcmp(what, "bshunchon")) {        /* a test hook: the next sweep has a hunch */
        bs_force_hunch = 1;
        *got = 1;
    } else if (!strcmp(what, "bshunchoff")) {     /* ... and has none */
        bs_force_hunch = 2;
        *got = 1;
    } else if (!strcmp(what, "bsjumphunch")) {    /* the sweep jumps to his hunch */
        if (seq_on && bs.s.hunch != 0xFFu)
            seq_pos = bs.s0 + bs.s.hunch_a + 20u;
        *got = bs.s.hunch != 0xFFu;
    } else if (!strcmp(what, "bsbeaten"))         /* hunches you rightly ignored this visit */
        *got = (int)bs.beaten;
    else if (!strcmp(what, "bsstreak"))
        *got = (int)bs.streak;
    else if (!strcmp(what, "bsjackpot"))
        *got = (int)bs.jackpot;
    else if (!strcmp(what, "bsitem"))             /* what the dig turned up (BX_*) */
        *got = (int)bs.item;
    else if (!strcmp(what, "bschain"))            /* how far up the dig ladder this visit is */
        *got = (int)bs.chain;
    else if (!strcmp(what, "bscentsabs"))       /* the detune now, cents, without its sign */
        *got = seq_cents_now < 0 ? -(int)seq_cents_now : (int)seq_cents_now;
    else if (!strcmp(what, "bssaveold"))          /* the settings saved as the record from before Beep Sweep (52 bytes) */
        *got = plat_store_save(OBJ_SETTINGS, &set, SET_V6_SIZE);
    else if (!strcmp(what, "bssave"))
        *got = store_now();
    else if (!strcmp(what, "bshitright")) {     /* test hooks, as a dig: in the treasure's window, outside it */
        if (seq_on)
            seq_pos = bs.s0 + bs.s.hit_a + 30u;
        bs_press(1u << 12, 0);
        *got = 1;
    } else if (!strcmp(what, "bshitwrong")) {
        uint32_t t = bs.s.hit_a > 400u ? bs.s.hit_a - 300u : bs.s.hit_b + 100u;
        if (seq_on)
            seq_pos = bs.s0 + t;
        bs_press(1u << 12, 0);
        *got = 1;
    } else if (!strcmp(what, "bshithunch")) {     /* a dig on his hunch */
        if (seq_on && bs.s.hunch != 0xFFu)
            seq_pos = bs.s0 + bs.s.hunch_a + 100u;
        bs_press(1u << 12, 0);
        *got = 1;
    } else if (!strcmp(what, "bshitnear")) {      /* a dig on the good-energy spot */
        if (seq_on && bs.s.near != 0xFFu)
            seq_pos = bs.s0 + bs.s.at[bs.s.near] + 100u;
        bs_press(1u << 12, 0);
        *got = 1;
    } else
        return 0;
    return 1;
}
#endif
