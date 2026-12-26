/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 asilagy */
/* Transpose Echo: the yodeling goat's game (THE G.O.A.T.). Included into app.c (one unity build) after Tweet Sheet,
 * before the select's "go". The far peak echoes everything a fourth higher; he trains to beat it to the echo. He yodels a
 * phrase over its root, the root jumps up a fourth (HUP!), and he sings the phrase again from there, confidently, until
 * one note, where he strains and holds it, shaking. You spot him: play what that note should be (it is usually wrong;
 * now and then he had it right and only lost his nerve, so you play the same note). Later he cramps sooner and you
 * finish the rep, then sing the whole echo. A right answer: he finishes with a yodel, takes the credit, and his watch
 * says his vocal age went down. A wrong one: he trusts his spotter completely and belts the rest of the phrase from your
 * note, ending somewhere else entirely, and then the mountain answers with the real echo, quietly, keys lit. Every
 * mistake plays the right answer. Untimed. The levels and the rounds are in eo_transecho.h; this is the round, the
 * screen and his lines (the dialogue sheet: docs/TRANSPOSE-ECHO-LINES.md, all drafts).
 * His rule (a proposal, DRAFT): he is always improving. Every mistake is a technique he meant, every number on his watch
 * says he is getting younger, and he will not rest. Underneath: the echo always comes back a little quieter, and he
 * trains so he doesn't have to think about that (the rare slips say it; the last line lets it go). */
#include "eo_transecho.h"

enum { TE_TITLE, TE_LISTEN, TE_SPOT, TE_FINISH, TE_RIGHT, TE_MISS, TE_MEMO, TE_UP, TE_DONE };
enum { TQ_NONE, TQ_HOME, TQ_HIS, TQ_STRAIN, TQ_YOU, TQ_BELT, TQ_ECHO, TQ_FLOUR };   /* what a sequenced note is */
#define TE_GOAT 8u                       /* the goat in the cast pictures (app/res/eo_cast.h) */
#define TE_TOP set.gx2[0]                /* the saved progress: levels passed (0 to 10), in the second block of newer games' bytes */
#define TE_ROOT_MS 700u                  /* the root alone before he yodels, and again after the HUP */
#define TE_STRAIN_MS 2400u               /* the note he strains on, held and wobbling */
#define TE_RESTRAIN_MS 7000u             /* waiting on you this long: he strains on it again */
#define TE_AGE0 41u                      /* his vocal age the first time (by his watch) */
#define TE_AGE_MIN 19u
#define TE_ECHO_VOL 55u                  /* the mountain's echo: quieter (percent; his own notes are 90) */
static const uint8_t TE_VOICE = V_WARM;  /* his voice; the mountain's echo is the same voice, quieter */

static PLAT_POOL struct {
    te_round_t r;
    uint8_t ph, lvl, prog, cur, end, step, visits, said_n, streak, extra, trust, trust_ago, conf, rounds_lv, ever, slip_ago;
    uint8_t wrong_key, sq_n, playing, hup;   /* the key you missed with; the notes in the sequence; a sequence is playing; the root has jumped */
    uint8_t sq_tag[SEQ_CAP], sq_idx[SEQ_CAP];
    uint8_t last_line[16];
    uint32_t t0, hup_at, strain_at, wait_t0;
    const char *line;
    char buf[140];
} te;
static uint8_t te_age = TE_AGE0;          /* kept between visits (until the power goes) */
static uint8_t te_force_trust, te_force_conf;   /* test hooks: 1 = the next round is one, 2 = it is not */

/* ---- his lines (all DRAFT, for Andrew to shape: docs/TRANSPOSE-ECHO-LINES.md; '#' is a number, usually his vocal age) */
static const char *const TE_L_HELLO[] = {"Morning! That peak echoes everything I sing, a fourth higher. I'm training to beat it there. You're my spotter. Deal? Deal."};
static const char *const TE_L_BACK[] = {"Back for another session! My vocal age is down since you left. I measured. Twice.", "Visit #. Consistency. That's the whole secret. That and cold plunges."};
static const char *const TE_L_FIRST[] = {"I yodel it, then HUP, the root jumps up a fourth and I sing it again from there. If I wobble on a note, play what it should be."};
static const char *const TE_L_ASK[] = {"Warm-up set. Yo-de-lay. Watch the form.", "Today I'm ten percent more efficient. I cut out breathing.", "Raw egg, two lemons, a pinch of gravel. Vocal smoothie. Let's go.", "Slept nine hours with my mouth taped shut. Feeling elite.", "Personal best attempt. They all are.", "The echo's beaten me all week. Not today, mountain."};
static const char *const TE_L_CONF[] = {"Muscle confusion! If I don't know what I'm doing, my muscles can't either.", "Switching it up. The mountain hates when I do this.", "New interval. Keeps the vocal cords guessing. Also me."};
static const char *const TE_L_STRAIN[] = {"Hnnngh. Spot me. SPOT ME.", "Is this... the note? It feels like... the note.", "Fine. I'm fine. Totally fine. Spot me.", "This is where... the gains... happen."};
static const char *const TE_L_CRAMP[] = {"CRAMP. Cramp cramp cramp. Finish the rep for me!", "Vocal hamstring's gone. You take it from here.", "Tapping out. Bring it home!"};
static const char *const TE_L_WHOLE[] = {"Full-body cramp. Sing the whole echo. I'll supervise. Lying down.", "Rest day. Not mine. My throat's. You sing the whole thing.", "I'll yodel, you echo. I'm saving myself for the cool-down."};
static const char *const TE_L_HABIT[] = {"Ah. I sang it where it was. Old habit. Old me. Old me is slow.", "Forgot to move it up. Recovery-day brain. Thanks for the spot."};
static const char *const TE_L_OVER[] = {"A step too high? That's not a mistake. That's extra reps.", "Overshot it. Too strong. It's a curse. Thanks for the spot."};
static const char *const TE_L_SHORT[] = {"Half a step flat. I was saving energy. Efficiency! You fixed it anyway.", "I shaved off a half step. Marginal gains. Marginal losses, apparently."};
static const char *const TE_L_SCALE[] = {"Wrong rung of the ladder. Right ladder, though. That's basically right.", "One rung off. The rungs moved. I didn't. Probably."};
static const char *const TE_L_KEPT[] = {"Wait, it WAS right? I knew that. My watch knew that. Thanks for confirming.", "You played the same note. So I nailed it. Write that down. Somewhere."};
static const char *const TE_L_REP[] = {"Rep finished! Your form was perfect. I'll take partial credit.", "You beat the echo! A team effort. Mostly me.", "Vocal age #. I'm reversing. Thanks to you. Mostly to the gravel."};
static const char *const TE_L_WEIGHT[] = {"Three clean reps. Adding weight: one more note. Progressive overload, baby."};
static const char *const TE_L_BELT[] = {"Trusting my spotter. FULL VOLUME.", "You say that one? Then THAT ONE. Committing!", "If my spotter says so, the mountain can deal with it."};
static const char *const TE_L_ECHO[] = {"...The mountain is wrong. ...The mountain is never wrong. Hm.", "Even the echo's embarrassed for us. That's the right one, lit up.", "The mountain did it quieter. And correct. Show-off.", "Vocal age #. Up three. Rocks don't age. That's why it's smug."};
static const char *const TE_L_UP[] = {"Level #! I'd celebrate, but I'm doing calf raises.", "New personal best. New level. New supplement.", "Level #. The echo's getting nervous. I can tell. Rocks get nervous."};
static const char *const TE_L_SLIP[] = {"My dad yodeled till he was ninety. Then one morning the echo came back and he didn't. Anyway. I train a lot.", "If I stop, I slow down. If I slow down... let's not.", "Ever notice the echo always comes back a bit quieter? Every time. I try not to listen for it."};
static const char *const TE_L_DONE[] = {"All ten levels. The echo still comes back quieter. Maybe that's fine. Maybe that's what makes the next one count."};
#define TE_NL(a) (sizeof(a) / sizeof(a[0]))
enum { TL_E_BACK, TL_E_ASK, TL_E_CONF, TL_E_STRAIN, TL_E_CRAMP, TL_E_WHOLE, TL_E_RIGHT, TL_E_REP, TL_E_BELT, TL_E_ECHO, TL_E_UP, TL_E_SLIP };
static const struct { uint8_t lvl; const char *line; } TE_MEMO_L[] = {
    {4, "Leg day was yesterday. My vocal legs are gone. When I cramp, finish the last two notes. You're my legs now."},
    {6, "New programme: muscle confusion. Sometimes I go up a step, or a fifth, or down. The root shows you where. Follow the root."},
    {7, "Total cramp. I yodel it, the root jumps, and you sing the whole echo. I'll be down here. Stretching."},
    {10, "My yodel's been a bit flat lately. Age, probably. So today: confusion every round. We fight it."},
};

static const char *te_iv_name(int32_t iv)   /* the interval's name on the screen */
{
    switch (iv) {
    case 2: return "UP A STEP";
    case 4: return "UP A THIRD";
    case 5: return "UP A FOURTH";
    case 7: return "UP A FIFTH";
    case -2: return "DOWN A STEP";
    case -5: return "DOWN A FOURTH";
    }
    return "";
}

static void te_say(const char *s, uint32_t num)   /* he says it: '#' becomes num */
{
    uint32_t i, n = 0;
    for (i = 0; s[i] && n < sizeof te.buf - 4u; i++) {
        if (s[i] == '#') {
            if (num >= 10u)
                te.buf[n++] = (char)('0' + num / 10u % 10u);
            te.buf[n++] = (char)('0' + num % 10u);
        } else
            te.buf[n++] = s[i];
    }
    te.buf[n] = 0;
    te.line = te.buf;
    te.said_n++;
    ui.redraw = 1;
}
static const char *te_pick(uint32_t set_ix, const char *const *l, uint32_t n)   /* one of the set, not the one said last */
{
    uint32_t i = n > 1u ? eo_rng(&eo_seed) % n : 0u;
    if (n > 1u && i == te.last_line[set_ix])
        i = (i + 1u) % n;
    te.last_line[set_ix] = (uint8_t)i;
    return l[i];
}
#define TE_SAY(ix, set, num) te_say(te_pick(ix, set, TE_NL(set)), num)

static uint32_t te_open(void)            /* the highest level you may pick */
{
    uint32_t top = TE_TOP;
    if (set.pad & 1u)
        return TE_LEVELS;
    return top + 1u > TE_LEVELS ? TE_LEVELS : top + 1u;
}

/* ---- the sound: a sequence of his notes (each tagged), the drone for the root */
static void te_note(uint32_t *i, uint32_t at, uint32_t len, uint32_t key, uint32_t tag, uint32_t idx, int32_t c0, int32_t c1)
{
    if (*i >= SEQ_CAP)
        return;
    mv_sfx(*i, at, len, key > 30u ? 30u : key, TE_VOICE);
    seq_c0[*i] = (int16_t)c0;
    seq_c1[*i] = (int16_t)c1;
    te.sq_tag[*i] = (uint8_t)tag;
    te.sq_idx[*i] = (uint8_t)idx;
    (*i)++;
}
static void te_start(uint32_t n, uint32_t end, uint32_t vol)
{
    seq_on = 0;
    seq_n = n;
    seq_end = end;
    te.sq_n = (uint8_t)n;
    seq_fine_stage = 1;
    seq_vol_stage = (uint8_t)vol;
    eo_seq_start(0, 0);
    te.playing = 1;
}
static int32_t te_sounding(void)         /* the sequenced note sounding now (-1: none) */
{
    uint32_t i, p = seq_pos;
    if (!seq_on || !te.playing)
        return -1;
    for (i = 0; i < te.sq_n; i++)
        if (p >= seq_at[i] && p < (uint32_t)seq_at[i] + seq_len[i])
            return (int32_t)i;
    return -1;
}
static uint32_t te_strain_notes(uint32_t *i, uint32_t at, uint32_t key, uint32_t len)   /* a held note, wobbling wider as he tires, sagging at the end */
{
    uint32_t k, seg = len / 6u;
    static const int8_t W[7] = {0, 12, -14, 18, -22, 26, -40};
    for (k = 0; k < 6u; k++)
        te_note(i, at + k * seg, seg, key, TQ_STRAIN, te.r.at, W[k], W[k + 1u]);
    return at + len;
}
static uint32_t te_u(void)               /* a note's length, at the chosen speed */
{
    uint32_t u = eo_spd(400u);
    return u > 760u ? 760u : u;
}

static void te_listen(void)              /* the round's sound: the root, his yodel, HUP, his echo up to the note he strains on */
{
    uint32_t i = 0, k, at = TE_ROOT_MS, u = te_u();
    for (k = 0; k < te.r.n; k++) {       /* the yodel: on the last note his voice flips up and back (yo-de-LAY) */
        if (k + 1u == te.r.n) {
            te_note(&i, at, 70, te_home_key(&te.r, k) + 12u, TQ_HOME, k, 0, 0);
            te_note(&i, at + 70u, u * 3u / 2u, te_home_key(&te.r, k), TQ_HOME, k, 0, 0);
            at += 70u + u * 3u / 2u;
        } else {
            te_note(&i, at, u * 85u / 100u, te_home_key(&te.r, k), TQ_HOME, k, 0, 0);
            at += u;
        }
    }
    te.hup_at = at + 250u;               /* HUP: the root jumps */
    at = te.hup_at + TE_ROOT_MS;
    for (k = 0; k < te.r.at; k++) {
        te_note(&i, at, u * 85u / 100u, te_echo_key(&te.r, k), TQ_HIS, k, 0, 0);
        at += u;
    }
    te.strain_at = at;
    at = te_strain_notes(&i, at, te.r.strain, TE_STRAIN_MS);
    te.hup = 0;
    te_start(i, at + 50u, 0);
    eo_drone_set(KEY_NOTE0 + (int32_t)te.r.home, 1.0f);
}

static void te_restrain(void)            /* waiting on you: the strained note again */
{
    uint32_t i = 0;
    te_strain_notes(&i, 0, te.r.strain, TE_STRAIN_MS * 2u / 3u);
    te_start(i, TE_STRAIN_MS * 2u / 3u + 50u, 0);
    te.strain_at = 0;
    te.wait_t0 = plat_ms();
}

/* ---- the round */
static void te_round(void)
{
    const te_level_t *lv = te_level(te.lvl);
    uint32_t trust, conf;
    eo_seed_once();
    trust = te_force_trust == 1u || (te_force_trust == 0u && te.lvl >= 3u && te.rounds_lv > 0u && te.trust_ago >= 2u && eo_rng(&eo_seed) % 4u == 0u);
    conf = te_force_conf == 1u || (te_force_conf == 0u && lv->confuse && ((te.lvl == 6u && te.rounds_lv == 0u) || eo_rng(&eo_seed) % lv->confuse == 0u));
    te_force_trust = te_force_conf = 0;
    te_generate(te.lvl, &eo_seed, te.r.home, te.extra, trust, conf, &te.r);
    te.trust = (uint8_t)trust;
    te.conf = (uint8_t)conf;
    te.trust_ago = (uint8_t)(trust ? 0u : te.trust_ago < 99u ? te.trust_ago + 1u : 99u);
    te.rounds_lv++;
    te.cur = te.r.at;
    te.end = (uint8_t)(lv->take == 1u ? te.r.at + 1u : te.r.n);   /* the notes you play: [at, end) */
    te.wrong_key = 0xFFu;
    te.ph = TE_LISTEN;
    te.t0 = plat_ms();
    if (te.ever++ == 0u && te.lvl == 1u)
        te_say(TE_L_FIRST[0], 0);
    else if (te.conf)
        TE_SAY(TL_E_CONF, TE_L_CONF, 0);
    else
        TE_SAY(TL_E_ASK, TE_L_ASK, 0);
    te_listen();
    app_say("HE YODELS", "");
}

static void te_title(void)
{
    te.ph = TE_TITLE;
    te.playing = 0;
    eo_drone_set(-1, 0.0f);
    if (te.visits <= 1u)
        te_say(TE_L_HELLO[0], 0);
    else if (te.visits >= 3u)
        te_say(TE_L_BACK[1], te.visits);
    else
        te_say(TE_L_BACK[0], 0);
}

static void te_enter(void)
{
    uint32_t v = te.visits, k;
    for (k = 0; k < sizeof te; k++)
        ((uint8_t *)&te)[k] = 0;
    for (k = 0; k < sizeof te.last_line; k++)
        te.last_line[k] = 0xFFu;
    te.visits = (uint8_t)(v < 99u ? v + 1u : v);
    if (TE_TOP > TE_LEVELS) {            /* not a real record */
        TE_TOP = 0;
        set_dirty = 1;
    }
    te.lvl = (uint8_t)te_open();
    te.trust_ago = 2;
    te.slip_ago = 9;
    te.r.home = 0xFFu;
    ui.state = ST_TE;
    ui.text = TX_READY;
    te_title();
    app_say("TRANSPOSE ECHO", "");
}

static void te_end(void)
{
    seq_on = 0;
    seq_lit = 0;
    voice_note = -1;
    te.playing = 0;
    eo_drone_set(-1, 0.0f);
    if (set_dirty && !bu_held)
        store_now();
    sel_enter();
    sel_cur = 10;                        /* back on his page of the select */
}

static void te_level_step(int32_t d)     /* K1 on the title: the level, among the open ones */
{
    int32_t l = clamp((int32_t)te.lvl + d, 1, (int32_t)te_open());
    if (te.ph != TE_TITLE || l == (int32_t)te.lvl)
        return;
    te.lvl = (uint8_t)l;
    ui.redraw = 1;
}

static void te_begin_level(void)
{
    uint32_t i;
    te.prog = 0;
    te.rounds_lv = 0;
    te.streak = 0;
    te.extra = 0;
    for (i = 0; i < TE_NL(TE_MEMO_L); i++)
        if (TE_MEMO_L[i].lvl == te.lvl) {  /* something new: he says so first */
            te.ph = TE_MEMO;
            te.playing = 0;
            eo_drone_set(-1, 0.0f);
            te_say(TE_MEMO_L[i].line, 0);
            app_say("MEMO", "");
            return;
        }
    te_round();
}

static void te_spot(void)                /* he strains: your turn */
{
    const te_level_t *lv = te_level(te.lvl);
    te.ph = TE_SPOT;
    te.wait_t0 = plat_ms();
    if (lv->take == 0u)
        TE_SAY(TL_E_WHOLE, TE_L_WHOLE, 0);
    else if (lv->take >= 2u)
        TE_SAY(TL_E_CRAMP, TE_L_CRAMP, 0);
    else
        TE_SAY(TL_E_STRAIN, TE_L_STRAIN, 0);
    app_say("SPOT HIM", lv->take == 1u ? "PLAY THE NOTE" : "FINISH THE REP");
}

static void te_right(void)               /* you got it all: he finishes the phrase himself, and a yodel to top it */
{
    uint32_t i = 0, k, at = 60u, u = te_u(), root = te_echo_root(&te.r);
    eo_drone_set(KEY_NOTE0 + (int32_t)root, 0.5f);
    for (k = te.end; k < te.r.n; k++) {
        te_note(&i, at, u * 85u / 100u, te_echo_key(&te.r, k), TQ_HIS, k, 0, 0);
        at += u;
    }
    at += 120u;                          /* yo-DEL-ay-HEE: the root, a flip up the octave, the fifth, the octave held */
    te_note(&i, at, 160, root, TQ_FLOUR, 0xFFu, 0, 0);
    te_note(&i, at + 160u, 60, root + 12u, TQ_FLOUR, 0xFFu, 0, 0);
    te_note(&i, at + 220u, 160, root + 7u, TQ_FLOUR, 0xFFu, 0, 0);
    te_note(&i, at + 380u, 520, root + 12u, TQ_FLOUR, 0xFFu, 0, 18);
    te_start(i, at + 950u, 0);
    te.ph = TE_FINISH;
    te.prog++;
    te.streak++;
    if (te_age > TE_AGE_MIN)
        te_age--;
    te.slip_ago = (uint8_t)(te.slip_ago < 99u ? te.slip_ago + 1u : 99u);
    if (te.streak == 3u && te.extra == 0u && te.prog < te_level(te.lvl)->rounds) {
        te.extra = 1;                    /* three clean: he adds a note to the next ones (until a miss) */
        te_say(TE_L_WEIGHT[0], 0);
    } else if (te.lvl >= 4u && te.slip_ago >= 4u && eo_rng(&eo_seed) % 6u == 0u) {
        te.slip_ago = 0;                 /* now and then, the thing underneath */
        TE_SAY(TL_E_SLIP, TE_L_SLIP, 0);
    } else if (te_level(te.lvl)->take != 1u)
        TE_SAY(TL_E_REP, TE_L_REP, te_age);
    else
        switch (te.r.wrong) {
        case TE_WK_HABIT: TE_SAY(TL_E_RIGHT, TE_L_HABIT, 0); break;
        case TE_WK_OVER: TE_SAY(TL_E_RIGHT, TE_L_OVER, 0); break;
        case TE_WK_SHORT: TE_SAY(TL_E_RIGHT, TE_L_SHORT, 0); break;
        case TE_WK_SCALE: TE_SAY(TL_E_RIGHT, TE_L_SCALE, 0); break;
        default: TE_SAY(TL_E_RIGHT, TE_L_KEPT, 0); break;
        }
    app_say("SPOTTED", "");
}

static void te_wrong(uint32_t key)       /* a wrong key: he takes it, gladly, and belts the rest of the phrase from it */
{
    uint32_t i = 0, k, at = 60u, u = te_u();
    int32_t d = (int32_t)key - (int32_t)te_echo_key(&te.r, te.cur);
    te.wrong_key = (uint8_t)key;
    for (k = te.cur; k < te.r.n; k++) {
        int32_t kk = (int32_t)te_echo_key(&te.r, k) + d;
        if (kk < 0)
            kk = 0;
        if (k + 1u == te.r.n) {          /* the last one held, and his voice cracks into a bleat: BAAA-aa-aa */
            uint32_t s;
            te_note(&i, at, 400, (uint32_t)kk, TQ_BELT, k, 0, 0);
            for (s = 0; s < 6u; s++)
                te_note(&i, at + 400u + s * 90u, 90, (uint32_t)kk, TQ_BELT, k, s & 1u ? -45 : 15, s & 1u ? 15 : -45);
            at += 400u + 540u;
        } else {
            te_note(&i, at, u * 85u / 100u, (uint32_t)kk, TQ_BELT, k, 0, 0);
            at += u;
        }
    }
    te_start(i, at + 450u, 0);
    te.ph = TE_MISS;
    te.step = 0;
    te.streak = 0;
    te.extra = 0;
    te_age = (uint8_t)(te_age + 3u > 99u ? 99u : te_age + 3u);
    TE_SAY(TL_E_BELT, TE_L_BELT, 0);
    app_say("TRUSTING", "HIS SPOTTER");
}

static void te_echo(void)                /* the mountain answers: the real echo, quieter, lit */
{
    uint32_t i = 0, k, at = 0, u = te_u();
    for (k = 0; k < te.r.n; k++) {
        te_note(&i, at, u * 85u / 100u, te_echo_key(&te.r, k), TQ_ECHO, k, 0, 0);
        at += u;
    }
    te_start(i, at + 300u, TE_ECHO_VOL);
    eo_drone_vol = 0.35f;                /* (the root, softer under the far-away echo) */
    te.step = 1;
    TE_SAY(TL_E_ECHO, TE_L_ECHO, te_age);
    app_say("THE MOUNTAIN", "ECHOES");
}

static void te_key(uint32_t k)           /* a key on your turn */
{
    uint32_t i = 0;
    if (k != te_echo_key(&te.r, te.cur)) {
        te_wrong(k);
        return;
    }
    te_note(&i, 0, 380, k, TQ_YOU, te.cur, 0, 0);   /* (your note, in his voice) */
    te_start(i, 400u, 0);
    te.playing = 0;                      /* (you may play on while it sounds) */
    te.cur++;
    ui.redraw = 1;
    if (te.cur >= te.end)
        te.ph = TE_FINISH, te.step = 9;  /* (his finish starts when your note is done: te_tick) */
}

static void te_after(void)               /* the right answer's line is done: the next round, or the level is passed */
{
    if (te.prog >= te_level(te.lvl)->rounds) {
        uint32_t i = 0, r = 12u;
        eo_drone_set(-1, 0.0f);
        if (TE_TOP < te.lvl) {           /* a level passed is kept, now, in the quiet */
            TE_TOP = te.lvl;
            set_dirty = 1;
            store_now();
        }
        if (te.lvl >= TE_LEVELS) {
            te.ph = TE_DONE;
            te.playing = 0;
            te_say(TE_L_DONE[0], 0);
            app_say("ALL LEVELS", "COMPLETE");
            return;
        }
        te.ph = TE_UP;                   /* a big yodel, and the mountain answers it a fourth up, quieter: they agree for once */
        te_note(&i, 0, 200, r, TQ_FLOUR, 0xFFu, 0, 0);
        te_note(&i, 200, 70, r + 12u, TQ_FLOUR, 0xFFu, 0, 0);
        te_note(&i, 270, 200, r + 7u, TQ_FLOUR, 0xFFu, 0, 0);
        te_note(&i, 470, 600, r + 12u, TQ_FLOUR, 0xFFu, 0, 20);
        te_start(i, 1150u, 0);
        te_say(te_pick(TL_E_UP, TE_L_UP, TE_NL(TE_L_UP)), te.lvl + 1u);
        app_say("LEVEL UP", "");
        return;
    }
    te_round();
}

static void te_press(uint32_t new_keys, uint32_t new_btn)
{
    uint32_t k;
    if (new_btn & (1u << B_HOME)) {
        te_end();
        return;
    }
    switch (te.ph) {
    case TE_TITLE:
        if (new_btn & (1u << B_PLAY))
            te_begin_level();
        return;
    case TE_LISTEN:
    case TE_SPOT:
        if (new_btn & (1u << B_PLAY)) {  /* all of it again, from his yodel */
            te.cur = te.r.at;
            te.ph = TE_LISTEN;
            te_listen();
            return;
        }
        if (te.ph == TE_LISTEN && (!seq_on || seq_pos < te.strain_at))
            return;                      /* (listening: keys count once he strains) */
        for (k = 0; k <= 26u; k++)
            if (new_keys & (1u << k)) {
                if (te.ph == TE_LISTEN) {
                    seq_on = 0;          /* (he stops straining: you have him) */
                    te_spot();
                }
                te_key(k);
                return;
            }
        return;
    case TE_RIGHT:
        if (new_keys || (new_btn & (1u << B_PLAY)))
            te_after();
        return;
    case TE_MISS:
        if (te.step >= 2u && (new_keys || (new_btn & (1u << B_PLAY))))
            te_round();                  /* a new round: the missed one does not count */
        return;
    case TE_MEMO:
        if (new_keys || (new_btn & (1u << B_PLAY)))
            te_round();
        return;
    case TE_UP:
        if (!seq_on && (new_btn & (1u << B_PLAY))) {
            te.lvl++;
            te_begin_level();
        }
        return;
    case TE_DONE:
        if (new_btn & (1u << B_PLAY))
            te_title();
        return;
    }
}

static void te_tick(uint32_t now)
{
    static int32_t last_s = -2;
    int32_t s = te_sounding();
    if (s != last_s) {
        last_s = s;
        ui.redraw = 1;
    }
    if (te.ph == TE_LISTEN && te.playing && seq_on && !te.hup && seq_pos >= te.hup_at) {
        te.hup = 1;                      /* HUP: the root jumps */
        eo_drone_set(KEY_NOTE0 + (int32_t)te_echo_root(&te.r), 1.0f);
        app_say("HUP!", te_iv_name(te.r.iv));
        ui.redraw = 1;
    }
    if (te.ph == TE_LISTEN && te.playing && seq_on && seq_pos >= te.hup_at + TE_ROOT_MS)
        eo_drone_vol = 0.5f;             /* (soft under his notes) */
    else if (te.ph == TE_LISTEN && te.playing && seq_on && seq_pos >= TE_ROOT_MS && !te.hup)
        eo_drone_vol = 0.5f;
    if (te.ph == TE_LISTEN && te.playing && !seq_on) {   /* he is straining and can't finish: your turn */
        te.playing = 0;
        te_spot();
    }
    if (te.ph == TE_SPOT && te.cur == te.r.at && !seq_on && now - te.wait_t0 >= TE_RESTRAIN_MS)
        te_restrain();                   /* (still waiting: he strains on it again, so you can hear it) */
    if (te.ph == TE_FINISH && te.step == 9u && !seq_on) {
        te.step = 0;
        te_right();
    } else if (te.ph == TE_FINISH && te.step == 0u && !seq_on) {
        te.ph = TE_RIGHT;
        te.t0 = now;
        te.playing = 0;
        eo_drone_set(-1, 0.0f);
    }
    if (te.ph == TE_RIGHT && now - te.t0 >= 1800u + (uint32_t)eo_strlen(te.line) * 30u)
        te_after();
    if (te.ph == TE_MISS && te.step == 0u && !seq_on)
        te_echo();
    else if (te.ph == TE_MISS && te.step == 1u && !seq_on) {
        te.step = 2;
        te.playing = 0;
        eo_drone_set(-1, 0.0f);
        app_say("ANY KEY", "NEXT ROUND");
        ui.redraw = 1;
    }
    if (te.ph == TE_UP && te.playing && !seq_on)
        te.playing = 0;
    if (te.ph == TE_SPOT || te.ph == TE_LISTEN || te.ph == TE_MISS || te.ph == TE_FINISH) {
        static uint32_t last;            /* he shakes, the echo rings: about 20 pictures a second */
        if (now / 50u != last) {
            last = now / 50u;
            ui.redraw = 1;
        }
    }
}

static void te_key_levels(uint32_t *bright, uint32_t *mid, uint32_t *dim)
{
    int32_t s = te_sounding();
    *bright = ui.keys;
    *mid = 0u;
    *dim = 0u;
    if (te.ph == TE_LISTEN || te.ph == TE_SPOT || te.ph == TE_MISS)   /* the root's key, steady: the old one, then the new */
        *mid = 1u << (te.ph == TE_LISTEN && !te.hup ? te.r.home : te_echo_root(&te.r));
    if (s >= 0 && seq_key[s] <= 26u) {
        uint32_t tag = te.sq_tag[s];
        if (tag == TQ_ECHO || tag == TQ_YOU || (tag == TQ_HIS && (te_level(te.lvl)->lit || te.ph == TE_FINISH)) || (tag == TQ_HOME && te_level(te.lvl)->lit))
            *bright |= 1u << seq_key[s];
    }
}

#ifdef PLAT_HOST
static uint32_t te_lines(const char *s)  /* how many lines of his box a line takes (as pp_wrap breaks it; '#' as two digits) */
{
    char line[160], cand[160], word[64];
    uint32_t n = 0, len = 0, wl, m, k;
    while (*s) {
        while (*s == ' ')
            s++;
        if (!*s)
            break;
        for (wl = 0; *s && *s != ' ' && wl < 60u; s++) {
            word[wl++] = *s == '#' ? '9' : *s;
            if (*s == '#')
                word[wl++] = '9';
        }
        word[wl] = 0;
        for (m = 0, k = 0; k < len; k++)
            cand[m++] = line[k];
        if (len)
            cand[m++] = ' ';
        for (k = 0; k < wl && m < 158u; k++)
            cand[m++] = word[k];
        cand[m] = 0;
        if (len && text_w(&FONT_S, cand) > 220) {   /* the word starts the next line */
            n++;
            for (k = 0; k <= wl; k++)
                line[k] = word[k];
            len = wl;
        } else {
            for (k = 0; k <= m; k++)
                line[k] = cand[k];
            len = m;
        }
    }
    return n + (len ? 1u : 0u);
}
static uint32_t te_fit(void)             /* 1: every line fits his box (four lines); otherwise prints the ones that do not */
{
    static const char *const *const SETS[] = {TE_L_HELLO, TE_L_BACK, TE_L_FIRST, TE_L_ASK, TE_L_CONF, TE_L_STRAIN, TE_L_CRAMP, TE_L_WHOLE, TE_L_HABIT, TE_L_OVER, TE_L_SHORT, TE_L_SCALE, TE_L_KEPT, TE_L_REP, TE_L_WEIGHT, TE_L_BELT, TE_L_ECHO, TE_L_UP, TE_L_SLIP, TE_L_DONE};
    static const uint8_t N[] = {TE_NL(TE_L_HELLO), TE_NL(TE_L_BACK), TE_NL(TE_L_FIRST), TE_NL(TE_L_ASK), TE_NL(TE_L_CONF), TE_NL(TE_L_STRAIN), TE_NL(TE_L_CRAMP), TE_NL(TE_L_WHOLE), TE_NL(TE_L_HABIT), TE_NL(TE_L_OVER), TE_NL(TE_L_SHORT), TE_NL(TE_L_SCALE), TE_NL(TE_L_KEPT), TE_NL(TE_L_REP), TE_NL(TE_L_WEIGHT), TE_NL(TE_L_BELT), TE_NL(TE_L_ECHO), TE_NL(TE_L_UP), TE_NL(TE_L_SLIP), TE_NL(TE_L_DONE)};
    uint32_t a, i, ok = 1;
    for (a = 0; a < sizeof N; a++)
        for (i = 0; i < N[a]; i++)
            if (te_lines(SETS[a][i]) > 4u || eo_strlen(SETS[a][i]) > sizeof te.buf - 6u) {
                printf("  too long (%u lines): %s\n", (unsigned)te_lines(SETS[a][i]), SETS[a][i]);
                ok = 0;
            }
    for (i = 0; i < TE_NL(TE_MEMO_L); i++)
        if (te_lines(TE_MEMO_L[i].line) > 4u || eo_strlen(TE_MEMO_L[i].line) > sizeof te.buf - 6u) {
            printf("  too long (%u lines): %s\n", (unsigned)te_lines(TE_MEMO_L[i].line), TE_MEMO_L[i].line);
            ok = 0;
        }
    return ok;
}
#endif

/* ---- the screen: a mountain morning, the goat on his ledge, the far peak that echoes, and what he says */
#define TE_INK EO_RGB(235, 235, 225)
#define TE_GOLD EO_RGB(250, 206, 90)
static void te_peak(uint32_t glow, uint32_t now)   /* the far peak, on the right; it glows and rings while it echoes */
{
    int32_t r;
    for (r = 0; r < 70; r++) {           /* a triangle, its tip at (188, 52) */
        int32_t w = r * 7 / 6;
        mrect(188 - w, 52 + r, w * 2 + 1, 1, r < 16 ? EO_RGB(240, 244, 250) : glow ? EO_RGB(150, 130, 170) : EO_RGB(112, 116, 140));
    }
    if (glow) {
        uint32_t k;
        for (k = 0; k < 3u; k++) {       /* rings going out from the tip */
            int32_t rr = (int32_t)((now / 40u + k * 9u) % 27u) + 4;
            mrect(188 - rr, 50 - rr / 2, rr * 2, 1, TE_GOLD);
            mrect(188 - rr, 50 + rr / 2, rr * 2, 1, TE_GOLD);
        }
    }
}

static void te_scene(uint32_t now)
{
    int32_t y, gx = 0, gy = 46;
    uint32_t k, strain = te.ph == TE_SPOT || (te.ph == TE_LISTEN && te.playing && seq_on && seq_pos >= te.strain_at);
    int32_t s = te_sounding();
    char lb[24];
    mrect(0, 26, 240, 40, EO_RGB(150, 196, 236));   /* the sky, lighter toward the hills */
    mrect(0, 66, 240, 40, EO_RGB(186, 216, 240));
    mrect(0, 106, 240, 40, EO_RGB(206, 226, 240));
    te_peak(te.ph == TE_MISS && te.step == 1u, now);
    mrect(0, 122, 240, 24, EO_RGB(96, 140, 92));    /* the valley */
    for (y = 0; y < 30; y++)             /* his ledge, on the left */
        mrect(0, 116 + y, 150 - y / 2, 1, EO_RGB(126, 112, 96));
    if (strain)                          /* he shakes */
        gx = (now / 60u) & 1u ? 2 : -2;
    if (te.ph == TE_MISS && te.step == 1u)
        gx = -6;                         /* (he leans back, staring at the mountain) */
    cast_paint(TE_GOAT, (s >= 0 && te.sq_tag[s] != TQ_ECHO && te.sq_tag[s] != TQ_YOU) || te.ph == TE_UP ? 1u : 0u, 6 + gx, gy, 3, 2);
    if (strain) {                        /* sweat, flying off */
        for (k = 0; k < 3u; k++) {
            uint32_t t = (now + k * 230u) % 690u;
            mrect(128 + (int32_t)(t / 30u) + (int32_t)k * 6, 54 - (int32_t)k * 8 + (int32_t)(t / 60u), 3, 5, EO_RGB(90, 170, 240));
        }
        mrect(152, 58, 72, 16, EO_RGB(200, 50, 40));
        mtext(158, 62, &FONT_S, "SPOT ME!", C_WHITE);
    }
    if (te.streak) {                     /* his streak: a barbell by his hooves, a plate each end per clean rep */
        uint32_t pl = te.streak < 4u ? te.streak : 4u;
        mrect(104, 138, 56, 2, EO_RGB(150, 150, 160));
        for (k = 0; k < pl; k++) {
            mrect(110 + (int32_t)k * 5, 131, 4, 16, EO_RGB(50, 50, 58));
            mrect(150 - (int32_t)k * 5, 131, 4, 16, EO_RGB(50, 50, 58));
        }
    }
    if (s >= 0 && te.sq_tag[s] == TQ_BELT && (seq_c0[s] | seq_c1[s]))
        mtext(112, 40, &FONT_B, "BAAA!", EO_RGB(200, 40, 40));   /* (the bleat at the end of his belt: his voice cracks) */
    if (te.ph == TE_MISS && te.step >= 1u)
        mtext(96, 46, &FONT_B, "?!", EO_RGB(40, 60, 100));   /* (he stares at the mountain) */
    if (te.ph == TE_LISTEN || te.ph == TE_SPOT || te.ph == TE_FINISH || te.ph == TE_MISS) {
        const char *iv = te_iv_name(te.r.iv);
        if (te.ph != TE_LISTEN || te.hup) {   /* the interval, by the peak */
            if (te.conf) {
                mtext(240 - text_w(&FONT_XS, "CONFUSION!") - 4, 30, &FONT_XS, "CONFUSION!", EO_RGB(200, 40, 140));
            }
            mtext(240 - text_w(&FONT_XS, iv) - 4, te.conf ? 40 : 30, &FONT_XS, iv, EO_RGB(40, 60, 100));
        }
        if (te.ph == TE_LISTEN && te.hup && seq_pos < te.hup_at + TE_ROOT_MS)
            mtext(150, 96, &FONT_B, "HUP!", EO_RGB(200, 40, 40));
        if (te.ph == TE_SPOT && te.end > te.r.at + 1u) {   /* your rep: a dot per note */
            for (k = te.r.at; k < te.end; k++)
                mrect(200 - (int32_t)(te.end - te.r.at) * 6 + (int32_t)(k - te.r.at) * 12, 128, 8, 8, k < te.cur ? TE_GOLD : EO_RGB(60, 80, 60));
        }
    }
    {
        const char *h = 0;
        switch (te.ph) {
        case TE_TITLE: h = "PLAY: BEGIN   K1: LEVEL"; break;
        case TE_SPOT: h = te.end > te.r.at + 1u ? "PLAY THE REST   PLAY: AGAIN" : "PLAY THE NOTE   PLAY: AGAIN"; break;
        case TE_MISS: h = te.step >= 2u ? "ANY KEY: NEXT ROUND" : 0; break;
        case TE_MEMO: h = "ANY KEY: GO ON"; break;
        case TE_UP: h = "PLAY: NEXT LEVEL"; break;
        case TE_DONE: h = "PLAY: AGAIN"; break;
        }
        if (h) {
            mrect(0, 146, 240, 12, EO_RGB(40, 52, 40));
            mctext(147, &FONT_XS, h, C_WHITE);
        }
    }
    mrect(0, 0, 240, 26, C_BLACK);
    mgame(4, &FONT_B, "TRANSPOSE ECHO", TE_INK);
    lb[0] = 'L'; lb[1] = 'V'; lb[2] = ' ';
    if (te.lvl >= 10u) { lb[3] = '1'; lb[4] = '0'; lb[5] = 0; }
    else { lb[3] = (char)('0' + te.lvl); lb[4] = 0; }
    mtext(4, 8, &FONT_XS, lb, C_GRAY);
    if (te.ph == TE_TITLE) {             /* his watch: the vocal age */
        const char *w = "VOCAL AGE";
        mtext(236 - text_w(&FONT_XS, w), 2, &FONT_XS, w, C_GRAY);
        lb[0] = (char)('0' + te_age / 10u); lb[1] = (char)('0' + te_age % 10u); lb[2] = 0;
        mtext(236 - text_w(&FONT_XS, lb), 13, &FONT_XS, lb, TE_GOLD);
    } else {                             /* the rounds toward the level, and the age, small */
        uint32_t r = te_level(te.lvl)->rounds;
        for (k = 0; k < r; k++)
            mrect(236 - (int32_t)(r - k) * 7, 4, 5, 5, k < te.prog ? TE_GOLD : EO_RGB(70, 68, 60));
        lb[0] = 'A'; lb[1] = 'G'; lb[2] = 'E'; lb[3] = ' ';
        lb[4] = (char)('0' + te_age / 10u); lb[5] = (char)('0' + te_age % 10u); lb[6] = 0;
        mtext(236 - text_w(&FONT_XS, lb), 13, &FONT_XS, lb, TE_GOLD);
    }
    mrect(0, 158, 240, 82, EO_RGB(40, 52, 40));       /* what he says, in a box */
    mrect(4, 160, 232, 76, EO_RGB(22, 30, 22));
    if (te.line)
        pp_wrap(10, 166, 220, &FONT_S, te.line, C_WHITE, 17, 0);
}

static void te_bands(uint32_t now)
{
    static const uint8_t HY[3] = {0, 80, 160};
    uint32_t i;
    for (i = 0; i < 3u; i++) {
        mv_oy = HY[i];
        mv_h = 80;
        cv_begin(240, 80, C_BLACK);
        te_scene(now);
        cv_blit(0, HY[i]);
    }
}
