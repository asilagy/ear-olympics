# Beep Sweep: design draft (first build, 0.55.296)

**Status: DRAFT.** Built on the branch `claude/beep-sweep`, merged into `claude/intro-retime` as 0.55.296, and checked in the host simulator only. Nothing here has run on
an FM-1 yet. Every choice marked *default* is a placeholder for the owner to keep or change.

Beep Sweep is the crab beachcomber's game: pitch memory and pitch detection. It sits in the Root compilation (single
notes) beside Pitch Please, Tuna Tuner and Simoné Says. It is the one game that relaxes the no-timing rule: pressing at the
right moment is the whole mechanic.

## The crab (THE SEEKER)

A New Age hippy who is thriving. He believes in 432 Hz sincerely, and he never mentions the divorce.

**His comic rule (proposal):** everything is a gift from the universe, especially the things that clearly aren't. A bottle
cap is treasure "if you think about it". A miss is "the universe redirecting". The nearer something comes to the divorce, the
harder he reframes it, and the reframing is the tell. That is the bible's depth (what we refuse to say, and how much work it
takes not to say it) played as comedy: he never stops being positive, and the effort shows.

- **432:** "I tune to 432. It's the frequency of the universe. The FM-1 says 440. We're working on it."
- **It's all relative, man:** he says it as a musing. In the full game the raccoon or the snail answers "Relative to what?",
  and he has no answer (design doc 4.18). Not built: it needs the cross-game cameos.
- **The near slip:** the bible says the divorce almost slips **once** in his whole arc. The build holds several candidate
  slips so they can be judged; at most one shows per visit, from level 3, rarely. Once one is chosen, the rest go.
- **The ring:** a wrong dig on level 3 or later can turn up a ring (one wrong dig in eight, and it counts as the visit's one
  slip). "Oh. A ring. Somebody's ring. Not mine. I don't wear one, because of the sand. Next spot!"

## A round (a sweep)

1. **The treasure tone.** His detector sounds the reference pitch for 1.1 s, with its key lit (mid). It is a new pitch each
   round, C4 to C5 (*default*). No other root sounds: the treasure tone is the thing everything is relative to.
2. **The sweep.** 0.7 s later the sweep starts. The keys are dark and the screen gives nothing away: he walks left to right
   across the sand as the sweep goes by, so you can see how far along it is, never where the tone is.
3. **Dig.** Press any key when the treasure tone comes back. It comes back exactly once.
4. **A find** gets a three-note chime, a coin, a shell or a tuning fork out of the hole, and one of his lines; the next
   sweep starts by itself (any key starts it sooner).
5. **A wrong dig, or none.** The whole thing plays again: a dull clunk, the treasure tone, the sweep, with the treasure's key
   lit bright and THERE! on screen while it sounds (and YOU DUG over the beep you dug at). Every mistake plays the right
   answer. Any key afterwards starts a new sweep.

**What counts (default):** a dig counts from 80 ms after the treasure tone starts until 450 ms after it stops (your
reaction). Sooner than 80 ms is a guess. On a glide, the treasure is the stretch within 30 cents of the tone.

**Progress (default):** a find adds one toward the level; a miss takes one away (never below 0), so mashing keys does not
get you through. Levels open one at a time; K1 picks among the open ones on his title. HOME goes back to the select.

## The three kinds of sweep

- **Beeps (a simple melody).** Short beeps, one every 440 to 700 ms. The decoys are within a fifth of the treasure tone.
- **The bend.** One long tone that glides (about 2.6 semitones a second, *default*). It passes near the treasure tone once
  and turns back (1.5 to 2 semitones short at level 5), and crosses it exactly once. Dig as it crosses.
- **Sample and hold.** Fast random steps, one every 240 ms (180 ms on level 8), legato, like a synth's sample-and-hold. The
  treasure is one of the steps.

## The good-energy spot (the level-4 twist)

On level 4 one decoy is the treasure tone 32 cents off (the gap between 432 and 440 Hz), and his detector pings at it:
rings and PING! on screen. He calls it good energy. A dig there is not a find ("It's a little off. But off is just on, from
somewhere else."). Walk past it and find the real one, and he may say "The detector pinged at the off one and you didn't even
flinch." On levels 7 and 8 the off spot is there with no ping. The off spot is never next to the treasure, and never inside
its reaction window, so a dig on it can never count as a find.

This is the bible's proposal ("the detector keeps pinging at one spot where the pitch is off and he calls it good energy"),
and it teaches the game's real lesson: close is not the same pitch.

## The level ladder (default)

| Level | Kind | Steps | Decoys | Also | Finds |
|---|---|---|---|---|---|
| 1 | Beeps | 5, every 700 ms | 5+ semitones away | | 5 |
| 2 | Beeps | 6, every 650 ms | 3+ semitones away | | 6 |
| 3 | Beeps | 7, every 560 ms | a semitone away can happen | | 6 |
| 4 | Beeps | 7, every 600 ms | 2+ semitones | **Good energy:** an off spot, and the detector pings at it | 6 |
| 5 | The bend | one glide, about 4 to 8 s | | turns back 1.5 to 2 semitones short | 6 |
| 6 | Sample and hold | 16, every 240 ms | 1+ semitone | | 6 |
| 7 | Beeps | 10, every 440 ms | 1+ semitone | the treasure comes late; an off spot with no ping | 6 |
| 8 | Any of the three | up to 18, every 180 to 300 ms | 1+ semitone | off spots; a glide turns back 0.8 to 1.3 semitones short | 8 |

Levels 4, 5 and 6 open with a short memo from him that says what is new.

## The look

A beach: sky, sun, the sea with rolling waves, the foam line and the sand. He is his cast picture at its own size, with a
little bob, and his footprints trail behind him. A small detector readout at the top left says TUNING, SWEEPING, FOUND,
NOT IT or MISSED, and what to press. His lines sit in a box at the bottom, four lines at most. No new art: the crab is his
cast portrait; everything else is drawn as rectangles and discs (the coin, shell, tuning fork, bottle cap, flip-flop, key
and ring).

## Sound

Every beep, the treasure tone and the glide are the soft triangle voice. The treasure tone and the off spot can be detuned by
cents, and the glide moves smoothly: a new, general feature of the sequencer (each note can have a detune at its start and its
end; the melody voice's pitch follows it). A find is three rising bell notes; a level up is that twice.

## Saving

His progress (levels passed, 0 to 8) is byte 2 of the newer games' bytes (`set.gx[2]`), the 4-byte field Tuna Tuner added
at the end of the settings record (byte 0 is Tuna Tuner's). A 52-byte record from before those bytes still loads, with no
Beep Sweep levels passed (a test checks this across a reboot).

## The fun pass (0.55.303, branch claude/beep-sweep-fun, DRAFT)

After the owner's first try (25 Dec: "they all work, but none of them are particularly fun"), three changes that buck the
hear-it, name-it, ding-or-buzz loop. The crab is the one who gets things wrong, your ear is how you catch him, and a miss shows
you a joke instead of a buzzer.

1. **His hunches (flip who's wrong).** From level 2 (not on level 4, where the detector's ping is the joke), in about two sweeps
   in five and always the first of a visit, he hops mid-sweep and shouts THIS ONE! at a decoy ("My claws are tingling. That
   means treasure. Usually. Sometimes."). He is always wrong. Trust him and you dig up an unhappy jellyfish ("You trusted my
   hunch! Nobody trusts my hunch."); ignore him and find the real one and he keeps score on himself: "I'm going to journal about
   that", then "my hunches are consistent", then "Zero for three on hunches. I'm going to start hunching the other way."
   A hunch is never the treasure, never next to it or the good-energy spot, and never close enough in time that trusting him
   could count as a find (the native test checks every level). On a bend, he shouts at the near turn, where the tone comes
   close and turns back.
2. **The dig ladder (a miss is a joke worth seeing).** Each wrong dig of a visit turns up something stranger than the last: a
   bottle cap, a flip-flop, a tuning fork tuned to 440 ("Ugh."), a message in a bottle in his own handwriting that he doesn't
   remember writing (his near slip: it counts as the visit's one), his cousin Gary (the crab at half size), and a whole jet
   ski. Then the old finds come round. The old one-in-eight ring is gone (the bottle took its place).
3. **The streak, and a jackpot.** Finds in a row get him more and more impressed ("Three in a row! You're like a dolphin."
   "Four. You're like a dolphin with a degree." "Six. I've run out of animals."). Five in a row is a JACKPOT: a treasure chest,
   a run up the keys, and the find counts twice, so a beginner on a roll moves up fast. A miss after a streak of three or more
   gets his callback: "The dolphin has left the beach. That's okay. Dolphins come back." The readout shows STREAK n.

Not built (ideas for the owner): see docs/beep_sweep_changes_0.55.303.md.

## Open questions for the owner

1. The comic rule: keep "everything is a gift from the universe", or another?
2. Which near slip is the one (or none of these)? They are BS-090 to BS-094 on the dialogue sheet.
3. Timing: is 450 ms of reaction too kind, too strict? Should later levels shrink it?
4. Should a dig be any key, or only keys near the treasure tone? Any key keeps it about the ear, not the keyboard.
5. The bend's speed and how close the near turn comes.
6. Does the treasure tone need to be heard twice at the start of the higher levels?
7. Should he have a story between rounds, like the hedgehog's paperclips?
