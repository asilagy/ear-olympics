# Transpose Echo: design draft (0.55.311)

**Status: DRAFT.** Built on the branch `claude/transpose-echo` and checked in the host simulator only. Nothing here has run
on an FM-1 yet. Every number is a *default* for the owner to keep or change. The lines are on their own sheet:
`docs/TRANSPOSE-ECHO-LINES.md`.

Transpose Echo is the goat's game: transposition. It sits in the Mi compilation (melody and intervals) beside Copycat,
Name That Interval and Wrong Note.

**The core (the owner's, 26 Dec):** you hear a short melody, then you are given the note it starts on, which is not the
pitch it started on, and you play the melody back from there. It is not only "up a fourth". The first build (a fourth up,
spot one note) was rebuilt around this the same day.

## The goat (from the design document's bible)

THE G.O.A.T.: a good-natured optimization and fitness fanatic in a sweatband. The yodel is a vocal warm-up. Underneath:
mortality. Optimization is his refusal to run down; his arc goes from tracking everything, to his yodel going flat, to
letting go. The bible's image: each echo comes back a little quieter, and he stops fighting that.

**His rule (a proposal):** he is always improving. Every mistake is a technique he meant ("I shaved off a half step.
Marginal gains."), every number on his watch says he is getting younger, and he will not rest. The joke is on his
optimizing, never on him (north star 6).

## A round

1. **He yodels a short melody** (his voice flips up the octave on its last note: yo-de-LAY).
2. **The start note is given:** a bell rings it (0.9 s), its key lights, and a gold bell with START HERE shows by the peak.
   The start note's key keeps glowing on your turn until you play it.
3. **You play the whole melody from the start note**, note by note, untimed. A dot per note fills in as you go. Keys count
   from the moment the bell rings. PLAY hears it all again (your echo starts over). Waiting 9 s, the bell rings again.
4. **Right:** he tops it with a yodel from your start note and takes the credit ("You beat the mountain! A team effort.
   Mostly me."). His vocal age drops a year.
5. **A wrong note is the punchline:** he trusts you completely ("You say that one? Then THAT ONE. Committing!") and belts
   the rest of the melody from your note, so it ends somewhere else entirely, and his last note cracks into a bleat
   (BAAA!). Then his rival, the far peak, answers with the real echo from the start note, quieter (55% against his 90),
   keys lit, while he stares at it (?!): "The mountain did it quieter. And correct. Show-off." Every mistake still plays the
   right answer. Any key: a new round; the missed one does not count (no rounds are taken off).

## Surprises and running gags

- **He goes first (from level 3, about one round in four or five; level 3's first round always, after its memo; level 10
  about one in three).** After the bell he sings the echo himself from the start note, proudly, and strains on one note
  (never the first: you were given that), held and shaking (SPOT ME!). You spot him by playing what it should be, and he
  finishes it. How he gets it wrong is how a beginner gets it wrong, each with his excuse: the pitch it had in his own
  melody ("Old habit. Old me. Old me is slow."), a whole step over ("That's extra reps."), a half step under from level 3
  ("Efficiency!"), one scale step off from level 5 ("Wrong rung of the ladder. Right ladder, though."). About one of these
  rounds in three he had it right and lost his nerve: you play the same note, and he takes the credit. His words never
  give that away.
- **His vocal age:** VOCAL AGE 41 on his watch the first time; a year off per right answer (19 at least), three on per miss.
  Kept between visits until the power goes, not saved.
- **Progressive overload:** three right in a row and he adds a note to the next melodies until a miss; a barbell by his
  hooves gets a plate each end per clean echo.
- **The slip:** rarely, after a right answer from level 4, the thing underneath ("Ever notice the echo always comes back
  a bit quieter? Every time. I try not to listen for it."). His last line, after level 10, lets it go.

## The levels (defaults to confirm)

| Level | New idea | Notes | The start note moves | Rounds |
|---|---|---|---|---|
| 1 | do re mi; his notes light their keys | 3 | a step, up or down | 5 |
| 2 | up to sol, no lights (memo) | 3 | a third or a fourth | 5 |
| 3 | longer; he goes first now and then (memo); half-step mistakes | 4 | a fourth or a fifth | 6 |
| 4 | anywhere (memo) | 4 | a half step to a fifth, up or down | 6 |
| 5 | la, and a leap (always answered by a step back); scale-step mistakes | 4-5 | anywhere | 6 |
| 6 | five notes | 5 | anywhere | 6 |
| 7 | the whole octave | 5 | anywhere | 6 |
| 8 | longer | 5-6 | anywhere | 6 |
| 9 | six notes, two leaps | 6 | anywhere | 6 |
| 10 | the boss; he goes first more often (memo: "My yodel's been a bit flat lately") | 6 | anywhere | 6 |

Melodies are in the major scale, steps first, then thirds, then leaps of a fourth or fifth. Every note of both melodies is
on the keys at C4 or above (the speaker is small); his melody sits low in the range so yours has room either way. Never the
same start note twice running. Levels are open up to one above the highest passed (debug: all). There is no drone: the
melody and the start note are the whole reference, which is what the owner described.

## Controls

PLAY on his title: begin; K1: the level. On your turn the keys; PLAY: hear it all again. HOME: back to his page of the
select (the eleventh).

## Sound, screen, art

His voice is WARM; the start note is a BELL (given, not sung); the mountain's echo is his voice at 55%. No new art: the
goat's cast picture (both poses, at 3/2), a sky, his ledge, the far snow-capped peak and the bell are drawn. Words live in
the resource region like the other new games' (gen_text.py).

## Save data

A new settings field, `gx2[4]`, after `gx` (the record grows from 56 to 60 bytes; one byte would cost the same four, the
record is padded to 4). `gx2[0]` is Transpose Echo's levels passed; `gx2[1]` to `gx2[3]` are spare. A 56-byte record (any
build up to 0.55.310) still loads, with Transpose Echo at zero (`te_save.txt`). `gx[1]` is untouched: it is Scale Racer's.

## Merge notes

- Scale Racer (built in parallel) also adds the eleventh select page, state 20, select id 107, the same few hook lines in
  app.c and the last tile in `app/tests/intro.txt`. Whichever merges second renumbers (state 21, id 108, page 11, SEL_N 12)
  and moves its "back to my page" index.
- Tweet Sheet's HOME now goes back to page 9 by number (it used "the last page").
- The sequencer has a per-sequence loudness now (`seq_vol_stage`, percent; 0 is the usual 90%), staged like `seq_fine_stage`.

## Size (host simulator measure, x86 -Os)

About 9 KB of game code, 0.75 KB of tables, about 4 KB of words in the resource region, 0.4 KB of pool RAM, 4 bytes of
settings (plus about 2 KB of test hooks that only the simulator has). Not measured on the device.

## Ideas not built

- A drone or a "hum the root" option for the hardest levels, or a level where the start note is given only by sound.
- Minor melodies, or a melody that starts on a note other than its root on purpose (the shape is the same, the scale is not).
- His yodel goes flat on level 10 for real, so the story beat is heard, not just said.
- A rival goat on the next peak who echoes from a different bell, at the same time.
- Callbacks: he names a technique after the mistake you make most.
- The hedgehog pairing from the bible: one short exchange (he optimizes, the hedgehog never tries).
- The Pan easter egg: a reed-pipe sound under one yodel.
