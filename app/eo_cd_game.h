/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 asilagy */
/* Chord Detective: the raccoon's game. Included into app.c (one unity build) after Wrong Note, before the select's "go".
 * A case file opens, home sounds, then a whole chord progression plays. A lineup of suspects stands on his board, each a
 * progression in Roman numerals (I vi IV V) on its own key: pick the one that played. Right, and the camera whips along
 * the string while the numerals fill in, chord by chord, as it plays again. Wrong, and he arrests the innocent suspect you
 * picked (bars, a stamp, an outburst), then plays your pick and the culprit side by side: every mistake is a lesson.
 * The fun rounds: every third case he jumps in and accuses one first (wrong two times in three: overrule him); from level 3
 * a light is sometimes planted on a wrong suspect's key while you listen. A case solved first try counts. Untimed.
 * The levels, cases and voicings are in eo_chorddet.h; this is the round, the screen and his lines (the dialogue sheet:
 * docs/CHORD-DETECTIVE-LINES.md, a draft). His voice in three sizes, mid-sentence: ^big^ for outbursts, normal, _tiny and
 * dim_ for muttering. A line that starts with '!' smashes in on his face (going red, the screen shaking); '~' is a manic
 * aside, laid out like a ransom note. */
#include "eo_chorddet.h"

enum { CD_TITLE, CD_BRIEF, CD_LISTEN, CD_LINEUP, CD_SOLVED, CD_ARREST, CD_TEACH, CD_NEXT, CD_UP, CD_DONE };
enum { CDX_NONE, CDX_SMASH, CDX_WHIP };
#define CD_RACCOON 3u                    /* the raccoon in the cast pictures (app/res/eo_cast.h) */
#define CD_TOP set.van_hx[1]             /* the saved progress: levels passed (0 to 8), in the settings record's spare byte (Pitch Please: [0], Wrong Note: [2]) */
#define CD_EV_MAX 16u
#define CD_TONIC 0xFEu                   /* an event that is home's note alone, not a chord */
#define CD_SMASH_MS 1100u
#define CD_POP_MS 60u                    /* a manic aside's words pop up one at a time, out of order: rapid fire */
#define CD_WHIP_MS 1700u
#define CD_ARREST_MS 2600u               /* the innocent suspect is arrested, before he plays both back */
#define CD_BOARD_Y 24
#define CD_BOARD_H 126
static const uint8_t CD_OPT_KEY[CD_MAX_OPT] = {12, 14, 16, 18};   /* the suspects' keys: F4 G4 A4 B4 (white keys, as Chord Dogtor's answers) */
static const char *const CD_OPT_NAME[CD_MAX_OPT] = {"F", "G", "A", "B"};

static PLAT_POOL struct {
    cd_puzzle_t p;
    uint8_t ph, lvl, prog, tries, visits, playing, fx, pick, aside_ago, lastp, lastc, said_n, ev_n, ev_cur, mutter, manic;
    uint8_t kind, trick, cases, force_kind, part;   /* the fun rounds: CDK_*, the suspect he accuses or the planted one, this visit's cases, a test's forced kind (0xFF none), the lesson's part (1 your pick, 2 the culprit) */
    uint8_t rev[CD_MAX_LEN];             /* the numeral showing in each slot (a role; 0xFF: a question mark) */
    uint8_t ev_role[CD_EV_MAX], ev_slot[CD_EV_MAX], ev_say[CD_EV_MAX];   /* each event: the chord's role, its slot (0xFF none), and a line to say as it starts (0: none) */
    uint16_t ev_at[CD_EV_MAX], ev_len[CD_EV_MAX];
    int8_t ev_v[CD_EV_MAX][4];           /* the voicing (three notes, then the bass), as offsets from C4 */
    uint8_t last_line[12];
    uint32_t t0, play_t0, fx_t0, smash_t, say_t;
    uint16_t redpal[16];                 /* his palette, going red */
    const char *line;
    char buf[136];
    char nm[24];                         /* a suspect's numerals (or nickname), for a line */
} cd;

/* ---- his lines (drafts: docs/CHORD-DETECTIVE-LINES.md). '#' is a suspect's numerals, '%' a number.
 * '^' starts and ends big words, '_' tiny ones. A leading '!' smashes in on his face; '~' is a manic aside. */
static const char *const CD_L_HELLO[] = {"You. Over here. _don't look around._ I've been expecting you. Question everything."};
static const char *const CD_L_BACK[] = {"You came back. Good. _were you followed?_", "You're the only one I trust. Probably. _don't make me arrest you._", "Visit %. I'm keeping a file. _on everyone._"};
static const char *const CD_L_OPEN[CD_CASES] = {
    "Every carton tastes the same. ^EVERY ONE.^ Oranges aren't that consistent. _someone is._",
    "!Red. Every time I reach the corner. ^THEY KNOW I'M A RACCOON.^",
    "Elevator music. It never lands on home. _never._ Twelve floors. Not one resolution.",
    "Two socks go in. One comes out. Where's the other one? ^WHERE.^",
    "~Why are there twelve notes? Who picked twelve? _...same people who picked twelve months._ ^PIN IT.^",
    "The FM-2. Ever heard of it? ^EXACTLY.^ That's how you know it's real.",
    "You hear that chord? Major. Happy. ^THAT'S WHAT THEY WANT YOU TO FEEL.^",
    "~What if we're all inside a synthesizer? _...no. that's crazy._ Next case.",
};
static const char *const CD_L_SOLVED[CD_CASES] = {
    "^THE FACTORY.^ It always comes back to the factory.",
    "Whoever controls the lights controls the ^CORNER.^",
    "There IS a floor thirteen. ^I KNEW IT.^",
    "The dryer. It was ^ALWAYS^ the dryer. _poor sock._",
    "Twelve notes. Twelve months. ^SAME COMMITTEE.^",
    "No FM-2 anywhere. _which is exactly what they'd do._",
    "Big Major is watching. _and it sounds so nice._",
    "Keys. Speaker. Code. We're inside a... ^NO.^ _that's crazy. next case._",
};
static const char *const CD_L_LISTEN[] = {"Case file. % chords. Listen to the whole thing.", "Listen close. _they're always listening too._", "Home first. Then the progression. Listen."};
static const char *const CD_L_LINEUP[] = {"The lineup. Which one did it? ^PICK ONE.^", "One of these did it. _the others are just standing there._", "Look at their numerals. _look at their faces._ Which one?"};
static const char *const CD_L_AGAIN[] = {"Again. _from the top._"};
static const char *const CD_L_YES[] = {"!#. YES. ^YES.^ Book it.", "!#. ^I KNEW IT.^ It always looked guilty."};
static const char *const CD_L_ACCUSE[] = {"It's #. ^OBVIOUSLY.^ _...right?_", "#. Look at it. ^LOOK AT ITS FACE.^", "I already know. #. _check if you want. you won't need to._"};
static const char *const CD_L_HIS_RIGHT[] = {"!Told you. ^#.^ _i'm never wrong. almost never._"};
static const char *const CD_L_OVERRULED[] = {"!You overruled me. ^AND YOU'RE RIGHT.^ _i hate that._", "!It wasn't #? ^IT WAS SO GUILTY.^ _good work. ugh._"};
static const char *const CD_L_ARREST[] = {"!I'm arresting #. ^IT LOOKED GUILTY.^", "!Book it. #. ^LIFE.^ _no parole._", "!Case closed. ^# DID IT.^ _no further questions._"};
static const char *const CD_L_BOTH[] = {"!We ^BOTH^ got played. _by a chord progression._"};
static const char *const CD_L_PLANT_SAW[] = {"You ignored the light. ^GOOD.^ It was planted. _they'll try harder._"};
static const char *const CD_L_PLANT_GOT[] = {"!^THEY GOT TO YOU.^ That light was planted. _trust your ears. only your ears._"};
static const char *const CD_L_TEACH[2] = {"You picked #. _the innocent one._", "It was #. ^HEAR IT?^"};
static const char *const CD_L_UP[] = {"Case closed. Level %. _they're onto us._", "!A promotion. Or a trap. ^PROBABLY A TRAP.^", "Level %. The board's getting full. _good._"};
static const char *const CD_L_MINOR[] = {"A minor key. Home is a hideout now. Small numerals: minor chords. _secrets._"};
static const char *const CD_L_SHIFT[] = {"Home moves now. New key, same numerals. ^SAME CRIME.^ _different city._"};
static const char *const CD_L_ASIDE1[] = {   /* now and then in place of the verdict: levels 1 to 3 */
    "~432 hertz. The tuning they don't want you to hear.",
    "~A suspended chord. Sus. ^THEY'RE NOT EVEN HIDING IT.^",
    "~The keys light up when a note plays. Who decided that? ^WHO BENEFITS?^",
};
static const char *const CD_L_ASIDE2[] = {   /* levels 4 to 6: the cast */
    "~The cat has perfect pitch in a relative-pitch contest. ^EXPLAIN THAT.^",
    "~The alien's snack runs line up with every wrong chord. Coincidence? Probably. _pin it anyway._",
    "~Every member of the cast is on my board. Every one. _...right?_",
    "~That number in the corner. What comes after it? _think about it._",
    "!~^WHO DESIGNED THIS SLOP?^ _...someone who cared. it's a game. it's fine._",
};
static const char *const CD_L_ASIDE3[] = {   /* levels 7 and 8 */
    "~What if we're all inside a synthesizer? _no. that's crazy._ Next case.",
    "~...Unless. _no._ Not you. ^NEVER YOU.^",
    "~You're the only one I trust. _probably._",
};
static const char *const CD_L_DONE[] = {"Every case. Every string. They all go to one place. _you._ The one thing I'm sure of."};
#define CD_NL(a) (sizeof(a) / sizeof(a[0]))
enum { CS_BACK, CS_LISTEN, CS_YES, CS_LINEUP, CS_UP, CS_A1, CS_A2, CS_A3, CS_ACCUSE, CS_OVER, CS_ARREST };

static uint8_t cd_force_aside;           /* a test hook: the next solved case gets an aside */

static void cd_say(const char *s, const char *name, uint32_t num)   /* he says it: '#' a suspect, '%' num */
{
    uint32_t i, n = 0, now = plat_ms();
    int bang = s[0] == '!';
    if (bang)
        s++;
    cd.manic = s[0] == '~';
    if (cd.manic)
        s++;
    cd.say_t = now;
    for (i = 0; s[i] && n < sizeof cd.buf - 24u; i++) {
        const char *sub = s[i] == '#' ? name : 0;
        if (sub) {
            while (*sub && n < sizeof cd.buf - 4u)
                cd.buf[n++] = *sub++;
        } else if (s[i] == '%') {
            if (num >= 10u)
                cd.buf[n++] = (char)('0' + num / 10u);
            cd.buf[n++] = (char)('0' + num % 10u);
        } else
            cd.buf[n++] = s[i];
    }
    cd.buf[n] = 0;
    cd.line = cd.buf;
    cd.said_n++;
    {                                    /* mostly muttering: the camera pulls back, and he is small in his corner */
        uint32_t tiny = 0, in = 0;
        for (i = 0; cd.buf[i]; i++) {
            if (cd.buf[i] == '_')
                in = !in;
            else if (in)
                tiny++;
        }
        cd.mutter = tiny * 5u >= n * 2u;
    }
    if (bang && cd.fx != CDX_WHIP && now - cd.smash_t >= 3000u) {   /* an outburst: the smash zoom (not two close together) */
        cd.fx = CDX_SMASH;
        cd.fx_t0 = now;
        cd.smash_t = now;
    }
    ui.redraw = 1;
}
static const char *cd_pick(uint32_t set_ix, const char *const *l, uint32_t n)   /* one of the set, not the one said last */
{
    uint32_t i = n > 1u ? eo_rng(&eo_seed) % n : 0u;
    if (n > 1u && i == cd.last_line[set_ix])
        i = (i + 1u) % n;
    cd.last_line[set_ix] = (uint8_t)i;
    return l[i];
}
static const char *cd_sus(uint32_t opt)  /* a suspect's numerals, for a line */
{
    cd_numerals(cd.p.opt[opt < CD_MAX_OPT ? opt : 0u], cd.nm, sizeof cd.nm);
    return cd.nm;
}

static uint32_t cd_open(void)            /* the highest level you may pick */
{
    uint32_t top = CD_TOP;
    if (set.pad & 1u)
        return CD_LEVELS;
    return top + 1u > CD_LEVELS ? CD_LEVELS : top + 1u;
}

static void cd_silence(void)
{
    uint32_t j;
    for (j = 0; j < CHORD_VOICES; j++)
        eo_chord_note[j] = -1;
    eo_drone_set(-1, 0.0f);
    cd.ev_cur = 0xFFu;
}

/* ---- the sound: a list of timed events (home's note, or a chord), played from cd_tick */
static void cd_ev(uint32_t at, uint32_t len, uint32_t role, uint32_t slot, uint32_t say, const int32_t *v, int32_t bass)
{
    uint32_t i = cd.ev_n, k;
    if (i >= CD_EV_MAX)
        return;
    cd.ev_at[i] = (uint16_t)at;
    cd.ev_len[i] = (uint16_t)len;
    cd.ev_role[i] = (uint8_t)role;
    cd.ev_slot[i] = (uint8_t)slot;
    cd.ev_say[i] = (uint8_t)say;
    for (k = 0; k < 3u; k++)
        cd.ev_v[i][k] = (int8_t)(v ? v[k] - CD_C4 : -127);
    cd.ev_v[i][3] = (int8_t)(bass - CD_C4);
    cd.ev_n++;
}
static uint32_t cd_unit(void)            /* a chord's length, at the chosen speed */
{
    uint32_t u = eo_spd(1150u);
    return u < 600u ? 600u : u > 2200u ? 2200u : u;
}
static uint32_t cd_add_prog(uint32_t at, uint32_t pi, uint32_t with_home, uint32_t say_first)   /* home's note (optional), then progression pi -> the time after */
{
    uint32_t u = cd_unit(), i, n = cd_prog_len(pi);
    int32_t prev[3] = {-1, -1, -1}, v[3], bass;
    if (with_home) {
        int32_t h = CD_C4 + cd.p.home;
        cd_ev(at, 800u, CD_TONIC, 0xFFu, 0u, 0, h - 24);
        cd.ev_v[cd.ev_n - 1u][0] = (int8_t)(h - CD_C4);
        at += 1050u;
    }
    for (i = 0; i < n; i++) {
        cd_voicing(cd.p.home, CD_PROG[pi][i], prev, v, &bass);
        cd_ev(at, u * 88u / 100u, CD_PROG[pi][i], i, i == 0u ? say_first : 0u, v, bass);
        prev[0] = v[0]; prev[1] = v[1]; prev[2] = v[2];
        at += u;
    }
    return at;
}
static void cd_play_start(void)
{
    uint32_t i;
    cd.play_t0 = plat_ms();
    cd.playing = 1;
    cd.ev_cur = 0xFFu;
    seq_on = 0;
    for (i = 0; i < CD_MAX_LEN; i++)
        cd.rev[i] = 0xFFu;
}
static void cd_play_listen(void)         /* the case: home, then the progression */
{
    cd.ev_n = 0;
    cd_add_prog(0u, cd.p.prog, 1u, 0u);
    cd_play_start();
}
static void cd_play_teach(void)          /* your pick, then the culprit: the numerals fill in as each plays */
{
    uint32_t at = 300u;
    cd.ev_n = 0;
    at = cd_add_prog(at, cd.p.opt[cd.pick], 0u, 1u);
    cd_add_prog(at + 700u, cd.p.prog, 0u, 2u);
    cd.part = 0;
    cd_play_start();
}

static void cd_title(void)
{
    cd.ph = CD_TITLE;
    cd.playing = 0;
    cd_silence();
    if (cd.visits <= 1u)
        cd_say(CD_L_HELLO[0], "", 0);
    else
        cd_say(cd.visits >= 3u ? CD_L_BACK[2] : cd_pick(CS_BACK, CD_L_BACK, 2u), "", cd.visits);
}

static void cd_enter(void)
{
    uint32_t v = cd.visits, k;
    for (k = 0; k < sizeof cd; k++)
        ((uint8_t *)&cd)[k] = 0;
    for (k = 0; k < sizeof cd.last_line; k++)
        cd.last_line[k] = 0xFFu;
    cd.lastp = cd.lastc = 0xFFu;
    cd.force_kind = 0xFFu;
    cd.visits = (uint8_t)(v < 99u ? v + 1u : v);
    cd.smash_t = plat_ms() - 10000u;
    if (CD_TOP > CD_LEVELS) {            /* not a real record */
        CD_TOP = 0;
        set_dirty = 1;
    }
    cd.lvl = (uint8_t)cd_open();
    cd.aside_ago = 9;
    ui.state = ST_CD;
    ui.text = TX_READY;
    eo_drone_set(-1, 0.0f);
    cd_title();
    app_say("CHORD DETECTIVE", "");
}

static void cd_end(void)
{
    seq_on = 0;
    seq_lit = 0;
    voice_note = -1;
    cd.playing = 0;
    cd_silence();
    if (set_dirty && !bu_held)
        store_now();
    sel_enter();
    sel_cur = 6;                         /* back on his page of the select */
}

static void cd_level_step(int32_t d)     /* K1 on the title: the level, among the open ones */
{
    int32_t l = clamp((int32_t)cd.lvl + d, 1, (int32_t)cd_open());
    if (cd.ph != CD_TITLE || l == (int32_t)cd.lvl)
        return;
    cd.lvl = (uint8_t)l;
    cd.prog = 0;
    ui.redraw = 1;
}

static void cd_case(void)                /* a new case file: its opener, then any key (or a while) and it plays */
{
    uint32_t i;
    eo_seed_once();
    cd_generate(cd.lvl, &eo_seed, cd.lastp, cd.lastc, &cd.p);
    cd.lastp = cd.p.prog;
    cd.lastc = cd.p.cs;
    cd.kind = (uint8_t)(cd.force_kind != 0xFFu ? cd.force_kind : cd_kind(cd.lvl, cd.cases, &eo_seed));
    cd.force_kind = 0xFFu;
    cd.cases = (uint8_t)(cd.cases < 250u ? cd.cases + 1u : 3u);
    cd.trick = (uint8_t)cd_trick(&cd.p, cd.kind, &eo_seed);
    cd.tries = 0;
    cd.pick = 0xFFu;
    for (i = 0; i < CD_MAX_LEN; i++)
        cd.rev[i] = 0xFFu;
    cd.ph = CD_BRIEF;
    cd.t0 = plat_ms();
    cd.fx = CDX_NONE;
    cd_silence();
    cd_say(CD_L_OPEN[cd.p.cs], "", 0);
    app_say("CASE FILE", CD_CASE[cd.p.cs].title);
}

static void cd_listen(void)
{
    cd.ph = CD_LISTEN;
    cd_say(cd_pick(CS_LISTEN, CD_L_LISTEN, CD_NL(CD_L_LISTEN)), "", cd.p.n);
    cd_play_listen();
    app_say("LISTEN", "");
}

static void cd_begin_level(void)
{
    uint32_t prev = cd.lvl > 1u ? cd.lvl - 1u : 0u;
    cd.prog = 0;
    if (cd.lvl == 4u || (cd_level(cd.lvl)->shift && (!prev || !cd_level(prev)->shift))) {   /* a memo first: the minor key, or home starts to move */
        cd.ph = CD_NEXT;
        cd.p.n = 0;
        cd.p.nopt = 0;
        cd_silence();
        cd_say(cd.lvl == 4u ? CD_L_MINOR[0] : CD_L_SHIFT[0], "", 0);
        return;
    }
    cd_case();
}

static void cd_lineup(void)              /* the listening is over: the lineup (his theory: he accuses one first) */
{
    cd.ph = CD_LINEUP;
    if (cd.kind == CDK_HIS)
        cd_say(cd_pick(CS_ACCUSE, CD_L_ACCUSE, CD_NL(CD_L_ACCUSE)), cd_sus(cd.trick), 0);
    else
        cd_say(cd_pick(CS_LINEUP, CD_L_LINEUP, CD_NL(CD_L_LINEUP)), "", 0);
    app_say(cd.kind == CDK_HIS ? "HE ACCUSES ONE" : "THE LINEUP", "WHICH ONE PLAYED?");
}

static void cd_solved(void)              /* the case clicks: the camera whips along the string while the numerals fill in */
{
    cd.ph = CD_SOLVED;
    cd.t0 = plat_ms();
    if (!cd.tries)
        cd.prog++;
    cd.aside_ago = (uint8_t)(cd.aside_ago < 99u ? cd.aside_ago + 1u : 99u);
    if (cd.kind == CDK_PLANTED)
        cd_say(CD_L_PLANT_SAW[0], "", 0);
    else if (cd.kind == CDK_HIS && cd.trick == cd.p.ans)
        cd_say(CD_L_HIS_RIGHT[0], cd_sus(cd.p.ans), 0);
    else if (cd.kind == CDK_HIS)
        cd_say(cd_pick(CS_OVER, CD_L_OVERRULED, CD_NL(CD_L_OVERRULED)), cd_sus(cd.trick), 0);
    else if (cd_force_aside || (cd.aside_ago >= 3u && eo_rng(&eo_seed) % 4u == 0u)) {   /* now and then an aside */
        cd.aside_ago = 0;
        if (cd.lvl >= 7u)
            cd_say(cd_pick(CS_A3, CD_L_ASIDE3, CD_NL(CD_L_ASIDE3)), "", 0);
        else if (cd.lvl >= 4u)
            cd_say(cd_pick(CS_A2, CD_L_ASIDE2, CD_NL(CD_L_ASIDE2)), "", 0);
        else
            cd_say(cd_pick(CS_A1, CD_L_ASIDE1, CD_NL(CD_L_ASIDE1)), "", 0);
    } else if (eo_rng(&eo_seed) % 3u == 0u)
        cd_say(cd_pick(CS_YES, CD_L_YES, CD_NL(CD_L_YES)), cd_sus(cd.p.ans), 0);
    else
        cd_say(CD_L_SOLVED[cd.p.cs], "", 0);
    cd_force_aside = 0;
    if (cd.fx != CDX_SMASH) {
        cd.fx = CDX_WHIP;
        cd.fx_t0 = cd.t0;
    }
    cd.ev_n = 0;
    cd_add_prog(150u, cd.p.prog, 0u, 0u);   /* and the case plays again, its numerals filling in */
    cd_play_start();
    app_say("CASE SOLVED", cd_sus(cd.p.ans));
}

static void cd_arrest(void)              /* a wrong pick: he arrests the innocent suspect */
{
    cd.ph = CD_ARREST;
    cd.t0 = plat_ms();
    cd.tries++;
    cd.playing = 0;
    cd_silence();
    cd.smash_t = cd.t0 - 10000u;         /* (this outburst always smashes in) */
    if (cd.kind == CDK_PLANTED && cd.pick == cd.trick)
        cd_say(CD_L_PLANT_GOT[0], "", 0);
    else if (cd.kind == CDK_HIS && cd.pick == cd.trick)
        cd_say(CD_L_BOTH[0], "", 0);
    else
        cd_say(cd_pick(CS_ARREST, CD_L_ARREST, CD_NL(CD_L_ARREST)), cd_sus(cd.pick), 0);
    app_say("WRONG SUSPECT", cd_sus(cd.pick));
}

static void cd_choose(uint32_t opt)
{
    cd.pick = (uint8_t)opt;
    cd.playing = 0;
    cd_silence();
    if (opt == cd.p.ans)
        cd_solved();
    else
        cd_arrest();
}

static void cd_after(void)               /* a solved case's line is done: the next case, or the level is passed */
{
    if (cd.prog >= cd_level(cd.lvl)->rounds) {
        cd.playing = 0;
        cd_silence();
        cd.fx = CDX_NONE;
        if (CD_TOP < cd.lvl) {           /* a level passed is kept, now */
            CD_TOP = cd.lvl;
            set_dirty = 1;
            store_now();
        }
        if (cd.lvl >= CD_LEVELS) {
            cd.ph = CD_DONE;
            cd_say(CD_L_DONE[0], "", 0);
            app_say("ALL CASES", "CLOSED");
        } else {
            cd.ph = CD_UP;
            cd_say(cd_pick(CS_UP, CD_L_UP, CD_NL(CD_L_UP)), "", cd.lvl + 1u);
            seq_on = 0;                  /* a stinger: three quick rising notes */
            mv_sfx(0, 0, 120, 12, V_TRI);
            mv_sfx(1, 140, 120, 16, V_TRI);
            mv_sfx(2, 280, 320, 19, V_TRI);
            seq_n = 3;
            seq_end = 650;
            eo_seq_start(0, 0);
            app_say("LEVEL UP", "");
        }
        return;
    }
    cd_case();
}

static void cd_press(uint32_t new_keys, uint32_t new_btn)
{
    uint32_t k;
    if (new_btn & (1u << B_HOME)) {
        cd_end();
        return;
    }
    switch (cd.ph) {
    case CD_TITLE:
        if (new_btn & (1u << B_PLAY))
            cd_begin_level();
        return;
    case CD_BRIEF:
        if (new_keys || (new_btn & (1u << B_PLAY)))
            cd_listen();
        return;
    case CD_LISTEN:
        return;                          /* (it is playing: hear it all first) */
    case CD_LINEUP:
        if (new_btn & (1u << B_PLAY)) {  /* the case again, as often as you like */
            cd_say(CD_L_AGAIN[0], "", 0);
            cd_play_listen();
            return;
        }
        for (k = 0; k < cd.p.nopt; k++)
            if (new_keys & (1u << CD_OPT_KEY[k])) {
                cd_choose(k);
                return;
            }
        return;
    case CD_SOLVED:
        if (plat_ms() - cd.t0 > 600u && (new_keys || (new_btn & (1u << B_PLAY))))
            cd_after();
        return;
    case CD_ARREST:
        return;
    case CD_TEACH:
        if (!cd.playing && (new_keys || (new_btn & (1u << B_PLAY))))
            cd_case();                   /* a new case: the missed one does not count */
        return;
    case CD_NEXT:
        if (new_keys || (new_btn & (1u << B_PLAY)))
            cd_case();
        return;
    case CD_UP:
        if (!seq_on && (new_btn & (1u << B_PLAY))) {
            cd.lvl++;
            cd_begin_level();
        }
        return;
    case CD_DONE:
        if (new_btn & (1u << B_PLAY))
            cd_title();
        return;
    }
}

static int32_t cd_sounding(void)         /* the event sounding now (-1: none) */
{
    uint32_t i, t;
    if (!cd.playing)
        return -1;
    t = plat_ms() - cd.play_t0;
    for (i = 0; i < cd.ev_n; i++)
        if (t >= cd.ev_at[i] && t < (uint32_t)cd.ev_at[i] + cd.ev_len[i])
            return (int32_t)i;
    return -1;
}

static void cd_tick(uint32_t now)
{
    int32_t s = cd_sounding();
    if (cd.playing && (uint8_t)(s < 0 ? 0xFF : s) != cd.ev_cur) {   /* an event starts or stops: the chord voices follow */
        uint32_t j;
        cd.ev_cur = (uint8_t)(s < 0 ? 0xFF : s);
        for (j = 0; j < CHORD_VOICES; j++)
            eo_chord_note[j] = -1;
        if (s >= 0) {
            for (j = 0; j < 3u; j++)
                if (cd.ev_v[s][j] > -127)
                    eo_chord_note[j] = CD_C4 + cd.ev_v[s][j];
            eo_drone_set(CD_C4 + cd.ev_v[s][3], 0.32f);
            if (cd.ev_say[s]) {          /* the lesson: a part starts, its slots start over */
                cd.part = cd.ev_say[s];
                for (j = 0; j < CD_MAX_LEN; j++)
                    cd.rev[j] = 0xFFu;
                cd_say(CD_L_TEACH[cd.part - 1u], cd_sus(cd.part == 1u ? cd.pick : cd.p.ans), 0);
            }
            if ((cd.ph == CD_SOLVED || cd.ph == CD_TEACH) && cd.ev_slot[s] < CD_MAX_LEN)
                cd.rev[cd.ev_slot[s]] = cd.ev_role[s];   /* its numeral fills in */
        } else
            eo_drone_set(-1, 0.0f);
        ui.redraw = 1;
    }
    if (cd.playing && cd.ev_n && now - cd.play_t0 >= (uint32_t)cd.ev_at[cd.ev_n - 1u] + cd.ev_len[cd.ev_n - 1u] + 80u) {   /* the events are over */
        cd.playing = 0;
        cd_silence();
        if (cd.ph == CD_LISTEN)
            cd_lineup();
        ui.redraw = 1;
    }
    if (cd.ph == CD_BRIEF && now - cd.t0 >= 2600u + (uint32_t)eo_strlen(cd.line) * 40u)
        cd_listen();
    if (cd.ph == CD_ARREST && now - cd.t0 >= CD_ARREST_MS + (uint32_t)eo_strlen(cd.line) * 25u) {
        cd.ph = CD_TEACH;
        cd_play_teach();
    }
    if (cd.ph == CD_SOLVED && !cd.playing && now - cd.t0 >= CD_WHIP_MS + 1800u + (uint32_t)eo_strlen(cd.line) * 30u)
        cd_after();
    if (cd.fx == CDX_SMASH && now - cd.fx_t0 >= CD_SMASH_MS)
        cd.fx = CDX_NONE;
    if (cd.fx == CDX_WHIP && now - cd.fx_t0 >= CD_WHIP_MS)
        cd.fx = CDX_NONE;
    if (cd.fx != CDX_NONE || (cd.manic && now - cd.say_t < 40u * CD_POP_MS))   /* the zoom, the whip and the words popping up move every frame */
        ui.redraw = 1;
    else if (cd.mutter || cd.ph == CD_ARREST || cd.ph == CD_DONE) {   /* the twitch, the bars coming down, the blinking slot: a few frames a second */
        static uint32_t last_b;
        if (now / 130u != last_b) {
            last_b = now / 130u;
            ui.redraw = 1;
        }
    }
}

static int cd_planted_lit(int32_t s)     /* the planted light is on: while the case plays, from its second chord */
{
    return cd.kind == CDK_PLANTED && cd.ph == CD_LISTEN && s >= 0 && cd.ev_slot[s] != 0xFFu && cd.ev_slot[s] >= 1u;
}

static void cd_key_levels(uint32_t *bright, uint32_t *mid, uint32_t *dim)
{
    uint32_t i;
    int32_t s = cd_sounding();
    *bright = ui.keys;
    *mid = 0u;
    *dim = 0u;
    if (cd_planted_lit(s)) {             /* a wrong suspect's key, lit as if it were evidence */
        *bright |= 1u << CD_OPT_KEY[cd.trick];
        return;
    }
    if (cd.ph == CD_LINEUP) {            /* the suspects' keys glow: pick one; his accused one a little brighter */
        for (i = 0; i < cd.p.nopt; i++)
            *dim |= 1u << CD_OPT_KEY[i];
        if (cd.kind == CDK_HIS)
            *mid = 1u << CD_OPT_KEY[cd.trick];
    }
    if (cd.ph == CD_SOLVED)
        *bright |= 1u << CD_OPT_KEY[cd.p.ans];
    if ((cd.ph == CD_ARREST || (cd.ph == CD_TEACH && cd.part == 1u)) && cd.pick < CD_MAX_OPT)
        *mid = 1u << CD_OPT_KEY[cd.pick];
    if (cd.ph == CD_TEACH && cd.part == 2u)
        *bright |= 1u << CD_OPT_KEY[cd.p.ans];
}

/* ---- the screen. The board is drawn through a camera (for the whip): world points go through cd_tx / cd_ty. */
static int32_t cd_cx = 120, cd_cy = 87, cd_z = 256, cd_shx, cd_shy;
static int32_t cd_tx(int32_t x) { return 120 + (x - cd_cx) * cd_z / 256 + cd_shx; }
static int32_t cd_ty(int32_t y) { return 87 + (y - cd_cy) * cd_z / 256 + cd_shy; }
static void cd_rect(int32_t x, int32_t y, int32_t w, int32_t h, uint16_t c)
{
    int32_t X = cd_tx(x), Y = cd_ty(y), W = w * cd_z / 256, H = h * cd_z / 256;
    if (W < 1) W = 1;
    if (H < 1) H = 1;
    if (Y < CD_BOARD_Y) { H -= CD_BOARD_Y - Y; Y = CD_BOARD_Y; }   /* the board is a window: nothing spills onto the header or the words */
    if (Y + H > CD_BOARD_Y + CD_BOARD_H) H = CD_BOARD_Y + CD_BOARD_H - Y;
    if (H > 0)
        mrect(X, Y, W, H, c);
}
static void cd_text(int32_t x, int32_t y, const felucca_font_t *f, const char *s, uint16_t c, int32_t centre)
{
    int32_t X = cd_tx(x) - (centre ? text_w(f, s) / 2 : 0), Y = cd_ty(y);
    if (Y >= CD_BOARD_Y && Y + 10 <= CD_BOARD_Y + CD_BOARD_H)
        mtext(X, Y, f, s, c);
}
static void cd_line(int32_t x0, int32_t y0, int32_t x1, int32_t y1, uint16_t c)   /* the red string: a line two pixels thick, sagging a little */
{
    int32_t dx = x1 - x0, dy = y1 - y0, n = (dx < 0 ? -dx : dx) + (dy < 0 ? -dy : dy), i;
    if (n < 1)
        n = 1;
    for (i = 0; i <= n; i += 2) {
        int32_t sag = (int32_t)(i * (n - i)) * 8 / (n * n / 4 + 1) / 4;   /* a gentle droop in the middle */
        cd_rect(x0 + dx * i / n, y0 + dy * i / n + sag, 2, 2, c);
    }
}

static uint16_t cd_role_col(uint32_t r)
{
    static const uint16_t C[4] = {EO_RGB(90, 170, 90), EO_RGB(80, 140, 220), EO_RGB(220, 90, 70), EO_RGB(150, 110, 190)};   /* home, getaway, motive, the rest */
    return C[CD_ROLE[r].fn];
}
static void cd_board(uint32_t now, int32_t sounding_slot)
{
    uint32_t n = cd.p.n, i;
    int32_t x0 = (240 - (int32_t)n * 46 + 6) / 2, px[CD_MAX_LEN + 1];
    cd_rect(-200, CD_BOARD_Y - 60, 640, CD_BOARD_H + 120, EO_RGB(150, 106, 66));   /* cork */
    for (i = 0; i < 90u; i++) {                                         /* its speckles */
        uint32_t h = i * 2654435761u;
        cd_rect((int32_t)(h % 240u), CD_BOARD_Y + (int32_t)((h >> 9) % 126u), 2, 1, (h >> 20) & 1u ? EO_RGB(128, 88, 52) : EO_RGB(170, 126, 84));
    }
    if (cd.ph == CD_TITLE || cd.ph == CD_NEXT || cd.ph == CD_UP) {      /* his board between cases: the inkblot cards he insists are chords */
        static const int8_t BX[5] = {16, 72, 132, 186, 100}, BY[5] = {36, 52, 34, 56, 88};
        for (i = 0; i < 5u; i++) {
            int32_t x = BX[i], y = BY[i], k;
            cd_rect(x, y, 36, 28, EO_RGB(238, 232, 214));
            for (k = 0; k < 5; k++) {                                   /* a blot, mirrored like an inkblot test */
                uint32_t h = (i * 5u + (uint32_t)k) * 2246822519u;
                int32_t w = 3 + (int32_t)(h % 7u), yy = y + 5 + (int32_t)((h >> 8) % 16u);
                cd_rect(x + 18 - w, yy, w, 3 + (int32_t)((h >> 13) % 4u), EO_RGB(30, 28, 34));
                cd_rect(x + 18, yy, w, 3 + (int32_t)((h >> 13) % 4u), EO_RGB(30, 28, 34));
            }
            cd_rect(x + 16, y - 3, 5, 5, EO_RGB(220, 40, 40));
        }
        for (i = 0; i + 1u < 5u; i++)
            cd_line(BX[i] + 18, BY[i], BX[i + 1u] + 18, BY[i + 1u], EO_RGB(200, 30, 30));
        if (cd.ph == CD_NEXT || cd.ph == CD_UP) {
            cd_rect(60, 96, 120, 26, EO_RGB(240, 236, 220));
            cd_text(120, 104, &FONT_S, cd.ph == CD_UP ? "PROMOTED" : "MEMO", EO_RGB(150, 30, 30), 1);
        }
        return;
    }
    if (cd.ph == CD_DONE) {              /* every string goes to one place: you, pinned at the centre */
        static const int8_t CX[6] = {8, 104, 196, 8, 104, 196}, CY[6] = {34, 30, 34, 110, 118, 110};
        for (i = 0; i < 6u; i++)
            cd_line(CX[i] + 18, CY[i] + 4, 120, 70, EO_RGB(200, 30, 30));
        for (i = 0; i < 6u; i++)
            if (i != 1u && i != 4u) {
                cd_rect(CX[i], CY[i], 36, 22, EO_RGB(238, 232, 214));
                cd_rect(CX[i] + 16, CY[i] - 2, 5, 5, EO_RGB(220, 40, 40));
            }
        cd_rect(94, 54, 52, 44, EO_RGB(255, 245, 200));
        cd_rect(97, 58, 46, 26, EO_RGB(50, 48, 52));
        cd_text(120, 86, &FONT_T, "YOU", EO_RGB(150, 30, 30), 1);
        cd_rect(118, 50, 5, 5, EO_RGB(220, 40, 40));
        return;
    }
    /* the case file's title, on a strip of tape (he peeks in at its left end) */
    cd_rect(40, 28, 190, 13, EO_RGB(236, 226, 190));
    cd_text(135, 29, &FONT_T, CD_CASE[cd.p.cs].title, EO_RGB(60, 40, 30), 1);
    for (i = 0; i < n; i++)
        px[i] = x0 + (int32_t)i * 46 + 20;
    for (i = 0; i + 1u < n; i++)         /* the red string between the slots whose numerals are in */
        if (cd.rev[i] != 0xFFu && cd.rev[i + 1u] != 0xFFu)
            cd_line(px[i], 52, px[i + 1u], 52, EO_RGB(200, 30, 30));
    for (i = 0; i < n; i++) {            /* the slots: a question mark each, until the numeral fills in */
        int32_t x = x0 + (int32_t)i * 46, y = 50;
        if (cd.rev[i] != 0xFFu) {
            uint32_t r = cd.rev[i];
            int lit = (int32_t)i == sounding_slot;
            cd_rect(x + 2, y + 2, 40, 34, EO_RGB(60, 40, 25));
            cd_rect(x, y, 40, 34, lit ? EO_RGB(255, 245, 200) : EO_RGB(238, 232, 214));
            cd_rect(x, y + 30, 40, 4, cd_role_col(r));
            cd_text(x + 20, y + 7, text_w(&FONT_M, CD_ROLE[r].num) <= 38 ? &FONT_M : &FONT_S, CD_ROLE[r].num, cd.ph == CD_TEACH && cd.part == 1u ? EO_RGB(120, 110, 100) : EO_RGB(40, 30, 30), 1);
            cd_rect(x + 18, y - 3, 5, 5, EO_RGB(220, 40, 40));
        } else {
            uint16_t oc = (int32_t)i == sounding_slot ? C_WHITE : EO_RGB(110, 76, 46);   /* the slot whose chord is sounding: count them as they come */
            cd_rect(x, y, 40, 2, oc);
            cd_rect(x, y + 32, 40, 2, oc);
            cd_rect(x, y, 2, 34, oc);
            cd_rect(x + 38, y, 2, 34, oc);
            cd_text(x + 20, y + 10, &FONT_S, "?", oc, 1);
        }
    }
    for (i = 0; i < cd.p.nopt; i++) {    /* the lineup: each suspect a mugshot, its numerals, its key */
        char num[24];
        const char *nk = cd_nick(cd.p.opt[i]);
        int32_t x = 6 + (int32_t)(i % 2u) * 116, y = 89 + (int32_t)(i / 2u) * 31;
        uint16_t bg = EO_RGB(238, 232, 214);
        const felucca_font_t *f;
        if (cd_planted_lit(cd_sounding()) && i == cd.trick)
            bg = EO_RGB(255, 200, 70);   /* the planted light: it glows here too */
        if ((cd.ph == CD_SOLVED || (cd.ph == CD_TEACH && cd.part == 2u)) && i == cd.p.ans)
            cd_rect(x - 2, y - 2, 116, 31, EO_RGB(60, 170, 80));
        if (cd.ph == CD_LINEUP && cd.kind == CDK_HIS && i == cd.trick) {   /* his accused one: a red outline and a string to it */
            cd_rect(x - 2, y - 2, 116, 31, EO_RGB(200, 30, 30));
            cd_line(20, 46, x + 56, y, EO_RGB(200, 30, 30));
        }
        cd_rect(x, y, 112, 27, bg);
        cd_rect(x, y, 15, 27, EO_RGB(60, 40, 26));
        cd_text(x + 7, y + 6, &FONT_S, CD_OPT_NAME[i], C_AMB, 1);
        cd_numerals(cd.p.opt[i], num, sizeof num);
        f = text_w(&FONT_S, num) <= 94 ? &FONT_S : &FONT_T;
        cd_text(x + 18, y + (nk ? 0 : 6), f, num, EO_RGB(40, 30, 30), 0);
        if (nk)
            cd_text(x + 18, y + 15, &FONT_T, nk, EO_RGB(130, 110, 90), 0);
        if ((cd.ph == CD_ARREST || cd.ph == CD_TEACH) && i == cd.pick && i != cd.p.ans && (cd.ph != CD_ARREST || now - cd.t0 > 500u)) {
            int32_t b;                   /* arrested: bars over the innocent one, and a stamp */
            for (b = 0; b < 9; b++)
                cd_rect(x + 18 + b * 11, y, 2, 27, EO_RGB(40, 40, 46));
            cd_rect(x + 30, y + 8, 64, 11, EO_RGB(200, 30, 30));
            cd_text(x + 62, y + 8, &FONT_T, "ARRESTED", C_WHITE, 1);
        }
    }
}

/* the three sizes: lay out (and draw, unless measure) a line with ^big^ and _tiny_ words, wrapped to w -> its height.
 * Ordinary lines keep every word on one shared baseline, the loud words white like the rest: a voice going up and down.
 * A manic aside (cd.manic) is a ransom note: each word a little up or down, the loud words yellow, and the words popping up
 * out of order, one every CD_POP_MS. */
static const uint8_t CD_BASE[3] = {13, 19, 10};   /* each font's baseline below its top: FONT_S, FONT_M, FONT_T (their capitals' bottoms) */
static uint32_t cd_word(const char *s, int32_t *j, uint32_t *st, char *wd)   /* the next word from s[*j]: its style + 1 (0: none) */
{
    uint32_t m = 0, ws = *st;
    while (s[*j] == ' ')
        (*j)++;
    while (s[*j] && s[*j] != ' ' && m < 31u) {
        char ch = s[*j];
        if (ch == '^')
            *st = *st == 1u ? 0u : 1u;
        else if (ch == '_')
            *st = *st == 2u ? 0u : 2u;
        else {
            if (!m)
                ws = *st;
            wd[m++] = (char)(*st && ch >= 'a' && ch <= 'z' ? ch - 32 : ch);
        }
        (*j)++;
    }
    wd[m] = 0;
    return m ? ws + 1u : 0u;
}
static int32_t cd_rich(int32_t x, int32_t y, int32_t w, const char *s, int draw)
{
    const felucca_font_t *F[3] = {&FONT_S, &FONT_M, &FONT_T};
    const uint16_t COL[3] = {C_WHITE, cd.manic ? EO_RGB(255, 210, 80) : C_WHITE, EO_RGB(118, 112, 104)};
    int32_t ly = y, i = 0, j, nw = 0, wi = 0, shown = 1 << 20, k = 1;
    uint32_t sty = 0, st, r;
    char wd[32];
    if (draw && cd.manic) {              /* how many words there are, and how many have popped up so far */
        for (j = 0, st = 0; cd_word(s, &j, &st, wd); )
            nw++;
        shown = (int32_t)((plat_ms() - cd.say_t) / CD_POP_MS) + 1;
        while (nw > 1 && (k == 1 || nw % k == 0))   /* a step that visits every word once, out of order */
            k = k == 1 ? 7 : k + 2;
    }
    while (s[i]) {
        int32_t lw = 0, end = i, base = 0;
        uint32_t st_end = sty;
        j = i;
        st = sty;
        for (;;) {                       /* gather a line: words until the width is used */
            int32_t ww;
            r = cd_word(s, &j, &st, wd);
            if (!r)
                break;
            ww = text_w(F[r - 1u], wd) + (lw ? text_w(F[r - 1u], " ") : 0);
            if (lw && lw + ww > w)
                break;
            lw += ww;
            if (CD_BASE[r - 1u] > base)
                base = CD_BASE[r - 1u];
            end = j;
            st_end = st;
        }
        if (end == i)                    /* (nothing fitted: stop rather than loop) */
            break;
        if (draw) {
            int32_t xx = x;
            j = i;
            st = sty;
            while (j < end && (r = cd_word(s, &j, &st, wd)) != 0) {
                const felucca_font_t *f = F[r - 1u];
                int32_t yy = ly + base - CD_BASE[r - 1u], rank = nw ? (wi * k + 3) % nw : 0;
                if (xx > x)
                    xx += text_w(f, " ");
                if (cd.manic) {          /* the ransom note: each word knocked up or down, and a little sideways */
                    uint32_t h = (uint32_t)(wi + 1) * 2654435761u;
                    yy += (int32_t)((h >> 13) % 11u) - 5;
                    if (rank < shown)
                        mtext(xx + (r == 3u ? 0 : (int32_t)((h >> 21) % 5u) - 2), yy, f, wd, COL[r - 1u]);   /* (the mutter stays put: it is small enough already) */
                } else
                    mtext(xx, yy, f, wd, COL[r - 1u]);
                xx += text_w(f, wd);
                wi++;
            }
        }
        ly += base + (base > 13 ? 6 : 5);
        i = end;
        sty = st_end;
    }
    return ly - y;
}

static void cd_redpal(uint32_t heat)     /* his palette pushed toward red (heat of 256) */
{
    uint32_t i;
    for (i = 0; i < 16u; i++) {
        uint32_t c = EO_CAST_PAL[CD_RACCOON][i], r = c >> 11, g = (c >> 5) & 63u, b = c & 31u;
        if (!c) {
            cd.redpal[i] = 0;
            continue;
        }
        r = r + (31u - r) * heat / 256u;
        g = g * (256u - heat * 3u / 4u) / 256u;
        b = b * (256u - heat * 3u / 4u) / 256u;
        cd.redpal[i] = (uint16_t)((r << 11) | (g << 5) | b);
    }
}

static int32_t cd_big_word(const char *s, char *out)   /* the outburst's big words (the first ^...^), in capitals -> length */
{
    int32_t n = 0;
    const char *a = s;
    while (*a && *a != '^')
        a++;
    if (*a)
        a++;
    while (*a && *a != '^' && n < 30) {
        out[n++] = (char)(*a >= 'a' && *a <= 'z' ? *a - 32 : *a);
        a++;
    }
    out[n] = 0;
    return n;
}

static void cd_scene(uint32_t now)
{
    uint32_t el = now - cd.fx_t0, i;
    int32_t s = cd_sounding(), sl = -1;
    char lb[8];
    if (s >= 0 && cd.ev_role[s] != CD_TONIC)
        sl = cd.ev_slot[s] < CD_MAX_LEN ? (int32_t)cd.ev_slot[s] : -1;
    cd_shx = cd_shy = 0;
    cd_cx = 120;
    cd_cy = 87;
    cd_z = 256;
    if (cd.fx == CDX_SMASH && el < CD_SMASH_MS && eo_res_ok()) {      /* the smash zoom: his face, going red, the screen shaking */
        uint32_t heat = el < 500u ? el * 256u / 500u : 256u;
        int32_t shx = (int32_t)((now * 37u) % 9u) - 4, shy = (int32_t)((now * 53u) % 7u) - 3, zin = el < 120u ? (int32_t)(120u - el) / 6 : 0;
        char bw[32];
        mrect(0, 0, 240, 240, EO_RGB(60 + heat / 3u, 10, 12));
        for (i = 0; i < 12u; i++)        /* speed lines */
            mrect((int32_t)((i * 97u + now / 3u) % 240u), 0, 2, 240, EO_RGB(110, 20, 20));
        cd_redpal(heat);
        spr_pal = cd.redpal;
        spr_paint(cast_px, EO_CASTP(CD_RACCOON, 1u), EO_CAST_W, EO_CAST_H, -42 + shx - zin * 3, 30 + shy - zin, 3, 1);
        if (cd_big_word(cd.line, bw)) {  /* the big words, outlined: one line in the biggest font that fits, or two */
            const felucca_font_t *f = text_w(&FONT_L, bw) <= 232 ? &FONT_L : &FONT_M;
            char l2[32];
            int32_t m = 0, cut = -1, k, y = 196 + shy;
            l2[0] = 0;
            if (text_w(f, bw) > 232) {   /* two lines: split at the space nearest the middle */
                for (k = 0; bw[k]; k++)
                    if (bw[k] == ' ' && (cut < 0 || (k * 2 - (int32_t)eo_strlen(bw)) * (k * 2 - (int32_t)eo_strlen(bw)) < (cut * 2 - (int32_t)eo_strlen(bw)) * (cut * 2 - (int32_t)eo_strlen(bw))))
                        cut = k;
                if (cut > 0) {
                    for (k = cut + 1; bw[k]; k++)
                        l2[m++] = bw[k];
                    l2[m] = 0;
                    bw[cut] = 0;
                    y -= 26;
                }
            }
            for (k = 0; k < 2; k++) {
                const char *t = k ? l2 : bw;
                int32_t x = (240 - text_w(f, t)) / 2 + shx, d;
                if (!t[0])
                    continue;
                for (d = 0; d < 4; d++)
                    mtext(x + (d == 0 ? -2 : d == 1 ? 2 : 0), y + (d == 2 ? -2 : d == 3 ? 2 : 0), f, t, C_BLACK);
                mtext(x, y, f, t, EO_RGB(255, 230, 90));
                y += f == &FONT_L ? 30 : 24;
            }
        }
        return;
    }
    if (cd.fx == CDX_WHIP && el < CD_WHIP_MS && cd.p.n) {             /* the whip: the camera flies along the string, pin to pin */
        uint32_t n = cd.p.n, u = el * 1000u / CD_WHIP_MS, seg = u * (n - 1u) / 1000u, f = (u * (n - 1u)) % 1000u;
        int32_t x0 = (240 - (int32_t)n * 46 + 6) / 2;
        if (seg >= n - 1u) { seg = n - 2u; f = 1000u; }
        f = f * f * (3000u - 2u * f) / 1000000u;   /* eased: a whip between pins, a beat on each */
        cd_cx = x0 + (int32_t)seg * 46 + 20 + 46 * (int32_t)f / 1000;
        cd_cy = 67;
        cd_z = 256 + (int32_t)(u < 500u ? u : 1000u - u) * 260 / 500;
    }
    cd_board(now, sl);
    if (cd.fx == CDX_WHIP && el < CD_WHIP_MS) {    /* mode 7: the board tilts like a floor in perspective and leans into the move */
        static PLAT_POOL uint16_t tmp[240];   /* (in the pool: RAM is the scarcest) */
        int32_t persp = (int32_t)(fm_sinf(3.1416f * (float)el / (float)CD_WHIP_MS) * 420.0f), lean = (int32_t)(fm_sinf(6.2832f * (float)el / (float)CD_WHIP_MS) * 300.0f), y, x;
        for (y = CD_BOARD_Y; y < CD_BOARD_Y + CD_BOARD_H; y++) {
            int32_t py = y - mv_oy, s1000 = 1000 + persp * (y - 87) / 63, sh = lean * (y - 87) / 1000;
            uint16_t *row;
            if (py < 0 || py >= mv_h)
                continue;
            if (s1000 < 300)
                s1000 = 300;
            row = &cv_px[(uint32_t)(py + cv_oy) * cv_w];
            for (x = 0; x < 240; x++) {
                int32_t sx = 120 + (x - 120) * 1000 / s1000 - sh;
                tmp[x] = row[sx < 0 ? 0 : sx > 239 ? 239 : sx];
            }
            for (x = 0; x < 240; x++)
                row[x] = tmp[x];
        }
    }
    cd_cx = 120; cd_cy = 87; cd_z = 256;
    if (eo_res_ok() && cd.fx != CDX_WHIP) {                           /* the raccoon: in his corner of the board, or small and twitching when he mutters */
        spr_pal = EO_CAST_PAL[CD_RACCOON];
        if (cd.mutter && cd.ph != CD_DONE) {
            int32_t tw = ((now / 140u) % 5u == 0u) ? 1 : 0;
            uint16_t vg = EO_RGB(40, 26, 16);
            mrect(0, CD_BOARD_Y, 240, 5, vg);                           /* the camera pulls back: a dark edge round the board, and he is small in his corner */
            mrect(0, CD_BOARD_Y + CD_BOARD_H - 5, 240, 5, vg);
            mrect(0, CD_BOARD_Y, 5, CD_BOARD_H, vg);
            mrect(235, CD_BOARD_Y, 5, CD_BOARD_H, vg);
            spr_paint(cast_px, EO_CASTP(CD_RACCOON, 0u), EO_CAST_W, EO_CAST_H, 6 + tw, 25 - tw, 1, 3);
            if ((now / 260u) & 1u)       /* one eye twitching */
                mrect(6 + 20 + tw, 25 + 6 - tw, 2, 1, EO_RGB(255, 255, 255));
        } else if (cd.ph == CD_TITLE || cd.ph == CD_NEXT || cd.ph == CD_UP || cd.ph == CD_DONE)
            spr_paint(cast_px, EO_CASTP(CD_RACCOON, cd.ph == CD_UP ? 1u : 0u), EO_CAST_W, EO_CAST_H, cd.ph == CD_DONE ? 2 : 140, 100, 2, 3);
        else                             /* in a case: he peeks in at the tape's end, small */
            spr_paint(cast_px, EO_CASTP(CD_RACCOON, cd.ph == CD_SOLVED ? 1u : 0u), EO_CAST_W, EO_CAST_H, 4, 24, 3, 8);
    }
    /* the header */
    mrect(0, 0, 240, CD_BOARD_Y, C_BLACK);
    mgame(4, &FONT_B, "CHORD DETECTIVE", EO_RGB(200, 60, 50));
    lb[0] = 'L'; lb[1] = 'V'; lb[2] = ' '; lb[3] = (char)('0' + cd.lvl); lb[4] = 0;
    mtext(4, 8, &FONT_XS, lb, C_GRAY);
    if (cd.ph != CD_TITLE) {             /* the cases toward the level: little red pins */
        uint32_t r = cd_level(cd.lvl)->rounds;
        for (i = 0; i < r; i++)
            mrect(236 - (int32_t)(r - i) * 6, 10, 4, 6, i < cd.prog ? EO_RGB(220, 50, 40) : EO_RGB(70, 60, 56));
    }
    /* what he says, in three sizes */
    mrect(0, CD_BOARD_Y + CD_BOARD_H, 240, 240 - CD_BOARD_Y - CD_BOARD_H, EO_RGB(18, 14, 12));
    mrect(0, CD_BOARD_Y + CD_BOARD_H, 240, 1, EO_RGB(200, 60, 50));
    if (cd.line)
        cd_rich(6, CD_BOARD_Y + CD_BOARD_H + 4, 228, cd.line, 1);
    {                                    /* what a key does now, smallest print, bottom right */
        const char *h = cd.ph == CD_TITLE ? "PLAY: OPEN A CASE   K1: LEVEL" : cd.ph == CD_LINEUP ? "PLAY: HEAR IT AGAIN" : cd.ph == CD_BRIEF ? "ANY KEY: LISTEN" :
                        (cd.ph == CD_TEACH && !cd.playing) || cd.ph == CD_NEXT ? "ANY KEY: NEXT CASE" : cd.ph == CD_UP ? "PLAY: NEXT LEVEL" : cd.ph == CD_DONE ? "PLAY: AGAIN" : "";
        if (h[0])
            mtext(234 - text_w(&FONT_T, h), 226, &FONT_T, h, EO_RGB(150, 120, 100));
    }
}

static void cd_bands(uint32_t now)
{
    static const uint8_t HY[3] = {0, 80, 160};
    uint32_t i;
    for (i = 0; i < 3u; i++) {
        mv_oy = HY[i];
        mv_h = 80;
        cv_begin(240, 80, C_BLACK);
        cd_scene(now);
        cv_blit(0, HY[i]);
    }
}

static int32_t cd_fit_max(void)          /* a test hook: the tallest of his lines, laid out in the words' box */
{
    static const char *const *const SETS[] = {CD_L_HELLO, CD_L_BACK, CD_L_OPEN, CD_L_SOLVED, CD_L_LISTEN, CD_L_LINEUP, CD_L_AGAIN, CD_L_YES, CD_L_ACCUSE, CD_L_HIS_RIGHT,
                                                CD_L_OVERRULED, CD_L_ARREST, CD_L_BOTH, CD_L_PLANT_SAW, CD_L_PLANT_GOT, CD_L_TEACH, CD_L_UP, CD_L_MINOR, CD_L_SHIFT,
                                                CD_L_ASIDE1, CD_L_ASIDE2, CD_L_ASIDE3, CD_L_DONE};
    static const uint8_t NS[] = {CD_NL(CD_L_HELLO), CD_NL(CD_L_BACK), CD_CASES, CD_CASES, CD_NL(CD_L_LISTEN), CD_NL(CD_L_LINEUP), 1, CD_NL(CD_L_YES), CD_NL(CD_L_ACCUSE), 1,
                                 CD_NL(CD_L_OVERRULED), CD_NL(CD_L_ARREST), 1, 1, 1, 2, CD_NL(CD_L_UP), 1, 1, CD_NL(CD_L_ASIDE1), CD_NL(CD_L_ASIDE2), CD_NL(CD_L_ASIDE3), 1};
    uint32_t a, b, c;
    int32_t mx = 0;
    for (a = 0; a < sizeof NS; a++)
        for (b = 0; b < NS[a]; b++)
            for (c = 0; c < CD_CASES; c++) {   /* every case's names and photo filled in */
                int32_t h;
                cd.p.cs = (uint8_t)c;
                cd_say(SETS[a][b], "i bVII bVI bVII i", 12);   /* (the longest numerals) */
                h = cd_rich(6, 0, 228, cd.line, 0);
                if (h > mx)
                    mx = h;
            }
    cd.fx = CDX_NONE;
    return mx;
}
