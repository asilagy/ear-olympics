# Chord Detective: design draft (0.55.304)

**Status: DRAFT.** Built on the branch `claude/chord-detective-fun` and checked in the host simulator only. Nothing here
has run on an FM-1 yet. Every choice marked *default* is a placeholder for the owner to keep or change.

Chord Detective is the raccoon's game: chord progressions, learned as wholes and named in Roman numerals (I vi IV V). It
sits in the Sol compilation (harmony) beside Chord Dogtor, Scale Racer and Tweet Sheet. The lines are on their own sheet:
`docs/CHORD-DETECTIVE-LINES.md`.

**What changed in 0.55.304 (the owner's notes after trying 0.55.293).** The game was about pinning chords one at a time,
which was not the idea: it is about hearing a progression as a whole and knowing it by its numerals. And it should be fun
and funny, not a quiz. So the round is now a lineup of suspects, and the jokes come from him being wrong, not you.

## The raccoon

A raccoon in a trench coat with a red-string board. Paranoid and neurotic, the guy you'd cross the street to avoid, but a
real sleuth underneath: his method is solid, it's just aimed at the wrong things. He sees a grand scheme behind everything
people accept as ordinary (every carton of orange juice tastes the same; the light turns red when he reaches the corner).
He'd rather there be a villain than nobody in charge, and he wants to protect his friends so nobody gets blindsided.

He talks to the player and only the player: guarded with everyone else, but he confides in you ("You're the only one I
trust. Probably."). His running thread is "what if we're all inside a synthesizer?", which is literally true and which he
keeps talking himself out of. On the last level the case is the synthesizer itself. When every case is closed, the strings
all go to one card at the centre of his board: YOU.

## Three sizes, mid-sentence

His captions mix three text sizes in one line, for his up-and-down energy:

| Size | Font | Use | What the camera does |
|---|---|---|---|
| Big | FONT_M (24 px), capitals, yellow | outbursts | a line that starts with `!` smashes in: a zoom on his face going red, the screen shaking, the big words over it (about 1.1 s, never twice within 3 s) |
| Normal | FONT_S (16 px), white | case notes | nothing |
| Tiny | FONT_T (12 px), small capitals, dim | muttering | when most of a line is mutter, the camera pulls back: a dark edge round the board, and he is small in his corner with one eye twitching |

**Two layouts (0.55.293, after the owner's first look).** Ordinary lines keep every word on one shared baseline, and the
loud words are white like the rest: a voice going up and down. Manic asides (a line that starts with `~`: all the asides,
the twelve notes and synthesizer openers, and "Wrong? Or is that what they WANT you to think") are a ransom note: each word
knocked up or down and a little sideways, the loud words yellow, and the words popping up out of order, one every 60 ms,
like an overstimulated mind's scattered thoughts.

Readability of the tiny size on the real 240 x 240 screen is the open question; the screenshots in
`app/build/host/cd_*.png` show it at size. Every line is checked to fit the words' box (a host test).

## A round: a case file

1. **The case opens.** A case title on tape and his opener ("Every carton tastes the same. EVERY ONE."). Any key, or a
   few seconds, and it plays.
2. **Listen.** Home's note alone, then the whole progression: 3 to 5 chords, a close voicing in the middle of the keyboard
   with the root as a bass. The empty slots on the board light one by one as each chord sounds, so you can count them.
   The lineup is already on the board while you listen.
3. **The lineup.** Two to four suspects, each a mugshot with its Roman numerals (I V vi IV) and, for the famous ones, a
   nickname (THE POP ANTHEM, THE DOO-WOP, THE JAZZ ONE). Each stands on its own key: F4, G4, A4, B4 (white keys, as Chord
   Dogtor's answers). Press the one that played. PLAY hears the case again, as often as you like. Suspects have the same
   number of chords where the level allows, so counting alone gives nothing away.
4. **Right.** The camera whips along the red string (mode 7, the board tilting like a floor) while the case plays again
   and its numerals fill into the slots, chord by chord, joined by string. That replay is the lesson: you hear the
   progression and see its numerals at the same time. Then his verdict and the next case.
5. **Wrong: he arrests the innocent suspect.** Bars come down over the mugshot you picked, a red ARRESTED stamp, and an
   outburst on his face ("Case closed. I V I DID IT."). Then he plays your pick with its numerals filling in ("You picked
   I V I. the innocent one."), then the culprit ("It was I IV V. HEAR IT?"). Getting it wrong is a joke you get to see,
   and the side-by-side is the lesson. That case does not count; any key opens a new one.

Only cases solved first try count toward a level. There is no clock. HOME goes back to the select. On his title, K1 picks
the level among the open ones (debug mode opens all).

## The fun rounds (flip who's wrong)

- **His theory** (every third case, from level 1): as the lineup appears he jumps in and accuses one, with a red string to
  it and its key half lit ("I already know. I V I. check if you want. you won't need to."). He is wrong two times in three.
  Overrule him and you're right: "You overruled me. AND YOU'RE RIGHT. i hate that." Go along with him when he's wrong:
  "We BOTH got played. by a chord progression." When he happens to be right, he is insufferable about it. Because he is
  sometimes right, you have to listen, not just disagree.
- **The planted light** (about one case in four from level 3): while the case plays, a wrong suspect's key lights up and
  its mugshot glows, as if it were evidence. Ignore it and he is proud of you ("You ignored the light. GOOD. It was
  planted."). Fall for it: "THEY GOT TO YOU. trust your ears. only your ears." It bucks the usual ear-training habit of
  lighting the answer, and teaches beginners to trust their ears over the lights.

## Three sizes, two layouts

His captions mix three text sizes in one line (big for outbursts, normal, tiny and dim for muttering). Ordinary lines keep
one baseline with the loud words white; manic asides (lines starting `~`) are a ransom note: words knocked up, down and
sideways, the loud words yellow, popping up out of order every 60 ms. A line that starts with `!` smashes in on his face
(going red, the screen shaking, the big words over it; never twice within 3 s). When most of a line is mutter, the camera
pulls back (a dark edge round the board, he is small and twitching). Every line is checked to fit the words' box.

## The level ladder (default)

| Level | Suspects | Progressions | Also | Cases to pass |
|---|---|---|---|---|
| 1 | 2 | I, IV and V: I IV V, I V I, I IV V I, I V IV I, I IV I V, I V I IV | | 4 |
| 2 | 3 | and the minor six: I V vi IV, I vi IV V, I IV vi V, vi IV I V, I vi V I | | 5 |
| 3 | 3 | and the two: ii V I, I ii V I, I vi ii V, ii V I vi, I IV ii V, vi ii V I | planted lights start | 5 |
| 4 | 3 | a minor key: i iv V i, i bVI bVII i, i bVII bVI V, i bVI iv V, and 4 more | a memo first | 5 |
| 5 | 3 | secondary dominants: I II V I, I III vi IV, I vi II V, and 3 more | | 5 |
| 6 | 4 | levels 1 to 3, in any key | home moves (a memo first) | 5 |
| 7 | 4 | the minor key, in any key | | 5 |
| 8 | 4 | levels 2 to 5 | the synthesizer case | 6 |

Lower case is minor (vi, ii, i, iv); b is flat (bVI, bVII). Passing a level saves it and opens the next. 31 progressions
in all (`CD_PROG` in `app/eo_chorddet.h`). The same progression never comes twice running, nor the same case.

## Cases (default: seven, plus the last level's)

The Orange Juice Case, The Red Light Case, The Elevator Case, The Sock Case, The Twelve Notes Case, The FM-2 Case, The Big
Major Case, and The Synthesizer Case, kept for level 8. Each has an opener and a verdict. A case is picked at random each round (not the one before).

## Asides

About one solved case in four (never two within three) gets an aside instead of the verdict, tiered by level: everyday
plots on levels 1 to 3 (432 Hz, "sus", who decided the keys light up), the cast on 4 to 6 (the cat's perfect pitch, the
alien's snack runs, the number in the corner, "WHO DESIGNED THIS SLOP?" answered warmly under his breath), and the
synthesizer and "Not you. NEVER YOU." on 7 and 8. About one in three of the rest is an outburst ("I V vi IV. I KNEW IT.").

## Sound

Chords use Chord Dogtor's chord voices (three of four) and the drone as the bass. A chord lasts about 1.15 s at normal
speed (the speed setting changes it, kept between 0.6 and 2.2 s). No new samples.

## Ideas not built yet

- **Fake-out cases:** he swears it's THE POP ANTHEM, the first three chords match, and the last one swerves. Two suspects
  that share an opening, so you have to hear the ending.
- **Call-backs:** arrested suspects stay on his board as a wall of shame between cases, and he apologises to them later.
- **The suspect talks:** each nicknamed progression gets a one-line alibi in its own little voice ("I was at the prom. All
  night. Ask anyone.").
- **Boss interrogation:** the Arcade's boss round (the design doc marks the game boss-capable): one long progression, and
  he asks which chord was the lie.
- **Sing-back:** after a solve, he hums the bass line and you play the roots back on the keys.
- **The gap on his board:** in Act 2, a lineup with an empty mugshot slot where the hedgehog should be.

## Open questions for the owner

- The level ladder, the suspect counts and the nicknames (all defaults).
- Is "lower case is minor" explained enough by the level 4 memo, or does level 2 need a memo for vi?
- The tiny mutter's readability on the device, and how often the smash zoom fires.
