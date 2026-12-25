/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 asilagy */
/* Chord Detective: the raccoon's game. Included into app.c (one unity build) after Wrong Note, before the select's "go".
 * A case file opens, home sounds, then a progression of chords plays. You pin each chord onto his red-string board in
 * order, on the key of its card (the cards are roles: home, the getaway, the motive, secrets...). A wrong pin sends the
 * string somewhere absurd, then he plays what you pinned, what it was, and the whole case again: every mistake is a
 * lesson. A case solved first try counts toward the level. Untimed. The levels, cases and voicings are in eo_chorddet.h;
 * this is the round, the screen and his lines (the dialogue sheet: docs/CHORD-DETECTIVE-LINES.md, a draft).
 * His voice in three sizes, mid-sentence: ^big^ for outbursts (smash zoom on his face, going red, the screen shaking),
 * normal for case notes, _tiny and dim_ for muttering (the camera pulls back, he is small in the corner, twitching). A
 * line that starts with '!' smashes in; one that starts with '_' is all mutter. When a case clicks, the camera whips
 * along the red string from pin to pin, mode-7 style. */
#include "eo_chorddet.h"

enum { CD_TITLE, CD_BRIEF, CD_LISTEN, CD_PIN, CD_SOLVED, CD_WRONG, CD_TEACH, CD_NEXT, CD_UP, CD_DONE };
enum { CDX_NONE, CDX_SMASH, CDX_WHIP };
#define CD_RACCOON 3u                    /* the raccoon in the cast pictures (app/res/eo_cast.h) */
#define CD_TOP set.van_hx[1]             /* the saved progress: levels passed (0 to 8), in the settings record's spare byte (Pitch Please: [0], Wrong Note: [2]) */
#define CD_EV_MAX 16u
#define CD_TONIC 0xFEu                   /* an event that is home's note alone, not a chord */
#define CD_SMASH_MS 1100u
#define CD_POP_MS 60u                    /* a manic aside's words pop up one at a time, out of order: rapid fire */
#define CD_WHIP_MS 1700u
#define CD_WRONG_MS 1500u                /* the string to the absurd photo, before he plays it back */
#define CD_BOARD_Y 24
#define CD_BOARD_H 126

static PLAT_POOL struct {
    cd_puzzle_t p;
    uint8_t ph, lvl, prog, slot, tries, visits, playing, fx, wrong_role, aside_ago, lastp, lastc, said_n, ev_n, ev_cur, mutter;
    uint8_t pinned[CD_MAX_LEN];          /* the role pinned in each slot (0xFF: none yet) */
    uint8_t ev_role[CD_EV_MAX], ev_slot[CD_EV_MAX], ev_say[CD_EV_MAX];   /* each event: the chord's role, its slot (0xFF none), and a line to say as it starts (0: none) */
    uint16_t ev_at[CD_EV_MAX], ev_len[CD_EV_MAX];
    int8_t ev_v[CD_EV_MAX][4];           /* the voicing (three notes, then the bass), as offsets from C4 */
    uint8_t last_line[10];
    uint32_t t0, play_t0, fx_t0, smash_t, say_t;
    uint8_t manic;                       /* this line is a manic aside: a jumbled ransom-note layout, words popping up out of order, the loud words yellow */
    uint16_t redpal[16];                 /* his palette, going red */
    const char *line;
    char buf[136];
} cd;

/* ---- his lines (drafts: docs/CHORD-DETECTIVE-LINES.md). '#' is a card's name, '@' the absurd photo, '%' a number.
 * '^' starts and ends big words, '_' tiny ones. A leading '!' smashes in on his face. */
static const char *const CD_L_HELLO[] = {"You. Over here. _don't look around._ I've been expecting you. Question everything."};
static const char *const CD_L_BACK[] = {"You came back. Good. _were you followed?_", "You're the only one I trust. Probably. _don't make me pin you._", "Visit %. I'm keeping a file. _on everyone._"};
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
static const char *const CD_L_LISTEN[] = {"Case file. % chords. Listen.", "Listen close. _they're always listening too._", "Home first. Then the chords. Listen."};
static const char *const CD_L_PINNOW[] = {"Pin them in order. ^ONE BY ONE.^"};
static const char *const CD_L_REVEAL[] = {"First one's home. It's always home. _until it isn't._"};
static const char *const CD_L_AGAIN[] = {"Again. _from the top._"};
static const char *const CD_L_PIN[CR_N] = {   /* a right pin: the theory, built out of what you pinned */
    "#. Back home. ^THE ALIBI.^ Convenient.",
    "#. Minor. The lookout. _always there first._",
    "#. The getaway. Leaving the scene. _quietly._",
    "#. ^THE MOTIVE.^ Feel that tension?",
    "#. Minor. A secret. _everyone has one._",
    "#. Home, but sad. _a hideout._",
    "#. The cover-up. Minor. ^OF COURSE^ it's minor.",
    "#. The stash. Way off the map.",
    "#. The back door. _nobody checks the back door._",
    "#. The snitch. Tips off the motive. _typical._",
    "#. The mole. Points straight at the secret.",
};
static const char *const CD_L_YES[] = {"!#. YES. ^YES.^ Pin it.", "!#. ^I KNEW IT.^ Pin it."};
static const char *const CD_L_WRONG[] = {
    "!The string goes to... ^@?^ No. Listen.",
    "~Wrong? Or is that what they WANT you to think. _...no. it was wrong._",
    "@. That's not evidence. _that's just @._",
    "That doesn't connect. _the string doesn't lie._ Listen.",
};
static const char *const CD_L_TEACH[3] = {"You pinned this.", "It was this. ^HEAR IT?^", "The whole case. _from the top._"};
static const char *const CD_L_UP[] = {"Case closed. Level %. _they're onto us._", "!A promotion. Or a trap. ^PROBABLY A TRAP.^", "Level %. The board's getting full. _good._"};
static const char *const CD_L_MINOR[] = {"A minor key. Home is a hideout now. _everything's a little darker._"};
static const char *const CD_L_SHIFT[] = {"Home is moving now. Different key, same roles. ^A ROLE IS A ROLE.^"};
static const char *const CD_L_ASIDE1[] = {   /* now and then in place of a right pin's line: levels 1 to 3 */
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
    "~What if we're all inside a synthesizer? _no. that's crazy._ Next chord.",
    "~...Unless. _no._ Not you. ^NEVER YOU.^",
    "~You're the only one I trust. _probably._",
};
static const char *const CD_L_DONE[] = {"Every case. Every string. They all go to one place. _you._ The one thing I'm sure of."};
#define CD_NL(a) (sizeof(a) / sizeof(a[0]))
enum { CS_BACK, CS_LISTEN, CS_YES, CS_WRONG, CS_UP, CS_A1, CS_A2, CS_A3 };

static uint8_t cd_force_aside;           /* test hooks: the next right pin is an aside; the next line smashes regardless of the wait */

static void cd_say(const char *s, const char *name, uint32_t num)   /* he says it: '#' a card, '@' the photo, '%' num */
{
    uint32_t i, n = 0, now = plat_ms();
    const char *ph = CD_CASE[cd.p.cs < CD_CASES ? cd.p.cs : 0u].photo;
    int bang = s[0] == '!';
    if (bang)
        s++;
    cd.manic = s[0] == '~';
    if (cd.manic)
        s++;
    cd.say_t = now;
    for (i = 0; s[i] && n < sizeof cd.buf - 24u; i++) {
        const char *sub = s[i] == '#' ? name : s[i] == '@' ? ph : 0;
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
static uint32_t cd_add_prog(uint32_t at, uint32_t with_home, uint32_t say_first)   /* home's note (optional), then the chords -> the time after */
{
    uint32_t u = cd_unit(), i;
    int32_t prev[3] = {-1, -1, -1}, v[3], bass;
    if (with_home) {
        int32_t h = CD_C4 + cd.p.home;
        cd_ev(at, 800u, CD_TONIC, 0xFFu, 0u, 0, h - 24);
        cd.ev_v[cd.ev_n - 1u][0] = (int8_t)(h - CD_C4);
        at += 1050u;
    }
    for (i = 0; i < cd.p.n; i++) {
        cd_voicing(cd.p.home, cd.p.r[i], prev, v, &bass);
        cd_ev(at, u * 88u / 100u, cd.p.r[i], i, i == 0u ? say_first : 0u, v, bass);
        prev[0] = v[0]; prev[1] = v[1]; prev[2] = v[2];
        at += u;
    }
    return at;
}
static void cd_play_start(void)
{
    cd.play_t0 = plat_ms();
    cd.playing = 1;
    cd.ev_cur = 0xFFu;
    seq_on = 0;
}
static void cd_play_listen(void)         /* the case: home, then the progression */
{
    cd.ev_n = 0;
    cd_add_prog(0u, 1u, 0u);
    cd_play_start();
}
static void cd_play_chord(uint32_t role) /* one chord, as you pin it */
{
    int32_t v[3], bass, prev[3] = {-1, -1, -1};
    uint32_t i;
    for (i = 0; i < cd.p.n; i++)         /* voiced as it is in the progression, so it sounds the same */
        if (cd.p.r[i] == role)
            break;
    cd.ev_n = 0;
    {
        uint32_t k;
        for (k = 0; k <= i && k < cd.p.n; k++) {
            cd_voicing(cd.p.home, cd.p.r[k], prev, v, &bass);
            prev[0] = v[0]; prev[1] = v[1]; prev[2] = v[2];
        }
    }
    if (i >= cd.p.n)
        cd_voicing(cd.p.home, role, 0, v, &bass);
    cd_ev(0u, 650u, role, 0xFFu, 0u, v, bass);
    cd_play_start();
}
static void cd_play_teach(void)          /* what you pinned, what it was, then the whole case with each card lit */
{
    int32_t v[3], bass;
    uint32_t at = 350u, s = cd.slot;
    cd.ev_n = 0;
    cd_voicing(cd.p.home, cd.wrong_role, 0, v, &bass);
    cd_ev(at, 1000u, cd.wrong_role, 0xFFu, 1u, v, bass);
    at += 1350u;
    cd_voicing(cd.p.home, cd.p.r[s], 0, v, &bass);
    cd_ev(at, 1000u, cd.p.r[s], s, 2u, v, bass);
    at += 1700u;
    cd_add_prog(at, 1u, 3u);
    cd.ev_say[cd.ev_n - cd.p.n - 1u] = 3u;   /* the line comes with home's note */
    cd.ev_say[cd.ev_n - cd.p.n] = 0u;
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
    cd.tries = 0;
    cd.slot = 0;
    for (i = 0; i < CD_MAX_LEN; i++)
        cd.pinned[i] = 0xFFu;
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
        cd_silence();
        cd_say(cd.lvl == 4u ? CD_L_MINOR[0] : CD_L_SHIFT[0], "", 0);
        return;
    }
    cd_case();
}

static void cd_pin_ready(void)           /* the listening is over: pin them */
{
    cd.ph = CD_PIN;
    if (cd_level(cd.lvl)->reveal && cd.slot == 0u) {   /* the first is pinned for you */
        cd.pinned[0] = cd.p.r[0];
        cd.slot = 1;
        cd_say(CD_L_REVEAL[0], "", 0);
    } else
        cd_say(CD_L_PINNOW[0], "", 0);
    app_say("PIN THE CHORDS", "");
}

static void cd_solved(void)              /* the theory clicks: the camera whips along the string */
{
    cd.ph = CD_SOLVED;
    cd.t0 = plat_ms();
    if (!cd.tries)
        cd.prog++;
    cd_say(CD_L_SOLVED[cd.p.cs], "", 0);
    cd.fx = CDX_WHIP;
    cd.fx_t0 = cd.t0;
    cd.ev_n = 0;
    cd_add_prog(150u, 0u, 0u);           /* and the whole case plays under it, every card lit */
    cd_play_start();
    app_say("CASE SOLVED", "");
}

static void cd_pin(uint32_t role)        /* a card pressed while pinning */
{
    const char *nm = cd_card_name(cd.p.cs, role);
    if (role != cd.p.r[cd.slot]) {       /* the string goes somewhere absurd */
        cd.wrong_role = (uint8_t)role;
        cd.tries++;
        cd.ph = CD_WRONG;
        cd.t0 = plat_ms();
        cd.playing = 0;
        cd_silence();
        cd_say(cd_pick(CS_WRONG, CD_L_WRONG, CD_NL(CD_L_WRONG)), nm, 0);
        app_say("WRONG", "");
        return;
    }
    cd.pinned[cd.slot] = (uint8_t)role;
    cd.slot++;
    if (cd.slot >= cd.p.n) {
        cd_solved();
        return;
    }
    cd_play_chord(role);
    cd.aside_ago = (uint8_t)(cd.aside_ago < 99u ? cd.aside_ago + 1u : 99u);
    if (cd_force_aside || (cd.aside_ago >= 4u && eo_rng(&eo_seed) % 5u == 0u)) {   /* now and then an aside */
        cd.aside_ago = 0;
        if (cd.lvl >= 7u)
            cd_say(cd_pick(CS_A3, CD_L_ASIDE3, CD_NL(CD_L_ASIDE3)), nm, 0);
        else if (cd.lvl >= 4u)
            cd_say(cd_pick(CS_A2, CD_L_ASIDE2, CD_NL(CD_L_ASIDE2)), nm, 0);
        else
            cd_say(cd_pick(CS_A1, CD_L_ASIDE1, CD_NL(CD_L_ASIDE1)), nm, 0);
    } else if (eo_rng(&eo_seed) % 4u == 0u)
        cd_say(cd_pick(CS_YES, CD_L_YES, CD_NL(CD_L_YES)), nm, 0);
    else
        cd_say(CD_L_PIN[role], nm, 0);
    cd_force_aside = 0;
    app_say("PINNED", nm);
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
        return;                          /* (it is playing) */
    case CD_PIN:
        if (new_btn & (1u << B_PLAY)) {  /* the case again, as often as you like; the cards pinned so far light as they play */
            cd_say(CD_L_AGAIN[0], "", 0);
            cd.ev_n = 0;
            cd_add_prog(0u, 1u, 0u);
            cd_play_start();
            return;
        }
        for (k = 0; k <= 26u; k++)
            if (new_keys & (1u << k)) {
                int r = cd_card_of_key(cd_level(cd.lvl), k);
                if (r >= 0) {
                    cd_pin((uint32_t)r);
                    return;
                }
            }
        return;
    case CD_SOLVED:
        if (plat_ms() - cd.t0 > 600u && (new_keys || (new_btn & (1u << B_PLAY))))
            cd_after();
        return;
    case CD_WRONG:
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
            if (cd.ev_say[s])
                cd_say(CD_L_TEACH[cd.ev_say[s] - 1u], "", 0);
        } else
            eo_drone_set(-1, 0.0f);
        ui.redraw = 1;
    }
    if (cd.playing && cd.ev_n && now - cd.play_t0 >= (uint32_t)cd.ev_at[cd.ev_n - 1u] + cd.ev_len[cd.ev_n - 1u] + 80u) {   /* the events are over */
        cd.playing = 0;
        cd_silence();
        if (cd.ph == CD_LISTEN)
            cd_pin_ready();
        ui.redraw = 1;
    }
    if (cd.ph == CD_BRIEF && now - cd.t0 >= 2600u + (uint32_t)eo_strlen(cd.line) * 40u)
        cd_listen();
    if (cd.ph == CD_WRONG && now - cd.t0 >= CD_WRONG_MS + (uint32_t)eo_strlen(cd.line) * 20u) {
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
    else if (cd.mutter || cd.ph == CD_WRONG || cd.ph == CD_PIN || cd.ph == CD_DONE) {   /* the twitch, the string flying out, the blinking slot: a few frames a second */
        static uint32_t last_b;
        if (now / 130u != last_b) {
            last_b = now / 130u;
            ui.redraw = 1;
        }
    }
}

static void cd_key_levels(uint32_t *bright, uint32_t *mid, uint32_t *dim)
{
    const cd_level_t *lv = cd_level(cd.lvl);
    uint32_t i, n = cd_ncards(lv);
    int32_t s = cd_sounding();
    *bright = ui.keys;
    *mid = 0u;
    *dim = 0u;
    if (cd.ph == CD_TITLE || cd.ph == CD_BRIEF || cd.ph == CD_LISTEN || cd.ph == CD_NEXT || cd.ph == CD_UP || cd.ph == CD_DONE)
        return;                          /* (listening is by ear: nothing lit) */
    if (cd.ph == CD_PIN)
        for (i = 0; i < n; i++)          /* the cards' keys glow: pin one */
            *dim |= 1u << cd_role_key(lv->cards[i]);
    if (s >= 0 && cd.ev_role[s] != CD_TONIC) {   /* a chord sounding: its card lights, if it is pinned (or it is the lesson) */
        uint32_t sl = cd.ev_slot[s];
        if (cd.ph == CD_TEACH || cd.ph == CD_SOLVED || (sl < CD_MAX_LEN && cd.pinned[sl] != 0xFFu))
            *bright |= 1u << cd_role_key(cd.ev_role[s]);
    }
    if (cd.ph == CD_WRONG && cd.slot < cd.p.n)
        *mid = 1u << cd_role_key(cd.wrong_role);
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
static const char *cd_short(const char *s)   /* a card's label drops its "THE " */
{
    return (s[0] == 'T' && s[1] == 'H' && s[2] == 'E' && s[3] == ' ') ? s + 4 : s;
}
static void cd_icon(int32_t x, int32_t y, uint32_t fn, uint32_t minor, uint16_t c)   /* the card's picture: a house, a getaway arrow, a lightning bolt, a question mark */
{
    int32_t i;
    switch (fn) {
    case CF_HOME:
        for (i = 0; i < 7; i++)
            cd_rect(x + 9 - i, y + i, 2 + 2 * i, 1, c);
        cd_rect(x + 3, y + 7, 14, 8, c);
        cd_rect(x + 8, y + 10, 4, 5, EO_RGB(240, 235, 220));
        break;
    case CF_GETAWAY:
        cd_rect(x + 1, y + 6, 12, 4, c);
        for (i = 0; i < 6; i++)
            cd_rect(x + 13 + i, y + 2 + i, 1, 12 - 2 * i, c);
        break;
    case CF_MOTIVE:
        for (i = 0; i < 7; i++)
            cd_rect(x + 12 - i, y + i, 4, 1, c);
        cd_rect(x + 5, y + 7, 10, 2, c);
        for (i = 0; i < 7; i++)
            cd_rect(x + 11 - i, y + 9 + i, 4, 1, c);
        break;
    default:
        cd_rect(x + 6, y + 1, 8, 2, c);
        cd_rect(x + 13, y + 3, 2, 4, c);
        cd_rect(x + 9, y + 7, 4, 2, c);
        cd_rect(x + 9, y + 9, 2, 3, c);
        cd_rect(x + 9, y + 13, 2, 2, c);
        break;
    }
    if (minor)                           /* minor: a secret, so a little dark corner */
        cd_rect(x + 16, y, 4, 4, EO_RGB(40, 30, 50));
}
static void cd_card(int32_t x, int32_t y, uint32_t role, uint32_t lit)   /* a polaroid pinned to the board */
{
    const char *nm = cd_short(cd_card_name(cd.p.cs, role));
    char a[16], b[16];
    uint32_t i = 0, j = 0, cut = 0;
    cd_rect(x + 2, y + 2, 40, 50, EO_RGB(60, 40, 25));                 /* its shadow */
    cd_rect(x, y, 40, 50, lit ? EO_RGB(255, 245, 200) : EO_RGB(238, 232, 214));
    cd_rect(x + 3, y + 4, 34, 24, EO_RGB(50, 48, 52));
    cd_icon(x + 10, y + 8, CD_ROLE[role].fn, CD_ROLE[role].q == CQ_MIN, cd_role_col(role));
    for (i = 0; nm[i]; i++)              /* the label on two lines, split at the space nearest the middle */
        if (nm[i] == ' ' && (!cut || (i > 2u && i < 10u)))
            cut = i;
    if (!cut || text_w(&FONT_T, nm) <= 38)
        cut = 0;
    for (i = 0; nm[i] && (!cut || i < cut) && j < 15u; i++)
        a[j++] = nm[i];
    a[j] = 0;
    j = 0;
    if (cut)
        for (i = cut + 1u; nm[i] && j < 15u; i++)
            b[j++] = nm[i];
    b[j] = 0;
    cd_text(x + 20, y + (cut ? 30 : 35), &FONT_T, a, EO_RGB(40, 30, 30), 1);
    if (cut)
        cd_text(x + 20, y + 40, &FONT_T, b, EO_RGB(40, 30, 30), 1);
    cd_rect(x + 18, y - 3, 5, 5, EO_RGB(220, 40, 40));                 /* the pin */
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
    /* the case file's title, on a strip of tape */
    cd_rect(12, 28, 216, 13, EO_RGB(236, 226, 190));
    cd_text(120, 29, &FONT_T, CD_CASE[cd.p.cs].title, EO_RGB(60, 40, 30), 1);
    for (i = 0; i < n; i++)
        px[i] = x0 + (int32_t)i * 46 + 20;
    for (i = 0; i + 1u < n; i++)         /* the string between the pins so far */
        if (cd.pinned[i + 1u] != 0xFFu)
            cd_line(px[i], 50, px[i + 1u], 50, EO_RGB(200, 30, 30));
    for (i = 0; i < n; i++) {
        int32_t x = x0 + (int32_t)i * 46, y = 50;
        if (cd.pinned[i] != 0xFFu)
            cd_card(x, y, cd.pinned[i], (int32_t)i == sounding_slot);
        else if (cd.ph == CD_TEACH && (!cd.playing || (int32_t)i == sounding_slot || (i == cd.slot && cd.ev_n > 1u && now - cd.play_t0 >= cd.ev_at[1]))) {
            cd_rect(x - 2, y - 2, 44, 54, EO_RGB(60, 170, 80));   /* the lesson: the right card shows in its slot from when it is played */
            cd_card(x, y, cd.p.r[i], (int32_t)i == sounding_slot);
        }
        else {                           /* an empty slot: an outline and a question; the next one to pin blinks */
            uint16_t oc = (cd.ph == CD_PIN && i == cd.slot && ((now / 400u) & 1u)) ? C_AMB : EO_RGB(110, 76, 46);
            if (cd.ph == CD_LISTEN && (int32_t)i == sounding_slot)
                oc = C_WHITE;            /* the slot whose chord is sounding: you can count them as they come */
            cd_rect(x, y, 40, 2, oc);
            cd_rect(x, y + 48, 40, 2, oc);
            cd_rect(x, y, 2, 50, oc);
            cd_rect(x + 38, y, 2, 50, oc);
            cd_text(x + 20, y + 18, &FONT_S, "?", oc, 1);
        }
    }
    if (cd.ph == CD_WRONG || (cd.ph == CD_TEACH && cd.slot < n)) {      /* the wrong string: off to an absurd photo */
        uint32_t el = now - cd.t0;
        int32_t tx = 200, ty = 118, fx0 = cd.slot ? px[cd.slot - 1u] : px[0], k = cd.ph == CD_WRONG && el < 600u ? (int32_t)el * 100 / 600 : 100;
        int32_t ex = fx0 + (tx - fx0) * k / 100, ey = 50 + (ty - 50) * k / 100;
        cd_line(fx0, 50, ex, ey, EO_RGB(200, 30, 30));
        if (k >= 100) {
            cd_rect(tx - 26, ty - 4, 52, 30, EO_RGB(238, 232, 214));
            cd_rect(tx - 23, ty - 1, 46, 16, EO_RGB(70, 90, 110));
            cd_text(tx, ty + 15, &FONT_T, CD_CASE[cd.p.cs].photo, EO_RGB(60, 40, 30), 1);
            cd_rect(tx - 2, ty - 6, 5, 5, EO_RGB(220, 40, 40));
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
        cd_cy = 70;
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
    if (cd.fx != CDX_WHIP && cd.ph != CD_TITLE) {                      /* the cards you can pin, on their keys */
        const cd_level_t *lv = cd_level(cd.lvl);
        uint32_t n = cd_ncards(lv);
        static const char *const NN[12] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
        if (cd.ph == CD_PIN || cd.ph == CD_LISTEN || cd.ph == CD_BRIEF)
            for (i = 0; i < n; i++) {
                uint32_t r = lv->cards[i];
                int32_t x = 72 + (int32_t)(i % 2u) * 84, y = 105 + (int32_t)(i / 2u) * 15;
                mrect(x, y, 80, 13, EO_RGB(60, 40, 26));
                mrect(x, y, 4, 13, cd_role_col(r));
                mtext(x + 6, y + 1, &FONT_T, NN[CD_ROLE[r].root], C_AMB);
                mtext(x + 20, y + 1, &FONT_T, cd_short(cd_card_name(cd.p.cs, r)), EO_RGB(236, 226, 200));
            }
    }
    if (eo_res_ok() && cd.fx != CDX_WHIP) {                           /* the raccoon: in his corner of the board, or small and twitching when he mutters */
        spr_pal = EO_CAST_PAL[CD_RACCOON];
        if (cd.mutter && cd.ph != CD_DONE) {
            int32_t tw = ((now / 140u) % 5u == 0u) ? 1 : 0;
            uint16_t vg = EO_RGB(40, 26, 16);
            mrect(0, CD_BOARD_Y, 240, 5, vg);                           /* the camera pulls back: a dark edge round the board, and he is small in his corner */
            mrect(0, CD_BOARD_Y + CD_BOARD_H - 5, 240, 5, vg);
            mrect(0, CD_BOARD_Y, 5, CD_BOARD_H, vg);
            mrect(235, CD_BOARD_Y, 5, CD_BOARD_H, vg);
            spr_paint(cast_px, EO_CASTP(CD_RACCOON, 0u), EO_CAST_W, EO_CAST_H, 8 + tw, 120 - tw, 1, 3);
            if ((now / 260u) & 1u)       /* one eye twitching */
                mrect(8 + 20 + tw, 120 + 6 - tw, 2, 1, EO_RGB(255, 255, 255));
        } else if (cd.ph == CD_TITLE || cd.ph == CD_NEXT || cd.ph == CD_UP || cd.ph == CD_DONE)
            spr_paint(cast_px, EO_CASTP(CD_RACCOON, cd.ph == CD_UP ? 1u : 0u), EO_CAST_W, EO_CAST_H, cd.ph == CD_DONE ? 2 : 140, 100, 2, 3);
        else
            spr_paint(cast_px, EO_CASTP(CD_RACCOON, cd.ph == CD_SOLVED ? 1u : 0u), EO_CAST_W, EO_CAST_H, 2, 102, 2, 3);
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
        const char *h = cd.ph == CD_TITLE ? "PLAY: OPEN A CASE   K1: LEVEL" : cd.ph == CD_PIN ? "PLAY: HEAR IT AGAIN" : cd.ph == CD_BRIEF ? "ANY KEY: LISTEN" :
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
    static const char *const *const SETS[] = {CD_L_HELLO, CD_L_BACK, CD_L_OPEN, CD_L_SOLVED, CD_L_LISTEN, CD_L_PINNOW, CD_L_REVEAL, CD_L_AGAIN, CD_L_PIN, CD_L_YES,
                                                CD_L_WRONG, CD_L_TEACH, CD_L_UP, CD_L_MINOR, CD_L_SHIFT, CD_L_ASIDE1, CD_L_ASIDE2, CD_L_ASIDE3, CD_L_DONE};
    static const uint8_t NS[] = {CD_NL(CD_L_HELLO), CD_NL(CD_L_BACK), CD_CASES, CD_CASES, CD_NL(CD_L_LISTEN), 1, 1, 1, CR_N, CD_NL(CD_L_YES), CD_NL(CD_L_WRONG), 3,
                                 CD_NL(CD_L_UP), 1, 1, CD_NL(CD_L_ASIDE1), CD_NL(CD_L_ASIDE2), CD_NL(CD_L_ASIDE3), 1};
    uint32_t a, b, c;
    int32_t mx = 0;
    for (a = 0; a < sizeof NS; a++)
        for (b = 0; b < NS[a]; b++)
            for (c = 0; c < CD_CASES; c++) {   /* every case's names and photo filled in */
                int32_t h;
                cd.p.cs = (uint8_t)c;
                cd_say(SETS[a][b], cd_card_name(c, CR_IV), 12);
                h = cd_rich(6, 0, 228, cd.line, 0);
                if (h > mx)
                    mx = h;
            }
    cd.fx = CDX_NONE;
    return mx;
}
