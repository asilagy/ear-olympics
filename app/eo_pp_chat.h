/* SPDX-License-Identifier: MPL-2.0 */
/* Copyright (C) 2026 asilagy */
/* Pitch Please's chat: who is there, what they say and when. Part of app.c, in its own file so that its words are kept in the resource region (gen_text.py, docs/RESOURCE-REGION.md). */
#pragma once

/* ---- the stream's chat: her lines get bolder level by level (shy at first, at home by the end); the Helper only speaks after a long struggle; the Drive-by wanders in and out. All DRAFT copy, kept in the SpeakHer dialogue sheet. ---- */
static const char *const SH_LISTEN[PP_NLVL] = {"ok um. this is a song i guess", "you came back?? ok. song two", "ok this one has a bounce", "this one is kind of reggae. sorta", "ok chat. loud one. be brave", "this one is just vibes. trust me", "ok chat. lights low. this one is moody", "disco. i was told to say disco", "bossa. i put on my smoothest voice", "this one is 300 years old. i am 4", "its a waltz. count to three. then do it again. forever", "gospel. i asked the choir. the choir is me", "ok this one is fast. I would be headbanging, but i have a stiff neck, chat. Sorry!", "listen to the bottom note. it is lying to you", "i found this music box in the drive through. its sad. i love it", "I'm cruising through a neon drenched night-scape. Rad.", "ok so. i made a megamix. nine songs. one stream. please clap", "ok so this is the theme. you know the theme. play along"};
static const char *const SH_BRIDGE[PP_NLVL] = {"um is this the bridge. yes", "uh oh it changes", "hold on to something", "bridge! i planned this", "here comes the good part", "bridge. feel it. or dont", "it gets moodier. stay with me", "mirror ball moment. be ready", "bridge. sip something", "the violins are copying each other. its legal. its a canon", "everybody spin. i will stay here", "everybody now", "its getting stormy in here", "that low G will not leave. ignore it", "chat the music box is winding down. stay with me", "neon. so much neon", "new song. new key. find home again", "hold on. it is climbing. keep going up"};
static const char *const DB_IN[PP_NLVL] = {"wait is this a music thing", "is the stream still going", "just checking this out", "oh its the speaker one", "ok i stayed", "back again", "why is it so dark in here. i like it", "wait is that a disco ball", "is this the jazz cafe", "wait is this a museum", "wait is this a ball", "wait is this church", "who put the violin on fast forward", "is this a lullaby or a test", "why is this so moody. i love it", "is this a driving game. it sounds like a driving game", "is this a mixtape", "wait is this the olympic song"};
static const char *const DB_OUT[PP_NLVL] = {"ok bye", "cya", "gotta run", "same time next week?", "brb", "bye speakher", "too moody for me. bye", "staying alive. bye", "ciao", "my carriage is here. bye", "my feet hurt. bye", "amen. bye", "too many notes. bye", "too pretty. need a nap. bye", "too sad to stay. jk. bye", "gotta drive into the sunset. bye", "too many keys. bye", "that was dramatic. bye"};
static const char *const PC_GOOD[4] = {"ok this is actually nice", "wait the bass is good", "ooh", "who is this player"};
static const char *const PC_MEH[3] = {"hmm", "is it supposed to do that", "i like the drums"};
static const char *const SH_LIFT[3] = {"wait is that a melody", "ok that fill was cool", "who added that bass??"};
static const char *const SH_BASS = "oh the bass is you!";
static const char *const CARD_P[PP_NLVL] = {"i think that went ok? i was nervous. thanks for playing along.", "you came back and it went better. i might do this again.", "chat was kind of into it. i felt that one.", "i wasnt sure about that one. but it worked. huh.", "ok that went pretty well. i cant wait to stream again.", "i think we made something. i cant wait to stream again next week.", "home moved off C and you found it in the dark. smooth.", "we did a disco. i have no feet but i felt it.", "that was so smooth i forgot i was nervous.", "a new root every bar and you found them. very stately.", "you danced the whole thing. i watched. it was beautiful.", "i got chills. speakers dont get chills. i got them.", "the chords kept falling and you caught every one. vivace!", "the bass kept lying and you kept finding home. wow", "home was minor and you found it anyway. thats deep", "the song drove off to E minor and you followed it. wow", "nine songs, eight doors, and you walked through every one. teacher would be proud.", "#1 STREAMER: SPEAKHER!!! we did it!!! every note!!! thank you!!!!!!"};
static const char *const CARD_F[PP_NLVL] = {"that was a lot of notes for a first stream. one more try?", "ok that one got away from us. again? i believe in you.", "the groove ran off without us. once more with feeling?", "reggae is hard. even for a speaker. again?", "loud is hard. we go again. chat is with us.", "i dont know what happened. the vibes were weird. again?", "home is D this time. listen low. again?", "the ball spun without us. again?", "bossa is sneaky. the chords move early. again?", "the chords change every bar in this one. again? the wig stays on.", "we stepped on some toes. one more dance?", "the choir lost its place. one more time?", "those chords fell fast. one more go?", "that bass is a liar. listen past it. again?", "home is A this time, not C. one more go?", "the sun came up and we lost the road. again?", "the doors between songs got us. the chord before each door points the way. again?", "SO CLOSE!!! you can do it!!! one more try!!!"};
/* THE ROSTER. 0 SpeakHer, 1 the Helper, 2 to 4 the Drive-by (by level), then the regulars: 5 a spammer, 6 a pedant, 7 a hype goblin, 8 a supporter, 9 a weirdo, 10 a lurker, 11 to 13 the pranksters (the only ones the mod kicks), 14 the mod. 15 and 16 are the system (the bot, and the mod's actions): drawn as a dim band with a stripe, not as a chatter. */
#define PC_MOD 14u
#define PC_VAN 15u                           /* Van, a viewer: he drops in now and then (a few lines a level), never a channel of his own here */
#define PC_SYS 16u
#define PC_KICKLN 17u
static const struct { const char *nm; uint16_t sq, nc; } PC_WHO[21] = {
    {"speakher", EO_RGB(249, 57, 177), EO_RGB(251, 136, 212)},
    {"synth_sage", EO_RGB(61, 220, 107), EO_RGB(150, 235, 175)},
    {"tone_ninja", EO_RGB(173, 47, 246), EO_RGB(214, 166, 255)},
    {"oldcable", EO_RGB(255, 190, 60), EO_RGB(255, 222, 150)},
    {"new2pitch", EO_RGB(122, 108, 255), EO_RGB(185, 176, 255)},
    {"chordzilla", EO_RGB(255, 120, 60), EO_RGB(255, 175, 130)},
    {"well_actually", EO_RGB(120, 170, 200), EO_RGB(180, 210, 230)},
    {"HYPE_GOBLIN", EO_RGB(255, 225, 40), EO_RGB(255, 240, 140)},
    {"vibes_only", EO_RGB(255, 140, 190), EO_RGB(255, 190, 215)},
    {"moth_dad", EO_RGB(190, 150, 110), EO_RGB(220, 195, 165)},
    {"lurk_lord", EO_RGB(110, 110, 140), EO_RGB(160, 160, 185)},
    {"totally_a_bot", EO_RGB(90, 200, 200), EO_RGB(150, 225, 225)},
    {"freebird_guy", EO_RGB(210, 90, 90), EO_RGB(235, 150, 150)},
    {"first_lol", EO_RGB(150, 200, 90), EO_RGB(190, 225, 150)},
    {"mod_mallow", EO_RGB(30, 170, 90), EO_RGB(110, 230, 160)},
    {"ivan_terval", EO_RGB(150, 215, 60), EO_RGB(205, 240, 120)},
    {"pitchbot", EO_RGB(70, 190, 220), EO_RGB(70, 190, 220)},
    {"mod", EO_RGB(255, 170, 50), EO_RGB(255, 170, 50)},
    {"a_real_human", EO_RGB(90, 200, 200), EO_RGB(150, 225, 225)},     /* 18 to 20: the pranksters back under new names (same colours: you can tell) */
    {"freebird_guy_2", EO_RGB(210, 90, 90), EO_RGB(235, 150, 150)},
    {"second_lol", EO_RGB(150, 200, 90), EO_RGB(190, 225, 150)}};
static uint8_t pc_dn;
static uint8_t pp_won, pp_wk, pp_wprev;        /* the colour wash over her room: on or off, the colour now, the colour before */
static uint32_t pp_wt;
static void pp_wash_bar(uint32_t now, uint32_t lv, uint32_t sc);
static uint32_t pc_fnext, pc_fn;
static uint8_t pc_nfree, pc_nlate, pc_necho, pc_nevt;
static void pc_clear(void)
{
    pc_nfree = pc_nlate = pc_necho = 0u;
    pc_nevt = 0u;
    pp_vpeak = 0u;
    pc_fnext = 0u;
    pc_fn = 0u;
    pc_dn = 0u;
    pp_won = 0u;
    pc_cnt = 0u;
    pc_trl = 0u;
    pc_npr = 0u;
    pc_tout = 0u;
    pc_alt = 0u;
    pc_cv = 0u;
    pc_cvl = 3u;
    pc_ncv = 0u;
    pc_nnudge = 0u;
    pc_nvan = 0u;
    pc_nstory = 0u;
    pp_thin_req = 0u;
    pp_thin_on = 0u;
    pp_thin_n = 0u;
    pc_kicked = 0u;
    pc_nsys = 0u;
    pc_nmsg = 0u;
    pc_nhint = 0u;
    pc_bad = 0u;
    pc_cool = 0u;
    pc_noted = 0u;
    pc_gprev = 0u;
    pc_prev = 50000;
    pc_exc_t = 0u;
    pc_offt = 0u;
    pc_ont = 0u;
    pc_helped = 0u;
    pc_hintn = 0u;
    pc_hint_t = pp_ms() - 5000u;
}
static void pc_put(uint8_t who, const char *t)
{
    uint32_t i;
    if (pc_cnt == PC_N) {
        for (i = 1u; i < PC_N; i++) {
            pc_txt[i - 1u] = pc_txt[i];
            pc_who[i - 1u] = pc_who[i];
        }
        pc_cnt--;
    }
    pc_txt[pc_cnt] = t;
    pc_who[pc_cnt] = who;
    pc_cnt++;
    if (pc_nmsg < 255u)
        pc_nmsg++;
    if (who == 1u && pc_nhint < 255u)
        pc_nhint++;
    if ((who == PC_SYS || who == PC_KICKLN) && pc_nsys < 255u)
        pc_nsys++;
    ui.redraw = 1;
}
static const char *pc_dtxt[8];                /* chat that is on its way: each line is typed a moment after the bar starts, never on the beat, like people in a real room */
static uint8_t pc_dwho[8], pc_dl;
static uint32_t pc_dq[8];                    /* the start of the bar each delayed line belongs to (a line can spill a little into the next bar) */
static uint32_t pc_ddue[8], pc_dlast, pc_dnow, pc_dseed;
static uint32_t pc_hold;                     /* until then (ms) the room holds its breath: a line that matters is being read, and ordinary chat is let go */
static void pc_say(uint8_t who, const char *t)
{
    uint32_t h, due;
    if (pc_hold && (int32_t)(pc_hold - pp_ms()) > 0)
        return;
    pc_hold = 0u;
    if (!pc_dl || pc_dn >= 8u) {
        pc_put(who, t);
        return;
    }
    pc_dseed = pc_dseed * 1664525u + 1013904223u + pc_dnow;
    h = pc_dseed >> 12;
    due = pc_dnow + 200u + h % 1900u;                   /* anywhere in the first two seconds of the bar */
    if (pc_dn && due < pc_ddue[pc_dn - 1u] + 500u)       /* one after another, a person's typing apart */
        due = pc_ddue[pc_dn - 1u] + 500u + (h >> 8) % 700u;
    pc_dtxt[pc_dn] = t;
    pc_dwho[pc_dn] = who;
    pc_ddue[pc_dn] = due;
    pc_dq[pc_dn] = pc_dnow;
    pc_dn++;
}
static uint32_t pc_offmin = 99999u, pc_offmax, pc_offn;   /* how long after the bar started each delayed line came (the tests read these) */
static void pc_flush(uint32_t now)
{
    while (pc_dn && (int32_t)(now - pc_ddue[0]) >= 0) {
        uint32_t i, off = now - pc_dq[0];   /* (measured from its own bar, not the one it lands in) */
        if (off < pc_offmin) pc_offmin = off;
        if (off > pc_offmax) pc_offmax = off;
        pc_offn++;
        pc_put(pc_dwho[0], pc_dtxt[0]);
        for (i = 1u; i < pc_dn; i++) {
            pc_dtxt[i - 1u] = pc_dtxt[i];
            pc_dwho[i - 1u] = pc_dwho[i];
            pc_ddue[i - 1u] = pc_ddue[i];
            pc_dq[i - 1u] = pc_dq[i];
        }
        pc_dn--;
    }
}
static void pc_hint(uint32_t cix)            /* the Helper: which way to go, how far only roughly; the note itself is never named */
{
    const char *t = "hold a key down!";
    if (pp_cur >= 0) {
        uint32_t pc = (uint32_t)(KEY_NOTE0 + pp_cur + 120 - pp_keysemi) % 12u, d = (PP_CH[cix][0] + 12u - pc) % 12u;
        uint32_t up = d <= 6u, n = up ? d : 12u - d;
        if ((pp_score < 25000 && pc_hintn >= 3u) || pc_hintn >= 5u) {            /* really lost: now he says exactly how many half steps */
            char *o = pc_hb[pc_hbi];
            uint32_t m = 0;
            pc_hbi = (uint8_t)((pc_hbi + 1u) % (PC_N + 1u));
            if (!up) { o[m++] = 'd'; o[m++] = 'o'; o[m++] = 'w'; o[m++] = 'n'; }
            else { o[m++] = 'u'; o[m++] = 'p'; }
            o[m++] = ' ';
            o[m++] = (char)('0' + n);
            o[m++] = ' ';
            o[m++] = 'h'; o[m++] = 'a'; o[m++] = 'l'; o[m++] = 'f'; o[m++] = ' ';
            o[m++] = 's'; o[m++] = 't'; o[m++] = 'e'; o[m++] = 'p';
            if (n > 1u)
                o[m++] = 's';
            o[m++] = '!';
            o[m] = 0;
            t = o;
        } else if (n <= 2u)
            t = up ? "just a bit higher!" : "just a bit lower!";
        else if (n <= 4u)
            t = up ? "up a few steps!" : "down a few steps!";
        else
            t = up ? "way higher, go up!" : "way lower, go down!";
    }
    pc_say(1u, t);
    if (pc_hintn < 255u)
        pc_hintn++;
    pc_helped = 1u;
    pc_cool = 2u;
}
static const char *const PC_NUDGE[3] = {"listen for the note the bass keeps coming back to", "try humming it first", "the bass knows where home is"};
static void pp_resc_step(uint32_t bar, uint32_t kind, uint32_t dt)   /* every frame of the scored part: watch each bar, and turn the lit root on or off as a new one begins */
{
    if (bar != pp_resc_bar) {
        if (pp_resc_bar != 255u) {
            uint32_t miss = (uint32_t)(pp_resc_root * 3u < pp_resc_el), k, n = 0;   /* missed: on the root for less than a third of the bar */
            pp_resc_hist = (uint8_t)(((uint32_t)pp_resc_hist << 1 | miss) & 63u);
            for (k = 0; k < 6u; k++)
                n += (uint32_t)pp_resc_hist >> k & 1u;
            if (pp_resc) {
                pp_resc_ok = (uint8_t)(pp_resc_ok + !miss);
                if (pp_resc_ok >= 3u) {
                    pp_resc = 0u;
                    pp_resc_hist = 0u;
                    pc_hintn = 0u;
                    pc_helped = 0u;
                    pc_offt = 0u;
                    pc_put(0u, "you got it! lights off. your turn");
                }
            } else if (pp_resc_soon) {       /* she has said it, a bar ago: now the light */
                pp_resc_soon = 0u;
                pp_resc = 1u;
                pp_resc_ok = 0u;
                pp_resc_n++;
                pc_cool = 2u;
            } else if (n >= 3u) {            /* first she says, plainly, that she is going to help, and has the chat to herself for that bar */
                pp_resc_soon = 1u;
                pc_dn = 0u;
                if (pc_gag_n && pc_gag_b == bar) {   /* (a joke said this very moment: help comes first, the joke is told again after) */
                    pc_gag_n--;
                    pc_gag_nx = (uint8_t)(pc_gag_nx + 1u);
                }
                pc_put(0u, "im going to help you! watch your keys. the right note will light up");
                pc_hold = pp_ms() + 2600u;
                pc_fnext = pp_ms() + 3000u;
                pc_cool = 2u;
            }
        }
        pp_resc_bar = (uint8_t)bar;
        pp_resc_root = pp_resc_el = 0u;
    }
    pp_resc_el += dt;
    if (kind == 1u)
        pp_resc_root += dt;
}
static void pc_help(uint32_t now, uint32_t cix, uint32_t kind, uint32_t gr, uint32_t dt)   /* the guide: the smallest help first, one step at a time, only while you are still lost. 1 the music thins for a bar, 2 a chatter nudges, 3 and on the Helper names the way */
{
    if (kind == 1u) {
        pc_offt = 0u;
        pc_ont += dt;
        if (pc_helped && pc_ont >= 600u) {
            if (pc_hintn >= 2u)
                pc_say(1u, "yes! that's it!");
            pc_helped = 0u;
            pc_hintn = 0u;
        }
    } else if (!gr) {
        pc_ont = 0u;
        pc_offt += dt;
        if (pc_offt >= 1800u && now - pc_hint_t >= (pc_hintn >= 2u ? 4500u : 3000u)) {
            if (pc_hintn == 0u) {                            /* step 1: the music gets simpler for a bar. Nothing is said */
                pp_thin_req = 1u;
                pc_hintn = 1u;
                pc_helped = 1u;
            } else if (pc_hintn == 1u) {                     /* step 2: someone in the room says something useful */
                pc_say((uint8_t)(2u + pp_lvl % 3u), PC_NUDGE[pp_lvl % 3u]);
                pc_nnudge++;
                pc_hintn = 2u;
            } else {
                pc_hint(cix);                                /* step 3: the Helper */
            }
            pc_hint_t = now;
        }
    }                                        /* just after a chord change (the grace): neither counted nor reset */
}
static const char *const PC_SPAM[6] = {"aaaaaaaaaaaaaaa", "kkkkkkkkkkkk", "skibidi skibidi skibidi", "asdfghjkl", "W W W W W W W", "boop boop boop"};
static const char *const PC_PEDANT[4] = {"well actually that was a major third", "technically the root is a pitch class", "ok but is the bass mid or lit", "actually i prefer the other chord"};
static const char *const PC_HYPE[4] = {"LETS GOOOOO", "SKIBIDI FIRMWARE IS LIT", "NO CAP THIS SLAPS", "CLIP IT CLIP IT"};
static const char *const PC_SUP[5] = {"you got this fr", "love this stream", "speakher is so valid", "this is so cozy", "player 1 is cooking"};
static const char *const PC_WEIRD[6] = {"my moth is here", "bro brought a goat", "is the drummer a fish", "rizz level: root note", "my cat is on the keys", "do the notes have feelings"};
static const char *const PC_TROLL[3] = {"this stream is mid", "can you play freebird", "first!! (it is minute 3)"};
static const char *const PC_MODSAY[3] = {"ok no pranks in the room please", "we do not do that here. warning", "friendly mod voice: knock it off"};
static const char *const PC_WELCOME[PP_NLVL] = {"welcome to the stream. be nice. mods are watching", "welcome back. chat rules: be kind, be weird", "new viewers: say hi. no spam waves", "pitchbot is online. no roots were harmed", "chat is busy. mods are awake", "full room. mods on duty. be good", "mood lighting on. be kind, be weird", "dancefloor rules: be kind. mods are the bouncers", "cafe rules: be kind, inside voices", "court rules: be kind. powder your own wig", "ballroom rules: be kind. no stepping on the mods", "church rules: be kind. say amen if you want", "welcome. if it aint baroque dont fix it", "welcome. todays song is in C. mostly. sort of", "welcome. todays stream is in a minor mood", "welcome. it is 1986 in here", "welcome. todays stream is nine songs in a trench coat", "welcome. todays stream is the anthem. no pressure"};
static const char *const PC_GREET[4] = {"hi chat", "hello hello", "o/", "just got here. what did i miss"};
static const char *const PC_LURK[2] = {"first message ever. hi", "i have been here for 3 streams. hi"};
static const char *const PC_SPONSOR[PP_NLVL] = {"", "todays song is brought to you by espresso bpm. 3 extra bars free", "espresso bpm. a tempo you can trust. 30 day money back groove", "espresso bpm: 90 beats a minute. zero questions asked", "this bar brought to you by espresso bpm. tap to stay in time", "espresso bpm. trusted by 1 million metronomes", "espresso bpm. now with 12 percent more beats", "espresso bpm. hot beats. cold brew tempo", "espresso bpm. now available as an actual espresso", "This song is brought to you by our sponsor, snooty wigs.", "espresso bpm. now served in threes", "espresso bpm. a tempo with faith in you", "espresso bpm. now in allegro", "espresso bpm. well tempered, never bitter", "espresso bpm. for when your mood is minor", "espresso bpm. now with a neon grid", "espresso bpm. nine shots, nine songs", "espresso bpm. a pre-climb shot, free"};
static const char *const PC_AFF[PP_NLVL] = {"", "", "", "you guys keep asking about my lighting. link in bio", "not sponsored. affiliate link below. code SPEAKHER15", "you NEED this lighting kit. 6500K. always 6500K", "link in bio for the mood lighting kit. its mostly off", "glowforge pro disco edition. affiliate link below", "code SPEAKHER15 also works on the mug", "", "streamaura 9000 chandelier edition. link in bio", "streamaura 9000 sunday edition. link in bio", "", "", "", "", "", ""};
static const char *const PC_AFF2[PP_NLVL] = {"", "", "", "", "tonights stream is brought to you by glowforge pro", "this grille is lit by streamaura 9000. 16 million colors", "this mood is lit by streamaura 9000", "streamaura 9000. 16 million colors. one personality", "this cafe is lit by streamaura 9000", "ambientx: 16 million colors. one personality", "creatorglow studio kit. tell them speakher sent you", "tonights choir is lit by streamaura 9000", "", "", "", "", "", ""};
typedef struct { uint8_t w[3]; const char *t[3]; } pc_conv_t;
static const pc_conv_t *pc_cvp;                /* the exchange being said (a chatter conversation or a story beat) */
static const pc_conv_t PC_CONV[14] = {
    {{6, 3, 6}, {"well actually the bass is the root", "in my day we had one note. it was enough", "which note"}},
    {{9, 8, 9}, {"my moth likes this one", "aw whats its name", "gerald. he does the sound"}},
    {{5, 7, 5}, {"ASDFASDF", "LETS GOOO", "that was a word i promise"}},
    {{4, 3, 4}, {"wait whats a root", "the note the song goes home to", "oh. i was home the whole time"}},
    {{8, 2, 8}, {"speakher looks so nice tonight", "is that rim lighting", "its called a good mood"}},
    {{10, 6, 10}, {"lurking. still lurking", "you could just type hi", "this is hi"}},
    {{7, 9, 7}, {"CLIP IT", "clip what", "i dont know. CLIP IT"}},
    {{2, 6, 2}, {"the bass is mid", "mid is a place not a quality", "ok the bass is lit then"}},
    {{9, 15, 9}, {"my moth is named gerald", "solid name. very moth", "he says thanks"}},
    {{6, 15, 6}, {"actually that was a tritone", "cool. is that a snack", "no"}},
    {{8, 15, 8}, {"player 1 is doing great", "agreed. ten out of ten roots", "thanks van"}},
    /* arguments, from level 6: two chatters who will never agree (11 to 13) */
    {{6, 5, 6}, {"the dominant is not a root", "ITS A ROOT IF YOU BELIEVE", "belief is not harmony"}},
    {{3, 2, 3}, {"this would sound better on a tube preamp", "it is a speaker with a face", "tube preamp. face. speaker"}},
    {{7, 6, 7}, {"LOUDER", "it is already at the correct loudness", "LOUDER BUT CORRECT"}}};
#define PC_NCONV 14u
static const pc_conv_t PC_CB = {{8, 14, 15}, {"moment of silence for the one who got kicked", "he is in the lobby. he is fine", "the lobby has snacks. i checked"}};   /* a callback, once a session, after someone has been kicked */
/* surprise events, once on levels 2, 5, 8 and 11 (first play only): small things that break the pattern */
static const pc_conv_t PC_EVT[4] = {
    {{16, 0, 8}, {"pitch live: you have 3 new notifications", "they are all from pitch live", "mine too"}},
    {{9, 14, 9}, {"hello. i am also moth_dad. different moth", "there can only be one moth_dad", "we are a moth family now"}},
    {{8, 0, 8}, {"this stream got me through a hard week", "oh. thank you. that means a lot", "thats all. back to the bass"}},
    {{0, 15, 0}, {"a cashier recognized my voice today. he said root note", "he was right", "i still paid for the groceries"}}};
static uint8_t pc_last;                        /* how the last round went (0 none, 1 missed, 2 passed, 3 great), and surprise events said this level */
static const char *const PC_RETRY[3] = {"second try. we got this", "round two. i have a feeling", "again again again"};
static const char *const PC_GREAT[3] = {"that last round was CLEAN", "back to back. i will allow it", "chat remembers that last round"};
static const char *const PC_LATE[4] = {"just got here. whats happening", "is this the pitch thing", "did i miss it", "wait is she live"};
static uint8_t pc_ses_kick, pc_cb_done;        /* how many have been kicked since the game was switched on, and whether the callback has been said */

static const char *const PC_VAN_LV[PP_NLVL] = {"", "oh its the speaker one. any snacks in here", "the bass ends on the same note every time. just saying", "offbeat. the chord is late on purpose. i respect it", "loud one. my planet has no volume knob", "this one is just a chord i could live in", "this song wears sunglasses at night", "the ball keeps spinning and nobody stops it. respect", "bossa. the chords show up early. like me to snacks", "harpsichord. sounds like a drawer of forks. love it", "waltz. one two three. where does four go", "gospel. the iv chord is just home with a hat on", "why do the chords keep falling. is it gravity", "the low note says one thing and the chord says another. relatable", "this song is sad but the beat is chill. like me", "the song moved to a new key. no forwarding address", "nine songs. is this a buffet", "the song goes up and then it goes up again. i like that"};
static const char *const PC_VAN_SP[PP_NLVL] = {"", "espresso bpm. is that a drink or a speed", "i would try the espresso. i dont have a pulse. hm", "link in bio. what is a bio", "affiliate. like a cousin but for money", "6500K is just a number. i like it", "streamaura. 16 million colors. i know 4", "glowforge pro. sounds like a pokemon", "a mug. nice. what goes in it", "snooty wigs. do they come in antenna", "three espressos. bold", "faith in a tempo. i have faith in naps", "allegro. is that a snack", "well tempered. like a snack at room temperature", "a minor. is that a small snack", "a neon grid. can i eat it", "nine shots. i will take the snack size", "going up. is that a snack size mountain"};
static const char *const PC_VAN_MOD[3] = {"that guy was fine honestly", "mod is chill. i like her", "bye freebird guy. nice try"};
static const char *const PC_VAN_BACK = "still here. chat got bigger. nice";
static const char *const PC_WAVE[3] = {"W", "WWWWWWW", "ate. no crumbs"};
/* SPEAKHER'S JOURNEY. One story beat a level, said in chat during the listening bars, only the first time you play that level (a replay gets a small callback instead). The player is never named: they are the first viewer, and the last beat remembers it. 0 speakher, 7 HYPE_GOBLIN, 8 vibes_only, 9 moth_dad, 6 well_actually, 14 mod_mallow, 15 Van, 16 pitchbot (a system line) */
static const pc_conv_t PC_STORY[PP_NLVL] = {
    {{8, 0, 8}, {"hi. is this a music stream", "yes! um. hi! welcome!", "ok. staying"}},
    {{0, 8, 16}, {"wait. vibes_only. you came back", "i said i was staying", "vibes_only is speakher's first follower"}},
    {{9, 6, 14}, {"gerald is back", "a moth is not a viewer", "gerald has watched more streams than you"}},
    {{0, 7, 0}, {"i tried a new intro today. did anyone notice", "NOTICED. LOVED IT. WHAT WAS IT", "i said hi a little louder"}},
    {{16, 0, 15}, {"tone_ninja raided with 40 viewers", "a raid?? hi! there are snacks. no there arent", "there are never snacks here. its fine"}},
    {{0, 8, 0}, {"chat is so big. i dont know everyones name anymore", "you know mine", "i know yours"}},
    {{16, 0, 15}, {"stream health: poor. speakher is buffering", "sorry chat. my wifi is a drive through", "honestly she sounds the same"}},
    {{8, 14, 0}, {"remember when this stream had like 3 people", "two of them were bots", "and the third one is still here"}},
    {{16, 0, 7}, {"espresso bpm sent speakher a mug", "it says worlds okayest streamer", "WORLDS OKAYEST. CROWNED. HISTORIC"}},
    {{0, 15, 0}, {"i got invited to a collab with a lamp", "the lamp has more followers. respect", "the lamp did not show up"}},
    {{16, 8, 0}, {"pitch live award: most improved speaker (category of 1)", "you earned it", "i didnt know there were awards. im holding it now"}},
    {{0, 10, 0}, {"quiet stream today. just the regulars", "i like it like this", "me too"}},
    {{0, 14, 0}, {"someone requested four seasons. i only have one season", "which one", "stream season"}},   /* (Level 13: DRAFT) */
    {{0, 8, 0}, {"my bass note has been lying to me this whole time", "the bass is not the boss", "putting that on a mug"}},   /* (Level 14: DRAFT) */
    {{0, 9, 0}, {"todays home is A minor. its a little sad in here", "sad is a home too", "ok that was beautiful gerald"}},   /* (Level 15: DRAFT) */
    {{0, 7, 0}, {"my song moved to E minor. i didnt even pack", "how far is E minor from here", "four half steps and a whole vibe"}},   /* (Level 16: DRAFT) */
    {{0, 8, 0}, {"every song has a door. the door is a chord", "knock knock", "who is there. the new key"}}, {{0, 8, 14}, {"this is the song i wanted to play on my very first stream", "the theme?? you had a theme?", "i had a theme. i didnt have a stream"}}};   /* (Level 17: DRAFT) */
static const char *const PC_REPLAY[3] = {"rewatching the classics", "this is the one where it got good", "i was here for this one"};
static uint32_t pc_h(uint32_t a, uint32_t b)       /* a small scramble so the same round always chats the same way (the tests rely on it) */
{
    uint32_t h = a * 2654435761u + b * 40503u + 12345u;
    return (h >> 11) & 0xffffu;
}
static void pc_kick_line(const char *verb, const char *name)   /* "mod_mallow kicked NAME" or "mod_mallow timed out NAME", built into one of two buffers */
{
    const char *p = verb;
    char *o = pc_sb[pc_sbi & 1u];
    uint32_t n = 0u;
    while (*p && n < 22u)
        o[n++] = *p++;
    while (*name && n < 38u)
        o[n++] = *name++;
    p = "";
    while (*p && n < 38u)
        o[n++] = *p++;
    o[n] = 0;
    pc_say((uint8_t)PC_KICKLN, o);
    pc_sbi++;
}
static const char *const PC_CHEER[14] = {"YOU CAN DO IT!!!", "You're on FIRE SPEAKHER!!!!!!", "KEEP GOING YOU'RE SO CLOSE", "THIS IS YOUR MOMENT", "NOBODY CAN STOP YOU NOW", "BELIEVE!!!", "LEGEND IN THE MAKING", "YOU WERE BORN FOR THIS", "THE BOSS IS YOU", "ONE MORE BAR!!! ONE MORE BAR!!!", "SPEAKHER TO THE MOON", "i am crying in the best way", "WE BELIEVE IN YOU", "NUMBER ONE STREAMER!!!"};   /* the finale's chat: nothing but cheering (DRAFT copy) */
/* the medley's switches: the bar before a join she says something is coming; on the join she says, plainly, where home goes. DRAFT copy */
static const char *const PC_MSW[PP_MN - 1u] = {"ok switching things up!", "new song incoming!", "ok plot twist!", "switching again! hold on", "ok new vibe. ready?", "change of plans, chat!", "next one is LOUD. get ready", "last switch! lets go"};
static const char *const PC_MGO[PP_MN - 1u] = {"next bar, home is C. down a fourth from F", "next bar, home is D. up a whole step from C", "home is B now. down 3 half steps from D", "next bar, home is A. down a whole step from B", "home is F sharp now. down 3 half steps from A", "next bar, home is A. up 3 half steps from F sharp", "next bar, home is F. down 4 half steps from A", "next bar, home is D. down 3 half steps from F"};
/* the running gags: a few lines in order, each left up long enough to read. On the classical songs, the wig's sponsor; on synthwave, how to make it */
static const char *const PC_WIGAD[4] = {"This song is brought to you by our sponsor, snooty wigs.", "Support my channel, link is in the bio, www. snootywigs.com /speakher", "for a 3% discount on all purchases.", "snooty wigs. do they come in antenna"};
static const char *const PC_NEON[5] = {"The World is yours", "First you get the account", "Then you get the followers", "Then you get the power", "Then you get the affiliate links"};
static void pc_gag_reset(void)
{
    pc_gag_n = pc_gag_nx = 0u;
    pc_gag_b = 255u;
    pc_hold = 0u;
}
static volatile uint32_t pp_msw_n;   /* (the tests count them) */
static volatile uint32_t pp_dude_ln;          /* Level 4: how many times Van has cheered the siren */
static volatile uint32_t pp_solo_ln;          /* Level 5: how many times she has announced her solo (the tests count them) */
static void pc_bar(uint32_t bar, uint32_t lis, uint32_t cix)   /* a new bar: the chat. Quiet at the start, busier and weirder as the levels go on. One thing a bar, a few more at the biggest moments */
{
    uint32_t sc, h, lv = pp_lvl;
    uint8_t db = (uint8_t)(2u + lv % 3u);
    (void)cix;
    if (bar == 0u) {
        pc_say(0u, SH_LISTEN[lv]);
        return;
    }
    if (lv == 17u) {                                     /* the finale: the whole chat is cheering her on, a line every bar, and she answers now and then */
        uint32_t hh = pc_h(bar, 17u + 3u);
        if (bar % 5u == 0u)
            pc_say(0u, bar % 10u == 0u ? "I CAN FEEL IT. LETS GOOOOO" : "ok chat. THIS IS THE ONE");
        else
            pc_say((uint8_t)(hh & 1u ? 7u : 8u), PC_CHEER[hh % 14u]);
        return;
    }
    if (bar == 5u && lv == 10u) {                        /* Level 11: a second thing about the song while you listen */
        pc_put(0u, "waltz. i asked someone to dance. i am bolted down");
        return;
    }
    if (bar < lis) {
        if (bar == 1u)
            pc_say((uint8_t)PC_SYS, PC_WELCOME[lv]);
        else if (bar == 2u && pp_lvl >= PP_TOP) {    /* the first time on this level: her story moves on */
            pc_cvp = &PC_STORY[lv];
            pc_say(pc_cvp->w[0], pc_cvp->t[0]);
            pc_cvl = 1u;
            pc_nstory++;
        } else if (bar >= 3u && pc_cvl < 3u) {
            pc_say(pc_cvp->w[pc_cvl], pc_cvp->t[pc_cvl]);
            pc_cvl++;
            if (pc_cvp >= PC_STORY && pc_cvp < PC_STORY + PP_NLVL)
                pc_nstory++;
        } else if (bar == 2u)
            pc_say(db, DB_IN[lv]);
        else if (bar == 3u && (pc_last == 1u || pc_last == 3u)) {   /* the last round shapes what they say: a miss gets a second try, a great one a mention */
            pc_say(pc_last == 1u ? 8u : 7u, pc_last == 1u ? PC_RETRY[lv % 3u] : PC_GREAT[lv % 3u]);
            pc_last = 0u;
        } else if (bar == 3u && pp_lvl < PP_TOP)        /* a replay: someone has seen this one before */
            pc_say(lv & 1u ? 10u : 8u, PC_REPLAY[lv % 3u]);
        else if (bar == 3u && lv >= 1u)
            pc_say((uint8_t)(lv >= 3u ? 8u : 10u), lv >= 3u ? PC_GREET[lv & 3u] : PC_LURK[lv & 1u]);
        else if (bar >= 4u && lv >= 4u)
            pc_say((uint8_t)(bar == 4u ? 9u : 7u), bar == 4u ? PC_WEIRD[lv % 6u] : PC_HYPE[lv & 3u]);
        return;
    }
    sc = bar - lis;
    if (sc == 0u) {                                      /* the first beat you play on: the wig or the sunglasses land on her, right now */
        if (lv == 9u)
            pc_put(0u, "baroque. i put a wig on the speaker. i am the speaker");
        if (lv == 15u)
            pc_put((uint8_t)PC_SYS, "sunglasses on.");
        pc_prev = pp_score;
        return;
    }
    pc_prev = pp_score;
    if (pc_cool)
        pc_cool--;
    h = pc_h(sc, lv);
    if (lv == 9u && sc == 2u) {                          /* Level 10: and a third thing, about the harpsichord */
        pc_say(0u, "harpsichord. it's like a piano, but snootier");
        return;
    }
    {
        uint32_t wig = lv == 9u || lv == 10u || lv == 12u || lv == 13u, n = wig ? 4u : lv == 15u ? 5u : 0u, first = lv == 9u ? 4u : wig ? 8u : 7u;
        if (n && sc >= first && (pc_gag_n < n || sc < pc_gag_nx)) {
            if (pc_gag_n < n && sc >= pc_gag_nx && !pp_resc_soon) {   /* (if she is about to help, the joke waits) */
                pc_hold = 0u;
                pc_dn = 0u;
                pc_put((uint8_t)(wig && pc_gag_n == 3u ? PC_VAN : 0u), wig ? PC_WIGAD[pc_gag_n] : PC_NEON[pc_gag_n]);
                pc_gag_n++;
                pc_gag_b = (uint8_t)bar;
                pc_gag_nx = (uint8_t)(sc + (wig ? 2u : 1u));
                pc_hold = pc_dnow + (wig ? 4400u : 2200u);
                pc_fnext = pc_hold + 400u;
            }
            return;
        }
    }
    if (lv == PP_MED && sc < 8u * (PP_MN - 1u) && (sc & 7u) >= 6u) {   /* the medley: on the bar line, a warning, then where home goes */
        pc_put(0u, (sc & 7u) == 6u ? PC_MSW[sc >> 3] : PC_MGO[sc >> 3]);
        pc_fnext = pc_dnow + 2600u;                      /* (the room holds its breath, so the help stays on the screen) */
        pc_hold = pc_dnow + 1800u;
        pp_msw_n++;
        return;
    }
    if (lv == 3u && sc == 17u) {                         /* Level 4 (reggae): the bridge's lead wails like a siren; Van loves it, right as it climbs */
        pc_put((uint8_t)PC_VAN, "YEEEAAAAA DUUUUDE");
        pp_dude_ln++;
    }
    if (lv == 4u && sc == 15u) {                         /* Level 5 (rock): the bar before her solo she calls it, right on the bar line (not a moment later, like the rest of the chat) */
        pc_put(0u, "check out my solo!");
        pp_solo_ln++;
    }
    if (pc_trl == 1u) {                                  /* the mod answers a prank, in her own voice */
        pc_say((uint8_t)PC_MOD, pc_alt ? "nice try. same energy, new name" : PC_MODSAY[(pc_trw + lv) % 3u]);
        pc_trl = 2u;
    } else if (pc_trl == 2u) {                           /* and then the system line, by a rule: a first prank gets a timeout, a second a kick, a comeback under a new name a kick. Only ever about the prankster, never about the player */
        if (pc_npr == 1u) {
            pc_kick_line("mod_mallow timed out ", PC_WHO[11u + pc_trw].nm);
            pc_tout++;
        } else {
            pc_kick_line("mod_mallow kicked ", PC_WHO[(pc_alt ? 18u : 11u) + pc_trw].nm);
            pc_kicked++;
            if (pc_ses_kick < 255u)
                pc_ses_kick++;
        }
        pc_trl = 0u;
    } else if (lv >= 3u && sc == 7u && PC_AFF[lv][0]) {                   /* more sponsor each level: first the one read, then an affiliate link, then a second sponsor */
        pc_say(0u, PC_AFF[lv]);
    } else if ((lv == 2u || lv == 4u || lv == 7u) && sc == 2u && eo_ppbvol <= 1.05f) {   /* busy songs: she points at the bass knob (DRAFT copy) */
        pc_say(0u, "cant hear your bass? knob 2 turns you up");
    } else if (lv >= 8u && sc == 12u && pp_keymode == 0u) {   /* later: the surprise key (DRAFT copy) */
        pc_say(0u, "want a challenge? knob 3. every song in a surprise key");
    } else if (lv == 7u && (sc == 18u || sc == 19u || sc == 20u)) {   /* Level 8: she gets you ready for the key change, then calls it (DRAFT copy) */
        static const char *const KC[3] = {"ok chat. after this the whole song goes UP", "a whole step. new home. listen for it", "new key! find home again"};
        pc_say(0u, KC[sc - 18u]);
    } else if (lv >= 4u && sc == 18u && PC_AFF2[lv][0]) {
        pc_say(0u, PC_AFF2[lv]);
    } else if (lv >= 1u && sc == 5u) {                   /* the sponsor read: she is a creator now */
        pc_say(0u, PC_SPONSOR[lv]);
    } else if (sc == 16u) {
        pc_say(0u, SH_BRIDGE[lv]);
    } else if (sc == (lv == PP_MED ? 66u : 22u)) {
        pc_say(db, DB_OUT[lv]);
    } else if (lv >= 1u && (sc == 9u || (sc == 13u && lv >= 3u && lv != PP_MED) || (sc == 19u && lv >= 5u))) {
        static const char *const ALT[3] = {"beep. i mean hi. i am new here", "new account. can you play freebird", "second!!"};
        pc_npr++;
        if (pc_npr == 3u) {                              /* the one kicked last comes back under a new name */
            pc_alt = 1u;
            pc_say((uint8_t)(18u + pc_trw), ALT[pc_trw]);
        } else {
            pc_alt = 0u;
            pc_trw = (uint8_t)((sc + lv) % 3u);          /* a prankster: harmless, about the stream, never about you */
            pc_say((uint8_t)(11u + pc_trw), PC_TROLL[pc_trw]);
        }
        pc_trl = 1u;
    } else if (lv >= 2u && sc % 6u == 3u && pp_score >= 62000) {   /* a wave: when it is going well the room piles on */
        pc_say(7u, PC_WAVE[0]);
        pc_say(8u, PC_WAVE[1]);
        pc_say(9u, PC_WAVE[2]);
    } else if ((lv == 1u || lv == 4u || lv == 7u || lv == 10u) && sc == 17u && pp_lvl >= PP_TOP) {   /* a surprise: the first time on this level, something small and unexpected */
        pc_cvp = &PC_EVT[lv / 3u];
        pc_say(pc_cvp->w[0], pc_cvp->t[0]);
        pc_cvl = 1u;
        pc_nevt++;
    } else if (lv >= 1u && sc == 14u && pc_ses_kick && !pc_cb_done && !pc_kicked) {   /* a callback: someone remembers the one who was kicked, on a later level */
        pc_cb_done = 1u;
        pc_cvp = &PC_CB;
        pc_say(PC_CB.w[0], PC_CB.t[0]);
        pc_cvl = 1u;
        pc_ncv++;
    } else if (lv >= 1u && sc == 3u) {                   /* Van drops in: a treat, a few times a level, at set bars that nothing else uses */
        pc_say((uint8_t)PC_VAN, PC_VAN_LV[lv]);
        pc_nvan++;
    } else if (lv >= 1u && sc == (lv == PP_MED ? 8u : 6u)) {
        pc_say((uint8_t)PC_VAN, PC_VAN_SP[lv]);
        pc_nvan++;
    } else if (lv >= 1u && sc == 12u && pc_kicked) {
        pc_say((uint8_t)PC_VAN, PC_VAN_MOD[lv % 3u]);
        pc_nvan++;
    } else if (lv >= 4u && sc == 20u) {
        pc_say((uint8_t)PC_VAN, PC_VAN_BACK);
        pc_nvan++;
    } else if (pc_cvl < 3u) {                            /* a conversation going on between chatters: one line a bar, and it waits if something bigger happens */
        if (pc_cvp >= PC_STORY && pc_cvp < PC_STORY + PP_NLVL)
            pc_nstory++;
        pc_say(pc_cvp->w[pc_cvl], pc_cvp->t[pc_cvl]);
        pc_cvl++;
        pc_ncv++;
    } else if (lv >= 1u && (sc % 7u == 1u || (lv >= 4u && sc % 7u == 4u))) {
        pc_cv = (uint8_t)(lv >= 5u && (sc / 7u + lv) % 4u == 0u ? 11u + (sc / 7u + lv / 4u) % 3u : (sc / 7u * 3u + lv * 5u + (lv >= 4u && sc % 7u == 4u)) % 11u);   /* from level 6 now and then it is an argument */
        pc_cvl = 0u;
        pc_cvp = &PC_CONV[pc_cv];
        pc_say(PC_CONV[pc_cv].w[0], PC_CONV[pc_cv].t[0]);
        pc_cvl = 1u;
        pc_ncv++;
    } else if (sc % 3u == 1u && pp_score >= 62000) {
        if (h % 3u == 0u)
            pc_say(8u, PC_SUP[h % 5u]);
        else if (h % 3u == 1u && lv >= 2u)
            pc_say(7u, PC_HYPE[h % 4u]);
        else
            pc_say(db, PC_GOOD[(sc / 3u + lv) & 3u]);
    } else if (sc % 5u == 4u && pp_score >= 40000 && pp_score < 55000) {
        pc_say(h & 1u ? 8u : db, h & 1u ? PC_SUP[h % 5u] : PC_MEH[(sc / 5u + lv) % 3u]);
    }
}
