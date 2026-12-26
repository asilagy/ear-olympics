# Transpose Echo: design draft (0.55.311)

**Status: DRAFT.** Built on the branch `claude/transpose-echo` and checked in the host simulator only. Nothing here has run
on an FM-1 yet. Every number is a *default* for the owner to keep or change. The lines are on their own sheet:
`docs/TRANSPOSE-ECHO-LINES.md`.

Transpose Echo is the goat's game: transposition, a melody moved to a new root. It sits in the Mi compilation (melody and
intervals) beside Copycat, Name That Interval and Wrong Note. Built fun-first, with what worked on the other games' fun
passes: the character is confidently wrong and your ear catches him, a miss is a joke you get to see, and the rounds
surprise you.

## The goat (from the design document's bible)

THE G.O.A.T.: a good-natured optimization and fitness fanatic in a sweatband. The yodel is a vocal warm-up. Underneath:
mortality. Optimization is his refusal to run down, and his arc goes from tracking everything, to his yodel going flat,
to letting go. The bible's own image carries the game: each echo comes back a little quieter, and he stops fighting that.

**His rule (a proposal):** he is always improving. Every mistake is a technique he meant ("I shaved off a half step.
Marginal gains."), every number on his watch says he is getting younger, and he will not rest. The joke is on his
optimizing, never on him (north star 6).

## Why it is not Copycat on a new note

Copycat is: hear a melody, play it back. Transpose Echo turns it round:

1. **The far peak echoes everything a fourth higher, and he is trying to beat it.** He yodels a phrase over its root,
   the root jumps up a fourth (HUP!, the drone moves and its key lights), and he sings the echo himself, proudly. You
   always hear the phrase in its first key before you deal with it in the second: the skill is moving a shape, not
   remembering one.
2. **He strains on one note and you spot him.** On one note he holds and shakes (SPOT ME!), usually on a wrong pitch, and
   you play what it should be. How he gets it wrong is how beginners get it wrong, each with his excuse:
   - the old key: he sang it where it was before the root moved ("Old habit. Old me. Old me is slow.");
   - a whole step over ("That's not a mistake. That's extra reps.");
   - a half step under, from level 3 ("I was saving energy. Efficiency!");
   - one scale step off, from level 5 ("Wrong rung of the ladder. Right ladder, though.").
   Now and then (a trust round, about one in four from level 3) he had it right and only lost his nerve: you play the
   same note, and he takes the credit ("I knew that. My watch knew that."). His words never give a trust round away.
3. **The scaffolding comes off as he tires.** Levels 1 to 3: spot him on one note (he sings the rest). Levels 4 to 6:
   he cramps and you finish the last two notes of the rep (from the note he strained on). Levels 7 to 10: a full cramp,
   and you sing the whole echo yourself, from its first note.
4. **Muscle confusion.** From level 6 he switches the interval now and then "so the muscles can't guess": up a step, up a
   third, up a fifth, down a step, down a fourth. CONFUSION! and the interval show by the peak, and the drone says it.
   Level 6's first round is always one, after its memo; level 9 about one in three; level 10 every round.

## A miss is the punchline

Play a wrong note and he trusts his spotter completely: "Trusting my spotter. FULL VOLUME." He belts the rest of the
phrase from your note, so it ends somewhere else entirely, clashing with the root, and his last note cracks into a bleat
(BAAA!). Then the mountain answers with the real echo, quieter (55% against his 90), its keys lit, while he leans back
and stares at it (?!): "The mountain did it quieter. And correct. Show-off." Every mistake still plays the right answer,
as the joke's second half. Any key: a new round; the missed one does not count (no rounds are taken off).

## The running gags

- **His vocal age.** His watch (top right) says VOCAL AGE 41 on the first visit. Each right answer takes a year off (to 19
  at least), each miss adds three. Kept between visits until the power goes, not saved. Some lines read it out.
- **Progressive overload.** Three right in a row and he adds weight: one more note in the next phrases, until a miss
  ("Adding weight: one more note. Progressive overload, baby."). A barbell by his hooves gets a plate each end per clean
  rep.
- **The slip.** Rarely, after a right answer from level 4, the thing underneath: "Ever notice the echo always comes back
  a bit quieter? Every time. I try not to listen for it." His last line, at the end of level 10, lets it go.

## The levels (defaults to confirm)

| Level | New idea | Notes | You play | Rounds |
|---|---|---|---|---|
| 1 | do re mi; spot him on the last note; his notes light their keys | 3 | 1 | 5 |
| 2 | up to sol, no lights | 3 | 1 | 5 |
| 3 | longer; he may strain on any note but the first; half-step mistakes; trust rounds | 4 | 1 | 6 |
| 4 | he cramps: finish the last two notes (memo) | 4 | 2 | 6 |
| 5 | la, and a leap (a leap is always answered by a step back); scale-step mistakes | 4-5 | 2 | 6 |
| 6 | muscle confusion, about one round in three (memo) | 4-5 | 2 | 6 |
| 7 | a full cramp: the whole echo, short (memo) | 3-4 | all | 6 |
| 8 | the whole octave, longer | 4-5 | all | 6 |
| 9 | the whole echo, with muscle confusion | 5 | all | 6 |
| 10 | another interval every round, two leaps (memo: "My yodel's been a bit flat lately") | 5-6 | all | 6 |

The phrase is in the major scale, steps first, then thirds, then leaps of a fourth or fifth to a chord tone. Both roots
stay at C4 or above (the speaker is small) and every note on the keys. The first root moves round C4 to G4, never the same
twice running. A right answer counts toward the level; levels are open up to one above the highest passed (debug: all).

## A round, in order

The first root alone (0.7 s, its key lit softly), his yodel (his voice flips up the octave on the last note: yo-de-LAY),
HUP! (the drone jumps; 0.7 s alone), his echo up to the note he strains on, then that note held and wobbling wider for
2.4 s, sagging at the end. Keys count from the moment he strains. PLAY: all of it again. Waiting 7 s on you: he strains on
it again. A right answer: he finishes the phrase himself (when you only spotted one note), a yodel flourish (root, octave
flip, fifth, octave), and his line; the next round starts by itself, or on any key.

## Controls

PLAY on his title: begin; K1: the level. On your turn the keys; PLAY: hear it all again. HOME: back to his page of the
select (the eleventh).

## Sound, screen, art

His voice is WARM; the mountain's echo is the same voice at 55%. No new art: the goat's cast picture (both poses, at 3/2),
a sky, his ledge, the far snow-capped peak (drawn), rings from its tip while it echoes. Words live in the resource region
like the other new games' (gen_text.py).

## Save data

A new settings field, `gx2[4]`, after `gx` (the record grows from 56 to 60 bytes; one byte would cost the same four, the
record is padded to 4). `gx2[0]` is Transpose Echo's levels passed; `gx2[1]` to `gx2[3]` are spare for the next games.
A 56-byte record (any build up to 0.55.310) still loads, with Transpose Echo at zero (`te_save.txt`). `gx[1]` is untouched:
it is Scale Racer's.

## Merge notes

- Scale Racer (built in parallel) also adds the eleventh select page, state 20, select id 107, and the same few hook lines
  in app.c and the last tile in `app/tests/intro.txt`. Whichever merges second renumbers (state 21, id 108, page 11,
  SEL_N 12) and moves its "back to my page" index.
- Tweet Sheet's HOME now goes back to page 9 by number (it used "the last page").
- The sequencer has a per-sequence loudness now (`seq_vol_stage`, percent; 0 is the usual 90%), staged like `seq_fine_stage`.

## Size (host simulator measure, x86 -Os)

About 9.4 KB of game code, 0.1 KB of tables, 0.65 KB of line tables (pointers), 3.9 KB of words in the resource region,
0.4 KB of pool RAM, 4 bytes of settings. (Plus 2.1 KB of test hooks that only the simulator has.) Not measured on the
device.

## Ideas not built

- His yodel goes flat on level 10 for real (the home phrase a few cents low), so the story beat is heard, not just said.
  Careful: it bends the reference you transpose from.
- A rest-day round: the mountain sings first and he echoes it, and you check him.
- A rival goat on the next peak, who echoes a fifth.
- Callbacks: he names a technique after the mistake you made most ("the Andrew").
- The hedgehog pairing from the bible: one short exchange (he optimizes, the hedgehog never tries).
- The Pan easter egg: a reed-pipe sound under one yodel.
- A sound for HUP! (a grunt) and a short squat animation, if a pose can be drawn as code like Wrong Note's.
