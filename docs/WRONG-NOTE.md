# Wrong Note: design draft (0.55.294)

**Status: DRAFT.** Built on the branch `claude/wrong-note` and checked in the host simulator only. Nothing here has run
on an FM-1 yet. Every choice marked *default* is a placeholder for the owner to keep or change.

Wrong Note is the hedgehog inspector's game: error detection in a melody. It sits in the Mi compilation (melody and
intervals) beside Copycat, Name That Interval and Transpose Echo.

## The hedgehog

A by-the-books accountant. Mr Protocol: no nonsense, no charisma, and talking to him is like forced small talk with the
least interesting person in the office. He speaks like a stiff business email ("Hope this finds you well. Please see the
attached melody."). That flatness is the joke.

Underneath, he wants to be seen. It leaks out in rare slips: a personal detail nobody asked for, then filed away at once
("It's my birthday. Not relevant to the melody. Proceeding."). The slips grow across the levels and follow the story's
breadcrumb table:

| Levels | Breadcrumb stage | What he does |
|---|---|---|
| 1 and 2 | Boring | Flat lines only. Nothing to find. |
| 3 to 6 | Breadcrumbs | Faint slips: lunch at his desk, his birthday, the name tag. |
| 7 to 9 | Needs | Nobody asks how his week was; he has been very busy "with my game"; the cat gets an audience. |
| 10 to 12 | The tell | He counts how many players reach his game; "Did you notice the wrong note? Please confirm receipt." |
| Game complete | (sets up the reveal) | "Thank you for your time. Sincerely," and a blank where his name should be. |

A slip replaces a right-answer line about one time in five, never twice within three rounds. He stays nameless, which
is part of the joke until he is seen in the finale.

## A round

1. **Listen.** The melody plays once (*play 1*). No root sounds first (owner, 24 Dec). The answer keys glow, and each
   lights as its note sounds: the first note is key 1, the second key 2, in both plays. The pitches are not lit (owner,
   24 Dec).
2. **The inspection replay.** After a short gap the melody plays again with one note changed (*play 2*).
3. **Spot it.** The position keys glow: positions 1 to 8 are the white keys C4 to C5. Press the number of the note that
   changed. The screen shows numbered boxes over the key letters, and each box lights as its note sounds (white in
   play 1, amber in play 2), so counting positions never gets in the way of listening.
4. **Name it (levels 7, 8, 9 and 12).** After the right position, play the note it became. The root of play 2 glows.
5. **A right answer** gets a soft blip and one of his lines, then the next round starts by itself (any key starts it
   sooner).
6. **A miss** plays both versions again, with the changed position marked and its note lit as it sounds in each play.
   That round does not count, and a key moves on to a new melody. Every mistake plays the right answer.

There is no clock. PLAY replays both versions while you are spotting (he says "Just circling back on the melody."), or
the changed version alone on a name question. HOME goes back to the select. On his title screen, K1 picks the level
among the open ones.

## The level ladder (default)

| Level | Melodies | What the changed note does | Also | Rounds |
|---|---|---|---|---|
| 1 | Familiar tunes | Jumps far (a leap of a fourth or more, in the key) | | 5 |
| 2 | Familiar tunes | Moves a step (in the key) | | 6 |
| 3 | Familiar tunes | Leaves the key (one semitone, chromatic) | | 6 |
| 4 | His own, 5 notes | Jumps far | | 6 |
| 5 | His own, 5 to 6 | Moves a step | | 6 |
| 6 | His own, 6 to 7 | Leaves the key | The change comes in the second half | 6 |
| 7 | Familiar tunes | Jumps far | **Name it:** play the note it became | 6 |
| 8 | His own, 5 to 6 | Moves a step | Name it | 6 |
| 9 | His own, 7 to 8 | Anything (a step, a leap up to a fifth, or a chromatic semitone) | Late, name it | 8 |
| 10 | Familiar tunes | Moves a step | **The root moves** between the two plays | 6 |
| 11 | His own, 6 to 7 | Moves a step | The root moves | 6 |
| 12 | His own, 7 to 8 | Anything | Late, name it, the root moves (the inspection) | 8 |

Only first tries count toward a level. Passing a level saves it (the settings record's last spare byte, `van_hx[2]`;
Pitch Please uses `van_hx[0]`), and opens the next one.

**Levels 10 to 12 teach his secret as a mechanic.** In play 2 the whole melody is moved to a new root, 2 to 5 semitones
away, so every note sounds different. The new root sounds alone just before play 2, so the move can be heard (*default*). Only one note is wrong *relative to the root*. Before the first of these levels he
says: "Note: the root will move between the two plays. A note is only wrong relative to the root." It is the
game's lesson and, later, the story's confession.

## Melodies (default: both kinds)

- **Familiar tunes** for the first levels, because a wrong note is easiest to hear in a tune you already know. Ten
  opening phrases, all traditional or published before 1929: Twinkle Twinkle, Mary Had a Little Lamb, Ode to Joy,
  Frere Jacques, Hot Cross Buns, London Bridge, Row Your Boat, Yankee Doodle, Jingle Bells, Au Clair de la Lune. The
  tune's name is printed small on his clipboard. The same tune never comes twice in a row.
- **His own melodies** from level 4: dull on purpose. Mostly steps in the major scale, sometimes a third, starting on
  do, mi or sol and ending on a chord tone, within the octave above the root.

The roots are C4 to G4, the same as Copycat's chosen root (the root setting is used). Every note of both plays stays
on the keyboard (F3 to G5); `tests/host/wrongnote_test.c` checks that, and every rule above, for every level, root and
500 seeds.

## Sounds

- His instrument is the office electric piano (the melody voice `V_EPIANO`), whatever voice is picked for Copycat.
- A right answer: one soft blip, "filed".
- A miss: a low dull thud, then both versions.
- A level passed: three flat notes on the same pitch. A celebration, by procedure.

No new samples, so nothing goes into the resource region.

## Art

The hedgehog's existing cast portrait (idle, and his intro pose for right answers and promotions) is reused, so the
game adds no art. He is drawn at twice his size, up close behind his desk, with the numbered boxes on the desk (owner,
24 Dec). The screen is drawn in code: grey graph paper, a black header with the level and the rounds as small
squares, his clipboard with the phase ("PLAY 1 OF 2", "WHICH ONE CHANGED?", "PLAY THE NOTE IT BECAME", "CORRECT /
FILED"), the numbered boxes, and a plain box for his line (no typing effect and no flourish, on purpose).

## The camera (0.55.291; owner asked for angles, the shots are drafts)

While there is something to hear or answer, the shot stays at his desk. About two right answers in five cut to another
shot for the length of his line, never the same one twice running: all of him in an empty room; very far away at the
water cooler; a slow push in on a face that does nothing; the clipboard in close-up; a tilted thriller angle. The answer
shows as a small green tag. And if you think for more than 7 seconds, he leans in, very slowly, for 24 seconds.

## Poses, eyes and stories (0.55.292)

Three poses are redrawn as code from the owner's sheet (`app/eo_wn_poses.h`, about 1.9 KB): holding up a paperclip, from
behind, and lunch at his desk. The front views take his head from the cast portrait, so his face never changes. His eyes
can slide to the side and he can blink; nothing else on his face moves. The thumbs up comes a moment into the full-body
and water-cooler shots. A grey mug, one paperclip and a stapler sit on the desk when there are six positions or fewer.

He tells a story in pieces, one card after a right answer in place of the usual line: the paperclips (level 1, ending on
"Should I start over? Were you listening?", where YES and NO both start him over), mild (level 2), grey (level 3, ending on
a quiz: GREY, GREY or GREY (LIGHT)), and the answer to a question nobody asked (level 4). The cards are `WN_CARD`.

## Open choices for the owner

1. Twelve levels and the rounds per level (5 to 8).
2. Familiar tunes plus his own melodies, or only one kind.
3. Positions on the white keys C4 to C5, or another row.
4. Whether naming the note should come earlier or stay at level 7.
5. The slip rate (one in five right answers) and where each slip sits.
6. Whether the select tile should say IN DEVELOPMENT, as Pitch Please's does.

## Not done yet

- Device check: the sound of the electric piano on the speaker, and the frame rate.
- A first-visit introduction scene, and the Act 2 and finale hooks (the drift bending toward his note, "I was there
  all along", "I am enough").
- Practice mode and speed setting interplay beyond the beat length (the beat follows the speed setting, capped at 900 ms).
