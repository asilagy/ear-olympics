# Tuna Tuner: design draft (0.55.305, the fun pass)

**Status: DRAFT.** Built on the branch `claude/tuna-tuner` and checked in the host simulator only. Nothing here has run
on an FM-1 yet. Every choice marked *default* is a placeholder for the owner to keep or change. The lines are on their
own sheet: `docs/TUNA-TUNER-LINES.md`.

Tuna Tuner is the bear's game: tuning by ear, the only game with continuous pitch. It sits in the Root compilation
(pitch) beside Pitch Please, Beep Sweep and Simoné Says.

## The bear (persona sketch, DRAFT)

THE HEAVY: a huge bear fisherman in a bucket hat, standing on his dock at dawn. An existential pacifist who apologizes to
the tuna. He could crush anything and spends every line choosing the softest possible option.

**His rule (a proposal):** every tiny act is a moral question to him, and he apologizes to whatever is on the other end
of it: the tuna, the line, the knob, you. Tuning is tension, and tension is a kind of harm, so tightening a string is
something he has to justify ("Gently. It's under enough tension already."). It plays the same way Van's rule does: one
clear lens that shapes every line, so a new line can be judged by whether it follows the rule.

**Depth:** is his peace courage, or avoidance? He puts every tuna back. Is that kindness, or is it just easier? The
rare slips ask it, never answer it.

**Arc (rises):** a pacifist who has to hold the line. In the game this is literal: on level 10 his lines slip flat by
themselves, the way he always lets things go slack, and this time he has to hold them. His last line: "I'm going to keep
holding it. I think that's the brave part."

## The fun pass (0.55.305, DRAFT)

After the owner's first try (25 Dec: "they all work, but none of them are particularly fun"), three changes to buck the
hear-it, name-it, buzzer loop:

1. **He is the one who's wrong.** Every round he hands you a line he tuned himself and swears it's perfect ("Tuned it
   myself this morning. Perfect. You can check it. To be polite."). You are not taking a test: you are saving him from
   embarrassment in front of the tuna. A right answer is his sheepish thanks ("34 cents from glory. Thank you. I'll tell
   everyone I did it."), the number being how far off *he* was.
2. **A miss is a joke you get to see.** Lock it in out of tune and he serenades the tuna with it, held, so the wobble is
   plain (2.6 s), swaying, notes drifting off his head. The tuna surfaces and suffers by how far off it is: up to 25
   cents it winces and sweats, up to 60 it clamps its fins over where its ears would be and trembles, past 60 it faints
   belly up with an X for an eye. Then a breath, the right version (2 s), and the tuna recovers, with a small heart.
   Every mistake still plays the right answer, now as the punchline's second half. On a right answer the tuna pops up
   and waves a fin.
3. **Trust rounds.** About one round in five from level 2 (never a level's first round, never two within three, never
   on the slipping level 10) he really did tune it right: within a third of the window. Since he always says it's
   perfect, the words never give it away. Leave it alone and press PLAY and he nearly cries ("You didn't touch it. You
   trusted me. Nobody trusts me."). Turn it out of tune and it breaks ("It was perfect when I gave it to you. Let's ask
   the tuna. Tuna, brace."). This teaches the thing beginners skip: in tune is a sound too, not only the absence of a
   task.

The first round of level 1 has an explaining line: "I tuned my line. It's perfect. If it wobbles, it isn't. Turn K1 till
it stops. Then PLAY."

## A round

1. The root sounds alone (0.9 s, its key lit on the keyboard), then his fishing line joins it, out of tune by 15 to 60
   cents, sharp or flat.
2. You turn K1 (K1 to K4 when he has more lines) until it is in tune. A slow click moves the line 1 cent, a quick one 3,
   a fast spin 6 cents a click, so it is quick to get close and fine at the end. A line stops 200 cents out either way.
3. PLAY locks it in. Untimed: nothing hurries you.
4. Any key plays it again from the root (the line goes quiet for the root's moment, then joins it).

**Right:** every line within the level's window (15 cents on level 1, down to 8 on levels 9 and 10). A small tuner shows
where each line was and how many cents off ("3 CENTS SHARP"). About one right answer in three cuts to him letting a tuna
go, very gently (his second pose; his left side is cut by the frame there, so the picture is placed at the screen's left
edge and he reads as half out of the shot).

**Miss:** every mistake plays the right answer (see the fun pass): first his serenade as you left it, held, then a
breath, then as it should be. The tuner shows THE SERENADE with the marker where you were, then AS IT SHOULD BE with it
on the centre. Then any key starts a new round; the missed one does not count.

**What is in tune:** the equal-tempered interval above the root (unison, fourth, fifth, octave, twelfth). A pure fifth
is 2 cents wide of that and a pure fourth 2 cents narrow, well inside every window, so tuning by the beats works.

## Levels (default: 10)

| Lv | Lines | Sound | Tuned to | Window | Starts out | Rounds | New thing |
|---|---|---|---|---|---|---|---|
| 1 | 1 | held | the root | 15 c | 35 to 60 c | 3 | the line shakes at the beat you hear |
| 2 | 1 | held | the root | 10 c | 20 to 45 c | 4 | closer |
| 3 | 1 | held | an octave up | 12 c | 30 to 55 c | 4 | an octave |
| 4 | 1 | held | a fifth up | 10 c | 25 to 50 c | 4 | a fifth; the line no longer shows the beat |
| 5 | 1 | plucked | the root | 10 c | 25 to 50 c | 4 | plucked: it rings and dies away |
| 6 | 1 | plucked | a fourth, fifth or octave | 10 c | 25 to 50 c | 4 | which one varies |
| 7 | 2 | held | root, fifth | 10 c | 25 to 50 c | 4 | two lines, K1 and K2 |
| 8 | 3 | plucked | root, fifth, octave | 10 c | 20 to 45 c | 4 | three lines |
| 9 | 4 | plucked | root, fifth, octave, twelfth | 8 c | 20 to 45 c | 4 | four lines, K1 to K4 |
| 10 | 3 | held | root, fifth, octave | 8 c | 15 to 35 c | 4 | the lines slip flat by themselves (2.5 cents a second on average, each at its own speed): hold them |

He says a short memo before levels 4, 5, 7 and 10 (what is new). The root changes every round (C4 to G4, never the same
twice running), so you tune by ear and not by memory. K1 picks the level on his title, among the ones you have opened.

**Graded onboarding.** Levels 1 to 3 make the beat visible: each line shakes, and the shake swells and fades as fast as
the beat you hear (too fast to follow: a rough, nervous shake). Slower shaking means closer; still means in tune. From
level 4 the lines shake steadily while they sound and you have only your ears. Held strings come before plucked ones,
because two held notes beat for as long as you listen.

**Several lines.** Each line is tuned against the root, not against the others. On held levels the line you turned last
is loudest and the others drop back, so you can hear the one you are working on. On plucked levels, turning a line that
has died away rings it again with the root; any key rings them all.

## Screen

A lake at dawn: sky, pines on the far shore, the water, his wooden dock on the right. The bear stands on the dock at
one and a half times his cast size, rod up; his lines run from the rod's tip to red floats on the water, each labelled
with its knob and what it tunes to (K1 SAME, K2 FIFTH, ...). A tuna waits politely under the water. A hint bar over the
water says what to do (TURN K1   PLAY: LOCK IN). His words are in a soft box at the foot. No tuner is shown while you
tune, only after you lock it in.

## Sound

The root and the lines are their own voices (`app/eo_tt_voice.h`): any pitch, set as a phase step, so a line can sit
a few cents off. A warm tone with harmonics 1 to 7, so an octave, a fifth and a fourth have partials that beat. Held:
steady. Plucked: bright at first, mellowing as it dies away over a few seconds. They glide to each new level in about
5 ms, so nothing clicks. Measured in the simulator: about -16 dBFS at half MASTER with one line, about -12 dBFS with the
root and four lines (the other games peak higher; to judge by ear on the FM-1). Checked in a recording: a line 30
cents out beats about 5 times a second against a C-area root, 3 cents out under once a second.

## Save

Levels passed are kept in `set.gx[0]`. `gx[4]` is a new field at the end of the settings record (0.55.295): one byte
per newer game, so Beep Sweep and Tweet Sheet can take `gx[1]` and `gx[2]` without another migration. The record grows
from 52 to 56 bytes; a 52-byte record from before loads as it is, with `gx` zero. A value over 10 is reset to 0 on
entry.

## Open questions for the owner

- The rule for the bear, and every line (all drafts).
- The level ladder, the windows and the start ranges.
- Should a miss let you keep tuning the same round instead of starting a new one?
- Plucked strings: is 2.5 s of ring long enough on the FM-1 speaker?
- The drift speed on level 10, and whether lines should ever slip sharp too.
- Loudness against the other games, by ear on the device.
