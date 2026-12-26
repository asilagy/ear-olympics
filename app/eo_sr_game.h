/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 asilagy */
/* Scale Racer: the snail's game (THE SWIFT). Included into app.c (one unity build) after Tweet Sheet, before the select's
 * "go". Scale and mode recognition. You are his co-driver: the root sounds, he calls where the road goes before he has
 * heard a note of it, then he races up the scale (glacially) over the root, held underneath. You pick the road from two to
 * four signs on the keys F4 G4 A4 B4. Every scale is a place with a feel: major is Sunny Beach, minor Gloomy Woods, and so
 * on. Right: he arrives and swears he always meant to (or is smug that he called it). Wrong: a honk and a skid, he drives
 * proudly to the place YOU picked, then the action replay plays the real road and then yours, from the same root (every
 * mistake plays the right answer). The levels and the rounds: eo_scaleracer.h. The dialogue sheet:
 * docs/SCALE-RACER-LINES.md (all lines are drafts).
 * The snail. His rule (draft): everything was always going to happen the way it did, and he knew. He calls every result in
 * advance, and when the call is wrong he retells the past so that it was right. He never changes, and he is often right. */
#include "eo_scaleracer.h"

enum { SR_TITLE, SR_MEMO, SR_RUN, SR_PICK, SR_ARRIVE, SR_WRONG, SR_AFTER, SR_UP, SR_DONE };
#define SR_TOP set.gx[1]                 /* the saved progress: levels passed (0 to 8), in the newer games' bytes of the settings record */
#define SR_SNAIL 9u                      /* his picture in the cast (app/res/eo_cast.h) */
#define SR_SEG_MS 1500u                  /* a line stays this long, plus a little for each letter (he talks fast; you read at your speed) */
#define SR_TYPE_MS 9u                    /* his words come out this fast, a letter each */
#define SR_IDLE_MS 12000u                /* at the fork this long without a key: one line, once a round */
#define SR_ROOT_MS 700u                  /* the root alone, then a breath, then the run */
#define SR_GAP_MS 250u
#define SR_NOTE_MS 300u                  /* a note of the run; a turbo run's; the slow replay's */
#define SR_TURBO_MS 105u
#define SR_SLOW_MS 560u
static const uint8_t SR_OPT_KEY[SR_MAX_OPT] = {12, 14, 16, 18};   /* the signs' keys: F4 G4 A4 B4 (the same answer keys as the raccoon's lineup) */
static const char *const SR_OPT_NAME[SR_MAX_OPT] = {"F", "G", "A", "B"};
/* each road: its name on the sign, its place (on the sign and in his lines), and how the place looks */
static const char *const SR_NAME[SC_N] = {"MAJOR", "MINOR", "MAJ PENT", "MIN PENT", "HARMONIC", "MELODIC", "DORIAN", "MIXO", "PHRYGIAN", "LYDIAN", "LOCRIAN"};
static const char *const SR_PLACE[SC_N] = {"Sunny Beach", "Gloomy Woods", "Campfire", "Blues Bar", "Vampire Castle", "Spy HQ", "Funk Diner", "Roadhouse", "Desert Canyon", "Outer Space", "Broken Bridge"};
static const char *const SR_SIGN[SC_N] = {"BEACH", "WOODS", "CAMPFIRE", "BLUES BAR", "CASTLE", "SPY HQ", "DINER", "ROADHOUSE", "CANYON", "SPACE", "BRIDGE"};
enum { SE_SUN, SE_RAIN, SE_FIRE, SE_NEON, SE_CASTLE, SE_BEAM, SE_MESA, SE_STARS, SE_GAP, SE_TRACK };
static const struct { uint8_t sr, sg, sb, gr, gg, gb, em; } SR_LOOK[SC_N + 1] = {   /* sky, ground, what stands there */
    {110, 182, 240, 232, 204, 136, SE_SUN},      /* Sunny Beach */
    {62, 70, 90, 38, 66, 44, SE_RAIN},           /* Gloomy Woods */
    {26, 28, 60, 58, 72, 40, SE_FIRE},           /* Campfire */
    {26, 34, 86, 46, 36, 48, SE_NEON},           /* Blues Bar */
    {54, 22, 66, 28, 26, 32, SE_CASTLE},         /* Vampire Castle */
    {16, 36, 46, 56, 58, 66, SE_BEAM},           /* Spy HQ */
    {86, 186, 186, 200, 60, 60, SE_NEON},        /* Funk Diner */
    {232, 122, 62, 86, 58, 38, SE_NEON},         /* Roadhouse */
    {232, 140, 74, 172, 82, 40, SE_MESA},        /* Desert Canyon */
    {8, 8, 26, 70, 70, 80, SE_STARS},            /* Outer Space */
    {112, 112, 124, 40, 46, 60, SE_GAP},         /* Broken Bridge */
    {80, 128, 190, 70, 140, 70, SE_TRACK},       /* (the race: on the way, no place yet) */
};
#define SR_NOWHERE SC_N

static PLAT_POOL struct {
    sr_round_t r;
    uint8_t ph, lvl, num, prog, pick, call, visits, said_n, card, turbo, slow, idle_said, last_sc, sq_n, rounds_n;
    uint8_t gl, gl_n, gl_said, last_turbo, memo_i, memo_n, played, demo[3];   /* the glacier's half laps (this level); its visits (kept); the memo's demos */
    uint8_t last_line[16];               /* per line set: the last one said, so none repeats back to back */
    uint16_t b1, b2, run_at;             /* the wrong turn's action replay: where the real road and yours start; where a run starts after the root */
    uint32_t t0, seg_t0, key_t0;
    const char *rest;                    /* what follows the segment showing ('|' between segments), 0 when none */
    char buf[112];                       /* the segment showing, with the places filled in */
} sr;
static uint8_t sr_force;                 /* test hooks: bit 0 the next round is a turbo lap, bit 1 a backward one, bit 2 his call is right, bit 3 wrong, bit 4 no quiet card */

/* ---- his lines (DRAFTS, for Andrew to shape). S: the snail; G: the glacier (it only creaks). '|' passes to the next
 * segment. Filled in: '@' his call's place, '%' the real road's place, '!' the place you picked, '#' the level. The IDs
 * are in docs/SCALE-RACER-LINES.md. */
static const char *const SR_L_HELLO = "S:Snail. THE Swift. I drive, you co-drive. The root plays, I race up a scale, you tell me which road we took.|S:I'll already know. I always know. Helmet on.";
static const char *const SR_L_FIRST = "S:First the root. Then I race. Then you pick the road on the lit keys. Bright is Beach. Moody is Woods. Go go go.";
static const char *const SR_L_BACK[] = {
    "S:You're back. I knew. I saw it coming last week. Helmet on.",
    "S:Again? Great. I already won this one. We just have to play it.",
    "S:Coffee's hot. Engine's hot. Let's go. Fast. Slowly. Fast.",
};
static const char *const SR_L_CALL[] = {   /* his call, before the run: '@' */
    "S:@. Calling it now. I'm basically already there.",
    "S:This one's @. I can feel it in my shell.",
    "S:@. Don't even listen. Okay, listen. But it's @.",
    "S:I've seen how this one ends. @. Go go go.",
    "S:@! Written in the stars. In my handwriting.",
    "S:@. Ninety-nine percent sure. A hundred and ten.",
};
static const char *const SR_L_SMUG[] = {   /* right, and he called it */
    "S:Told you. I'm never wrong. I'm just early.",
    "S:Called it. I call everything. Some of it even happens.",
    "S:%. Where I said. Fastest snail alive. Officially. I made it official.",
    "S:Of course. I got here yesterday. I waited for you.",
};
static const char *const SR_L_RETCON[] = {   /* right, and he called something else */
    "S:%! Exactly where I was going. I said @? I meant %. Basically the same word.",
    "S:%. Yes. Planned. All of it. Even the bit where I said @.",
    "S:See, @ was a decoy. For the glacier. We were always going to %.",
    "S:%! Never doubted it. I'll deny I said @. Already denying it.",
};
static const char *const SR_L_WRONG_HE[] = {   /* you picked wrong; he had called it */
    "S:! it is. You're the co-driver. Wheee.|S:Hmm. That was %. I said %. I'm usually right. I'm just slow at being right.",
    "S:Turning for !. Hold my coffee.|S:Wrong road. I knew it would be. It was %. Destiny's very patient with you.",
    "S:! it is. I trust you. Mostly.|S:It was %, like I said. It's fine. I'll be right again in a minute.",
};
static const char *const SR_L_WRONG_SAME[] = {   /* you picked wrong, and it was his call too */
    "S:!! We agree! Great minds.|S:...Same wrong road. Together. As foretold. It was %.",
    "S:!! I said that too!|S:We were both wrong. So it was meant to be wrong. It was %.",
};
static const char *const SR_L_WRONG_BOTH[] = {   /* you picked wrong, and he had called another wrong one */
    "S:!? Bold. I said @. We're both lost.|S:It was %. Nobody said %. Let's never speak of this. Fast.",
    "S:Off to !. I said @.|S:It was %. Two wrong places. Very fast, though.",
};
static const char *const SR_L_TURBO[] = {
    "S:Sip. Okay. TURBO LAP. Don't blink. PLAY plays it at snail speed.",
    "S:Double espresso. Hold on to your ears. PLAY slows it down after.",
    "S:Coffee. More coffee. I can hear colours. Turbo!",
};
static const char *const SR_L_BACKWARD[] = {
    "S:Backwards lap! Faster this way. Nobody tells you that. Same road. Listen.",
    "S:Reversing. On purpose. The road doesn't care which way you drive it.",
};
/* the glacier: his rival, now and then (from level 2). It creaks. It gets warmer each time. Kept per power-on. */
static const char *const SR_L_GLACIER[] = {
    "S:See that? The glacier. My rival. Second slowest thing alive.|G:*creeeak*|S:I'm the first. First fastest.",
    "G:*creak*|S:It's trash-talking me. In glacier.",
    "S:The glacier's been training. It's two centimetres closer. I can tell.|G:*crrk*",
    "S:Some say the glacier is slow. Some say I'm slow. Nobody says it to my face. I'm not there long enough.",
    "G:*creeeeak*|S:I know, buddy. I know. Me too.",
    "S:The glacier and I go way back. Ten thousand years. Feels like a week.",
};
static const char *const SR_L_GL_AHEAD[] = {
    "S:The glacier's ahead. Tactically. I'm letting it get tired.",
    "S:It's drafting me. Classic glacier.",
};
static const char *const SR_L_GL_WON = "S:The glacier finished first. It won't tell anyone. It can't talk. I'm still going.";
static const char *const SR_L_IDLE[] = {
    "S:Take your time. I did. I still am.",
    "S:No rush. I'm extremely fast at waiting.",
    "S:PLAY plays it again. At my real speed. Shh.",
};
static const char *const SR_L_UP[] = {
    "S:Level #! Saw that coming. I've already seen level #. It's nice.",
    "S:Level #. A new record. Mine. I set all of them.",
    "S:Level #! Pit stop. Coffee. No time. Go.",
};
/* before a level that brings new roads: his card, and a test drive of each new one */
static const struct { uint8_t lvl; const char *line; } SR_MEMO_L[] = {
    {1, "S:Two roads. Major goes to Sunny Beach: bright. Minor goes to Gloomy Woods: moody. Test drive. Listen."},
    {2, "S:New road: the major pentatonic. Campfire. Five notes, no sharp corners."},
    {3, "S:New road: the minor pentatonic. The Blues Bar. Five notes, a bit sad, very cool. Like me."},
    {4, "S:Harmonic minor: Vampire Castle, the big spooky jump at the top. Melodic minor: Spy HQ, moody start, bright finish.|S:And some laps go backwards now. On purpose."},
    {5, "S:Same notes as major, new homes. Dorian: the Funk Diner, minor with a bright sixth. Mixolydian: the Roadhouse, major with a flat seventh."},
    {6, "S:Phrygian: Desert Canyon, dark half step right away. Lydian: Outer Space, a floaty sharp fourth.|S:Locrian: the Broken Bridge. No solid home. Don't park on it."},
    {7, "S:Every road now, and every lap comes back down. Round trips. I do round trips all the time. Fast. Slowly. Fast."},
    {8, "S:Last level. No straight runs. Licks. The road twists. You'll hear it anyway."},
};
/* the quiet ones: after a right answer at `at` laps into level `lvl`, in place of the usual line (his theme, never named) */
#define SR_NOCARD 0xFFu
static const struct { uint8_t lvl, at; const char *line; } SR_CARD[] = {
    {2, 3, "S:People ask if I'm fast or if everything else is slow. Same answer either way."},
    {4, 3, "S:Every race I ever ran, I knew how it ended. I still ran it. That's the fun part."},
    {6, 3, "S:The road's already there. Every note, already there. The only thing anybody picks is where home is.|S:You picked well. Mostly."},
    {8, 4, "S:I've already arrived. You're just catching up. Take your time."},
};
static const char *const SR_L_DONE = "S:All eight levels. I knew on day one. You didn't. I did.|S:Same time next year? I'll already be here.";
#define SR_NL(a) (sizeof(a) / sizeof(a[0]))
enum { SL_BACK, SL_CALL, SL_SMUG, SL_RETCON, SL_WHE, SL_WSAME, SL_WBOTH, SL_TURBO, SL_BACKWARD, SL_GAHEAD, SL_IDLE, SL_UP };

static void sr_cat(uint32_t *n, const char *s)
{
    while (*s && *n < sizeof sr.buf - 2u)
        sr.buf[(*n)++] = *s++;
}
static void sr_seg_set(const char *s)    /* show one segment (places and the level filled in); remember what follows */
{
    uint32_t i, n = 0;
    for (i = 0; s[i] && s[i] != '|'; i++) {
        char c = s[i];
        if (c == '@')
            sr_cat(&n, SR_PLACE[sr.r.opt[sr.call]]);
        else if (c == '%')
            sr_cat(&n, SR_PLACE[sr.r.sc]);
        else if (c == '!')
            sr_cat(&n, SR_PLACE[sr.r.opt[sr.pick < SR_MAX_OPT ? sr.pick : 0u]]);
        else if (c == '#') {
            if (sr.num >= 10u && n < sizeof sr.buf - 2u)
                sr.buf[n++] = (char)('0' + sr.num / 10u);
            if (n < sizeof sr.buf - 2u)
                sr.buf[n++] = (char)('0' + sr.num % 10u);
        } else if (n < sizeof sr.buf - 2u)
            sr.buf[n++] = c;
    }
    sr.buf[n] = 0;
    sr.rest = s[i] == '|' ? s + i + 1 : 0;
    sr.seg_t0 = plat_ms();
    sr.said_n++;
    ui.redraw = 1;
}
static void sr_say(const char *s) { sr.num = sr.lvl; sr_seg_set(s); }
static const char *sr_pickl(uint32_t set_ix, const char *const *l, uint32_t n)   /* one of the set, not the one said last */
{
    uint32_t i = n > 1u ? eo_rng(&eo_seed) % n : 0u;
    if (n > 1u && i == sr.last_line[set_ix])
        i = (i + 1u) % n;
    sr.last_line[set_ix] = (uint8_t)i;
    return l[i];
}
static uint32_t sr_seg_ms(void) { return SR_SEG_MS + eo_strlen(sr.buf) * 28u; }

static uint32_t sr_open(void)            /* the highest level you may pick */
{
    uint32_t top = SR_TOP;
    if (set.pad & 1u)
        return SR_LEVELS;
    return top + 1u > SR_LEVELS ? SR_LEVELS : top + 1u;
}

static uint32_t sr_root_key(void) { return SR_KEY_C4 + sr.r.root; }

static void sr_start_seq(uint32_t n, uint32_t end)
{
    seq_on = 0;
    seq_n = n;
    seq_end = end;
    sr.sq_n = (uint8_t)n;
    eo_seq_start(0, 0);
    sr.played = 1;
}
static void sr_drone(int on) { eo_drone_set(on ? KEY_NOTE0 + (int32_t)sr_root_key() - 12 : -1, on ? 0.45f : 0.0f); }

/* a run of scale `sc` from the round's root: the notes of the round (sc == the road) or a plain run up and down (another
 * scale, in the action replay). The root first, softly. Returns the time after it. */
static uint32_t sr_run(uint32_t *i, uint32_t at, uint32_t sc, uint32_t u, uint32_t root_first)
{
    uint32_t k, n;
    uint8_t notes[SR_MAX_NOTES];
    if (sc == sr.r.sc) {
        n = sr.r.n;
        for (k = 0; k < n; k++)
            notes[k] = sr.r.note[k];
    } else {                             /* yours: the same shape as the road's, in your scale (up, backward, or up and down) */
        sr_round_t t;
        uint32_t rng = 1u, shape = sr_level(sr.lvl)->shape;
        sr_notes(sc, shape == SRS_LICK ? SRS_UPDOWN : shape, sr.r.down, &rng, &t);
        n = t.n;
        for (k = 0; k < n; k++)
            notes[k] = t.note[k];
    }
    if (root_first) {
        mv_sfx(*i, at, 500, sr_root_key(), V_TRI);
        (*i)++;
        at += 500u + SR_GAP_MS;
    }
    for (k = 0; k < n; k++) {
        uint32_t len = k + 1u == n ? u * 2u : u * 9u / 10u;
        mv_sfx(*i, at, len, sr_root_key() + notes[k], V_EPIANO);
        (*i)++;
        at += u;
    }
    return at + u;
}

static uint32_t sr_note_ms(void) { return sr.turbo && !sr.slow ? SR_TURBO_MS : sr.slow ? SR_SLOW_MS : eo_spd(SR_NOTE_MS); }

static void sr_play(uint32_t slow)       /* the round: the root alone, a breath, the run over the root held underneath */
{
    uint32_t i = 0, at;
    sr.slow = (uint8_t)slow;
    mv_sfx(i++, 0, SR_ROOT_MS, sr_root_key(), V_TRI);
    sr.run_at = (uint16_t)(SR_ROOT_MS + SR_GAP_MS);
    at = sr_run(&i, sr.run_at, sr.r.sc, sr_note_ms(), 0);
    sr_start_seq(i, at);
    sr_drone(1);
    sr.ph = SR_RUN;
    sr.t0 = plat_ms();
    ui.redraw = 1;
}

static void sr_round(void)
{
    uint32_t first = sr.rounds_n == 0u, down;
    const sr_level_t *lv = sr_level(sr.lvl);
    eo_seed_once();
    down = (sr_force & 2u) || (lv->shape == SRS_UPREV && !first && eo_rng(&eo_seed) % 4u == 0u);
    sr_make(sr.lvl, &eo_seed, sr.last_sc, down, &sr.r);
    sr.last_sc = sr.r.sc;
    sr.pick = 0xFFu;
    sr.idle_said = 0;
    sr.card = SR_NOCARD;
    /* his call: he names the road before he hears it. Right about two times in five (with two signs, a coin) */
    if (sr_force & 4u)
        sr.call = sr.r.ans;
    else if ((sr_force & 8u) || eo_rng(&eo_seed) % 5u >= 2u) {
        sr.call = (uint8_t)((sr.r.ans + 1u + eo_rng(&eo_seed) % (sr.r.nopt - 1u)) % sr.r.nopt);
    } else
        sr.call = sr.r.ans;
    /* a turbo lap: from level 2, about one in four, never a level's first round, never two in a row */
    sr.turbo = (uint8_t)((sr_force & 1u) || (sr.lvl >= 2u && !first && !sr.last_turbo && eo_rng(&eo_seed) % 4u == 0u));
    sr.last_turbo = sr.turbo;
    if (sr.lvl == 1u && sr.prog == 0u && first && sr.visits <= 1u)
        sr_say(SR_L_FIRST);
    else if (sr.turbo)
        sr_say(sr_pickl(SL_TURBO, SR_L_TURBO, SR_NL(SR_L_TURBO)));
    else if (sr.r.down)
        sr_say(sr_pickl(SL_BACKWARD, SR_L_BACKWARD, SR_NL(SR_L_BACKWARD)));
    else if (sr.lvl >= 2u && sr.rounds_n % 4u == 3u) {   /* the glacier drops by */
        sr_say(SR_L_GLACIER[sr.gl_n < SR_NL(SR_L_GLACIER) ? sr.gl_n : 3u + sr.gl_n % (SR_NL(SR_L_GLACIER) - 3u)]);
        sr.gl_n = (uint8_t)(sr.gl_n < 250u ? sr.gl_n + 1u : 250u);
    } else
        sr_say(sr_pickl(SL_CALL, SR_L_CALL, SR_NL(SR_L_CALL)));
    sr_force &= 16u;
    sr.rounds_n++;
    sr_play(0);
    app_say("HIS CALL", SR_NAME[sr.r.opt[sr.call]]);
}

static void sr_title(void)
{
    sr.ph = SR_TITLE;
    sr.played = 0;
    sr_drone(0);
    if (sr.visits <= 1u)
        sr_say(SR_L_HELLO);
    else
        sr_say(sr_pickl(SL_BACK, SR_L_BACK, SR_NL(SR_L_BACK)));
}

static void sr_enter(void)
{
    uint32_t v = sr.visits, gn = sr.gl_n, k;
    for (k = 0; k < sizeof sr; k++)
        ((uint8_t *)&sr)[k] = 0;
    sr.gl_n = (uint8_t)gn;
    for (k = 0; k < sizeof sr.last_line; k++)
        sr.last_line[k] = 0xFFu;
    sr.card = SR_NOCARD;
    sr.last_sc = 0xFFu;
    sr.pick = 0xFFu;
    sr.visits = (uint8_t)(v < 99u ? v + 1u : v);
    if (SR_TOP > SR_LEVELS) {            /* not a real record */
        SR_TOP = 0;
        set_dirty = 1;
    }
    sr.lvl = (uint8_t)sr_open();
    ui.state = ST_SR;
    ui.text = TX_READY;
    sr_title();
    app_say("SCALE RACER", "");
}

static void sr_end(void)
{
    seq_on = 0;
    seq_lit = 0;
    voice_note = -1;
    sr.played = 0;
    sr_drone(0);
    if (set_dirty && !bu_held)
        store_now();
    sel_enter();
    sel_cur = (uint8_t)(SEL_N - 1u);     /* back on his page of the select (the last) */
}

static void sr_level_step(int32_t d)     /* K1 on the title: the level, among the open ones */
{
    int32_t l = clamp((int32_t)sr.lvl + d, 1, (int32_t)sr_open());
    if (sr.ph != SR_TITLE || l == (int32_t)sr.lvl)
        return;
    sr.lvl = (uint8_t)l;
    sr.prog = 0;
    ui.redraw = 1;
}

static void sr_demo_next(void)           /* the memo's test drive: the next new road, up from C4, over its root */
{
    uint32_t i = 0, at;
    if (sr.memo_i >= sr.memo_n) {
        sr_drone(0);
        return;
    }
    sr.r.sc = sr.demo[sr.memo_i];
    sr.r.root = 0;
    sr.r.down = 0;
    sr_notes(sr.r.sc, SRS_UP, 0, &eo_seed, &sr.r);
    at = sr_run(&i, 0, sr.r.sc, eo_spd(SR_NOTE_MS), 1);
    sr_start_seq(i, at);
    sr_drone(1);
    sr.memo_i++;
    ui.redraw = 1;
}

static void sr_begin_level(void)         /* a level that brings new roads: his card and a test drive of each first */
{
    uint32_t i;
    const sr_level_t *lv = sr_level(sr.lvl);
    sr.prog = 0;
    sr.gl = 0;
    sr.gl_said = 0;
    sr.rounds_n = 0;
    for (i = 0; i < SR_NL(SR_MEMO_L); i++)
        if (SR_MEMO_L[i].lvl == sr.lvl) {
            uint32_t m = lv->fresh, k = 0;
            while (m && k < 3u) {
                sr.demo[k++] = (uint8_t)sr_nth(m, 0);
                m &= m - 1u;
            }
            sr.memo_n = (uint8_t)k;
            sr.memo_i = 0;
            sr.ph = SR_MEMO;
            sr_say(SR_MEMO_L[i].line);
            sr_demo_next();
            return;
        }
    sr_round();
}

static void sr_jingle(uint32_t sc)       /* he arrives: the road's own chord, up, and its root on top */
{
    uint32_t i = 0;
    uint8_t t[3];
    sr_triad(sc, t);
    mv_sfx(i++, 0, 150, sr_root_key() + t[0], V_EPIANO);
    mv_sfx(i++, 150, 150, sr_root_key() + t[1], V_EPIANO);
    mv_sfx(i++, 300, 150, sr_root_key() + t[2], V_EPIANO);
    mv_sfx(i++, 450, 600, sr_root_key() + 12u, V_EPIANO);
    sr_start_seq(i, 1100);
}

static void sr_glacier_step(int talk)    /* every round, the glacier moves half a lap. If it passes him, or finishes first, he has an explanation (after a wrong turn) */
{
    uint32_t laps = sr_level(sr.lvl)->rounds;
    sr.gl++;
    if (!talk)
        return;
    if (sr.gl >= 2u * laps && sr.prog < laps && !(sr.gl_said & 2u)) {
        sr.gl_said |= 2u;
        sr_say(SR_L_GL_WON);
    } else if (sr.gl > 2u * sr.prog + 1u && !(sr.gl_said & 1u) && sr.gl < 2u * laps) {
        sr.gl_said |= 1u;
        sr_say(sr_pickl(SL_GAHEAD, SR_L_GL_AHEAD, SR_NL(SR_L_GL_AHEAD)));
    }
}

static void sr_choose(uint32_t o)        /* a sign: the road you say it was */
{
    uint32_t i = 0, c;
    seq_on = 0;
    sr_drone(0);
    sr.pick = (uint8_t)o;
    sr.t0 = plat_ms();
    if (o == sr.r.ans) {                 /* he arrives where you said, and it is where the road went */
        sr.ph = SR_ARRIVE;
        sr.prog++;
        sr_jingle(sr.r.sc);
        sr.card = SR_NOCARD;
        if (!(sr_force & 16u))
            for (c = 0; c < SR_NL(SR_CARD); c++)
                if (SR_CARD[c].lvl == sr.lvl && SR_CARD[c].at == sr.prog) {
                    sr.card = (uint8_t)c;
                    sr_say(SR_CARD[c].line);
                    break;
                }
        if (sr.card == SR_NOCARD) {
            if (sr.call == sr.r.ans)
                sr_say(sr_pickl(SL_SMUG, SR_L_SMUG, SR_NL(SR_L_SMUG)));
            else
                sr_say(sr_pickl(SL_RETCON, SR_L_RETCON, SR_NL(SR_L_RETCON)));
        }
        sr_glacier_step(0);
        app_say("ARRIVED", SR_NAME[sr.r.sc]);
        return;
    }
    /* the wrong turn: a skid and a honk, he drives proudly to YOUR place, then the action replay: the real road, then yours */
    {
        static const uint8_t SKID[5] = {26, 25, 23, 22, 20};
        uint32_t k, at, u = eo_spd(SR_NOTE_MS);
        for (k = 0; k < 5u; k++)
            mv_sfx(i++, k * 45u, 45, SKID[k], V_SQUARE);
        mv_sfx(i++, 330, 130, 17, V_SQUARE);   /* honk honk */
        mv_sfx(i++, 520, 220, 17, V_SQUARE);
        at = 2200u;
        sr.b1 = (uint16_t)at;
        at = sr_run(&i, at, sr.r.sc, u, 1);
        sr.b2 = (uint16_t)(at + 300u);
        at = sr_run(&i, at + 300u, sr.r.opt[o], u, 1);
        sr_start_seq(i, at);
    }
    sr.ph = SR_WRONG;
    if (sr.call == sr.r.ans)
        sr_say(sr_pickl(SL_WHE, SR_L_WRONG_HE, SR_NL(SR_L_WRONG_HE)));
    else if (sr.call == o)
        sr_say(sr_pickl(SL_WSAME, SR_L_WRONG_SAME, SR_NL(SR_L_WRONG_SAME)));
    else
        sr_say(sr_pickl(SL_WBOTH, SR_L_WRONG_BOTH, SR_NL(SR_L_WRONG_BOTH)));
    app_say("WRONG TURN", SR_NAME[sr.r.sc]);
}

static void sr_after(void)               /* the line is done: the next round, or the level is passed */
{
    if (sr.prog >= sr_level(sr.lvl)->rounds) {
        if (SR_TOP < sr.lvl) {           /* a level passed is kept, now, in the quiet */
            SR_TOP = sr.lvl;
            set_dirty = 1;
            store_now();
        }
        if (sr.lvl >= SR_LEVELS) {
            sr.ph = SR_DONE;
            sr_say(SR_L_DONE);
            app_say("ALL LEVELS", "COMPLETE");
        } else {                         /* a victory lap: major, at full turbo, and the chord */
            uint32_t i = 0, k;
            sr.ph = SR_UP;
            for (k = 0; k < 7u; k++)
                mv_sfx(i++, k * 70u, 65, 12u + SR_DEG[SC_MAJ][k], V_SQUARE);
            mv_sfx(i++, 520, 120, 12, V_EPIANO);
            mv_sfx(i++, 640, 120, 16, V_EPIANO);
            mv_sfx(i++, 760, 600, 19, V_EPIANO);
            sr_start_seq(i, 1400);
            sr.num = (uint8_t)(sr.lvl + 1u);   /* ('#' is the new level) */
            sr_seg_set(sr_pickl(SL_UP, SR_L_UP, SR_NL(SR_L_UP)));
            app_say("LEVEL UP", "");
        }
        return;
    }
    sr_round();
}

static void sr_press(uint32_t new_keys, uint32_t new_btn)
{
    uint32_t o;
    if (new_btn & (1u << B_HOME)) {
        sr_end();
        return;
    }
    switch (sr.ph) {
    case SR_TITLE:
        if (new_btn & (1u << B_PLAY))
            sr_begin_level();
        return;
    case SR_MEMO:
        if ((new_btn & (1u << B_PLAY)) || (new_keys && sr.memo_i >= sr.memo_n && !seq_on))
            sr_round();
        return;
    case SR_RUN:
        return;                          /* (listening) */
    case SR_PICK:
        if (new_btn & (1u << B_PLAY)) {  /* again, at snail speed (the real one) */
            sr_play(1);
            return;
        }
        for (o = 0; o < sr.r.nopt; o++)
            if (new_keys & (1u << SR_OPT_KEY[o])) {
                sr_choose(o);
                return;
            }
        return;
    case SR_ARRIVE:
    case SR_AFTER:
        if (new_keys || (new_btn & (1u << B_PLAY))) {
            if (sr.rest)
                sr_seg_set(sr.rest);     /* he has more to say */
            else if (sr.ph == SR_AFTER || !seq_on)
                sr_after();
        }
        return;
    case SR_WRONG:
        return;                          /* (the replay: listen to both) */
    case SR_UP:
        if (!seq_on && (new_btn & (1u << B_PLAY))) {
            sr.lvl++;
            sr_begin_level();
        }
        return;
    case SR_DONE:
        if (new_btn & (1u << B_PLAY))
            sr_title();
        return;
    }
}

static int32_t sr_sounding(void)         /* the sequenced note sounding now (-1: none) */
{
    uint32_t i, p = seq_pos;
    if (!seq_on)
        return -1;
    for (i = 0; i < sr.sq_n; i++)
        if (p >= seq_at[i] && p < (uint32_t)seq_at[i] + seq_len[i])
            return (int32_t)i;
    return -1;
}

static uint32_t sr_wrong_part(void)      /* the wrong turn: 0 the skid and his line, 1 the real road, 2 yours, 3 over */
{
    if (sr.ph == SR_AFTER)
        return 3;
    if (sr.ph != SR_WRONG || !seq_on)
        return 0;
    return seq_pos >= sr.b2 ? 2u : seq_pos >= sr.b1 ? 1u : 0u;
}

static void sr_tick(uint32_t now)
{
    static int32_t last_s = -2;
    static uint32_t last_part = 9u;
    int32_t s = sr_sounding();
    uint32_t part = sr_wrong_part();
    if (s != last_s || part != last_part) {
        last_s = s;
        last_part = part;
        ui.redraw = 1;
    }
    if (sr.played && !seq_on) {          /* a sequence is over */
        sr.played = 0;
        if (sr.ph == SR_RUN) {
            sr_drone(0);
            sr.ph = SR_PICK;
            sr.key_t0 = now;
            if (!sr.slow)
                app_say("WHICH ROAD", "");
        } else if (sr.ph == SR_MEMO)
            sr_demo_next();
        else if (sr.ph == SR_WRONG) {
            sr.ph = SR_AFTER;
            sr.t0 = now;
            if (!sr.rest)
                sr_glacier_step(1);
            else
                sr.gl++;
        }
        ui.redraw = 1;
    }
    if (sr.rest && now - sr.seg_t0 >= sr_seg_ms())
        sr_seg_set(sr.rest);             /* he goes on (while you listen, too) */
    if (sr.ph == SR_ARRIVE && !sr.rest && !seq_on && now - sr.seg_t0 >= sr_seg_ms() + 600u)
        sr_after();
    if (sr.ph == SR_PICK && !sr.idle_said && !seq_on && now - sr.key_t0 >= SR_IDLE_MS) {
        sr.idle_said = 1;
        sr_say(sr_pickl(SL_IDLE, SR_L_IDLE, SR_NL(SR_L_IDLE)));
    }
    {                                    /* his words come out fast; he jitters while he races; the wrong turn skids */
        static uint32_t last_f;
        uint32_t typing = now - sr.seg_t0 < eo_strlen(sr.buf) * SR_TYPE_MS + 40u;
        if ((typing || sr.ph == SR_RUN || (sr.ph == SR_WRONG && seq_pos < sr.b1)) && now / 40u != last_f) {
            last_f = now / 40u;
            ui.redraw = 1;
        }
    }
}

static void sr_key_levels(uint32_t *bright, uint32_t *mid, uint32_t *dim)
{
    int32_t s = sr_sounding();
    uint32_t o;
    *bright = ui.keys;
    *mid = 0u;
    *dim = 0u;
    if (s >= 0 && !(sr.ph == SR_WRONG && seq_pos < sr.b1)) {
        if (s == 0 && (sr.ph == SR_RUN || sr.ph == SR_MEMO))
            *mid = 1u << seq_key[s];     /* the root, softer */
        else if (sr.ph != SR_ARRIVE && sr.ph != SR_UP)
            *bright |= 1u << seq_key[s];
    }
    if (sr.ph == SR_PICK) {              /* the signs' keys glow: pick one; his call a little brighter */
        for (o = 0; o < sr.r.nopt; o++)
            *dim |= 1u << SR_OPT_KEY[o];
        *mid |= 1u << SR_OPT_KEY[sr.call];
    }
    if (sr.ph == SR_ARRIVE)
        *bright |= 1u << SR_OPT_KEY[sr.r.ans];
    if (sr.ph == SR_WRONG || sr.ph == SR_AFTER) {
        uint32_t part = sr_wrong_part();
        *mid |= 1u << SR_OPT_KEY[part == 2u && sr.pick < SR_MAX_OPT ? sr.pick : sr.r.ans];
    }
}

/* ---- the screen: the race strip (him and the glacier), the place (sky, ground, what stands there), the road and him on it,
 * the signs at the fork, and his line */
#define SR_RED EO_RGB(220, 70, 70)
#define SR_ICE EO_RGB(190, 230, 250)
static uint32_t sr_where(uint32_t now)   /* which place shows: on the road, at his call's place, the real one, or yours */
{
    uint32_t part;
    (void)now;
    switch (sr.ph) {
    case SR_MEMO:
        return sr.memo_i ? sr.demo[sr.memo_i - 1u] : SR_NOWHERE;
    case SR_ARRIVE:
        return sr.r.sc;
    case SR_WRONG:
    case SR_AFTER:
        part = sr_wrong_part();
        return part == 1u ? sr.r.sc : sr.r.opt[sr.pick < SR_MAX_OPT ? sr.pick : 0u];
    default:
        return SR_NOWHERE;
    }
}
static void sr_place(uint32_t w, uint32_t now)   /* the sky from 36 to 104, the ground to 118, and what stands there */
{
    uint16_t sky = EO_RGB(SR_LOOK[w].sr, SR_LOOK[w].sg, SR_LOOK[w].sb), gnd = EO_RGB(SR_LOOK[w].gr, SR_LOOK[w].gg, SR_LOOK[w].gb);
    int32_t k;
    mrect(0, 36, 240, 68, sky);
    mrect(0, 104, 240, 14, gnd);
    switch (SR_LOOK[w].em) {
    case SE_SUN:                         /* the sun and the sea */
        mdisc(196, 58, 13, EO_RGB(255, 220, 80));
        mrect(0, 96, 240, 8, EO_RGB(60, 140, 210));
        break;
    case SE_RAIN:                        /* dark pines and rain */
        for (k = 0; k < 6; k++) {
            int32_t x = 120 + k * 22, r;
            for (r = 0; r < 26; r++)
                mrect(x - r / 3, 78 + r, 2 * (r / 3) + 1, 1, EO_RGB(22, 44, 30));
        }
        for (k = 0; k < 30; k++) {
            int32_t x = (k * 37 + (int32_t)(now / 30u)) % 240, y = 40 + (k * 23 + (int32_t)(now / 9u)) % 60;
            mrect(x, y, 1, 4, EO_RGB(150, 160, 190));
        }
        break;
    case SE_FIRE:                        /* a campfire, flickering */
        {
            int32_t f = (int32_t)((now / 120u) & 1u), r;
            for (r = 0; r < 18; r++)
                mrect(186 - (18 - r) / 2 + f * (r & 1), 86 + r, 18 - r + 1, 1, r < 6 ? EO_RGB(255, 220, 90) : EO_RGB(240, 120, 40));
            mrect(176, 103, 22, 3, EO_RGB(100, 60, 30));
            for (k = 0; k < 14; k++)
                mrect((k * 53) % 240, 40 + (k * 29) % 40, 1, 1, C_WHITE);
        }
        break;
    case SE_NEON:                        /* a building with a neon sign: its name */
        {
            const char *t = SR_SIGN[w];
            int32_t tw = text_w(&FONT_S, t), x = 214 - tw, on = (int32_t)((now / 700u) % 5u) != 4;
            uint16_t neon = w == SC_NPENT ? EO_RGB(90, 160, 255) : w == SC_DOR ? EO_RGB(255, 110, 200) : EO_RGB(255, 80, 60);
            mrect(x - 18, 70, tw + 36, 34, EO_RGB(40, 34, 40));
            mrect(x - 6, 52, tw + 12, 1, on ? neon : EO_RGB(70, 60, 70));
            mrect(x - 6, 69, tw + 12, 1, on ? neon : EO_RGB(70, 60, 70));
            mrect(x - 6, 52, 1, 18, on ? neon : EO_RGB(70, 60, 70));
            mrect(x + tw + 5, 52, 1, 18, on ? neon : EO_RGB(70, 60, 70));
            mtext(x, 55, &FONT_S, t, on ? neon : EO_RGB(70, 60, 70));
            mrect(x + tw / 2 - 5, 88, 10, 16, EO_RGB(20, 16, 20));   /* the door */
        }
        break;
    case SE_CASTLE:                      /* a castle on a hill, a big moon */
        mdisc(204, 54, 11, EO_RGB(240, 236, 210));
        mrect(150, 72, 70, 32, EO_RGB(20, 12, 24));
        for (k = 0; k < 4; k++)
            mrect(146 + k * 22, 60, 12, 14, EO_RGB(20, 12, 24));
        mrect(181, 84, 4, 6, EO_RGB(250, 210, 80));
        break;
    case SE_BEAM:                        /* a searchlight sweeping */
        {
            int32_t sx = 60 + (int32_t)((now / 12u) % 240u), r;
            if (sx > 180)
                sx = 360 - sx;
            for (r = 0; r < 60; r++)
                mrect(200 + (sx - 200) * r / 60 - r / 6, 104 - r, r / 3 + 2, 1, EO_RGB(120, 140, 120));
            mrect(170, 76, 60, 28, EO_RGB(36, 40, 48));
        }
        break;
    case SE_MESA:                        /* mesas and a cactus */
        mrect(130, 74, 50, 30, EO_RGB(160, 70, 40));
        mrect(196, 84, 40, 20, EO_RGB(150, 64, 36));
        mrect(110, 86, 3, 18, EO_RGB(60, 120, 60));
        mrect(106, 90, 3, 5, EO_RGB(60, 120, 60));
        mrect(114, 88, 3, 5, EO_RGB(60, 120, 60));
        break;
    case SE_STARS:                       /* stars, a ringed planet */
        for (k = 0; k < 40; k++)
            mrect((k * 61 + 7) % 240, 38 + (k * 37) % 64, 1, 1, (k + (int32_t)(now / 300u)) % 7 ? C_WHITE : EO_RGB(120, 120, 160));
        mdisc(190, 62, 10, EO_RGB(200, 140, 220));
        mrect(172, 62, 36, 1, EO_RGB(240, 220, 160));
        break;
    case SE_GAP:                         /* the bridge, with a piece missing */
        mrect(0, 104, 240, 14, EO_RGB(30, 40, 60));
        mrect(0, 100, 150, 4, EO_RGB(110, 90, 70));
        mrect(184, 100, 56, 4, EO_RGB(110, 90, 70));
        for (k = 0; k < 6; k++)
            mrect(10 + k * 26, 104, 3, 14, EO_RGB(80, 66, 52));
        break;
    default:                             /* the race: grandstand stripes and a finish banner */
        for (k = 0; k < 12; k++)
            mrect(k * 20, 84, 20, 20, (k & 1) ? EO_RGB(200, 200, 210) : EO_RGB(170, 60, 60));
        break;
    }
}
static void sr_strip(void)               /* the race on the level: him (red) and the glacier (ice), lap by lap, to the flag */
{
    uint32_t laps = sr_level(sr.lvl)->rounds, gl = sr.gl > 2u * laps ? 2u * laps : sr.gl, p = sr.prog > laps ? laps : sr.prog;
    int32_t x0 = 8, x1 = 222, k;
    mrect(0, 26, 240, 10, EO_RGB(24, 24, 30));
    mrect(x0, 31, x1 - x0, 1, EO_RGB(80, 80, 90));
    for (k = 0; k < 4; k++)              /* the flag */
        mrect(x1 + (k & 1) * 3, 27 + (k >> 1) * 3, 3, 3, C_WHITE);
    mrect(x0 + (x1 - x0) * (int32_t)gl / (int32_t)(2u * laps) - 3, 28, 7, 6, SR_ICE);
    mrect(x0 + (x1 - x0) * (int32_t)p / (int32_t)laps - 2, 29, 5, 5, SR_RED);
}
static void sr_sign(int32_t x, int32_t y, uint32_t o, uint32_t now)   /* a sign at the fork */
{
    uint32_t sc = sr.r.opt[o], part = sr_wrong_part();
    uint16_t board = EO_RGB(30, 116, 66), edge = C_WHITE;
    int32_t w = 56;
    if ((sr.ph == SR_ARRIVE && o == sr.r.ans) || ((sr.ph == SR_WRONG || sr.ph == SR_AFTER) && o == sr.r.ans && part != 2u))
        edge = EO_RGB(255, 210, 60), board = EO_RGB(40, 150, 80);   /* the real road */
    else if ((sr.ph == SR_WRONG || sr.ph == SR_AFTER) && o == sr.pick)
        board = part == 2u ? EO_RGB(150, 60, 50) : EO_RGB(90, 40, 36);   /* yours */
    else if (sr.ph != SR_PICK && sr.ph != SR_RUN)
        board = EO_RGB(30, 66, 44);
    mrect(x - 1, y - 1, w + 2, 23, edge);
    mrect(x, y, w, 21, board);
    mtext(x + (w - text_w(&FONT_XS, SR_NAME[sc])) / 2, y - 2, &FONT_XS, SR_NAME[sc], C_WHITE);
    mtext(x + (w - text_w(&FONT_T, SR_SIGN[sc])) / 2, y + 8, &FONT_T, SR_SIGN[sc], EO_RGB(200, 230, 200));
    mtext(x + w / 2 - text_w(&FONT_T, SR_OPT_NAME[o]) / 2, y + 20, &FONT_T, SR_OPT_NAME[o], sr.ph == SR_PICK ? C_WHITE : C_GRAY);   /* its key, under it */
    if (o == sr.call && sr.ph != SR_TITLE) {   /* his call: a little red helmet on the sign */
        int32_t hx = x + w - 9, hy = y - 9, r;
        for (r = 0; r < 5; r++)
            mrect(hx - r, hy + r, 2 * r + 4, 1, SR_RED);
        mrect(hx - 4, hy + 5, 12, 2, C_WHITE);
        (void)now;
    }
    if ((sr.ph == SR_WRONG || sr.ph == SR_AFTER) && o == sr.pick) {   /* a skid mark through yours */
        int32_t k;
        for (k = 0; k < 20; k++)
            mrect(x + 18 + k, y + 4 + k, 2, 1, C_BLACK);
    }
}
static void sr_snail(int32_t ox, int32_t oy, uint32_t pose, int32_t num, int32_t den, int flip)
{
    spr_flip = (uint8_t)flip;
    cast_paint(SR_SNAIL, pose, ox, oy, num, den);
    spr_flip = 0;
}
static void sr_says(uint32_t now)        /* his line: typed out at his speed, read at yours */
{
    char t[sizeof sr.buf];
    uint32_t n = (now - sr.seg_t0) / SR_TYPE_MS, i, g = sr.buf[0] == 'G';
    mrect(0, 176, 240, 64, EO_RGB(16, 18, 30));
    mrect(0, 176, 240, 1, g ? SR_ICE : SR_RED);
    if (!sr.buf[0])
        return;
    mtext(10, 179, &FONT_XS, g ? "THE GLACIER" : "THE SWIFT", g ? SR_ICE : SR_RED);
    for (i = 0; i + 2u < sizeof t && sr.buf[i + 2u] && i < n; i++)
        t[i] = sr.buf[i + 2u];
    t[i] = 0;
    pp_wrap(10, 191, 220, &FONT_S, t, C_WHITE, 15, 0);
}

static void sr_scene(uint32_t now)
{
    char lb[8];
    uint32_t o, w = sr_where(now), title = sr.ph == SR_TITLE || sr.ph == SR_UP || sr.ph == SR_DONE;
    mrect(0, 0, 240, 26, C_BLACK);
    mgame(4, &FONT_B, "SCALE RACER", SR_RED);
    lb[0] = 'L'; lb[1] = 'V'; lb[2] = ' '; lb[3] = (char)('0' + sr.lvl); lb[4] = 0;
    mtext(4, 8, &FONT_XS, lb, C_GRAY);
    if (title) {                         /* him, big, at the start line */
        const char *h = sr.ph == SR_TITLE ? "PLAY: START" : sr.ph == SR_UP ? "PLAY: NEXT LEVEL" : "PLAY: AGAIN";
        sr_place(SR_NOWHERE, now);
        mrect(0, 118, 240, 58, EO_RGB(50, 50, 56));
        sr_snail(24, 30 + (int32_t)((now / 90u) & 1u), sr.ph == SR_TITLE ? 0u : 1u, 2, 1, 0);
        mrect(0, 160, 240, 16, C_BLACK);
        mtext(120 - text_w(&FONT_S, h) / 2, 160, &FONT_S, h, C_WHITE);
        if (sr.ph == SR_TITLE)
            mtext(232 - text_w(&FONT_XS, "K1: LEVEL"), 8, &FONT_XS, "K1: LEVEL", C_GRAY);
        sr_says(now);
        return;
    }
    {                                    /* the laps toward the level */
        uint32_t r = sr_level(sr.lvl)->rounds, i;
        for (i = 0; i < r; i++)
            mrect(236 - (int32_t)(r - i) * 6, 10, 4, 6, i < sr.prog ? SR_RED : EO_RGB(60, 64, 80));
    }
    sr_strip();
    sr_place(w, now);
    mrect(0, 118, 240, 24, EO_RGB(50, 50, 56));          /* the road */
    {
        int32_t k, run = sr.ph == SR_RUN && seq_pos >= sr.run_at, sh = run ? (int32_t)(now / (sr.turbo && !sr.slow ? 15u : 40u)) % 24 : 0;
        for (k = -1; k < 11; k++)
            mrect(k * 24 + (sr.r.down ? sh : -sh), 129, 12, 2, EO_RGB(220, 210, 120));
    }
    if (sr.ph == SR_RUN || sr.ph == SR_PICK) {   /* the glacier, racing beside him, at its own speed */
        int32_t gx = 150 + (sr.gl > 11u ? 44 : (int32_t)sr.gl * 4), r;
        for (r = 0; r < 22; r++)
            mrect(gx + (22 - r) / 3, 98 + r, 40 - 2 * ((22 - r) / 3), 1, r < 4 ? C_WHITE : SR_ICE);
        mrect(gx + 13, 106, 3, 3, EO_RGB(40, 60, 90));
        mrect(gx + 24, 106, 3, 3, EO_RGB(40, 60, 90));
        mrect(gx + 15, 114, 10, 1, EO_RGB(90, 140, 180));
    }
    {                                    /* him on the road: racing (glacially) while the run plays; at the place after */
        int32_t x = 6, y = 70, run = sr.ph == SR_RUN && seq_pos >= sr.run_at, jit = 0;
        if (run) {
            x += (int32_t)((seq_pos - sr.run_at) / 700u);   /* a pixel every 0.7 s. Top speed */
            jit = sr.turbo && !sr.slow ? (int32_t)((now / 30u) & 1u) : (int32_t)((now / 120u) & 1u);
        }
        if (sr.ph == SR_ARRIVE || sr.ph == SR_WRONG || sr.ph == SR_AFTER)
            x = 14;
        if (sr.ph == SR_WRONG && seq_pos < 700u)  /* the skid */
            jit = (int32_t)((now / 25u) % 3u) - 1;
        sr_snail(x + jit, y - (jit & 1), run ? 1u : 0u, 1, 1, sr.r.down && sr.ph == SR_RUN);
        if (sr.ph == SR_WRONG && sr_wrong_part() == 0u && seq_pos >= 600u) {   /* he looks around: this is not it */
            mrect(x + 70, y - 14, 22, 14, C_WHITE);
            mrect(x + 70, y, 4, 3, C_WHITE);
            mtext(x + 74, y - 15, &FONT_S, "?!", C_BLACK);
        }
        if (sr.ph == SR_ARRIVE) {        /* a chequered flag, waved */
            int32_t fx = x + 74, fy = y - 18 + (int32_t)((now / 150u) & 1u), k;
            mrect(fx, fy, 1, 24, EO_RGB(200, 200, 200));
            for (k = 0; k < 12; k++)
                mrect(fx + 1 + (k % 4) * 3, fy + (k / 4) * 3, 3, 3, ((k % 4) + (k / 4)) & 1 ? C_BLACK : C_WHITE);
        }
        if (sr.turbo && sr.ph == SR_RUN)   /* the coffee, steaming */
            mrect(x + 28, y + 2 - (int32_t)((now / 80u) % 6u), 2, 3, C_WHITE);
    }
    {                                    /* what is going on, top right of the sky */
        const char *h = "", *t = "";
        uint32_t part = sr_wrong_part();
        switch (sr.ph) {
        case SR_MEMO: h = "TEST DRIVE"; t = sr.memo_i ? SR_NAME[sr.demo[sr.memo_i - 1u]] : ""; break;
        case SR_RUN:
            if (seq_pos < sr.run_at) { h = "THE ROOT"; break; }
            h = sr.slow ? "SNAIL-CAM" : sr.turbo ? "TURBO!" : sr.r.down ? "REVERSE!" : "RACING"; break;
        case SR_PICK: h = "WHICH ROAD?"; t = "PLAY: SNAIL-CAM"; break;
        case SR_ARRIVE: h = "ARRIVED"; t = SR_SIGN[sr.r.sc]; break;
        case SR_WRONG:
        case SR_AFTER:
            if (part == 1u) { h = "ACTION REPLAY"; t = "THE REAL ROAD"; }
            else if (part == 2u) { h = "ACTION REPLAY"; t = "YOUR ROAD"; }
            else { h = "WRONG TURN"; t = SR_SIGN[sr.r.opt[sr.pick < SR_MAX_OPT ? sr.pick : 0u]]; }
            break;
        }
        if (h[0]) {
            int32_t hw = text_w(&FONT_S, h), tw = t[0] ? text_w(&FONT_XS, t) : 0, bw = (hw > tw ? hw : tw) + 8;
            mrect(6, 38, bw, t[0] ? 28 : 17, EO_RGB(14, 14, 20));
            mtext(10, 40, &FONT_S, h, sr.ph == SR_ARRIVE ? EO_RGB(120, 220, 130) : (sr.ph == SR_WRONG && part == 0u) ? EO_RGB(255, 120, 100) : C_WHITE);
            if (t[0])
                mtext(10, 55, &FONT_XS, t, C_GRAY);
        }
    }
    mrect(0, 142, 240, 34, EO_RGB(36, 38, 44));          /* the fork: the signs */
    if (sr.ph == SR_MEMO) {
        mtext(120 - text_w(&FONT_XS, sr.memo_i >= sr.memo_n && !seq_on ? "ANY KEY: GO" : "PLAY: SKIP") / 2, 152, &FONT_XS, sr.memo_i >= sr.memo_n && !seq_on ? "ANY KEY: GO" : "PLAY: SKIP", C_WHITE);
    } else
        for (o = 0; o < sr.r.nopt; o++)
            sr_sign(4 + (int32_t)o * 59 + (int32_t)(SR_MAX_OPT - sr.r.nopt) * 59 / 2, 143, o, now);
    if (sr.ph == SR_AFTER)
        mtext(234 - text_w(&FONT_T, "ANY KEY: NEXT"), 116, &FONT_T, "ANY KEY: NEXT", C_WHITE);
    sr_says(now);
}

static void sr_bands(uint32_t now)
{
    static const uint8_t HY[3] = {0, 80, 160};
    uint32_t i;
    for (i = 0; i < 3u; i++) {
        mv_oy = HY[i];
        mv_h = 80;
        cv_begin(240, 80, C_BLACK);
        sr_scene(now);
        cv_blit(0, HY[i]);
    }
}
