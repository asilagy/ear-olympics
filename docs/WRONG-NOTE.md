# Wrong Note: design draft (0.55.313)

**Status: DRAFT.** The version on `claude/intro-retime`. 0.55.313 is checked in the host simulator and builds for the device, but
has not run on an FM-1 yet. Every choice marked *default* is a placeholder for the owner to keep or change.

Wrong Note is the hedgehog inspector's game: error detection in a melody. It sits in the Mi compilation (melody and
intervals) beside Copycat, Name That Interval and Transpose Echo.

## The hedgehog

A by-the-books accountant. Mr Protocol: no nonsense, no charisma, and talking to him is like forced small talk with the
least interesting person in the office. He speaks like a stiff business email ("Hope this finds you well. Please see the
attached melody."). That flatness is the joke.

Underneath, he wants to be seen. It leaks out in rare slips: a personal detail nobody asked for, then filed away at once
("It's my birthday today. That's not relevant to the melody." "I got myself a card. I signed it 'Regards.'"). The slips grow across the levels and follow the story's
breadcrumb table:

| Levels | Breadcrumb stage | What he does |
|---|---|---|
| 1 and 2 | Boring | He introduces himself: some people say he's boring, he says he's consistent. Unsure of himself, but nothing to find. |
| 3 to 6 | Breadcrumbs | Faint slips: lunch at his desk, his birthday, the name tag. |
| 7 to 9 | Needs | Nobody asks how his week was; he has been very busy "with my game"; the cat gets an audience. |
| 10 to 12 | The tell | He counts how many people play his game; nobody knows his name; "It's a good game, I think." |
| Game complete | (sets up the reveal) | "Thank you for your time. Sincerely," and a blank where his name should be. |

The slips are chats and stories before a melody (0.55.300: they used to take the place of a right-answer line, and seemed to
answer something else). He stays nameless, which is part of the joke until he is seen in the finale.

**The twist: you are the teacher (owner, 25 Dec, built in 0.55.302; every line is a draft).** He says he is the inspector, but he is learning piano and
the wrong notes are his. It comes out slowly, and every clue holds up on a second playthrough:

| Levels | What you know |
|---|---|
| 1 and 2 | Nothing. The wrong notes are "on purpose", and the copier has been jammed since March. |
| 3, 6, 7, 8 | A new colleague plays the second version. They rush when nervous, practise at night, and would like to know if they are getting better. |
| 9 | "There is no colleague." He started in March, and the copier is how he keeps time. "So you've been the teacher this whole time." |
| 10 and 11 | He answers like a student: "Thank you. I'll practice that one." |
| 12 | His recital. There is one seat. He ends on a melody with every note right, and thanks you for teaching him. |

His bigger secret (he moves the root) stays hidden: level 10 only has "I think about that more than I should." The recital plays melodies you know
from the game, so the finale's one note of his own is still to come.

**The wink (owner, 25 Dec).** The flat lines alone read as bad writing, so he introduces himself first and says it out loud:
"Some people say I'm boring. I say I'm consistent." He has a drop of self-doubt, which is what makes him endearing. He
tries, he checks whether that was okay, and his face hardly ever changes (one small wince on a wrong pick).

## A round

1. **Sometimes he talks first**, a whole joke at a time: a run of two to five cards, before about every other melody. A key goes
   on, PLAY skips to the melody, and the cards also go on by themselves.
2. **Listen.** The melody plays (*play 1*), then again with something changed (*play 2*). No root sounds first (owner, 24
   Dec). The answer keys glow and light in order: on a short melody the first note is key 1, the second key 2; on a long one
   the key is the bar's, and stays lit while its bar plays. The pitches are not lit (owner, 24 Dec). His clipboard says what
   there is to find all through the round ("2 WRONG NOTES", with a box to tick for each).
3. **Say where, as soon as play 2 starts** (owner, 25 Dec). You need not wait for the end: an answer stops the melody, and a right
   one before play 2 is over is stamped CAUGHT LIVE. It is only a stamp; slow answers cost nothing. Up to 8 numbers are the white
   keys C4 to C5. ALL CLEAR is the next white key after the last number (G4 on level 6).
4. **PLAY plays both again**, from the next half bar. A replay may be answered at any time.
5. **Two to find.** The first one found stays green, the melody goes on, and he says there is another.
6. **A right answer** is stapled and gets the bell, one of his lines, and one more part in the beat. The next round starts by itself.
7. **A miss** drops the beat out for a moment, marks the answer and plays both versions again: all of a short melody, but only the
   wrong bars of a long one. If nothing was wrong, the bar you pressed plays twice, the same both times. The round does not
   count, and a key moves on to a new melody.

**He explains the game first** (owner, 25 Dec): four notes, the same four with the third one wrong, and you press 3. It plays on level 1,
and once for everybody.

There is no clock. HOME goes back to the select. On his title screen, K1 picks the level among the open ones.

## The level ladder (owner, 24 and 25 Dec; built in 0.55.298)

The old ladder was too easy up to level 6, and naming the changed note (old levels 7 to 9 and 12) is gone: there was nothing
on the keyboard to judge it by. The question is now always the same: what changed?

| Level | New trick | Melody | Boxes | Rounds |
|---|---|---|---|---|
| 1 | One wrong note, a third or more away | Familiar tune | Notes | 5 |
| 2 | His own melody, uneven rhythm | 2 bars, 6 to 8 notes | Notes | 6 |
| 3 | Two wrong notes, find both | 2 bars | Notes | 6 |
| 4 | Two notes traded places, find both | 2 bars | Notes | 6 |
| 5 | A long melody: which bar ("line item")? | 4 bars, about 15 notes | Bars | 5 |
| 6 | Sometimes nothing is wrong: ALL CLEAR | 4 bars | Bars, and ALL CLEAR | 6 |
| 7 | The timing is wrong, not the note: one note an eighth early or late | 2 bars | Notes | 6 |
| 8 | 8 bars | About 30 notes | Bars | 4 |
| 9 | 8 bars, two of them wrong | About 30 notes | Bars | 4 |
| 10 | The root moves between the plays | Familiar tune | Notes | 6 |
| 11 | The root moves on a long melody | 4 bars | Bars | 5 |
| 12 | His recital (the final inspection): each round is the rule of level 3, 4, 6, 7, 9, 10 or 11, never the same twice running. He says which | | | 8 |

**Ups and downs inside a level (0.55.313, owner, 25 Dec).** Flat gets boring, so each round of a level has its own kind of wrong note
(`WN_ARC`): it warms up, climbs, peaks near the end, and the last round lets you breathe.

| Kind | What it does | Where it is fair |
|---|---|---|
| OUT | Slips a semitone out of the key. The easiest: you hear it even in a tune you don't know, so it is rare, and one in three leaps instead | Warm-ups, a breather |
| LEAP | Leaps a third to a fifth, inside the key | Anywhere |
| STEP | Moves one step, inside the key | A short tune you can sing. In a long one it is a *hard round*, and the wrong bar is one that comes back |

| Level | Round by round (O out, L leap, **S** step) |
|---|---|
| 1 | L O L **S** L |
| 2 | L O **S** L **S** L |
| 3 (the first of the two; the other leaps) | O L **S** L **S** O |
| 4 (trades: S is two notes next to each other, else a third or more apart) | L L **S** L **S** L |
| 5 | O L L **S** O |
| 6 | L O L **S** L L |
| 7 | only the timing changes |
| 8 | O L **S** L |
| 9 | O L **S** L |
| 10 | L O **S** L **S** L |
| 11 | O L L **S** L |
| 12 | L **S** O L **S** L **S** L |

A hard round comes from level 5, and he says so first. After two misses in a row the round gets one kind easier, until you find one.
Nobody is told.
On level 6 at least one round in four is all clear. Each new level opens with its rule, close up on his clipboard, and a second thought. Only
first tries count. The rounds per level are defaults.

Passing a level saves it in `van_hx[2]`: the low 4 bits are the levels passed, the top bit says he has introduced himself.
Saves from before 0.55.298 keep their levels, and he introduces himself once.

**Levels 10 and 11 teach his secret as a mechanic.** The whole of play 2 sits on a new root, 2 to 5 semitones away, so every
note sounds different, but only one is wrong *relative to the root*. The new root sounds alone just before play 2 (*default*).

## Melodies (default: both kinds)

- **Familiar tunes** for the first levels, because a wrong note is easiest to hear in a tune you already know. Ten
  opening phrases, all traditional or published before 1929: Twinkle Twinkle, Mary Had a Little Lamb, Ode to Joy,
  Frere Jacques, Hot Cross Buns, London Bridge, Row Your Boat, Yankee Doodle, Jingle Bells, Au Clair de la Lune. The
  tune's name is printed small on his clipboard. The same tune never comes twice in a row.
- **His own melodies** (0.55.312; before, a random walk, which gave nothing to latch on to). They are put together from bars written by
  hand (`WN_OPEN`, `WN_ANSWER`, `WN_MID`): a rhythm and a shape you can sing, with chord notes on the strong beats. 16 openings, 11
  pairs of answers (one stops halfway on re or sol, the other starts the same and comes home to do) and 10 contrasts, each said again a step
  away. 2 bars: opening and answer. 4 bars: a b, a c. 8 bars: a b, a c, d d', a c. So eight bars are only four ideas, and three of the
  bars come back exactly.

The roots are C4 to G4, the same as Copycat's chosen root (the root setting is used). Every note of both plays stays
on the keyboard (F3 to G5); `tests/host/wrongnote_test.c` checks that, and every rule above, for every level, root and
500 seeds.

## Sounds

**The office beat (0.55.300, owner's idea).** The copier has been jammed since March, and it has a groove. A thump on the desk and a
stapler on 2 and 4; each right answer on the level adds a part: a typewriter, a round bass on the root, shuffled paper, then
extra thumps and the typewriter's bell. It runs under the melodies (quieter), while you think and while he talks. A bar is 8
eighths, as in the melodies, at the melody's speed. Everything that plays waits for its next half bar: melodies, replays, the
second play and the lesson after a miss. On levels 10 and 11 the bass moves with the root. It is off on the title and stops when
the last level is complete.

**The chords (0.55.308, owner's idea: long pads on the later levels).** From level 5 there is a soft pad. Since 0.55.311 (owner's note) it is a part that joins as
you go, not from the level's first melody: after two right answers, or on level 5 after the first, when he mentions the music. In his quiet moments it
always plays. He says someone is on hold on line
2; on level 9 he admits nobody is, he just likes the chords. Each chord swells in over about half a second and melts into the next, and the
bass follows it.

- **Under a melody:** one chord a bar, picked to fit the *right* version, and the same under both plays. So the chords never give the answer away by
  changing, but a wrong note rubs against them. About 70% of a melody is notes of its chord. The pad is quiet here.
- **While he talks or you think:** the level's own progression, two bars a chord (table below).
- **A miss** drops the pads out with the beat. On levels 10 and 11 they move with the root.

| Level | Progression | Chords |
|---|---|---|
| 5 | I vi IV V | Triads |
| 6 | I IV vi V | Triads |
| 7 | I vi ii V | Triads |
| 8 | ii V I vi | Sevenths |
| 9 | IV V vi I | Sevenths |
| 10 | ii V vi IV | Ninths |
| 11 | IV I ii V | Ninths |
| 12 | I V vi IV | Ninths |

- His instrument is a new electric piano (`V_DESK`, `app/eo_wn_sound.h`): the notes ring into each other, with a soft bark, a tine
  on top, a slow tremolo and a little room.
- A miss: a low dull thud in silence, then both versions, with the beat back.
- A level passed: the beat stops for three flat notes on the same pitch (a celebration, by procedure), then the whole office
  plays the melody the right way, and he gives you a sticker.

No samples. Every level and tone of the beat is a first guess, to be judged by ear.

## Art

The hedgehog's existing cast portrait (idle, and his intro pose for right answers and promotions) is reused, so the
game adds no art. He is drawn at twice his size, up close behind his desk, with the numbered boxes on the desk (owner,
24 Dec). The screen is drawn in code: grey graph paper, a black header with the level and the rounds as small
squares, his clipboard with the phase ("PLAY 1 OF 2", "WHICH ONE CHANGED?", "WHICH LINE IS WRONG?", "CORRECT /
FILED"), the numbered boxes, and a plain box for his line (no typing effect and no flourish, on purpose).

## The camera (0.55.291; owner asked for angles, the shots are drafts)

While there is something to hear or answer, the shot stays at his desk. About two right answers in five cut to another
shot for the length of his line, never the same one twice running: all of him in an empty room; very far away at the
water cooler; a slow push in on a face that does nothing; the clipboard in close-up; a tilted thriller angle. The answer
shows as a small green tag. And if you think for more than 7 seconds, he leans in, very slowly, for 24 seconds.

## Poses, eyes and stories (0.55.292)

Three poses are redrawn as code from the owner's sheet (`app/eo_wn_poses.h`, about 1.9 KB): holding up a paperclip, from
behind, and lunch at his desk. The front views take his head from the cast portrait, so his face stays the same. His eyes
can slide to the side and he can blink. On a wrong pick one eye crunches up a little for a second, where he sits, and lets go (0.55.311, owner's
idea). Nothing else on his face moves. The thumbs up comes a moment into the full-body
and water-cooler shots. A grey mug, one paperclip and a stapler sit on the desk when there are six positions or fewer.

Once the typewriter is in the beat, his head goes down with the stapler, very slightly ("I'm not dancing. I'm agreeing with the
copier."). The stickers so far, one a level, are on his clipboard at each promotion.

The stories are told in one go after the second right answer of their level (0.55.300; they used to come one card a round):
the paperclips (level 1, ending on "Were you listening?"), mild (2), grey and its quiz: GREY, GRAY, DARK WHITE (3), the
noise complaint (4), the stapler (5), the elevator (8), the numbers (10). Everything he tells is in `WN_CARD`.

**He finds the music distracting (level 5, 0.55.310, owner's line).** "...but nobody took that into consideration." And the music stops. He does not like that
either: "I can hear myself now. Please put it back." It is back with the next melody, and on level 9 he admits he likes the chords.

**Two bars at a time (0.55.312, owner's idea).** Nobody holds thirty new notes in their head, so on a long melody PLAY goes two bars at a
time: the right way, then the other way, then the next two. PLAY again skips ahead, and you can answer at any time. He offers it when level 5
and level 8 start. Where the root
moves (level 11), PLAY still plays the whole thing.

**When he mentions PLAY (0.55.313, owner's idea).** In the introduction he asks you to try it: PLAY, and he plays both again. After that: if you
think for six seconds (three rounds a level at the most, and not once you have used it); if you think for twenty, always; and at the
start of a round after two misses in a row.

**His opinions (0.55.310, owner's idea).** He gives reviews nobody asked for. On level 2 the first melody was "so-so. Average." Then: "I wrote it."
Five more are among the chats between melodies, from level 3 on.

**The quiet moments (0.55.309, owner's idea).** Once on levels 1, 2, 3, 4, 6, 7 and 11 you catch him thinking out loud. The room goes dark blue, the
office stops, and only the long pads and a soft bass play, even on the levels that have no chords yet. He is usually turned away. Then the beat
comes back with the next melody. They are stories in `WN_CARD` with `WN_QUIET`, and PLAY skips them like any other.

## Ideas for players of different experience (suggested 25 Dec, not decided)

- **Fix the note:** after you find it, play the note it should have been. Two lit keys for a beginner, no lights for an
  experienced player. A bonus that never blocks.
- **Check a spot:** hold a number to hear only that note, the right way and then the wrong way.

## Open choices for the owner

1. The rounds per level (4 to 8).
2. How often he talks before a melody (about every other one).
3. Which of the new lines stay (docs/WRONG-NOTE-LINES.md, all marked draft).
4. (Settled 0.55.317: his tile does not say IN DEVELOPMENT; the owner's list is in `SEL_DEV`, app.c.)

## Not done yet

- Device check: the beat and the electric piano on the speaker, whether the sound ever stutters, and the frame rate.
- The Act 2 and finale hooks (the drift bending toward his note, "I was there
  all along", "I am enough").
- Practice mode and speed setting interplay beyond the beat length (the beat follows the speed setting, capped at 900 ms).
