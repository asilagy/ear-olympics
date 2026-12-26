/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 asilagy */
/* Wrong Note: the hedgehog inspector's game. Included into app.c (one unity build) after Van, before the select's "go".
 * A melody plays, then plays again with something changed. You press the number of what changed: a note, or on the long
 * melodies a bar (1 to 8 are the white keys C4 to C5; ALL CLEAR is the key after the last number). A miss plays both
 * versions again with the answer marked, so every mistake is a lesson. Untimed: you may answer as soon as the second play
 * starts, or think for as long as you like. An office beat runs under all of it (0.55.300): everything that plays waits for
 * its next half bar, and each right answer adds a part. The levels and the puzzles are in eo_wrongnote.h, the sounds in
 * eo_wn_sound.h; this is the round, the screen and his lines (the dialogue sheet: docs/WRONG-NOTE-LINES.md, a draft).
 * His voice: a by-the-books accountant who writes like a stiff business email. Some people say he's boring; he says he's
 * consistent, and he isn't quite sure (owner, 25 Dec). The twist (owner, 25 Dec, 0.55.302): he is the one learning, and you
 * are the teacher. From level 3 he blames a new colleague for the wrong notes; on level 9 he admits it is him, and from then
 * on he answers you like a student; level 12 is his recital. He introduces himself, and he talks before some of the melodies. */
#include "eo_wrongnote.h"
#include "eo_wn_poses.h"

enum { WN_TITLE, WN_LISTEN, WN_SPOT, WN_RIGHT = 4, WN_TEACH, WN_NEXT, WN_UP, WN_DONE, WN_ASK };
#define WL_N_ 16u                        /* room for the line sets below */
#define WN_HEDGEHOG 6u                   /* the hedgehog in the cast pictures (app/res/eo_cast.h) */
#define WN_SAVE set.van_hx[2]            /* the settings record's last spare byte: the levels passed (0 to 12), and WN_MET */
#define WN_MET 0x80u                     /* he has introduced himself */
#define WN_TOP (WN_SAVE & 0x0Fu)
#define WN_RIGHT_MS 1500u                /* a right answer: his line, then the next round by itself (any key goes on sooner) */
#define WN_ALL 0xFFu                     /* every bar */
#define WN_MEL(pl) ((pl) == 1u || (pl) == 2u)   /* a melody note (not the root or the thud) */

/* the camera: at his desk while there is something to hear or answer; now and then a right answer cuts to another shot */
enum { WC_DESK, WC_FULL, WC_WIDE, WC_PUSH, WC_BOARD, WC_TILT, WC_EYES, WC_BACK, WC_N, WC_CLIP = WC_N, WC_LUNCH, WC_YESNO, WC_QUIZ, WC_RULE, WC_DEMO1, WC_DEMO2, WC_TRY, WC_AGAIN };   /* (up to WC_N: any answer may get them; after it: only the lines that ask for them; from the first demo on, the desk with its boxes) */
enum { WP_IDLE, WP_THUMB, WP_CLIP, WP_BACK, WP_LUNCH };   /* his poses: the first two are his cast portrait, the others are code (eo_wn_poses.h) */
#define WN_CREEP_AT 7000u                /* thinking this long: he starts to lean in, very slowly */
#define WN_CREEP_MS 24000u               /* and is as close as he gets after this much longer */
#define WN_NUDGE_AT 6000u                /* thinking this long: he reminds you of PLAY, */
#define WN_LONG_AT 20000u                /* still nothing: he says it once more, whether you know PLAY or not */
#define WN_NUDGES 3u                     /* in this many rounds of a level at the most, and not once you have used it */
#define WN_WINCE_MS 1000u                /* a wrong pick: one eye crunches up a little, and lets go */
static uint8_t wn_force_shot;           /* a test hook: the next right answer's shot */

static PLAT_POOL struct {
    wn_puzzle_t p;
    uint8_t ph, lvl, prog, pick, found, tries, playing, slip_ago, visits, said_n, sq_n, shot, shot_last, card, tag;
    uint8_t run, q_memo, chat, chat_ago;         /* what he is telling you (its first card), the level's news still to come, the last chat, and answers since he last talked */
    uint8_t open, asked, live, replied, nod, told, quiet, hush, part, nudged, nudges, missed;     /* you may answer; he has said what to look for; you answered before the first second play was over; a card is his answer to yours; his head is down; he has told you who plays the wrong notes; a quiet moment; the music has stopped for a joke; it plays two bars at a time; and his reminder that PLAY plays it again: said this round (2: and once more), and how often on this level; and misses in a row */
    uint32_t one_at, two_at;                     /* when the two plays start in the sequence */
    uint8_t pose, blink, row_y, row_pose, run_left, run_col, row[96];   /* the pose painter: the row it last unpacked */
    uint8_t wince;                               /* a wrong pick: how far one eye is crunched up (0, 1 half, 2) */
    uint32_t wince_at;                           /* when it began (0: he is not wincing) */
    int8_t look;                                 /* his eyes, in pixels to the side */
    uint16_t run_at;
    uint8_t sq_play[SEQ_CAP], sq_box[SEQ_CAP];   /* each sequenced note: which play (0 the root, 1, 2) and which box */
    uint8_t last_line[WL_N_];                       /* per line set: the last one said, so none repeats back to back */
    uint32_t t0;
    const char *line;                            /* what he is saying now */
    char buf[160];                               /* a line with the position or level filled in */
} wn;

/* ---- his lines (the approved drafts; '#' is the position or the level) */
static const char *const WN_L_HELLO[] = {"Hello. I'll be inspecting today. Please hold all questions until the end of the melody."};
static const char *const WN_L_BACK[] = {"You came back. Noted.", "Did you have a nice weekend. I reorganized my folders.", "You came back. I wasn't keeping track. Visit #."};
static const char *const WN_L_ASK[] = {"Hope this finds you well. Please see the attached melody.", "Per procedure, I will play it twice. This is the standard number.", "Gentle reminder: one note has been changed."};   /* (the last: only when that is so) */
static const char *const WN_L_ASK_ME[] = {"I'll play it the right way. Then I'll play it my way.", "The first one is the sheet. The second one is me.", "I've been working on this one. You'll be able to tell. Or you won't."};
static const char *const WN_L_AGAIN[] = {"Just circling back on the melody."};
/* your turn, by what there is to find */
#define WN_T_NOTE "One of these is wrong. Press its number when you hear it."
#define WN_T_TWO "Two of these are wrong. Press both numbers."
#define WN_T_SWAP "Two of these traded places. Press both numbers."
#define WN_T_TIME "One of these is early or late. Press its number."
#define WN_T_BAR "One line item is wrong. Press its number when you hear it."
#define WN_T_BARS "Two line items are wrong. Press both numbers."
#define WN_T_CLEAR "Press the line item that is wrong. Or ALL CLEAR, if everything is in order."
#define WN_T_PARTS "Two line items at a time. The right way, then the other way. PLAY skips ahead."
#define WN_T_NUDGE "Not sure? Press PLAY. I'll play both again. I have nowhere to be."
#define WN_T_NUDGE_BAR "Not sure? Press PLAY. I'll go two line items at a time. Nobody remembers all of it."
#define WN_T_LONG "Take your time. PLAY still works. I pressed it myself earlier."   /* (much later) */
#define WN_T_LONG_BAR "PLAY still works. Two line items at a time. I'll wait. I'm good at it."
#define WN_T_MISSES "Press PLAY as often as you like. I don't keep a tally. I did, but I shredded it."   /* (after two misses in a row) */
#define WN_T_HARD "This one is hard. I'm telling you now, so it isn't awkward later."
#define WN_T_MORE "Correct. That is one. There is another."
/* caught while the second play is still going */
static const char *const WN_L_LIVE[] = {"Caught in the act. I hadn't even finished.", "You interrupted me. That's allowed. I checked.", "That was fast. I'm adding a column for that."};
static const char *const WN_L_RIGHT[] = {"Position #. Correct. I'll make a note of it.", "That is accurate. Filed.", "Good. That matches my records.", "Thank you for your prompt response. Position # is correct.", "Confirmed. I have updated the records accordingly.", "Correct. I did a small fist pump. It was under the desk.", "Correct. I wrote down that you would get it. In pencil. But still."};
static const char *const WN_L_WRONG[] = {"That is not the position. Here are both versions, for your reference.", "Incorrect. It happens. I have it in a spreadsheet.", "Per my last melody, that is not the position.", "Please find both versions below for your reference.", "Apologies for any confusion. Please advise."};
static const char *const WN_L_WRONG_BAR[] = {"That line item is in order. This is the one that isn't.", "Incorrect. It happens. I have it in a spreadsheet.", "Apologies for any confusion. Please advise."};
#define WN_W_FALSE "Nothing was wrong there. Here it is twice. I also look for problems when it's going well."
#define WN_W_MISSED "It was not all clear. It rarely is."
static const char *const WN_L_RIGHT_BAR[] = {"Confirmed. There is a discrepancy in line item #.", "That is accurate. Filed.", "Line item #. Correct. You read the whole thing. People skim."};
static const char *const WN_L_RIGHT_TWO[] = {"Both correct. I'll make two notes of it.", "Both of them. That matches my records.", "Correct, twice. I only prepared one congratulations."};
static const char *const WN_L_RIGHT_TIME[] = {"Note #. It was off by an eighth. I felt it too.", "Correct. Note # was not on time. I've asked it for a reason."};
static const char *const WN_L_RIGHT_CLEAR[] = {"Nothing was wrong. This is the best day I've had in some time.", "All clear. I'm going to sit with that for a moment."};
/* after he has told you: he answers like a student */
static const char *const WN_L_RIGHT_ME[] = {"Thank you. I'll practice that one.", "Yes. That was my thumb.", "You're right. I knew it as soon as I did it.", "Correct. You're a good teacher. I put it in your file."};
static const char *const WN_L_TWO_ME[] = {"Both of them. I'll go slower.", "Yes. And yes. The rest went well, I thought."};
static const char *const WN_L_WRONG_ME[] = {"That one was right, actually. I was also surprised.", "It wasn't that one. I'll play both again. I need the practice.", "Not that one. It's okay. I miss them too. That's why we're here."};
#define WN_M_CLEAR "Nothing was wrong? I played it right? I'm going to sit with that for a moment."
#define WN_M_TIME "I rushed. Or I waited. My foot has its own opinions."
#define WN_M_FALSE "Nothing was wrong there. I played it right. You can check. I'd like you to check."
#define WN_M_MISSED "It was not all clear. But thank you for thinking so."
#define WN_U_FIRST "Congratulations. This is a sticker. I've had the pack since 2011. You're the first."   /* (level 1) */
static const char *const WN_L_UP[] = {"You have advanced one level. Paperwork to follow.", "Congratulations. There is no cake. Cake was not approved.", "Pleased to inform you of your promotion to level #.", "Please review the updated terms. Best regards."};
/* what he tells you: a setup and what follows it, one card after another, always together (0.55.300: before, a story came one card a
 * round, and nobody could follow it). A run starts where lvl is not 0. at: WN_AT_INTRO he introduces himself and explains the
 * game; WN_AT_MEMO the level's news, before its first melody; 0 a chat, from that level on, in order, about every other melody;
 * else a story, after that many right answers on that level. "mild", "grey" and the phone are the owner's, the rest are drafts. */
#define WN_NOCARD 0xFFu
#define WN_TELL 9u                       /* the level where he tells you that he plays the wrong notes */
#define WN_QUIET 0x40u                   /* with a story's place: a quiet moment */
#define WN_HUSH 0x80u                    /* in place of a later card's place: the music has stopped */
#define WN_AT_INTRO 0xFEu
#define WN_AT_MEMO 0xFDu
static const struct { uint8_t lvl, at, shot; const char *line; } WN_CARD[] = {
    {1, WN_AT_INTRO, WC_DESK, "Hello. I run this game. It's called Wrong Note."},
    {0, 0, WC_BOARD, "There's a right way and a wrong way to do things. I follow the steps I was given. In order."},
    {0, 0, WC_DESK, "Step one. I play a short melody two times."},
    {0, 0, WC_DEMO1, "The first time, every note is right. Each note has a number."},
    {0, 0, WC_DEMO2, "The second time, one note is wrong. Did you hear it?"},
    {0, 0, WC_TRY, "It was number 3. Press 3. It's the lit key."},
    {0, 0, WC_AGAIN, "You can always press PLAY to hear both again. Try it now, if you like."},
    {0, 0, WC_BOARD, "Any time. As often as you want. There's no limit. I looked."},
    {0, 0, WC_FULL, "That's the whole job. You can answer while I'm still playing. I won't be offended."},
    {0, 0, WC_FULL, "Some people say I'm boring."},
    {0, 0, WC_PUSH, "I say I'm consistent."},
    {0, 0, WC_EYES, "I practiced saying that in the mirror. The mirror also seemed tired."},
    {0, 0, WC_WIDE, "That sound is the copier. It's been jammed since March."},
    {0, 0, WC_PUSH, "I think it's getting better at it."},
    /* the levels' news: the rule, then he keeps talking */
    {2, WN_AT_MEMO, WC_RULE, "I wrote the next melodies myself. One note will still be wrong. On purpose."},
    {0, 0, WC_DESK, "Please be honest about them."},
    {0, 0, WC_EYES, "Not completely honest."},
    {3, WN_AT_MEMO, WC_RULE, "New rule. Now there are two wrong notes in every melody. You need to find both."},
    {0, 0, WC_BOARD, "Press one number, then the other. I'll keep count for you."},
    {0, 0, WC_FULL, "I know it's a lot. I believe in you. Professionally."},
    {4, WN_AT_MEMO, WC_RULE, "Two notes have traded places. Please find both of them."},
    {0, 0, WC_WIDE, "Nobody has ever asked to trade places with me. I did check."},
    {5, WN_AT_MEMO, WC_RULE, "This one is longer. It has four line items. Tell me which line item is wrong."},
    {0, 0, WC_BOARD, "If you lose track, press PLAY. I'll go two line items at a time."},
    {0, 0, WC_EYES, "I was told people like long songs. I was told that by a long person."},
    {6, WN_AT_MEMO, WC_RULE, "Sometimes nothing will be wrong. If so, press ALL CLEAR."},
    {0, 0, WC_PUSH, "I've always wanted to press it."},
    {7, WN_AT_MEMO, WC_RULE, "The notes will all be correct. But one will come early, or late."},
    {0, 0, WC_BOARD, "I've been late once. 2009. I still send them a card."},
    {8, WN_AT_MEMO, WC_RULE, "Eight line items. About thirty notes. One line item is wrong."},
    {0, 0, WC_TILT, "I had to get permission for this one. I gave it to myself. I was very firm."},
    {0, 0, WC_PUSH, "Nobody can hold thirty notes in their head. I tried. I had to lie down."},
    {0, 0, WC_BOARD, "So press PLAY and take two line items at a time. There's no limit."},
    {9, WN_AT_MEMO, WC_RULE, "Eight line items. Now two are wrong. You need to find both."},
    {0, 0, WC_BOARD, "Some line items come back later. You can check one against the other."},
    {0, 0, WC_WIDE, "If it gets to be too much, I'm right here. I'm always right here."},
    {10, WN_AT_MEMO, WC_RULE, "The root will move between the two plays. A note is only wrong relative to the root."},
    {0, 0, WC_PUSH, "I think about that more than I should."},
    {11, WN_AT_MEMO, WC_RULE, "A longer melody, and the root will move. Tell me which line item is wrong."},
    {0, 0, WC_BACK, "Everything can move and still be right. I find that comforting. Or I'm trying to."},
    {12, WN_AT_MEMO, WC_RULE, "This is my recital. I'll play a little of everything. I'll say which."},
    {0, 0, WC_WIDE, "There's one seat. You know the one."},
    {0, 0, WC_FULL, "I'm not nervous. This is how I stand."},
    /* the stories */
    {1, 2, WC_CLIP, "I have a paperclip collection. I don't tell everyone that."},
    {0, 0, WC_PUSH, "There are two sizes. I'll let that sink in."},
    {0, 0, WC_EYES, "Could you kindly stop looking at your phone. I'm almost at the good part."},
    {0, 0, WC_PUSH, "So I open the drawer. And they're all there."},
    {0, 0, WC_YESNO, "That was the good part. Were you listening?"},
    {2, 1, WC_DESK, "That melody was so-so. Average."},   /* (the owner's line for him, 25 Dec) */
    {0, 0, WC_PUSH, "I wrote it."},
    {0, 0, WC_EYES, "It's my best one so far."},
    {2, 2, WC_LUNCH, "Whenever I eat out, I always go for mild level spice."},
    {0, 0, WC_FULL, "The waiter asked if I was sure. I was."},
    {0, 0, WC_BACK, "Once they brought me medium. I finished it. I don't discuss that evening."},
    {3, 2, WC_FULL, "My favorite color is grey."},
    {0, 0, WC_EYES, "Nobody has asked which grey. But I have an answer ready."},
    {0, 0, WC_QUIZ, "A brief quiz. What is my favorite color?"},
    {4, 2, WC_DESK, "Someone called about the noise. I told them it's a copier jam."},
    {0, 0, WC_PUSH, "They said it was a good one."},
    {5, 1, WC_DESK, "You may hear music. Someone is on hold on line 2."},
    {0, 0, WC_PUSH, "I said I'd be right with them. That was Thursday. I don't know which one."},
    {5, 2, WC_DESK, "If you care to hear my opinion, I find the music distracting,"},   /* (the owner's line for him, 25 Dec) */
    {0, 0, WC_PUSH, "but nobody took that into consideration."},
    {0, WN_HUSH, WC_EYES, "Oh. It stopped."},
    {0, WN_HUSH, WC_WIDE, "I can hear myself now. Please put it back."},
    {5, 4, WC_FULL, "Tuesday. The stapler was empty. I went to the supply closet. I opened the door, and"},
    {0, 0, WC_PUSH, "there were staples."},
    {0, 0, WC_BOARD, "I signed for one box. It was a confident signature. I've thought about it since."},
    {8, 2, WC_FULL, "I was in an elevator with someone once. They said, \"Nice day.\" And I said,"},
    {0, 0, WC_PUSH, "\"Yes.\""},
    {0, 0, WC_BACK, "I've come up with several better answers since."},
    {10, 2, WC_BOARD, "212 people played my game this month. The cat's game had 4,000."},
    {0, 0, WC_EYES, "I'm not counting. I'm an inspector. It's different."},
    /* the colleague: who plays the wrong notes. On level 9 he tells you */
    {3, 4, WC_DESK, "You may be wondering who plays the second version."},
    {0, 0, WC_EYES, "A colleague. They're new. Please be kind."},
    {6, 3, WC_BOARD, "I passed your corrections along to my colleague."},
    {0, 0, WC_PUSH, "They went very quiet. Then they asked if you'd be back tomorrow."},
    {7, 3, WC_FULL, "My colleague rushes when they're nervous. They practice at night, when the building is empty."},
    {0, 0, WC_EYES, "That's what I heard. I wasn't here. Being here."},
    {8, 3, WC_BOARD, "My colleague has a question for you. I'm holding it for them."},
    {0, 0, WC_YESNO, "Are they getting better?"},
    {9, 2, WC_DESK, "I need to correct the record."},
    {0, 0, WC_BOARD, "There is no colleague."},
    {0, 0, WC_PUSH, "It's me. I play the second one. The wrong notes are mine."},
    {0, 0, WC_EYES, "I'm learning piano. I started in March."},
    {0, 0, WC_WIDE, "The copier isn't jammed. I leave it on. It helps me keep time."},
    {0, 0, WC_BACK, "Nobody is on hold, either. I just like the chords."},
    {0, 0, WC_FULL, "So you've been the teacher this whole time. I should have said. There's a form."},
    {10, 4, WC_DESK, "I practice with two fingers."},
    {0, 0, WC_PUSH, "The others are watching and learning."},
    {11, 3, WC_FULL, "Nobody has corrected me before. They just stopped listening."},
    {0, 0, WC_PUSH, "You kept pressing the number."},
    /* quiet moments (owner's idea, 25 Dec, and the owner's lines: protocol, I wish, my circle, accounting, not interesting): you catch him thinking out loud.
     * The lights are low and only the pads play, on any level */
    {1, WN_QUIET | 4, WC_FULL, "Thank you so much for following protocol."},
    {0, 0, WC_PUSH, "It means more to me than it does to the protocol."},
    {2, WN_QUIET | 4, WC_BACK, "I wish more people were more interested in what I have to say."},
    {0, 0, WC_WIDE, "I have quite a bit to say. It's alphabetized."},
    {0, 0, WC_EYES, "How long have you been standing there?"},
    {3, WN_QUIET | 5, WC_BACK, "I never really found my circle,"},
    {0, 0, WC_PUSH, "unless you count a pie chart."},
    {0, 0, WC_WIDE, "I was the small slice. They labeled it \"Other.\""},
    {4, WN_QUIET | 4, WC_BACK, "They say accounting is boring, but I appreciate the finer details."},
    {0, 0, WC_PUSH, "There's a column on page nine that adds up perfectly. I visit it."},
    {6, WN_QUIET | 5, WC_WIDE, "Sometimes I look out the window. The blinds are shut. I still look."},
    {0, 0, WC_YESNO, "Am I not interesting?"},
    {7, WN_QUIET | 5, WC_BACK, "I hum in the elevator. Nobody has complained."},
    {0, 0, WC_EYES, "Nobody has said anything."},
    {11, WN_QUIET | 1, WC_WIDE, "I played one all the way through last night. Nobody was here."},
    {0, 0, WC_BACK, "I clapped a little. Quietly. It was late."},
    /* the chats */
    {2, 0, WC_DESK, "You may notice my head is moving."},
    {0, 0, WC_DESK, "I'm not dancing. I'm agreeing with the copier."},
    {2, 0, WC_BACK, "This is usually when people leave. I'll look at the wall so it isn't awkward."},
    {0, 0, WC_EYES, "You're still here. Okay. Good. I didn't plan this far."},
    {2, 0, WC_DESK, "I've been working on my confidence."},
    {0, 0, WC_PUSH, "Is that okay?"},
    {2, 0, WC_DESK, "I was told to open with a joke."},
    {0, 0, WC_BOARD, "I've submitted one for approval."},
    {2, 0, WC_FULL, "Someone waved at me this morning."},
    {0, 0, WC_WIDE, "It was for the person behind me. I waved anyway. It felt good."},
    {3, 0, WC_FULL, "I was picked last for kickball."},
    {0, 0, WC_PUSH, "There were two of us."},
    {3, 0, WC_DESK, "My mother says I have a calming voice."},
    {0, 0, WC_FULL, "She falls asleep when I call. So it's working."},
    {3, 0, WC_DESK, "I made you a name tag. It says PLAYER."},
    {0, 0, WC_EYES, "I didn't want to assume we were close."},
    {3, 0, WC_LUNCH, "I brought a cake for the break room. Vanilla."},
    {0, 0, WC_WIDE, "There's quite a lot left. If you'd like some."},
    /* his opinions, which nobody asked for */
    {3, 0, WC_DESK, "I have some feedback about the lighting in here."},
    {0, 0, WC_BOARD, "I wrote it down, but it was too dark to read."},
    {4, 0, WC_FULL, "I don't care for the high notes."},
    {0, 0, WC_PUSH, "I feel like they know they're high."},
    {6, 0, WC_DESK, "There's a suggestion box in the hall. I'm the one who empties it."},
    {0, 0, WC_EYES, "Whoever is writing these has some very good points."},
    {7, 0, WC_FULL, "The hold music at my dentist is excellent."},
    {0, 0, WC_PUSH, "They picked up. I asked to be put back."},
    {8, 0, WC_WIDE, "Someone moved my chair an inch. I said it was fine."},
    {0, 0, WC_BACK, "I said it to the chair."},
    {4, 0, WC_DESK, "It's my birthday today. That's not relevant to the melody."},
    {0, 0, WC_BOARD, "I got myself a card. I signed it \"Regards.\""},
    {4, 0, WC_WIDE, "I went to a party once. I stood by the coats."},
    {0, 0, WC_FULL, "I know a lot about coats now."},
    {4, 0, WC_FULL, "People say I should loosen up. So I undid a button."},
    {0, 0, WC_EYES, "It's on the inside."},
    {4, 0, WC_DESK, "You're doing well. I'm very excited for you."},
    {0, 0, WC_PUSH, "This is what that looks like."},
    {5, 0, WC_BOARD, "I took a personality test."},
    {0, 0, WC_EYES, "It came back blank. They said that can happen."},
    {5, 0, WC_DESK, "I saved you a seat."},
    {0, 0, WC_WIDE, "There's only ever been one seat. But I saved it."},
    {6, 0, WC_FULL, "The cat asked me my name yesterday."},
    {0, 0, WC_BACK, "I said it. The cat said, \"Sorry, who?\""},
    {7, 0, WC_DESK, "Nobody asked how my week was. Which is fine."},
    {0, 0, WC_EYES, "It was good. I had a whole paragraph ready."},
    {7, 0, WC_DESK, "You could be playing any of the other games right now."},
    {0, 0, WC_BACK, "I'm not going to make it weird. Thank you."},
    {7, 0, WC_FULL, "The cat gets an audience. I get a clipboard."},
    {0, 0, WC_BOARD, "The clipboard has never left early."},
    {8, 0, WC_DESK, "I rehearsed this next part in the car."},
    {0, 0, WC_TILT, "\"Here is the melody.\" That was the part."},
    {9, 0, WC_DESK, "I've never used my out of office message."},
    {0, 0, WC_PUSH, "I've read it, though. It's very warm."},
    {10, 0, WC_DESK, "You can call me by my name."},
    {0, 0, WC_BACK, "You don't know it. That's fine. Nobody does."},
    {11, 0, WC_WIDE, "Most people don't get this far. Into my game, I mean."},
    {0, 0, WC_FULL, "I haven't decorated past here. Sorry about the walls."},
    {11, 0, WC_DESK, "It's a good game, I think."},
    {0, 0, WC_PUSH, "I think. It's fine. It's fine."},
};
static const char *const WN_CH_YN[] = {"YES", "NO"}, *const WN_CH_GREY[] = {"GREY", "GRAY", "DARK WHITE"};
#define WN_X_AGAIN "Yes. Like that. The first time is right, the second time is not."
#define WN_X_TRY "Not that one. It's the third note. Press 3. Take your time."
/* the level's rule in two short lines: on his clipboard, close up, with the news */
static const char *const WN_RULE_TX[WN_LEVELS][2] = {{"FIND 1", "WRONG NOTE"}, {"FIND 1", "WRONG NOTE"}, {"FIND 2", "WRONG NOTES"}, {"FIND 2", "THAT TRADED PLACES"}, {"FIND 1", "WRONG LINE ITEM"}, {"FIND 1", "OR PRESS ALL CLEAR"}, {"FIND 1", "EARLY OR LATE NOTE"}, {"FIND 1", "WRONG LINE ITEM OF 8"}, {"FIND 2", "WRONG LINE ITEMS"}, {"FIND 1", "THE ROOT MOVES"}, {"FIND 1", "LINE ITEM, ROOT MOVES"}, {"FIND 1 OR 2", "I WILL SAY WHICH"}};
/* the rule, said while the first play goes: on every round with two to find, and on the final inspection, where it is a different one each round */
static const char *const WN_L_RULE[WN_LEVELS] = {0, 0, "Two notes will be wrong. Please find both.", "Two notes will trade places. Please find both.", 0, "One line item is wrong. Or none.", "One note will come early, or late.", 0, "Two line items will be wrong. Please find both.", "The root will move. One note will be wrong.", "The root will move. One line item will be wrong.", 0};
static const char *const WN_L_DONE[] = {"That was every note. In order. Thank you for teaching me."};   /* then "Sincerely," and a blank where his name goes */
#define WN_NL(a) (sizeof(a) / sizeof(a[0]))
#define WN_U_LAST "One more. The right way this time. I'd just like to hear it."   /* (the recital's last melody) */
enum { WL_BACK, WL_ASK, WL_RIGHT, WL_WRONG, WL_UP, WL_LIVE, WL_CLEAR, WL_TWO, WL_BAR, WL_TIME, WL_ME_ASK, WL_ME, WL_ME_TWO, WL_ME_WRONG, WL_N };   /* the sets that rotate */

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

/* ---- the office beat: a bar is 8 eighths, as in the melodies, at the melody's speed. It never stops while you play; a miss drops it out for a moment */
static volatile uint16_t wnb_per = 240u;   /* an eighth, ms */
static volatile uint32_t wnb_pos, wnb_bar; /* ms into the bar, and the bar */
static volatile uint32_t wnb_rest;         /* silent for this long yet */
static volatile uint8_t wnb_lay;           /* how much of it plays: 1 the thump and the stapler, 2 and the typewriter, 3 and the bass, 4 and the paper, 5 all of it, with the bell */
/* the chords (from level 5): while a melody plays, each bar's own; between melodies, the level's progression, two bars a chord */
static const uint8_t WNC_LOOP[8][4] = {{0, 5, 3, 4}, {0, 3, 5, 4}, {0, 5, 1, 4}, {1, 4, 0, 5}, {3, 4, 5, 0}, {1, 4, 5, 3}, {3, 0, 1, 4}, {0, 4, 5, 3}};   /* levels 5 to 12 */
static uint8_t wnc_ch[WN_MAX_BARS], wnc_bars;      /* this melody's */
#define WNC_SEGS 9u
static struct { uint32_t at; uint8_t first, bars, second; } wnc_seg[WNC_SEGS];   /* where the sequence's plays start (ms): their first bar and how many, and whether they are on the second root */
static volatile uint32_t wnc_n;
static volatile int8_t wnc_now = -1;               /* the chord sounding, -1: none */
static uint32_t wnc_half;                          /* half bars since the last melody */
static volatile uint32_t wnb_turn;         /* when the sequence moves to the second root */

static void wn_hit(uint32_t k, float v)
{
    wns_vel[k] = v;
    wns_hit[k]++;
}
static uint32_t wn_pads(void)            /* do the pads play? from level 5 they are a part that joins as you go: after two right answers (on level 5 after the first, when he mentions the music). And always in his quiet moments */
{
    return wn.quiet || (wn.lvl >= WN_CHORD_LV && wn.prog >= (wn.lvl == WN_CHORD_LV ? 1u : 2u));
}
static void wn_chord_set(uint32_t d)     /* the pad moves to this chord (it stays where it is, if it is the same one), and the bass with it */
{
    static int32_t key;
    int32_t v[4], k;
    if (wnc_now != (int32_t)d || key != wns_root) {
        wn_voicing(wn.lvl, d, wns_root, v);
        for (k = 0; k < 4; k++)
            wns_pad[k] = v[k];
        wns_pad_n++;
    }
    key = wns_root;
    wnc_now = (int8_t)d;
    wns_bass = wns_root + wn_deg_off((int32_t)d);
}
static void wn_chords(uint32_t per)      /* on each half bar of the beat */
{
    if (!wn_pads()) {
        wns_bass = wns_root;
        return;
    }
    if (seq_on && wn.playing && wnc_n && seq_pos + 4u >= wnc_seg[0].at) {   /* a melody (4: the two clocks may be a tick apart) */
        uint32_t p = seq_pos + 4u, k = wnc_n - 1u, b;
        while (k && p < wnc_seg[k].at)
            k--;
        b = (p - wnc_seg[k].at) / (8u * per);
        if (b >= wnc_seg[k].bars)
            b = wnc_seg[k].bars - 1u;    /* (the last one rings on until the next play) */
        wns_root = KEY_NOTE0 + (int32_t)(wnc_seg[k].second ? wn.p.root2 : wn.p.root1);
        wnc_half = 0;
        wn_chord_set(wnc_ch[wnc_seg[k].first + b]);
        return;
    }
    wn_chord_set(WNC_LOOP[wn.lvl < WN_CHORD_LV ? 0u : wn.lvl - WN_CHORD_LV][wnc_half / 4u % 4u]);
    wnc_half++;
}
static void wn_beat_tick(void)           /* every ms */
{
    static const uint8_t VEL[16] = {9, 4, 7, 5, 8, 3, 6, 5, 9, 4, 7, 6, 8, 3, 7, 5};
    static uint32_t tail;
    static const uint16_t TYPE[2] = {0x4CCDu, 0xE5D7u};   /* a sixteenth a bit: he types in bursts */
    uint32_t p = wnb_pos, per = wnb_per, sub, st, bar = wnb_bar;
    float g;
    if (ui.state != ST_WN) {
        wnb_on = 0;
        if (tail && !--tail)
            wns_on = 0;
        return;
    }
    wns_on = 1;
    tail = 700;                          /* (the last sounds ring out after HOME) */
    if (!wnb_on || wnb_rest || wn.hush || !wn_pads()) {   /* no chords here, or the beat has dropped out: the pad fades */
        wns_pad_v = 0.0f;
        wnc_now = -1;
    }
    if (!wnb_on)
        return;
    if (seq_on && wn.playing)
        wns_root = KEY_NOTE0 + (int32_t)(seq_pos >= wnb_turn ? wn.p.root2 : wn.p.root1);
    if (p + 1u >= 8u * per) {
        wnb_pos = 0;
        wnb_bar = bar + 1u;
    } else
        wnb_pos = p + 1u;
    if (wnb_rest) {
        wnb_rest--;
        return;
    }
    if (wn.hush)
        return;
    sub = p % per;
    if (sub == 0u)
        st = p / per * 2u;
    else if (sub == per * 58u / 100u)    /* (a little swing) */
        st = p / per * 2u + 1u;
    else
        return;
    g = seq_on && wn.playing && wn.ph != WN_UP ? 0.55f : 0.85f;   /* quieter under a melody you have to listen to */
    if ((st & 7u) == 0u)
        wn_chords(per);
    if (wn_pads())
        wns_pad_v = g < 0.6f ? 0.40f : g;   /* (well under a melody you have to listen to) */
    if (wn.quiet) {                      /* a quiet moment: the office stops; only the pads, and a soft bass under each chord */
        if (st == 0u)
            wn_hit(WS_BASS, 0.45f);
        return;
    }
    if (st == 0u || st == 8u || (wnb_lay >= 5u && (st == 10u || (st == 15u && (bar & 1u)))))
        wn_hit(WS_THUMP, st < 9u ? g : g * 0.7f);
    if (st == 4u || st == 12u)
        wn_hit(WS_STAPLE, g);
    if (wnb_lay >= 2u && (TYPE[bar & 1u] >> st & 1u))
        wn_hit(WS_TYPE, g * 0.1f * (float)VEL[st]);
    if (wnb_lay >= 3u && (st == 0u || st == 6u || st == 8u || (st == 14u && (bar & 1u))))
        wn_hit(WS_BASS, st & 7u ? g * 0.7f : g);
    if (wnb_lay >= 4u && (st & 3u) == 2u)
        wn_hit(WS_PAPER, g * 0.8f);
    if (wnb_lay >= 5u && st == 12u && (bar & 3u) == 3u && g > 0.6f)
        wn_hit(WS_BELL, 0.5f);
}
static void wn_mel_tick(int32_t i)       /* the sequenced note sounding now (-1: none): his piano starts it once */
{
    if (i < 0 || seq_vo[i] != V_DESK) {
        wns_gate = 0;
        return;
    }
    if (i != wn_mel_i) {
        wn_mel_i = i;
        wns_mel = KEY_NOTE0 + seq_key[i];
        wns_mel_n++;
    }
    wns_gate = 1;
}

static void wn_beat_start(void)
{
    if (wnb_on)
        return;
    wnb_per = (uint16_t)(wn_unit() / 2u);
    wnb_pos = 0;
    wnb_bar = 0;
    wnb_rest = 0;
    wns_root = KEY_NOTE0 + WN_ROOT_LO;
    wnb_on = 1;
}
static void wn_layers(void)              /* each right answer adds a part, up to all of it */
{
    uint32_t l = 1u + wn.prog + (wn.lvl >= 5u ? 1u : 0u) + (wn.lvl >= 7u ? 1u : 0u);
    wnb_lay = (uint8_t)(l > 5u ? 5u : l);
}
static uint32_t wn_sync(uint32_t least)  /* ms from now to the beat's next half bar, at least this many: what starts then is in time */
{
    uint32_t per = wn_unit() / 2u, half = 4u * per, d;
    if (!wnb_on)
        return least;
    if (per != wnb_per) {                /* the speed was changed: the bar starts over */
        wnb_per = (uint16_t)per;
        wnb_pos = 0;
    }
    d = half - wnb_pos % half;
    while (d < least)
        d += half;
    return d;
}
static uint32_t wn_gap(uint32_t at, uint32_t t0)   /* after a play that started at t0: the next half bar, with a breath before it */
{
    uint32_t per = wn_unit() / 2u, half = 4u * per;
    return t0 + (at - t0 + 2u * per + half - 1u) / half * half;
}

static void wn_note(uint32_t *i, uint32_t at, uint32_t len, uint32_t key, uint32_t play, uint32_t box)
{
    if (*i >= SEQ_CAP)
        return;
    mv_sfx(*i, at, len, key, V_DESK);    /* the office's electric piano */
    wn.sq_play[*i] = (uint8_t)play;
    wn.sq_box[*i] = (uint8_t)box;
    (*i)++;
}

static void wn_seg(uint32_t at, uint32_t first, uint32_t bars, uint32_t second)   /* the chords from here in the sequence */
{
    if (wnc_n >= WNC_SEGS)
        return;
    wnc_seg[wnc_n].at = at;
    wnc_seg[wnc_n].first = (uint8_t)first;
    wnc_seg[wnc_n].bars = (uint8_t)bars;
    wnc_seg[wnc_n].second = (uint8_t)second;
    wnc_n++;
}

static void wn_seq_new(void)             /* before a sequence is filled: its chords and the root's move */
{
    wnb_turn = 0xFFFFFFFFu;
    wnc_n = 0;
    wnc_bars = (uint8_t)wn_harmony(&wn.p, wn.lvl, wnc_ch);
}

static uint32_t wn_add_play(uint32_t *i, uint32_t at, uint32_t play, uint32_t bar, uint32_t bars)   /* the melody, or some bars of it (when the root moved: the new root alone first, before the second play): -> the time after it */
{
    uint32_t tick = wn_unit() / 2u, k, t0 = bar == WN_ALL ? 0u : bar * WN_BAR, end = 0;
    if (play == 2u && wn.p.root2 != wn.p.root1) {
        wnb_turn = at;
        wn_note(i, at, 3u * tick, wn.p.root2, 0u, 0u);
        wn_seg(at, 0u, 1u, 1u);
        at += 4u * tick;
    }
    wn_seg(at, bar == WN_ALL ? 0u : bar, bar == WN_ALL ? wnc_bars : bars, play == 2u);
    for (k = 0; k < wn.p.n; k++) {
        uint32_t t = wn_at(&wn.p, play, k), len = wn_len(&wn.p, play, k);
        if (bar != WN_ALL && (wn_box(&wn.p, k) < bar || wn_box(&wn.p, k) >= bar + bars))
            continue;
        wn_note(i, at + (t - t0) * tick, len * tick * 85u / 100u, wn_key(&wn.p, play, k), play, wn_box(&wn.p, k));
        end = t - t0 + len;
    }
    return at + end * tick;
}

static void wn_hush(void)                /* stop what plays (the beat goes on) */
{
    seq_on = 0;
    voice_note = -1;
    wn.playing = 0;
}

static void wn_start_seq(uint32_t n, uint32_t end)
{
    seq_on = 0;
    seq_n = n;
    seq_end = end;
    wn.sq_n = (uint8_t)n;
    wn.playing = 1;
    eo_seq_start(0, 0);                  /* (his own lights: each note's answer key, as it sounds: wn_key_levels) */
}

static uint32_t wn_in_parts(void)        /* is PLAY on this melody two bars at a time? a long one (not where the root moves: that needs the whole of it) */
{
    return wn.p.bybar && wn.p.root1 == wn.p.root2;
}
static uint32_t wn_part_now(void)        /* the first bar of the part that is sounding */
{
    uint32_t k = wnc_n;
    while (k > 1u && seq_pos < wnc_seg[k - 1u].at)
        k--;
    return k ? wnc_seg[k - 1u].first : 0u;
}
static void wn_play_parts(uint32_t from) /* two bars the first way, the same two the second way, then the next two, to the end */
{
    uint32_t i = 0, at, t = 0, b, tick = wn_unit() / 2u, end = 0;
    wn_hush();
    wn_seq_new();
    wn.part = 1;
    at = wn.one_at = wn_sync(200u);
    for (b = from; b < wn.p.nbox && at + (4u * WN_BAR + 12u) * tick < 65000u; b += 2u) {   /* (as much as the sequencer's clock holds, at a slow speed) */
        t = at;
        at = wn_gap(wn_add_play(&i, at, 1u, b, 2u), t);
        if (b == from)
            wn.two_at = at;
        t = at;
        end = wn_add_play(&i, at, 2u, b, 2u);
        at = wn_gap(end, t);
    }
    wn_start_seq(i, end + 100u);
}

static void wn_play_both(void)           /* the original, then the changed one, on the beat */
{
    uint32_t i = 0, at;
    wn_hush();
    wn_seq_new();
    wn.part = 0;
    wn.one_at = wn_sync(200u);
    at = wn_add_play(&i, wn.one_at, 1u, WN_ALL, 1u);
    wn.two_at = wn_gap(at, wn.one_at);
    at = wn_add_play(&i, wn.two_at, 2u, WN_ALL, 1u);
    wn_start_seq(i, at + 100u);
}

static void wn_play_lesson(void)         /* a miss: a low, dull thud and the beat drops out; then both versions: all of a short melody; of a long one, only the bars that were wrong (or, if none was, the bar you pressed) */
{
    uint32_t i = 1, at, t, b, end = 0, m = wn.p.bad ? wn.p.bad : 1u << wn.pick;
    wn_hush();
    wn_seq_new();
    at = wn_sync(900u);
    wnb_rest = at;
    mv_sfx(0, 0, 160, 0, V_EPIANO);
    wn.sq_play[0] = 0xFFu;
    wn.sq_box[0] = 0;
    for (b = 0; b < wn.p.nbox; b++)
        if (!wn.p.bybar || (m >> b & 1u)) {
            uint32_t bar = wn.p.bybar ? b : WN_ALL;
            t = at;
            at = wn_gap(wn_add_play(&i, at, 1u, bar, 1u), t);
            t = at;
            end = wn_add_play(&i, at, 2u, bar, 1u);
            at = wn_gap(end, t);
            if (!wn.p.bybar)
                break;
        }
    wn_start_seq(i, end + 100u);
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

static uint32_t wn_told(void)            /* you know who plays the wrong notes: from the middle of level 9 */
{
    return wn.lvl > WN_TELL || (wn.lvl == WN_TELL && wn.told);
}

static void wn_round(void)
{
    const wn_level_t *r;
    eo_seed_once();
    wn.p.round = wn.prog;
    wn.p.miss = wn.missed;
    wn_generate(wn.lvl, set.root, &eo_seed, &wn.p);
    r = wn_rule();
    wn.tries = 0;
    wn.quiet = wn.hush = 0;
    wn.found = 0;
    wn.pick = 0xFFu;
    wn.open = 0;
    wn.asked = 0;
    wn.nudged = 0;
    wn.live = 1;
    wn.ph = WN_LISTEN;
    wn_beat_start();
    if (wn.p.hard)
        wn_say(WN_T_HARD, 0);            /* (what there is to find is on his clipboard, and he says it again) */
    else if (wn.missed == 2u)            /* (the round is easier now; he doesn't say that) */
        wn_say(WN_T_MISSES, 0);
    else if (wn.lvl >= WN_LEVELS || r->wrong > 1u)
        wn_say(WN_L_RULE[wn.p.row - 1u], 0);
    else if (wn_told())
        wn_say(wn_pick(WL_ME_ASK, WN_L_ASK_ME, WN_NL(WN_L_ASK_ME)), 0);
    else
        wn_say(wn_pick(WL_ASK, WN_L_ASK, r->wrong == 1u && !r->clear && r->change != WN_CH_TIME ? 3u : 2u), 0);
    wn_play_both();
    app_say("LISTEN", "");
}

static void wn_title(void)
{
    wn.ph = WN_TITLE;
    wn_hush();
    wnb_on = 0;
    if (wn.visits <= 1u)
        wn_say(WN_L_HELLO[0], 0);
    else
        wn_say(wn.visits >= 3u ? WN_L_BACK[2] : wn_pick(WL_BACK, WN_L_BACK, 2u), wn.visits);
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
    wn_hush();
    seq_lit = 0;
    wnb_on = 0;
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

static uint32_t wn_find(uint32_t lvl, uint32_t at)   /* the run for this place (WN_NOCARD: there is none) */
{
    uint32_t c;
    for (c = 0; c < WN_NL(WN_CARD); c++)
        if (WN_CARD[c].lvl == lvl && WN_CARD[c].at == at)
            return c;
    return WN_NOCARD;
}
static uint32_t wn_kind(void)            /* what he is telling you: WN_AT_INTRO, WN_AT_MEMO, or a chat or a story */
{
    return wn.card == WN_NOCARD ? 0u : WN_CARD[wn.run].at;
}

static void wn_demo(uint32_t play)       /* four notes to explain the game with: the third one is wrong the second time (3: both plays) */
{
    static const int8_t A[4] = {0, 4, 7, 12}, B[4] = {0, 4, 6, 12};
    uint32_t i;
    for (i = 0; i < 4u; i++) {
        wn.p.a[i] = A[i];
        wn.p.b[i] = B[i];
        wn.p.at[i] = (uint8_t)(i * 2u);
        wn.p.dur[i] = 2;
    }
    wn.p.n = wn.p.nbox = 4;
    wn.p.bybar = 0;
    wn.p.row = 1;
    wn.p.bad = 4;
    wn.p.td = 0;
    wn.p.root1 = wn.p.root2 = WN_ROOT_LO;
    wn_seq_new();
    i = 0;
    {
        uint32_t t = wn_sync(play == 3u ? 200u : 900u), end;
        if (play == 3u)
            t = wn_gap(wn_add_play(&i, t, 1u, WN_ALL, 1u), t);
        end = wn_add_play(&i, t, play == 1u ? 1u : 2u, WN_ALL, 1u);
        wn_start_seq(i, end + 100u);
    }
}

static void wn_card_show(uint32_t c)     /* one of his cards */
{
    wn_hush();
    wn.card = (uint8_t)c;
    wn.ph = WN_NEXT;
    wn.t0 = plat_ms();
    wn.tag = 0;
    wn.replied = 0;
    wn.shot = WN_CARD[c].shot;
    wn.hush = !WN_CARD[c].lvl && WN_CARD[c].at == WN_HUSH;
    if (wn_kind() == WN_AT_INTRO && wn.shot == WC_WIDE)
        wn_beat_start();                 /* "That sound is the copier." */
    if (wn.shot == WC_DEMO1 || wn.shot == WC_DEMO2)
        wn_demo(wn.shot == WC_DEMO1 ? 1u : 2u);
    if (wn.shot == WC_YESNO || wn.shot == WC_QUIZ) {
        wn.ph = WN_ASK;
        app_say(wn.shot == WC_YESNO ? WN_CARD[wn.run].lvl == 6u ? "NOT INTERESTING" : WN_CARD[wn.run].lvl > 1u ? "GETTING BETTER" : "WERE YOU LISTENING" : "FAVORITE COLOR", wn.shot == WC_YESNO ? "YES OR NO" : "GREY OR GRAY");
    }
    wn_say(WN_CARD[c].line, 0);
}
static void wn_run(uint32_t c)
{
    wn.run = (uint8_t)c;
    wn.quiet = WN_CARD[c].at < WN_AT_MEMO && (WN_CARD[c].at & WN_QUIET);
    if (wn.quiet)
        wnc_half = 0;                    /* (its chords start from the root) */
    if (WN_CARD[c].lvl == WN_TELL && WN_CARD[c].at && WN_CARD[c].at < WN_AT_MEMO)
        wn.told = 1;
    wn_card_show(c);
}
static void wn_talk_next(uint32_t skip)  /* the next card (or none of the rest), then the level's news if it is still to come, then the melody */
{
    if (!skip && wn.card != WN_NOCARD && wn.card + 1u < WN_NL(WN_CARD) && !WN_CARD[wn.card + 1u].lvl) {
        wn_card_show(wn.card + 1u);
        return;
    }
    wn.card = WN_NOCARD;
    if (wn.q_memo) {
        wn.q_memo = 0;
        wn_beat_start();
        wn_run(wn_find(wn.lvl, WN_AT_MEMO));
        return;
    }
    wn_round();
}

static uint32_t wn_chat(void)            /* before a melody he may have something to say: the next chat this level is ready for */
{
    uint32_t k, c = wn.chat;
    for (k = 0; k < WN_NL(WN_CARD); k++) {
        c = c + 1u < WN_NL(WN_CARD) ? c + 1u : 0u;
        if (WN_CARD[c].lvl && !WN_CARD[c].at && wn.lvl >= WN_CARD[c].lvl) {
            wn.chat = (uint8_t)c;
            wn_run(c);
            return 1;
        }
    }
    return 0;
}

static void wn_begin_level(void)
{
    wn.prog = 0;
    wn.quiet = wn.hush = 0;
    wn.told = 0;
    wn.nudges = wn.missed = 0;
    wn.p.n = 0;
    wn.chat_ago = 0;
    wn.card = WN_NOCARD;
    wn.q_memo = wn.lvl > 1u;
    wn_layers();
    if (wn.lvl == 1u || !(WN_SAVE & WN_MET)) {   /* he introduces himself and explains the game: the first time, and on level 1 */
        if (!(WN_SAVE & WN_MET)) {
            WN_SAVE |= WN_MET;
            set_dirty = 1;
        }
        wn_run(wn_find(1, WN_AT_INTRO));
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

static uint32_t wn_choices(void)
{
    return wn.shot == WC_QUIZ ? 3u : 2u;
}

static void wn_reply(uint32_t k)         /* you answered his question: a card, and then he goes on */
{
    uint32_t quiz = wn.shot == WC_QUIZ;
    wn.ph = WN_NEXT;
    wn.t0 = plat_ms();
    wn.replied = 1;
    if (quiz) {
        wn.shot = k == 2u ? WC_EYES : WC_FULL;
        wn_say(k == 2u ? "That's my second favorite. Close." : k == 1u ? "Also correct. That's the American spelling. It's a little more relaxed." : "Correct. You were listening.", 0);
    } else if (WN_CARD[wn.run].lvl == 6u) {  /* "Am I not interesting?" */
        wn.shot = k == 0u ? WC_EYES : WC_PUSH;
        wn_say(k == 0u ? "Yes, I'm not? Or yes, I am? I'll put down yes." : "No, I'm not? Or no, I'm not not? I'll put down no.", 0);
    } else if (WN_CARD[wn.run].lvl > 1u) {   /* "Are they getting better?" */
        wn.shot = k == 0u ? WC_PUSH : WC_EYES;
        wn_say(k == 0u ? "I'll let them know. They're going to be so calm about it." : "That's fair. I'll tell them gently. They know.", 0);
    } else {
        wn.shot = k == 0u ? WC_FULL : WC_CLIP;
        wn_say(k == 0u ? "Thank you. Nobody has ever made it to the drawer." : "Understood. I'll start over. I have a paperclip collection.", 0);
    }
}

static void wn_right(void)               /* found it (or both): a right answer; only a first try counts */
{
    uint32_t pos = 1;
    const wn_level_t *r = wn_rule();
    while (pos < WN_MAX_BOX && !(wn.p.bad >> (pos - 1u) & 1u))
        pos++;                           /* the (first) box that was wrong */
    wn_hush();
    wn.ph = WN_RIGHT;
    wn.t0 = plat_ms();
    wn.card = WN_NOCARD;
    wn.tag = 1;
    wn_hit(WS_STAPLE, 1.0f);             /* filed: stapled, and the bell */
    wn_hit(WS_BELL, 1.0f);
    wn.missed = 0;
    if (!wn.tries)
        wn.prog++;
    wn_layers();
    app_say("CORRECT", wn.live ? "CAUGHT LIVE" : "");
    wn_pick_shot();
    if (wn_told() && !(wn.live && wn.p.bad))
        wn_say(!wn.p.bad ? WN_M_CLEAR : r->change == WN_CH_TIME ? WN_M_TIME : r->wrong > 1u ? wn_pick(WL_ME_TWO, WN_L_TWO_ME, WN_NL(WN_L_TWO_ME)) : wn_pick(WL_ME, WN_L_RIGHT_ME, WN_NL(WN_L_RIGHT_ME)), 0);
    else if (!wn.p.bad)
        wn_say(wn_pick(WL_CLEAR, WN_L_RIGHT_CLEAR, WN_NL(WN_L_RIGHT_CLEAR)), 0);
    else if (wn.live)
        wn_say(wn_pick(WL_LIVE, WN_L_LIVE, WN_NL(WN_L_LIVE)), 0);
    else if (r->wrong > 1u)
        wn_say(wn_pick(WL_TWO, WN_L_RIGHT_TWO, WN_NL(WN_L_RIGHT_TWO)), 0);
    else if (wn.p.bybar)
        wn_say(wn_pick(WL_BAR, WN_L_RIGHT_BAR, WN_NL(WN_L_RIGHT_BAR)), pos);
    else if (r->change == WN_CH_TIME)
        wn_say(wn_pick(WL_TIME, WN_L_RIGHT_TIME, WN_NL(WN_L_RIGHT_TIME)), pos);
    else
        wn_say(wn_pick(WL_RIGHT, WN_L_RIGHT, WN_NL(WN_L_RIGHT)), pos);
}

static void wn_wrong(void)               /* both versions again, the answer marked */
{
    wn.ph = WN_TEACH;
    wn.wince_at = plat_ms() | 1u;
    wn.missed += wn.missed < 9u;
    wn.tries++;
    if (!wn.p.bad)
        wn_say(wn_told() ? WN_M_FALSE : WN_W_FALSE, 0);
    else if (wn.pick >= wn.p.nbox)
        wn_say(wn_told() ? WN_M_MISSED : WN_W_MISSED, 0);
    else if (wn_told())
        wn_say(wn_pick(WL_ME_WRONG, WN_L_WRONG_ME, WN_NL(WN_L_WRONG_ME)), 0);
    else if (wn.p.bybar)
        wn_say(wn_rule()->wrong > 1u ? wn_pick(WL_WRONG, WN_L_WRONG_BAR + 1, WN_NL(WN_L_WRONG_BAR) - 1u) : wn_pick(WL_WRONG, WN_L_WRONG_BAR, WN_NL(WN_L_WRONG_BAR)), 0);
    else
        wn_say(wn_pick(WL_WRONG, WN_L_WRONG, WN_NL(WN_L_WRONG)), 0);
    wn_play_lesson();
    app_say("INCORRECT", "");
}

static void wn_promote(void)             /* the level is passed: the beat stops for three flat notes, the same pitch (a celebration, by procedure), then the whole office plays the melody the right way */
{
    uint32_t k, i = 3, per = wn_unit() / 2u, at;
    wn_hush();
    wn_seq_new();
    wnb_lay = 5;
    at = wn_sync(300u);
    wnb_rest = at + 8u * per;
    for (k = 0; k < 3u; k++) {
        mv_sfx(k, at + k * 2u * per, k == 2u ? 2u * per : per, 14, V_TRI);
        wn.sq_play[k] = 0xFFu;
        wn.sq_box[k] = 0;
    }
    at = wn_add_play(&i, at + 8u * per, 1u, WN_ALL, 1u);
    wn_start_seq(i, at + 100u);
}

static void wn_finish(void)              /* the recital is over */
{
    wn_hush();
    wnb_on = 0;                          /* the copier stops */
    wn.ph = WN_DONE;
    wn_say(WN_L_DONE[0], 0);
    app_say("ALL LEVELS", "COMPLETE");
}

static void wn_after(void)               /* a right answer's line is done: the level is passed, or he has something to say, or the next round */
{
    uint32_t c;
    if (wn.prog >= wn_level(wn.lvl)->rounds) {
        wn_hush();
        if (WN_TOP < wn.lvl) {           /* a level passed is kept, now */
            WN_SAVE = (uint8_t)((WN_SAVE & WN_MET) | wn.lvl);
            set_dirty = 1;
            store_now();
        }
        if (wn.lvl >= WN_LEVELS) {       /* the end of his recital: the last melody once more, all of it right */
            wn.ph = WN_UP;
            wn.t0 = plat_ms();
            wn_promote();
            wn_say(WN_U_LAST, 0);
            app_say("RECITAL", "LAST MELODY");
        } else {
            wn.ph = WN_UP;
            wn.t0 = plat_ms();
            wn_promote();
            wn_say(wn.lvl == 1u ? WN_U_FIRST : wn_pick(WL_UP, WN_L_UP, WN_NL(WN_L_UP)), wn.lvl + 1u);
            app_say("LEVEL UP", "");
        }
        return;
    }
    c = wn_find(wn.lvl, wn.prog);
    if (c == WN_NOCARD)
        c = wn_find(wn.lvl, wn.prog | WN_QUIET);
    if (c != WN_NOCARD) {
        wn.chat_ago = 0;
        wn_run(c);
        return;
    }
    if (++wn.chat_ago >= 2u) {           /* every other melody or so he has something on his mind */
        wn.chat_ago = 0;
        if (wn_chat())
            return;
    }
    wn_round();
}

static void wn_try(uint32_t new_keys)    /* the explanation: press 3 */
{
    uint32_t k;
    for (k = 0; k <= (uint32_t)WN_KEY_MAX; k++) {
        int box;
        if (!(new_keys & (1u << k)))
            continue;
        box = wn_box_of_key(&wn.p, k);
        if (box < 0 || (uint32_t)box >= wn.p.nbox)
            continue;
        if (wn.p.bad >> box & 1u) {
            wn_hit(WS_STAPLE, 1.0f);
            wn_hit(WS_BELL, 1.0f);
            wn_talk_next(0);
        } else {
            wn.wince_at = plat_ms() | 1u;
            wn_say(WN_X_TRY, 0);
            wn_demo(2);                  /* hear it once more */
        }
        return;
    }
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
        if (!wn.open || seq_pos < wn.one_at)
            return;                      /* (the first play: a key now would be a guess; and a replay that hasn't started yet) */
        /* fall through */
    case WN_SPOT:
        if (new_btn & (1u << B_PLAY)) {  /* both again: it starts on the beat */
            wn.nudges = WN_NUDGES;       /* (you know about PLAY) */
            wn.live = 0;
            if (wn_in_parts()) {         /* a long one: two bars at a time, and PLAY again goes on to the next two */
                uint32_t from = wn.ph == WN_LISTEN && wn.part ? (wn_part_now() + 2u) % wn.p.nbox : 0u;
                wn_say(WN_T_PARTS, 0);
                wn.ph = WN_LISTEN;
                wn.asked = 1;            /* (what he just said stays) */
                wn_play_parts(from);
                return;
            }
            wn_say(WN_L_AGAIN[0], 0);
            wn.ph = WN_LISTEN;
            wn.asked = 0;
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
            else {                       /* one of two (the melody goes on, if it is still playing) */
                wn.t0 = plat_ms();
                wn.asked = 1;
                wn_hit(WS_STAPLE, 1.0f);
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
        if ((new_btn & (1u << B_PLAY)) && wn.shot == WC_AGAIN && !wn.replied) {   /* he asked you to: both again, and then he goes on by himself */
            wn.replied = 1;
            wn_say(WN_X_AGAIN, 0);
            wn_demo(3);
        } else if (new_btn & (1u << B_PLAY))
            wn_talk_next(1);
        else if (new_keys && wn.shot == WC_TRY)
            wn_try(new_keys);
        else if (new_keys)
            wn_talk_next(0);
        return;
    case WN_UP:
        if (plat_ms() - wn.t0 >= 700u && (new_btn & (1u << B_PLAY))) {
            if (wn.lvl >= WN_LEVELS) {
                wn_finish();
                return;
            }
            wn_hush();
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
    if (wn.ph == WN_LISTEN && seq_on && seq_pos >= wn.two_at && !(wn.open && wn.asked)) {   /* the second play starts: you may answer */
        wn.open = 1;
        wn.asked = 1;
        wn_say(wn_task(), 0);
    }
    if (wnb_on) {                        /* once there is a typewriter to it, his head goes with the stapler */
        uint32_t half = 4u * wnb_per, p = wnb_pos % half;
        uint8_t nd = (uint8_t)(wnb_lay >= 2u && !wnb_rest && p >= half / 2u && p < half / 2u + 150u);
        if (nd != wn.nod) {
            wn.nod = nd;
            ui.redraw = 1;
        }
    }
    if (wn.playing && !seq_on) {         /* the plays are over */
        wn.playing = 0;
        if (wn.ph == WN_LISTEN) {
            wn.ph = WN_SPOT;
            wn.live = 0;
            wn.open = 1;
            wn.t0 = now;
            if (!wn.asked)
                wn_say(wn_task(), 0);
            wn.asked = 1;
            app_say(wn.p.bybar ? "WHICH LINE ITEM" : "WHICH POSITION", "");
        }
        else if (wn.ph == WN_UP && wn.lvl >= WN_LEVELS)
            wn_finish();
        ui.redraw = 1;
    }
    if (wn.ph == WN_SPOT && wn.nudged < 2u && !wn.found && now - wn.t0 >= WN_LONG_AT) {
        wn.nudged = 2;
        wn_say(wn_in_parts() ? WN_T_LONG_BAR : WN_T_LONG, 0);
    }
    if (wn.ph == WN_SPOT && !wn.nudged && wn.nudges < WN_NUDGES && !wn.found && now - wn.t0 >= WN_NUDGE_AT) {
        wn.nudged = 1;
        wn.nudges++;
        wn_say(wn_in_parts() ? WN_T_NUDGE_BAR : WN_T_NUDGE, 0);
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
    {                                    /* a wrong pick: he winces, where he sits */
        uint32_t t = now - wn.wince_at;
        uint8_t w = 0;
        if (!(wn.ph == WN_TEACH || (wn.ph == WN_NEXT && wn.shot == WC_TRY)) || (wn.wince_at && t >= WN_WINCE_MS && t < 0x80000000u))
            wn.wince_at = 0;
        if (wn.wince_at)
            w = t < 0x80000000u && t >= 60u && t < WN_WINCE_MS - 160u ? 2u : 1u;
        if (w != wn.wince) {
            wn.wince = w;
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
    else if (wn.ph == WN_NEXT && wn.shot != WC_TRY && !wn.playing && now - wn.t0 >= (wn.quiet ? 3600u : wn.shot == WC_AGAIN && !wn.replied ? 8000u : 2200u) + (uint32_t)eo_strlen(wn.line) * 40u)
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
    if (wn.ph == WN_TITLE || wn.ph == WN_UP || wn.ph == WN_DONE || (wn.ph == WN_NEXT && wn.shot < WC_DEMO1))
        return;
    s = wn_sounding(&pl);
    if (wn.ph == WN_LISTEN || wn.ph == WN_TEACH || wn.ph == WN_NEXT) {     /* the answer keys glow, and each lights as its note sounds: the first note is key 1, the second key 2 (never the pitch: that would give the change away) */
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
    if (wn.ph == WN_LISTEN)
        *mid = wn_box_keys(wn.found);
    if (wn.ph == WN_NEXT && wn.shot == WC_TRY)
        *mid = wn_box_keys(wn.p.bad);    /* "It's the lit key." */
    if (wn.ph == WN_TEACH || wn.ph == WN_RIGHT)
        *mid = wn_box_keys(wn_answer());   /* the answer, brighter than the rest */
}

/* ---- the screen: graph paper, the inspector, his clipboard, the numbered positions, and what he says */
#define WN_INK EO_RGB(185, 175, 155)
static int32_t wn_px(const void *s, int32_t x, int32_t y)   /* one pixel of him: the pose, his portrait's head, and his eyes when they move */
{
    static const uint8_t *const RUNS[3] = {WN_POSE_CLIP, WN_POSE_BACK, WN_POSE_LUNCH};
    if (wn.wince && wn.pose != WP_BACK && y >= 17 && y <= 26 && x >= 53 && x <= 62) {   /* the wince: this eye only, 10 x 10, a bit a pixel: the outline, the white, the creases (the rest is his face) */
        static const uint16_t LINE[2][10] = {{0x000, 0x000, 0x000, 0x0FC, 0x132, 0x132, 0x0FC, 0x000, 0x000, 0x000}, {0x000, 0x000, 0x000, 0x1FC, 0x166, 0x0F8, 0x000, 0x000, 0x000, 0x000}};
        static const uint16_t WHITE[2][10] = {{0x000, 0x000, 0x000, 0x000, 0x0CC, 0x0CC, 0x000, 0x000, 0x000, 0x000}, {0x000, 0x000, 0x000, 0x000, 0x098, 0x000, 0x000, 0x000, 0x000, 0x000}};
        static const uint16_t FOLD[2][10] = {{0x000, 0x000, 0x000, 0x000, 0x000, 0x001, 0x000, 0x001, 0x0FC, 0x000}, {0x000, 0x000, 0x000, 0x000, 0x000, 0x001, 0x002, 0x0F8, 0x000, 0x000}};
        uint32_t w = wn.wince - 1u, b = 0x200u >> (x - 53);
        return spr_pal[LINE[w][y - 17] & b ? 14u : WHITE[w][y - 17] & b ? 1u : FOLD[w][y - 17] & b ? 7u : 5u];
    }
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
    mrect(0, 0, 240, 158, wn.quiet ? EO_RGB(30, 34, 48) : EO_RGB(58, 59, 54));   /* (a quiet moment: the lights are low) */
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
        wn_paint(t < 1500u || wn.quiet ? WP_IDLE : WP_THUMB, 90, 66, 1, 1);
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
    case WC_RULE:                        /* the level's rule, close up on his clipboard */
        mrect(28, 14, 184, 144, EO_RGB(120, 92, 60));
        mrect(34, 20, 172, 138, EO_RGB(232, 228, 214));
        mrect(90, 8, 60, 14, EO_RGB(150, 150, 150));
        {
            const char *const *u = WN_RULE_TX[wn.lvl - 1u];
            mtext(120 - text_w(&FONT_S, "NEW RULE") / 2, 34, &FONT_S, "NEW RULE", EO_RGB(150, 40, 40));
            mrect(50, 56, 140, 1, EO_RGB(170, 170, 160));
            mtext(120 - text_w(&FONT_L, u[0]) / 2, 66, &FONT_L, u[0], EO_RGB(30, 30, 30));
            mtext(120 - text_w(&FONT_S, u[1]) / 2, 116, &FONT_S, u[1], EO_RGB(60, 60, 60));
        }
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
        if (wn.live) {
            int32_t w = text_w(&FONT_XS, "CAUGHT LIVE") + 10;
            mrect(236 - w, 4, w, 19, C_AMB);
            mtext(241 - w, 7, &FONT_XS, "CAUGHT LIVE", C_BLACK);
        }
    }
    wn_says();
    if (wn.line)
        pp_wrap(10, 164, 220, &FONT_S, wn.line, C_WHITE, 17, 0);
}

static const char *wn_look(void)         /* what there is to find, in two or three words: on his clipboard all through the round */
{
    const wn_level_t *r = wn_rule();
    if (wn.p.bybar)
        return r->clear ? "1 LINE OR NONE" : r->wrong > 1u ? "2 WRONG LINES" : "1 WRONG LINE";
    return r->change == WN_CH_SWAP ? "2 TRADED PLACES" : r->change == WN_CH_TIME ? "1 EARLY OR LATE" : r->wrong > 1u ? "2 WRONG NOTES" : "1 WRONG NOTE";
}
static void wn_star(int32_t x, int32_t y)   /* a small gold sticker, 7 pixels */
{
    static const uint8_t R[7][2] = {{3, 1}, {3, 1}, {0, 7}, {1, 5}, {1, 5}, {1, 5}, {0, 7}};
    int32_t i;
    for (i = 0; i < 7; i++)
        mrect(x + R[i][0], y + i, R[i][1], 1, EO_RGB(214, 160, 30));
    mrect(x + 3, y + 6, 1, 1, EO_RGB(232, 228, 214));
}

static void wn_scene(uint32_t now)
{
    static const char *const PL[9] = {"C", "D", "E", "F", "G", "A", "B", "C", "D"};
    uint32_t pl = 0, i, n = wn.p.n ? wn.p.nbox : 0u, clear = n && wn_rule()->clear;
    int32_t s = wn_sounding(&pl), x0, y;
    char lb[24];
    if ((wn.ph == WN_RIGHT || wn.ph == WN_NEXT) && wn.shot && wn.shot < WC_DEMO1) {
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
        wn_paint(wn.ph == WN_RIGHT || wn.ph == WN_UP ? WP_THUMB : WP_IDLE, 62 - 48 * z / 256, 72 - 22 * z / 256 + (wn.nod && !wn.wince ? 3 : 0), z, 256);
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
        case WN_LISTEN:
            if (wn.part) {               /* which two bars, and which way */
                uint32_t k = wnc_n, b;
                while (k > 1u && seq_pos < wnc_seg[k - 1u].at)
                    k--;
                b = wn_part_now();
                lb[0] = 0;
                text_cat(lb, "LINES 1-2");
                lb[6] = (char)('1' + b);
                lb[8] = (char)('2' + b);
                h = lb;
                t = k && wnc_seg[k - 1u].second ? "THE OTHER WAY" : "THE RIGHT WAY";
                break;
            }
            h = s >= 0 && pl == 2u ? "PLAY 2 OF 2" : s >= 0 && pl == 1u ? "PLAY 1 OF 2" : "LISTEN"; t = wn_look(); break;
        case WN_SPOT:
            h = wn.found ? "AND WHICH" : wn.p.bybar ? wn_rule()->wrong > 1u ? "WHICH LINES" : "WHICH LINE" : wn_rule()->wrong > 1u ? "WHICH TWO" : "WHICH ONE";
            t = wn.found ? "OTHER ONE?" : wn.p.bybar ? wn_rule()->wrong > 1u ? "ARE WRONG?" : "IS WRONG?" : wn_rule()->change == WN_CH_SWAP ? "TRADED PLACES?" : wn_rule()->change == WN_CH_TIME ? "WAS OFF TIME?" : "CHANGED?";
            break;
        case WN_RIGHT: h = "CORRECT"; t = wn.live ? "CAUGHT LIVE" : "FILED"; tc = EO_RGB(40, 110, 50); break;
        case WN_TEACH: h = "INCORRECT"; t = wn.playing ? "FOR REFERENCE" : "ANY KEY: NEXT"; tc = EO_RGB(150, 40, 40); break;
        case WN_NEXT: 
            h = wn.shot == WC_DEMO1 ? "PLAY 1 OF 2" : wn.shot == WC_DEMO2 ? "PLAY 2 OF 2" : wn.shot == WC_AGAIN ? (wn.replied ? (s >= 0 && pl == 2u ? "PLAY 2 OF 2" : "PLAY 1 OF 2") : "PLAY") : wn.shot == WC_TRY ? "YOUR TURN" : wn_kind() == WN_AT_INTRO ? "HELLO" : wn_kind() == WN_AT_MEMO ? "MEMO" : wn_told() && wn.lvl == WN_TELL && WN_CARD[wn.run].lvl == WN_TELL && WN_CARD[wn.run].at ? "CORRECTION" : "UNRELATED";
            t = wn.shot == WC_DEMO1 ? "ALL CORRECT" : wn.shot == WC_DEMO2 ? "1 WRONG NOTE" : wn.shot == WC_AGAIN ? "HEAR IT AGAIN" : wn.shot == WC_TRY ? "PRESS 3" : "ANY KEY: NEXT";
            break;
        case WN_UP: h = wn.lvl >= WN_LEVELS ? "RECITAL" : "PROMOTION"; t = wn.lvl >= WN_LEVELS ? "LAST MELODY" : "PLAY: NEXT LEVEL"; tc = EO_RGB(40, 110, 50); break;
        case WN_ASK: h = "A QUESTION"; t = "PRESS ONE"; break;
        case WN_DONE: h = "COMPLETE"; t = "PLAY: AGAIN"; break;
        }
        mtext(184 - text_w(&FONT_S, h) / 2, 46, &FONT_S, h, EO_RGB(30, 30, 30));
        mrect(138, 66, 92, 1, EO_RGB(170, 170, 160));
        mtext(184 - text_w(&FONT_XS, t) / 2, 74, &FONT_XS, t, tc);
        if (wn.ph == WN_LISTEN && wn.part && wn_rule()->wrong < 2u) {
            mtext(184 - text_w(&FONT_XS, "PLAY: NEXT TWO") / 2, 88, &FONT_XS, "PLAY: NEXT TWO", EO_RGB(110, 110, 100));
        } else if (wn.ph == WN_SPOT && wn.p.tune == 0xFFu && wn_rule()->wrong < 2u) {
            mtext(184 - text_w(&FONT_XS, "PLAY: HEAR AGAIN") / 2, 88, &FONT_XS, "PLAY: HEAR AGAIN", EO_RGB(110, 110, 100));
        } else if (wn.ph == WN_NEXT) {
            const char *sk = wn.shot == WC_AGAIN && !wn.replied ? "ANY KEY: NEXT" : "PLAY: SKIP";
            mtext(184 - text_w(&FONT_XS, sk) / 2, 88, &FONT_XS, sk, EO_RGB(110, 110, 100));
        } else if (wn.ph == WN_TITLE) {
            mtext(184 - text_w(&FONT_XS, "K1: LEVEL") / 2, 88, &FONT_XS, "K1: LEVEL", EO_RGB(110, 110, 100));
        } else if (wn.ph == WN_UP) {     /* the stickers so far, one a level */
            uint32_t c = WN_TOP;
            for (i = 0; i < c; i++)
                wn_star(184 - (int32_t)c * 4 + (int32_t)i * 8, 90);
        } else if (n && (wn.ph == WN_LISTEN || wn.ph == WN_SPOT) && wn_rule()->wrong > 1u) {   /* two to find: a box to tick for each */
            for (i = 0; i < 2u; i++) {
                int32_t x = 170 + (int32_t)i * 16;
                mrect(x, 91, 12, 12, EO_RGB(60, 60, 60));
                mrect(x + 1, 92, 10, 10, i < wn_count(wn.found) ? EO_RGB(60, 150, 70) : EO_RGB(232, 228, 214));
            }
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
            mrect(x, 121, 72, 22, c == 3u ? i == 2u ? EO_RGB(200, 200, 196) : EO_RGB(110, 110, 110) : EO_RGB(70, 68, 60));
            mtext(x + 36 - text_w(&FONT_XS, w[i]) / 2, 126, &FONT_XS, w[i], c == 3u && i == 2u ? C_BLACK : C_WHITE);
            mtext(x + 36 - text_w(&FONT_XS, PL[i]) / 2, 145, &FONT_XS, PL[i], C_GRAY);
        }
    }
    /* the numbered positions, over the keys they stand for */
    if (n && wn.ph != WN_ASK && wn.ph != WN_TITLE && wn.ph != WN_UP && wn.ph != WN_DONE && (wn.ph != WN_NEXT || wn.shot >= WC_DEMO1)) {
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
            if (wn.ph == WN_RIGHT || wn.ph == WN_SPOT || wn.ph == WN_LISTEN ? wn.found >> i & 1u : 0u) {
                bg = EO_RGB(60, 150, 70);
                fg = C_WHITE;
            }
            if (wn.ph == WN_NEXT && wn.shot == WC_TRY && (wn.p.bad >> i & 1u)) {   /* "Press 3." */
                bg = C_AMB;
                fg = C_BLACK;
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
