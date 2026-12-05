/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 asilagy */
/* Name That Interval (Van): the intervals, the levels, and what Van says. The game's code is eo_van_game.h.
 * Every line here is also in the Van dialogue sheet (kept in sync): when a line changes, the sheet changes with it.
 * A card that starts with '*' is an action line (something the art does not show), and one that starts with '#' is Van's
 * symbol-font gibberish. '~' is e-acute, as elsewhere. */
#pragma once
#include <stdint.h>

#define VAN_LEVELS 9u                    /* level 9 is the hard mode, after the win (the root moves; 9ths, 11ths and 13ths) */
#define VAN_FIXED 8u                     /* the levels before it, the ones that win the game */
#define VAN_PL_T2_TRIES 3u               /* Play tier 2: the third wrong note ends the tries (no count; Van counts it out) */
#define VAN_MISS_BACK 2u                 /* a wrong answer (the first miss on a question) sets the level's progress back by this many (never below 0) */
#define VAN_ROUNDS 6u                    /* intervals named right to graduate a level */
#define VAN_MAX_KEYS 4u
#define VAN_BEATS 3u                     /* chat beats between questions (a first guess: it sets how much of a visit is hangout) */
static const uint8_t van_answer_key[VAN_MAX_KEYS] = {7, 9, 11, 12};   /* A C4, B D4, C E4, D F4: the white keys from C (they were F4 to B4) */

typedef struct { uint8_t semi; const char *name; const char *joke; } van_iv_t;   /* index = semitones - 1 */
static const van_iv_t van_iv[21] = {
    {1, "MINOR 2ND", "A second. Tiny. Goldfish-memory tiny. Three of those and she's forgotten the first."}, {2, "MAJOR 2ND", "A second. Like the time kind. ...Both go by before I'm ready."}, {3, "MINOR 3RD", 0}, {4, "MAJOR 3RD", 0}, {5, "FOURTH", 0},
    {6, "TRITONE", "Tritone? That's the one giving sus."}, {7, "FIFTH", "A fifth's the chill one."}, {8, "MINOR 6TH", 0},
    {9, "MAJOR 6TH", 0}, {10, "MINOR 7TH", 0}, {11, "MAJOR 7TH", 0}, {12, "OCTAVE", "Octave. Same note, bigger vibes."},
    {13, "MINOR 9TH", 0}, {14, "MAJOR 9TH", 0}, {15, "MINOR 10TH", 0}, {16, "MAJOR 10TH", 0}, {17, "11TH", 0}, {18, "SHARP 11TH", 0}, {19, "12TH", 0}, {20, "MINOR 13TH", 0}, {21, "MAJOR 13TH", 0}};   /* hard mode: 9ths, 11ths, 13ths (the 10ths and the 12th are not asked) */

typedef struct {
    uint8_t keys;                        /* how many answer keys are lit (never more than four) */
    uint8_t pn;                          /* how many intervals are in the pool */
    uint8_t close;                       /* 1: the wrong answers are the nearest neighbours of the right one */
    uint8_t cmp;                         /* 1: no names yet: two gaps, which is bigger (or smaller)? mind: the least difference between them */
    uint8_t mind;
    uint8_t pool[12];                    /* semitones, the new ones last */   /* (level 9: the hard ones, root moves) */
} van_level_t;
static const van_level_t van_level_tab[VAN_LEVELS] = {
    {2, 2, 0, 1, 5, {12, 7}},                                  /* 1: which gap is bigger or smaller (no names): only the octave and the fifth */
    {2, 4, 0, 1, 2, {12, 7, 4, 2}},   /* 2: the same, closer together; the major third and major second join (one pair at a time) */
    {2, 2, 0, 0, 0, {12, 7}},                                  /* 3: now they have names: octave, fifth */
    {3, 4, 0, 0, 0, {12, 7, 4, 3}},
    {3, 6, 0, 0, 0, {12, 7, 4, 3, 5, 2}},
    {4, 8, 0, 0, 0, {12, 7, 4, 3, 5, 2, 9, 10}},
    {4, 10, 1, 0, 0, {12, 7, 4, 3, 5, 2, 9, 10, 1, 6}},
    {4, 12, 1, 0, 0, {12, 7, 4, 3, 5, 2, 9, 10, 1, 6, 8, 11}},
    {4, 6, 1, 0, 0, {13, 14, 17, 18, 20, 21}},                 /* 9 (hard mode): the 9ths, 11ths and 13ths, the root moves */
};
static const char *const van_level_name[VAN_LEVELS] = {"HIGHER OR LOWER, WIDE", "HIGHER OR LOWER, CLOSE", "NAMES: OCTAVE, FIFTH", "+ THIRDS", "+ FOURTH, SECOND", "+ SIXTHS, SEVENTH", "+ HALF STEP, TRITONE", "ALL TWELVE", "HARD: ROOT MOVES"};
static const van_level_t *van_level(uint32_t l) { return &van_level_tab[(l >= 1u && l <= VAN_LEVELS ? l : 1u) - 1u]; }

/* ---- the lines */
enum { P_IDLE, P_LOUNGE, P_TALK, P_LAUGH, P_COOKED, P_TAPE, P_SNACK, P_PHONE, P_ASLEEP, P_FISH };   /* the poses: the cast's two, then Van's seven */
enum { K_SAY, K_ASK, K_MEOW, K_HUM, K_FISH, K_BLINK, K_TEN, K_PHONE, K_FRIDGE, K_MOM };   /* K_MOM: a short moment of sound and picture; its id is the beat's arg */
typedef struct {
    const char *c[4];                    /* the cards, in order (the last is the question for an ask) */
    uint8_t kind, pose;
    const char *ch[3];                   /* an ask: the choices (short) ... */
    const char *re[3];                   /* ... and Van's reply to each */
    uint8_t arg;                         /* a moment: which one */
    uint8_t nx;                          /* an ask: after the reply, this beat follows (a longer conversation); 0 = none */
} van_beat_t;

#define VAN_SAY(p, ...) {{__VA_ARGS__}, K_SAY, p, {0, 0, 0}, {0, 0, 0}}
static const van_beat_t van_beat[] = {
    /* normal things, odd */
    VAN_SAY(P_TALK, "Your pants have a little room in them. And you keep stuff in it. Wild."),
    VAN_SAY(P_TALK, "You cut the day into twenty-four pieces and then just follow them."),
    VAN_SAY(P_LOUNGE, "A beanbag has no beans. I checked. ...Still gonna sit on it."),
    VAN_SAY(P_TALK, "Door. A wall that opens. Sometimes you push, sometimes you pull. Nobody knows ahead of time."),
    VAN_SAY(P_TALK, "These are really good. Five. Great number."),
    VAN_SAY(P_TALK, "It rained on the window. By itself. Nobody asked."),
    VAN_SAY(P_TALK, "The moon's out again. Same one. Like it's nothing."),
    VAN_SAY(P_TALK, "Humans ask how you are and then just keep walking. Wild."),
    VAN_SAY(P_TALK, "Humans have a day where everyone eats the same cake and sings at it. And it's not even about the cake."),
    VAN_SAY(P_TALK, "You guys make water colder on purpose? ...Huh. Cool. Literally. Anyway, I'm good."),
    VAN_SAY(P_TALK, "How do you know when a sandwich is done? ...Mine just ends."),
    /* odd things, normal */
    VAN_SAY(P_TALK, "Mom runs the department that decides what counts as a distance. She's good at it."),
    VAN_SAY(P_FISH, "*The goldfish is at the glass.", "She's been like that since lunch."),
    VAN_SAY(P_COOKED, "Found a sock. ...Don't know if it's left or right foot. Good sock, though."),
    VAN_SAY(P_IDLE, "*The fridge hum changes pitch.", "Oh. It's in a new key. Good for it."),
    VAN_SAY(P_TALK, "I measured the couch once. Four tape-lengths. Then I forgot what a tape-length was. Anyway, it's still a couch."),
    {{"*Van and you watch the fish.", 0, 0, 0}, K_FISH, P_FISH, {0, 0, 0}, {0, 0, 0}},
    VAN_SAY(P_TALK, "Home's sun comes with a thirty-year warranty. Mom keeps the receipt."),
    VAN_SAY(P_TALK, "I requested a form. They sent back a form saying my request is a form. So technically I got what I asked for."),
    VAN_SAY(P_TALK, "Space is mostly nothing. Honestly? Less to carry."),
    VAN_SAY(P_TALK, "Sometimes I say a word until it stops being a word. Spoon. Spoon. Spoon. ...I think it's a different word now. I'm keeping it."),
    VAN_SAY(P_TAPE, "I had a dream I was a tape measure. I was really good at it."),
    VAN_SAY(P_TALK, "The couch is thinking about something. I can tell. I'm not gonna ask."),
    VAN_SAY(P_TALK, "Meow likes the warm spot on the couch. When I get up, he takes it. When I sit back down, he moves one inch. That's the deal. We both know the deal."),
    VAN_SAY(P_SNACK, "We have a word for when the snack's gone but your hand keeps going. I won't say it. Eleven syllables and one of them is sad."),
    VAN_SAY(P_SNACK, "I was gonna do my assignment first. Then I had a snack. Now it's a snack day."),
    VAN_SAY(P_TALK, "On my planet we sort food by how loud it is to eat. Quiet food, medium food, Tuesday food.",
            "Tuesday food is leftovers. My fifth birthday was all Tuesday food. They measured me against a wall.",
            "I came out, like, a fifth. Mom cried. Not a bad cry. ...Anyway. Hot dogs."),
    /* measuring */
    VAN_SAY(P_TAPE, "The kilogram used to be a metal cylinder. Now it's a number. The cylinder's still around. I felt that."),
    VAN_SAY(P_SNACK, "An inch is three barley grains. I tried it with chips. Different inch. Tastier."),
    VAN_SAY(P_TALK, "Atoms wiggle. I know an Adam. He wiggles when there's chips. Same thing, probably."),
    VAN_SAY(P_TALK, "A foot is a foot. Supposedly a king's. That's the whole system."),
    VAN_SAY(P_TAPE, "A meter is how far light goes in a really tiny moment. I asked how tiny. They had a number. I trust it. I'm the surveyor, not the number guy."),
    VAN_SAY(P_TALK, "Approximately is the best unit. It works everywhere."),
    VAN_SAY(P_TAPE, "My tape measure doesn't have numbers. I just kind of know. It's all feel, bub."),
    /* asks, and the ones with sound */
    {{"Real question. What's a hot dog?", 0, 0, 0}, K_ASK, P_TALK, {"A sandwich.", "Not a dog.", "Don't ask."},
     {"Okay, bold. I've been calling it a snack bun with a guy in it.",
      "Right? Back home we had a food called a glorp. Also not a dog. Nobody checked.", "Valid. Moving on."}},
    {{"Huh.", 0, 0, 0}, K_ASK, P_TALK, {"Huh.", "Yeah.", "..."}, {"Right?", "Right?", "Right?"}},
    {{"*Something meows, offstage.", "That's Meow. He doesn't like the fridge. I don't either, but I respect it.", 0, 0}, K_MEOW, P_IDLE, {0, 0, 0}, {0, 0, 0}},
    {{"*Van looks at the TV.", "Hold on. Come look at this with me.", "Trust me. This is gonna be awesome.", "Don't say anything. Just watch."}, K_HUM, P_IDLE, {0, 0, 0}, {0, 0, 0}},
    /* the fish: what Van says afterwards */
    VAN_SAY(P_FISH, "She does that. Just looks. Like she knows something.", "She doesn't. But she looks."),
    VAN_SAY(P_FISH, "I asked her what's coming. She said snacks.", "...She's never been wrong."),
    VAN_SAY(P_FISH, "They say a goldfish remembers three seconds. Is that true?", "...Or is that just something people tell fish?"),
    /* more of him: neighbours, clothes, sleep, music, time, the kitchen, names, a pigeon */
    VAN_SAY(P_TALK, "There's a guy upstairs who walks the same eight steps every night. I think it's a song."),
    VAN_SAY(P_TALK, "I've started counting them. Eight. Then a pause. Then eight."),
    VAN_SAY(P_TALK, "I think the guy upstairs is a drummer. Or lost. Either way, we get along."),
    VAN_SAY(P_SNACK, "I left a snack outside his door once. It was gone by morning. No note. Perfect."),
    VAN_SAY(P_TALK, "(retired)"),   /* beats 45-48: the socks thread, cut 28 Nov; kept as placeholders so the later beat numbers do not move */
    VAN_SAY(P_COOKED, "(retired)"),
    VAN_SAY(P_TALK, "(retired)"),
    VAN_SAY(P_TALK, "(retired)"),
    VAN_SAY(P_TALK, "You lie down, close your eyes, and just leave for eight hours. Every night. Brave."),
    VAN_SAY(P_TALK, "I sleep standing up. It's less to explain."),
    VAN_SAY(P_ASLEEP, "I had a dream I was awake. Then I woke up and was also awake. Confusing day."),
    {{"Meow sleeps like he's been told to.", "*Meow, asleep.", 0, 0}, K_MOM, P_TALK, {0, 0, 0}, {0, 0, 0}, 10},
    VAN_SAY(P_TALK, "Music is just air being shaken in a polite order."),
    VAN_SAY(P_TALK, "Back home we shake the air all the time. We just don't have an order."),
    VAN_SAY(P_TALK, "You guys have an order. And it makes people cry. In a good way. I asked."),
    VAN_SAY(P_TAPE, "The tape measure doesn't hear it. I'm working on that."),
    VAN_SAY(P_TALK, "Humans have a thing called later. You can keep stuff there. For a long time."),
    VAN_SAY(P_SNACK, "I put my assignment in later. It's doing great."),
    VAN_SAY(P_TALK, "Soon is like later, but nervous."),
    VAN_SAY(P_TALK, "I like now. Fewer moving parts."),
    VAN_SAY(P_TALK, "The fridge makes cold. On purpose. For free. Nobody thanks it."),
    {{"I thanked it. It hummed.", "Shh. Listen. ...Right now.", 0, 0}, K_FRIDGE, P_IDLE, {0, 0, 0}, {0, 0, 0}},   /* the fridge, really humming */
    VAN_SAY(P_TALK, "Then I opened it to say thanks again and the light came on. We're good."),
    VAN_SAY(P_TALK, "There's a drawer with only spoons. I respect that level of commitment."),
    VAN_SAY(P_TALK, "Seems like a lot of people here have two names. One for friends, one for forms.", "The hedgehog makes me fill out lots of forms."),
    VAN_SAY(P_TALK, "I'm Van for friends. Ivan for forms. Terval for the cousins."),
    VAN_SAY(P_TALK, "There's an Ivan down the hall. Different Ivan. We nod. It's weird. It's nice."),
    VAN_SAY(P_TALK, "Mom says a name is just a sound that got lucky. ...She's good at lunches."),
    VAN_SAY(P_TALK, "The pigeon outside has opinions. I've asked it nothing. It tells me anyway."),
    VAN_SAY(P_TALK, "It does the walk-and-nod. That's the whole plan. I admire it."),
    VAN_SAY(P_SNACK, "I offered it a chip. It looked at me like I'd offered it a lease."),
    VAN_SAY(P_TALK, "We're not close. But we're aware of each other."),
    /* Van asks about you: your pick, and he answers (two cards where he has more to say; | splits them) */
    {{"Okay, I have to ask. What do you do all day?", 0, 0, 0}, K_ASK, P_TALK, {"Music.", "Not much.", "This."},
     {"Music. On purpose? ...Respect. That's basically my job, but with feelings.|Mine's measuring. Yours sounds better.", "Not much. That's a real answer. I'm going to think about it for a week.", "This? Hanging out with me? ...Best job I've heard."}},
    {{"What do you do when nobody's around?", 0, 0, 0}, K_ASK, P_TALK, {"Sing.", "Nap.", "Talk to myself."},
     {"Sing. Sure. I'd listen. ...From another room.", "A nap. Good. Great. Honestly the dream.", "Talking to yourself. I do it too. ...I'm in the room when I do it, so it counts."}},
    {{"I like sounds that come before you notice them. Like a fridge.", "Or an ice cream truck in the distance, getting closer. Nice.", "Do you have a favorite sound?", 0}, K_ASK, P_TALK, {"Rain.", "A chord.", "Silence."},
     {"Rain. Water falling on purpose. Classic.", "A chord. Of course. That's why you're here.|It's why I'm here too. Kind of. Mostly the snacks.", "Silence. I keep that one in the drawer with the spoons."}},
    {{"Are you more of a morning person or a night person?", 0, 0, 0}, K_ASK, P_ASLEEP, {"Morning.", "Night.", "Neither."},
     {"Morning. Wow. So you're up when it's bright. That sounds loud.", "Night. Same. The dark has better light.", "Neither. A third thing. A secret afternoon person. I see you."}},
    {{"If I learned one human thing, what should it be?", 0, 0, 0}, K_ASK, P_TALK, {"Whistling.", "Small talk.", "Napping."},
     {"Whistling. You make air go in a shape. I've been practicing. It's just air.", "Small talk. Like, 'so, weather.' ...Weather's great. We do it already.", "Napping. I'll be bad at it. I'll do it on purpose."}},
    {{"What's the weirdest thing about being human?", 0, 0, 0}, K_ASK, P_TALK, {"Feet.", "Alarms.", "Lunch."},
     {"Feet. Yeah. Two of them, in the dark, in socks, in shoes. Every day.", "Alarms. You choose a time to be woken up and then get mad at it. I love that.", "Needing lunch. Every day. Like, it keeps coming back. Honestly? Relatable."}},
    {{"Be honest. Do I talk too much about the measuring?", 0, 0, 0}, K_ASK, P_TAPE, {"Not at all.", "A little.", "Love it."},
     {"Good. That's my job. I'm here to measure stuff. It's the whole deal.", "Fair. I'll keep it short. ...No promises. Mom says I rehearse.", "Same. It's the best part of my day. Don't tell the couch."}},
    {{"Do you like snacks?", 0, 0, 0}, K_ASK, P_SNACK, {"Yes.", "Always.", "Define snack."},
     {"Yes. We're going to be good friends.", "Always. See? Aligned.", "Define snack. ...Mom does that too. We could be a family."}},
    /* the song: 81 asks, and every answer leads into the song (van_song), then 82 asks what you think */
    {{"*Van sits up. He seems nervous.", "Do you want to hear a song I'm working on?", 0, 0}, K_ASK, P_TALK, {"Sure.", "Please.", "No."},
     {"Sweet. Okay. Okay okay okay.@", "Please. He said please. Okay.@", "Too late. It's already happening.@"}},
    {{"So. What do you think?", 0, 0, 0}, K_ASK, P_TALK, {"Love it.", "It's long.", "Encore."},
     {"Really? ...Okay. I'm putting it in the fridge. For later.", "Yeah. It's a draft. A long draft. I'll cut it. ...Probably not.", "Encore? ...Okay. I only know this one. ...Mashed potatoes."}},
    /* 83: after the cat (thread 2): the petting */
    VAN_SAY(P_TALK, "Meow lets me pet him. That reminds me. I pet a human once.", "I asked first. He said, 'Dude, I'm a person.'", "I felt really bad. Then he gave me a pretzel, so it worked out."),
    /* 84: the staring contest (he loses, on purpose or not) */
    {{"*Van stares at you. He is not blinking.", "Staring contest. Go. Don't blink.", 0, 0}, K_BLINK, P_TALK, {0, 0, 0}, {0, 0, 0}},
    /* 85: the invitation to 10-ISH (inner: Van offers it after two interval questions, it is in no thread) */
    {{"Hey. Wanna see something cool?", "I got this console.", "Wanna play 10-ISH? Two paddles, one ball.", 0}, K_ASK, P_LOUNGE, {"Yes", "Later", 0},
     {"Sweet. You're the right paddle.|Just twist knob four. I'll go easy on you.", "No stress. It's not going anywhere. It's a TV.", 0}},
    /* 86: Mom calls */
    {{"*A tiny phone buzzes. Van picks it up.", "_Hey, Mom. ...No, I'm at work. ...Measuring. ...Yes, things.", "_...Yes, I ate. A snack is a meal if you're brave. ...Love you too. Bye. Bye. Bye.", "*Van hangs up. ...Mom says hi. And to wear a hat."}, K_PHONE, P_PHONE, {0, 0, 0}, {0, 0, 0}},
    /* 87: did you hear that? (a cricket, very faint; yes or no) */
    {{"*Van stops. Tilts his head.", "...", "...Hey. Did you hear that?", 0}, K_ASK, P_COOKED, {"Yes", "No", 0},
     {"...Are you sure?|...Huh. Okay. Yeah. That's a cricket. He lives here now.", "Huh. Must be me.|...No. There it is. A cricket. Tiny. Brave. He lives here.", 0}},
    /* 88: moment: footsteps */
    {{"*Van looks up at the ceiling.", "_Hold on. Let me turn down the radio.", "...There. Listen.", 0}, K_MOM, P_IDLE, {0, 0, 0}, {0, 0, 0}, 0},
    /* 89: moment: station */
    {{"*Van reaches over and turns the radio dial.", "I'm just seeing what's out there.", 0, 0}, K_MOM, P_LOUNGE, {0, 0, 0}, {0, 0, 0}, 1},
    /* 90: moment: asleep */
    {{"I'm listening. I'm really listening.", "...", 0, 0}, K_MOM, P_ASLEEP, {0, 0, 0}, {0, 0, 0}, 2},
    /* 91: moment: flicker */
    {{"*The light buzzes.", 0, 0, 0}, K_MOM, P_IDLE, {0, 0, 0}, {0, 0, 0}, 3},
    /* 92: moment: rain */
    {{"*Something taps the window.", "...Is that rain?", 0, 0}, K_MOM, P_IDLE, {0, 0, 0}, {0, 0, 0}, 4},
    /* 93: moment: channels */
    {{"*Van picks up the remote. It is mostly buttons.", "Let's see what's on.", 0, 0}, K_MOM, P_LOUNGE, {0, 0, 0}, {0, 0, 0}, 5},
    /* 94: moment: knock */
    {{"*Knock. Knock.", "...Don't move.", 0, 0}, K_MOM, P_IDLE, {0, 0, 0}, {0, 0, 0}, 6},
    /* 95: moment: snack */
    {{"*Van opens a bag. It is very loud.", 0, 0, 0}, K_MOM, P_SNACK, {0, 0, 0}, {0, 0, 0}, 7},
    /* 96: moment: silence */
    {{"Okay. Quiet time.", "...Everyone. Just. Quiet.", 0, 0}, K_MOM, P_IDLE, {0, 0, 0}, {0, 0, 0}, 8},
    /* 97: moment: tape */
    {{"*Van pulls out the tape measure.", "Hold still. I'm measuring your screen.", 0, 0}, K_MOM, P_TAPE, {0, 0, 0}, {0, 0, 0}, 9},
    /* the establishing beats (98-104): right after he introduces himself on level 1, one setup and then the tag (98): "That's what I do." The tag is shared, so beat 98 is in all seven of these threads */
    VAN_SAY(P_TALK, "That's what I do. I measure things.", "...And eat snacks.", "...And talk.", "%All day long."),
    VAN_SAY(P_TALK, "This couch is exactly four of my feet wide. Five if I'm being generous."),
    VAN_SAY(P_SNACK, "There are eleven snacks left. Yesterday it was fourteen. I'm not saying anything. I'm just counting."),
    VAN_SAY(P_TALK, "Simon~ blinks about once a minute. Give or take. I've been watching."),
    VAN_SAY(P_TAPE, "The distance from the couch to the TV is nine of my steps. I walked it. Twice."),
    VAN_SAY(P_TALK, "The sink drips every four seconds. It used to be five. Something's changing."),
    VAN_SAY(P_TALK, "The clock in here is four minutes slow. It's been four minutes slow since I moved in."),
    /* 105: the radio: after a scan he comments (the arrival line, set in code) and asks. Keep leaves it on; Next scans again (DRAFT wording, not yet approved) */
    {{"Keep this one, or check out the others?", 0, 0, 0}, K_ASK, P_LOUNGE, {"Keep", "Next", 0},
     {"Cool. Loyal. I respect that.", "On it. Turning the dial.", 0}},
    /* 106: now and then, between questions, he offers (DRAFT wording, not yet approved). Sure: a short scan; Surprise me: the whole dial gag */
    {{"Should we try a different station?", 0, 0, 0}, K_ASK, P_LOUNGE, {"Sure", "Nah", "Surprise me"},
     {"On it. Turning the dial.", "Okay. Same station. Respect.", "Ooh. Okay. Hold on to something."}},
    /* 107-117: the four longer conversations (DRAFT wording, reviewed by you 29 Nov). Each is an ask whose reply leads on to a second ask or straight to the closer; they are in no thread: a schedule brings them (once or twice a visit) */
    {{"I gotta file a report on this planet.", "I've got one line so far.", 0, 0}, K_ASK, P_TAPE, {"What's it say?", "Who reads it?", "Want help?"},
     {"'Humans: lots of gaps. Snacks: unclear.'|Strong start, I think.", "The hedgehog. He reads everything. Never says anything.|Just reads. ...I assume that's a yes.", "Yes. Okay. Hold the tape.|No, the other end."}, 0, 108},
    {{"What should I add?", 0, 0, 0}, K_ASK, P_TAPE, {"Snacks are good", "Couches and Beanbags", "Nothing"},
     {"Writing that down. Underlining it.", "Couches and beanbags. Bold. Underlined. That's the real data.", "Minimalist. Respect."}, 0, 109},
    VAN_SAY(P_TALK, "What do you even write about a whole planet? ...Honestly it's just 'I looked.'", "That's most of the job. You look. Then you write down that you looked.", "...Filed. Under 'later'."),
    {{"Meow took the couch spot. Again.", "I need a ruling.", 0, 0}, K_ASK, P_LOUNGE, {"Meow's a cat", "You were first", "It's not worth it."},
     {"Sure. But I'm the dude that measures things, comfortably.", "Thank you. Finally someone.", "...Yeah. Probably.|...It's a really good couch though."}, 0, 111},
    {{"*Meow looks at you. Slowly.", "He heard. He's deciding.", "Should I sit on him?", 0}, K_ASK, P_LOUNGE, {"Yes", "No", "Offer a snack"},
     {"Bold. No. I love him.", "Right. Diplomacy. I like that.", "That's actually smart.|...I'm gonna go get a snack."}, 0, 112},
    VAN_SAY(P_LOUNGE, "He moves one inch. I move one inch. We've done this for years.", "I don't think anybody wins the couch. You just keep sitting near each other.", "...Okay. Measuring."),
    {{"I never asked.", "Do you play something?", 0, 0}, K_ASK, P_TALK, {"Keys", "Guitar", "Mostly voice"},
     {"Like a snack machine, but sound comes out.|No snack. Still cool.", "Strings. You pull one and it goes wow. Respect.", "You carry it with you, wherever you go. No batteries. Easy."}, 0, 114},
    {{"Do you practice?", 0, 0, 0}, K_ASK, P_TALK, {"Every day", "Sometimes", "Define practice"},
     {"Inspiring. I've been practicing a nap since Tuesday.", "Same. That's balance.", "...I'll look it up. Later. Not now."}, 0, 115},
    VAN_SAY(P_TALK, "So you do a thing, and then you do it again, and it gets a little better, and nobody asked you to?", "That's the best thing I've heard all week.", "Writing that down. Under 'important'. Right below snacks. But close."),
    {{"On my planet you can't eat a thing until it's been introduced.", 0, 0, 0}, K_ASK, P_SNACK, {"To what?", "Introduced how?", "What about chips?"},
     {"To the other food. Politely.", "A handshake. Sometimes two. It takes forever.", "Chips don't get introduced. They're too fast. Lawless.... Crispy."}, 0, 117},
    VAN_SAY(P_SNACK, "Maybe that's why the other food tastes better. Somebody slowed down and said hi first.", "Everything's better if you say hi first.", "...Okay. Now I want chips."),
    /* 118-131: new chat beats, reviewed by you 29 Nov (the "New chat beats (draft)" tab): six standalone, then four two-beat chains */
    VAN_SAY(P_TALK, "Stairs are a hill that somebody organized."),
    VAN_SAY(P_TALK, "I tried an umbrella. A tiny roof you carry. I get it now. I get everything now."),
    VAN_SAY(P_TALK, "Mirrors. A guy looks at you, you look at him, nobody says anything. Respect."),
    VAN_SAY(P_TALK, "You put a number on the day, and then tomorrow it's a different number, and everyone's fine with it."),
    VAN_SAY(P_TALK, "An elevator is a tiny room that goes places. Nobody talks. It's the best thing you built."),
    VAN_SAY(P_TALK, "Wi-Fi. Air with a password. You guys are wild."),
    VAN_SAY(P_TALK, "There's a plant in the corner. I think it's mine."),
    VAN_SAY(P_TALK, "I water it when I remember. It grows when I forget. ...I'm not sure who's in charge."),
    VAN_SAY(P_TALK, "I tried to learn the shoe knot."),
    VAN_SAY(P_TALK, "I did it twice. Both times a different knot. I'm calling it jazz."),
    VAN_SAY(P_TALK, "Keys are a tiny set of rules you carry around."),
    VAN_SAY(P_TALK, "Each one opens one thing. That's its whole life. ...I respect the grind."),
    VAN_SAY(P_TALK, "I joined a line once. I didn't know what it was for."),
    VAN_SAY(P_SNACK, "It was for ice cream. They let me try all the flavors. Twice."),
    /* 132-145: new chat beats, batch 2 (music and life), reviewed by you 29 Nov */
    VAN_SAY(P_TALK, "You know when a song is almost over and you already miss it? That's a weird thing to feel about air."),
    VAN_SAY(P_TAPE, "A note by itself is just a guy. Two notes, it's a gap. I measure the gap. ...Turns out that's most of music."),
    VAN_SAY(P_TALK, "Why do the notes go up and down? Nobody asked them to."),
    VAN_SAY(P_TALK, "They just do it. And you guys follow along. ...It's the nicest group project I've ever seen."),
    VAN_SAY(P_TALK, "I don't know what the song is about. I just know the gap before the last note felt like a Sunday."),
    VAN_SAY(P_TALK, "Silence is part of the music. It's the room the notes live in."),
    VAN_SAY(P_SNACK, "...Okay, I want a sandwich."),
    VAN_SAY(P_TALK, "Humming is just thinking where other people can hear it."),
    VAN_SAY(P_LOUNGE, "I think the trick is to be where your feet are. Mine are right here. They've been very consistent."),
    VAN_SAY(P_LOUNGE, "You guys hurry to get to the weekend. Then it's the weekend, and you hurry to relax. ...I'm in the weekend. I live here."),
    VAN_SAY(P_TALK, "I've been thinking about how I don't really know what I'm doing."),
    VAN_SAY(P_TALK, "And it keeps working out. ...Either I'm lucky or that's what everybody's doing."),
    VAN_SAY(P_SNACK, "A good snack is a small reason to look forward to the next ten minutes. That's most of it, probably."),
    VAN_SAY(P_ASLEEP, "Falling asleep is the one thing you get better at by trying less. ...I'm very good."),
    /* the wall clock (moment 11): the last of the later, and soon, and now thread (drafts for review, 4 Dec) */
    {{"*Van's eyes land on the clock on the wall.", "...Huh.", 0, 0}, K_MOM, P_IDLE, {0, 0, 0}, {0, 0, 0}, 11},
    {{"Wanna play more 10-ISH?", 0, 0, 0}, K_ASK, P_LOUNGE, {"Yea", "Nah", 0}, {0, 0, 0}},   /* the last beat: the offer after a game (see VAN_MORE) */
};
static const char *const van_ten_rules1[5] = {"Alright. First to 9.", "Okay, rules. First to 9.", "First to 9 wins. Winner gets bragging rights.", "Game's to 9. Don't ask why.", "Whoever scores 9 wins. Nine! Nine! Nine! ...There, I said three times. Felt good."};   /* 10-ISH: the rules, the first game of a visit (reviewed 30 Nov) */
static const char *const van_ten_rules2 = "9 is 10-ish. Truth... Almost.";
static const char *const van_ten_win[3] = {"Nine. That's the game. Don't make it weird.", "And that's the game. Sorry. Not sorry. A little sorry.", "Nine. I win. I'd say good game, but you know."};   /* when he reaches 9 first */
static const char *const van_ten_lose[3] = {"...Nine. You win. I let you. I didn't.", "You got 9. I'm calling it ten-ish.", "Well played. I'd high-five you, but... screen."};   /* when you do */
static const char *const van_ten_free = "TV's free if you want in on some 10-ISH";   /* the invitation once you have played (chips: Yes / Later) */
/* said first when you pressed PLAY to hear the question again before you answered (then his normal answer follows). The first is yours (30 Nov); the other two are drafts for review. */
static const char *const van_replay_say[3] = {"The interval so nice, you had to hear it twice. Cool.", "Heard it twice. That's just measuring twice. I respect it.", "A second listen. Good call. The gap doesn't mind."};
static const char *const van_ten_ask = "Wanna play more 10-ISH?";
static const char *const van_ten_yea[2] = {"Same rules.", "Okay."};
static const char *const van_ten_nah[4] = {"Fair. The TV needs a rest anyway.", "Nah is valid. Turning it off.", "Ok. Everything in moderation. ...Except Guac. ...Extra Guac, Always.", "No stress. It's not going anywhere. It's a TV."};
#define VAN_MORE ((uint32_t)(VAN_NBEATS - 1u))   /* the last beat: "Wanna play more 10-ISH?" */
#define VAN_CONV_FIRST 107u                  /* the first beat of each longer conversation: 107, 110, 113, 116 */
#define VAN_DIFQ 106u                    /* the "different station?" question's beat */
#define VAN_STQ 105u                     /* the radio question's beat */
#define VAN_NBEATS ((uint32_t)(sizeof van_beat / sizeof van_beat[0]))

static const char *const van_intro[4] = {"#", "...Hold on. Decoder was off.", "Sup duude, the name's Ivan Terval, but my bro-bros call me Van.",
                                         "Yeah, I'm not, like, the evolved kind. Sorry."};
static const char *const van_again = "Oh. Hey. You're back. Cool.";
static const char *const van_fridge_after[3] = {"There. ...You hear it?", "It's a B. A little flat. Every fridge. Same B.", "I'm counting that as a thank you."};
static const char *const van_cricket_bye = "...The cricket stopped. I think he moved out. ...I'll miss him.";
#define VAN_WIN_N 15u
static const char *const van_win_chain[VAN_WIN_N] = {
    "Water falls out of the sky here. On my planet we just keep it.",
    "How did the water get so high up?",
    "Okay, don't answer that. I like not knowing.",
    "Ten thousand raindrops, none of them in tune. Wild.",
    "Every drop is a different note. It's jazz.",
    "Hold on. Listen. ...It's wet sounding.",
    "Sorry. Zoned out. Rain does that to me.",
    "Rain sounds like static if you stop listening, and music if you start. Don't tell the others... Especially Meow.",
    "Funny. Nothing falls on us back home. Everything just stays up.",
    "My people never invented rain. We invented umbrellas first. Just in case.",
    "I thought this was the sky applauding. Then I came to your world and met the sky.",
    "I'm getting a lot of feelings from weather.",
    "Back home we have a word for this sound. It's 'snack weather'.",
    "Anyway.",
    "Sky's crying and I'm here with snacks. ...Wonder what Mom's up to...",
};   /* what he says over the rain on the window, one card each: it all runs on one picture (the window shot, then a close-up of the glass with his reflection, then wide again) */
static const char *const van_mom_after[12][2] = {{"Eight. ...Always eight.", "I think he's writing something."}, {"...Same station. It's always this one.", "I don't mind."}, {"...I was listening. Totally.", "What were we doing?"}, {"That's the building clearing its throat.", "It does that."}, {"Water, falling on purpose. Classic.", 0}, {"Nothing's on. ...Good nothing, though.", 0}, {"...That's the other Ivan.", "We don't answer. It's a whole thing."}, {"Want one? ...Right. You can't. I forget.", 0}, {"...That was nice. I didn't do anything. Best one yet.", "The fridge hum decided to join in. We made space for it, and it just... happened."}, {"Eleven-ish. ...Good screen.", 0}, {"...", "Respect."}, {"That thing counts every second.", "...Seems exhausting."}};
static const uint16_t van_mom_ms[12] = {7600, 15000, 6500, 3200, 6500, 11000, 3500, 4500, 32000, 11500, 10000, 12000};   /* the quiet time is the long one */
static const char *const van_hum_after[3] = {"...", "@...yeeaaaa, dude.", "If I touch it, I can feel the static electricity. ...Like a tiny handshake."};
static const char *const van_cake_lines[2] = {"Major 2nd, reminds me of that cake day song. Crazy.", "Maybe I'm hungry again."};   /* after the birthday-cake beat, now and then, on a right Major 2nd */
static const char *const van_brunch = "Almost an octave but not quite. Like brunch. Technically breakfast, but...";   /* wrong on a 7th */
static const char *const van_tenjoke[3] = {"...10ish. Tennish. Tennis-ish.", "...The dev really wanted that joke to land.", "The dev asked me to say that."};
static const char *const van_again_lead[2] = {"Just a sec, one more...", "Hold on. Gotta measure something again."};   /* a second measurement, soon after the first */
static const char *const van_rush_lead[3] = {"Ok! Ok! I got you... Next measurement.", "Okay, okay. Fast hands. Measuring.", "Alright, alright. Skipping ahead. ...Measurement."};   /* when you have been tapping through the talk: he notices and goes straight to the next measurement (first one is the designer's; the other two are drafts) */
static const char *const van_name_fifth[2] = {"That one was a Perfect Fifth.", "What makes it perfect? I dunno. ...Anyways."};   /* on the bigger/smaller levels, the first time a fifth or an octave turns up */
static const char *const van_name_octave[2] = {"And that one was an Octave.", "Same note, but different. Big gap."};
static const char *const van_remind = "Hit play if you wanna hear that again.";
/* ---- Play That Interval, slice 1 (tier 1: first time, unlimited notes). VAN-689 to VAN-715 are approved; VAN-716 onward are drafts for review (1 Dec).
 * The comments on a wrong note, by how far off it is: group 0 more than 4 steps below the target, 1 two to four below, 2 one below, 3 one above, 4 two to four above, 5 more than four above,
 * 6 below the first note, 7 the first note again */
static const char *const van_pl_cmt[8][3] = {
    {"Higher, dude. Quite a bit higher.", "Nope, up. Keep going up.", "Way up there somewhere. Climb."},                          /* VAN-689 to 691 */
    {"Maybe a tiny bit higher.", "Getting warmer. A little more up.", "Close-ish. Up a bit."},                                   /* VAN-692 to 694 */
    {"Very close. One more up.", "So close. Nudge it higher.", "Almost. Just a hair up."},                                       /* VAN-695 to 697 */
    {"Very close. A hair lower.", "Almost. Back down one.", "So close. Just under that."},                                       /* VAN-698 to 700 */
    {"Maybe a tiny bit lower.", "Warm. A little back down.", "Close-ish. Down a bit."},                                          /* VAN-701 to 703 */
    {"Lower, dude. Quite a bit lower.", "Down, down. Keep going down.", "Too high up. Come back."},                              /* VAN-704 to 706 */
    {"That's under the first note. Other way.", "Wrong direction. Go up from there.", "Wrong direction. Go up from there."},     /* VAN-707, 708 */
    {"That's the first one again. Find it a friend.", "Same note. Go find a different one.", "Same note. Go find a different one."}};   /* VAN-709, 710 */
static const uint8_t van_pl_cmt_n[8] = {3, 3, 3, 3, 3, 3, 2, 2};   /* how many of each group are real (the last two groups have two) */
/* Play tiers 2 and 3 (drafts for review): tier 3 is one try, so the first wrong note is told plainly (the level goes back a step); tier 2 running out of tries is a count, then this line when you find it */
static const char *const van_pl_t3miss[3] = {"That was the one try. Level goes back a step. Find it anyway.", "Nope. One try, that's the deal now. Find it anyway.", "Not that one. That cost a step. Go on, find it."};   /* VAN-767 to 769 */
static const char *const van_pl_outwin[3] = {"Out of tries on that one. It doesn't count, but you found it.", "That one's on the house. Doesn't count, though.", "Found it. Doesn't count. Van's not keeping score. Okay, a little score."};   /* VAN-770 to 772 */
static const char *const van_pl_count_slow = "Okay, let's do it the slow way. One, two, three...";   /* VAN-712; VAN-711 is "Count with me. [Seven] steps up from the C." (built in the code) */
static const char *const van_pl_ok[2] = {"That's the one.", "There it is."};   /* VAN-713, 714; VAN-715 is "Yep. [Perfect fifth]. Nice." (the name is filled in) */
static const char *const van_pl_num[22] = {"Zero", "One", "Two", "Three", "Four", "Five", "Six", "Seven", "Eight", "Nine", "Ten", "Eleven", "Twelve", "Thirteen", "Fourteen", "Fifteen", "Sixteen", "Seventeen", "Eighteen", "Nineteen", "Twenty", "Twenty-one"};
/* the set-up (drafts, VAN-716 onward). A: the first Play question ever, five cards. Card 1 is VAN-716 and its alternates 717 to 719, card 2 is VAN-720 and 721, 722, card 3 is VAN-723, card 4 is VAN-724
 * (the interval's name goes in), card 5 is VAN-725 and its alternates 726, 727 (727 has the name too) */
static const char *const van_pl_a1[3] = {"Okay. We're going to do something different now.", "Okay. Something different now.", "Let's do something a little different this time..."};
static const char *const van_pl_a2[3] = {"Rather than name the interval, or pick which gap is bigger, you're going to play the notes on the keyboard.", "No naming the gap this time. No bigger or smaller. You play the notes yourself, on the keyboard.", "Instead of telling me which gap is bigger, or what it's called, you play it. On the keys."};
static const char *const van_pl_a2b[3] = {"For measurement reasons, of course.", "It's for measuring. Obviously.", "Strictly for science. Measuring science."};
static const char *const van_pl_a3 = "Here's a root note.";
static const char *const van_pl_a5[3] = {"Now you play both. The C, then the other one. Any key works. The whole keyboard's yours.", "Play the C, then the one that sounds like that. Whole keyboard. Go.", "Play the root, then find the "};
/* B: later Play questions, one card (VAN-728 to 731); the interval's name is filled in */
static const char *const van_pl_b_pre[4] = {"Same deal. Root, then ", "Okay, one more like that. Root, then ", "Play the root, then the ", "Root's lit. Find me "};
static const char *const van_pl_b_post[4] = {". Your turn.", ".", " above it.", "."};
/* C: a keyboard reminder, once (VAN-732, 733); D: back to normal after a Play question, one time in three (VAN-734 to 736) */
static const char *const van_pl_c[2] = {"Heads up, the whole keyboard works now. Any key. Go wild. Gently.", "No A, B, C, D this time. The whole keyboard's yours."};
static const char *const van_pl_d[3] = {"Okay. Back to measuring.", "And back to the regular kind. Measurement.", "That was fun. Anyway. Gap time."};
static const char *const van_snack = "Wait, was that your snack break? ...Oh. Cool. Cool cool cool.";
static const char *const van_song[] = {
    "*Van clears his throat. Twice. A third time, to be safe.",
    "Mashed potatoes. Mashed potatoes. Ma-ashed pot-tay-toes.",
    "Ma-ashed spoo-tay-toes. Doot doo doo.",
    "Mashed potatoes. Mashed potatoes. Ma-ashed pot-tay-toes. Ma-ashed spoo-tay-toes. Doot doo doo.",
    "*Van closes his eyes.",
    "Oh, they're soft. And they're warm. And they've never done me wrong.",
    "Mashed potatoes. Ma-ashed pot-tay-toes. Mashed potatoes, all night long.",
    "Ma-ashed spoo-tay-toes. Ma-ashed spoo-tay-toes. Doot doo doo. Doot doo doo-doo.",
    "This is the bridge. Butter. Butter. Bu-u-utter. Butter.",
    "Mashed potatoes. Ma-ashed pot-tay-toes. Ma-ashed spoo-tay-toes. Doot doo doo. Doot doo doo.",
    "Doot doo doo. Doot doo doo. Doot... doo... doooo.",
    "*A long note. It keeps going. He seems to be enjoying it.",
    "Mashed. Pot-a-toes.",
    "*Van opens his eyes. He seems surprised it's over.",
};
static const char *const van_song_yeah = "@Yeaaaaah. Duuuuude.";   /* the big slow drawl after the song, before "So. What do you think?" */
#define VAN_NSONG ((uint32_t)(sizeof van_song / sizeof van_song[0]))
static const char *const van_radio_down = "*Van turns the radio down.";
static const char *const van_blink_after[3] = {"*Van blinked.", "...You win.", "I wasn't even trying. ...Okay, I was a little."};
static const char *const van_tenish_hint[3] = {"Knob four. The paddle sits still until you turn it.", "Knob four. It's shy. Give it a nudge.", "No pressure. I'll just play both sides."};
#define VAN_LEAD_N 31u
#define VAN_LEAD_TERVAL 30u               /* the last one has an aside: a second card */
static const char *const van_lead[VAN_LEAD_N] = {"*Van pulls out the tape measure.", "Hold on. Gotta measure something.", "Okay, tape measure time.", "Two notes. How far apart?",
    "Yep. Still my job. Measuring stuff.", "Don't mind me. I'm just here to measure stuff.", "That's what I'm here for. Gaps.", "Okay. Back to work. Sort of.",
    "Okay. Tape out. Ears on.", "Alright. Measuring time. Snacks later.", "One sec. Got a gap for you.", "Lowkey got a good one this time.", "Okay, listen up.",
    "Hold on. Let me find the tape. ...Found it. It was in my hand.", "Okay. Chips down. Tape out.", "Here's one. I think it's a gap. Most are.", "Ready? Me neither. Here we go.",
    "Another one. The universe provides.", "Measuring... measuring... nope, that's a sandwich. Okay. Listen.", "Quick one. Then back to snacks.", "Alright, bro. Ears.",
    "Tape's warm. That means it's ready. I think.", "Gap time. Hold the vibes.", "Hey. Listen!", "Um... duty calls. Ears, activate.", "Help me out real quick...",
    "Hey... I gotta quick thing...", "Quick question...", "Interval time. Let's go...", "Homework time.", "It's Terval time!!"};
static const char *const van_lead_terval2 = "...Yea, that's a new one. Wanted to try it out. ...Anyways.";
/* the names as a person says them, and what each one sounds like: Van drops these now and then after a higher/lower question, so the names arrive slowly */
static const char *const van_name_lc[21] = {"minor second", "major second", "minor third", "major third", "perfect fourth", "tritone", "perfect fifth", "minor sixth", "major sixth", "minor seventh", "major seventh", "octave",
                                            "minor ninth", "major ninth", "minor tenth", "major tenth", "perfect eleventh", "sharp eleventh", "perfect twelfth", "minor thirteenth", "major thirteenth"};
static const char *const van_vibe[12] = {"Sounds tense, right? Like someone's about to say something.", "Sounds like a small step. Because it is.", "Sounds a little sad. The cozy kind.", "Sounds pretty happy, right?",
                                         "Sounds like it's about to go somewhere.", "Sounds like a question nobody answered.", "Sounds sturdy. Like a good chair.", "Sounds wistful. Like missing a bus.",
                                         "Sounds like a sunny window.", "Sounds like it wants to keep going.", "Sounds like it's leaning. Hard.", "Same note, bigger. Sounds like home."};
static const char *const van_drop_pre[6] = {"By the way, humans call that one ", "I've been told that was ", "That's what you guys call ", "Small thing. That was ", "Official word for that: ", "Fun fact: that's "};
static const char *const van_drop_post[6] = {".", ". I'm choosing to believe it.", ". Fun name.", ". Don't tell the tape measure.", ". Humans love a word.", ". Keep it."};
#define VAN_RIGHT_N 40u                   /* the general replies to a right answer; two more fit only the "which gap" levels, one only the naming levels */
static const char *const van_right[VAN_RIGHT_N] = {"Sick.", "Nice ears, dude.", "That's the one.", "That one landed.", "Okay, you've done this before.", "Yep.", "Ears: confirmed.",
                                           "Mm. That's it.", "You're better at this than my tape measure.", "Cool. Cool cool.", "Boom. That's a note.", "Correct. I think. I checked the tape.",
    "Yep. Snack-worthy.", "Correct. I'd clap, but I'm holding a hotdog.", "Right. I measured. Twice.", "Blingo. Is that a human word? Blingo.", "Nailed it. Whatever it was.", "Ears: excellent.",
    "Mm-hm. The tape agrees.", "Look at you.", "Yes. Very yes.", "Yep. My planet would give you a small trophy. It's a condiment.", "Clean. Like a fresh tape.",
    "Correct. I felt that one in my antenna.", "Sweet.", "Yea.", "Awesome.", "Totally.", "Lowkey? You're doing good.", "Bro, you're locked in.", "Aura undeniable.",
    "Correct. I'd high-five you, but I'm holding snacks.", "Snack-tier ears. Genuinely.", "Okay. Easy as gravy.", "Yep. The tape says you're good.", "Tasty.",
    "Respect. Want a chip? ...Never mind, I ate it.", "You ate.", "Nice.", "Yea, yea yea."};
static const char *const van_right_gap[2] = {"You found the gap. Nice.", "That's the gap. Dude knows the gap."};   /* only on the two "which gap is bigger" levels */
static const char *const van_right_num[1] = {"Right on the number."};   /* only once the intervals have names */
static const char *const van_score_van[4] = {"Point. Me.", "That's one for the guy on the left.", "I'm not good. I'm just consistent.", "Oh. I scored? Cool."};   /* 10-ISH: said now and then when Van scores (reviewed 29 Nov) */
static const char *const van_score_you[4] = {"Okay, that one's yours.", "Point you. Respect.", "Huh. I blinked.", "I let that one through. Totally."};   /* ...and when you score */
static const char *const van_wrong[10] = {"Eh, close-ish.", "Not that one. No worries.", "Huh. Okay.", "Ooh. That was a different one.", "Hm. Bold. I respect the confidence.",
                                           "Nope. But a good nope.", "Close. Or far. I wasn't measuring.", "That one was a different one.", "Interesting choice.", "Mm. Not quite."};
static const char *const van_up[7] = {   /* one for each level-up, by the level just finished */
    "Okay, the gaps are closer now. Lowkey harder. Respect.", "Some intervals have names now. Don't tell the gaps. They're sensitive.",
    "Thirds. Like a snack and a backup snack.", "Fourths. Seconds. The time kind and the other kind. I get them mixed up.",
    "Sixths and sevenths. We're getting into the weird part of town.", "Half steps. Tritone. Tritone's the odd one. I said what I said. Love you tritone!",
    "That's all twelve. Every gap there is. ...I think. I haven't checked the whole universe."};

/* ---- conversation: beats come in threads (a few that follow from one another), with a link between threads, so it talks
 * like a person who wanders but does not just list facts. Each number is an index into van_beat[]; 255 ends a thread. */
#define VAN_THREADS 65u
#define VAN_PLAIN 58u                         /* the first 58 threads are the ordinary chat; the last seven are the level-1 openers */
#define VAN_FIRST_INNER 82u                  /* beat 82 is only reached from the song, not from a thread */
static const uint8_t van_thread[VAN_THREADS][6] = {
    {0, 7, 1, 8, 3, 9},                  /* humans, and their habits */
    {5, 6, 19, 255, 0, 0},               /* the window: rain, moon, space */
    {11, 17, 18, 255, 0, 0},             /* home, and Mom's department */
    {12, 16, 38, 39, 40, 35},            /* the goldfish: at the glass, a long look, then what Van thinks of her */
    {2, 22, 23, 36, 83, 255},             /* the couch, and Meow */
    {25, 4, 24, 10, 255, 0},            /* snacks */
    {26, 34, 255, 0, 0, 0},              /* food on his planet, then hot dogs */
    {15, 33, 21, 255, 0, 0},             /* the tape measure */
    {27, 28, 29, 255, 0, 0},             /* what things are made of, and weighed by */
    {30, 31, 32, 255, 0, 0},             /* feet, meters, approximately */
    {13, 14, 20, 255, 0, 0},             /* small odd things in the room */
    {37, 255, 0, 0, 0, 0},               /* the TV (once, ever) */
    {43, 44, 255, 0, 0, 0},              /* the guy upstairs, later (the first two lines are the opener) */
        {49, 50, 51, 52, 255, 0},            /* sleep */
    {53, 54, 55, 56, 255, 0},            /* music, from outside */
    {57, 58, 59, 60, VAN_NBEATS - 2u, 255},   /* later, and soon, and now, then the wall clock */
    {61, 62, 63, 64, 255, 0},            /* the fridge, the drawer */
    {65, 66, 67, 68, 255, 0},            /* names */
    {73, 74, 255, 0, 0, 0},              /* you: your days */
    {75, 76, 255, 0, 0, 0},              /* you: sounds and sleep */
    {77, 78, 255, 0, 0, 0},              /* you: being human */
    {79, 80, 255, 0, 0, 0},              /* you: the measuring, and snacks */
    {81, 255, 0, 0, 0, 0},               /* the song */
    {84, 255, 0, 0, 0, 0},               /* the staring contest */
    {86, 255, 0, 0, 0, 0},               /* Mom */
    {87, 255, 0, 0, 0, 0},               /* did you hear that (the cricket) */
    {88, 255, 0, 0, 0, 0},               /* moment: footsteps */
    {89, 255, 0, 0, 0, 0},               /* moment: station */
    {90, 255, 0, 0, 0, 0},               /* moment: asleep */
    {91, 255, 0, 0, 0, 0},               /* moment: flicker */
    {92, 255, 0, 0, 0, 0},               /* moment: rain */
    {93, 255, 0, 0, 0, 0},               /* moment: channels */
    {94, 255, 0, 0, 0, 0},               /* moment: knock */
    {95, 255, 0, 0, 0, 0},               /* moment: snack */
    {96, 255, 0, 0, 0, 0},               /* moment: silence */
    {97, 255, 0, 0, 0, 0},               /* moment: tape */
    {118, 255, 0, 0, 0, 0},              /* stairs */
    {119, 255, 0, 0, 0, 0},              /* umbrella */
    {120, 255, 0, 0, 0, 0},              /* mirrors */
    {121, 255, 0, 0, 0, 0},              /* the calendar */
    {122, 255, 0, 0, 0, 0},              /* elevators */
    {123, 255, 0, 0, 0, 0},              /* Wi-Fi */
    {124, 125, 255, 0, 0, 0},            /* the plant */
    {126, 127, 255, 0, 0, 0},            /* the shoe knot */
    {128, 129, 255, 0, 0, 0},            /* keys */
    {130, 131, 255, 0, 0, 0},            /* the line */
    {132, 255, 0, 0, 0, 0},              /* a song you miss before it ends */
    {133, 255, 0, 0, 0, 0},              /* a note is a guy */
    {134, 135, 255, 0, 0, 0},            /* the notes go up and down */
    {136, 255, 0, 0, 0, 0},              /* a Sunday gap */
    {137, 138, 255, 0, 0, 0},            /* silence, then a sandwich */
    {139, 255, 0, 0, 0, 0},              /* humming */
    {140, 255, 0, 0, 0, 0},              /* where your feet are */
    {141, 255, 0, 0, 0, 0},              /* the weekend */
    {142, 143, 255, 0, 0, 0},            /* not knowing what he's doing */
    {144, 255, 0, 0, 0, 0},              /* a good snack */
    {145, 255, 0, 0, 0, 0},              /* falling asleep */
    {69, 70, 71, 72, 255, 0},            /* the pigeon */
    {41, 42, 98, 255, 0, 0},             /* opener: the guy upstairs, then the tag */
    {99, 98, 255, 0, 0, 0},              /* opener: the couch */
    {100, 98, 255, 0, 0, 0},             /* opener: the snacks */
    {101, 98, 255, 0, 0, 0},             /* opener: the goldfish blinking */
    {102, 98, 255, 0, 0, 0},             /* opener: the steps to the TV */
    {103, 98, 255, 0, 0, 0},             /* opener: the drip */
    {104, 98, 255, 0, 0, 0},             /* opener: the clock */
};
static const char *const van_link_new[16] = {"Anyway.", "Okay, different thing.", "Oh. Unrelated.", "Hm. Random.", "So. Update.",
                                            "Wait. Thought of something.", "Where was I? ...Doesn't matter.", "Okay. New topic. Same couch.",
    "Okay. Brain just did a thing.", "Hold on. Snack thought.", "Cool. Anyways. New channel.", "Okay, but also, quick thing.", "Mm. Switching tabs.", "Weird. Okay. So.",
    "Different vibe. Same guy.", "Okay, unrelated. Mostly."};
static const char *const van_link_in[14] = {"Also.", "Speaking of.", "Related.", "Oh, and.", "Same energy.", "One more.",
    "And another thing.", "Which reminds me.", "Okay, hang on. There's more.", "Plus. Also.", "Don't let me stop.", "Same thing. Different angle.", "While we're here.", "Yeah, and."};
static const char *const van_link_back[12] = {"Anyway. Where was I?", "Right. So.", "Okay. Back to it.", "Sorry. You were saying nothing. Where was I?",
    "Okay. Where were we. Snacks? ...Not snacks.", "Back. Did I miss anything? ...Cool.", "Okay. Rejoining.", "Right. The thing. Yes.", "Alright, I'm back. Mentally.",
    "Okay. Picking it back up.", "Cool. Anyway.", "What was I saying? ...It's coming."};
/* #23: a made-up name stands in for a wrong answer, now and then, for the intervals that have one (the index is the number of semitones) */
static const char *const van_joke_names[13] = {0, "MINOR TOAST", "MAJOR TOAST", "MAJOR GLURP", "MINOR GLURP", "FOURTH MEAL", "TRITUNA", "BLIBBERFLORP", "SIX SNACKS", "MAJOR SIX-PACK", "BRUNCH", "ALMOST BRUNCH", "FRENCH FRIES"};
static const char *van_joke_name(uint32_t semi) { return semi < 13u ? van_joke_names[semi] : 0; }
static const char *const van_joke_say[4] = {"Sounds like you might need a snack.", "Bold. I respect it.", "That's... a food. I'm proud of you.", "I would also pick the fries."};
static int van_joke_food(const char *n) { return n && !(n[0] == 'B' && n[1] == 'L') && !(n[0] == 'M' && n[6] == 'G') ; }   /* everything but BLIBBERFLORP and the two GLURPs is something to eat or drink */
static int van_joke_fries(const char *n) { return n && n[0] == 'F' && n[1] == 'R'; }
static const char *const van_retry[8] = {"Go again. I'll wait.", "Again. Nobody's timing you.", "Try another. I've got snacks.", "Listen again. No rush.",
                                           "Take your time. I live here.", "Same notes. Fresh ears.", "One more time. It's a good one.", "Shake it off. Go again."};
static const char *const van_retry_ok[4] = {"There it is.", "That one doesn't count toward the level. But it counts to me.", "Got there. Scenic route.", "Doesn't count for the level. Still nice, though."};
