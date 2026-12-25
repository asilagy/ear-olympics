# Chord Detective: design draft (0.55.293)

**Status: DRAFT.** Built on the branch `claude/chord-detective` and checked in the host simulator only. Nothing here has
run on an FM-1 yet. Every choice marked *default* is a placeholder for the owner to keep or change.

Chord Detective is the raccoon's game: chord progressions. It sits in the Sol compilation (harmony) beside Chord Dogtor,
Scale Racer and Tweet Sheet. The lines are on their own sheet: `docs/CHORD-DETECTIVE-LINES.md`.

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

1. **The case opens.** A case title on tape across the top of the board and his opener (the orange juice case: "Every
   carton tastes the same. EVERY ONE."). Any key, or a few seconds, and it plays.
2. **Listen.** Home's note sounds alone, then the progression: 3 to 5 chords, a close voicing in the middle of the
   keyboard with the root as a bass. Nothing lights: it is an ear game. The empty slots on the board light one by one as
   each chord sounds, so you can count them.
3. **Pin them, in order.** The cards you can pin sit under the board with their keys; each card has its own key, always
   the same one. Press the key of the first chord's card, then the next. A right pin plays that chord, pins the card, runs
   the red string to it, and he builds his theory out of it ("THE TRUCK. The getaway. Leaving the scene. quietly.").
   PLAY hears the case again, as often as you like, with the cards pinned so far lighting as they play.
4. **The theory clicks.** The last right pin starts the whip: the camera flies along the red string from pin to pin, the
   board tilting like a mode-7 floor, while the whole case plays with every card lit, and he gives the verdict ("THE
   FACTORY. It always comes back to the factory."). Then the next case starts by itself (any key sooner).
5. **A wrong pin.** The string flies off to the case's absurd photo (a juice box, a pigeon, one sock), he reacts, then he
   plays what you pinned ("You pinned this."), what it was ("It was this. HEAR IT?", its card showing in the slot), and the
   whole case again with every card showing and lighting as it plays. Every mistake plays the right answer. That case does
   not count; any key opens a new one.

Only cases solved with no wrong pin count toward a level. There is no clock. HOME goes back to the select. On his title,
K1 picks the level among the open ones (debug mode opens all).

## Roles, not numbers

The cards are roles, never bare numerals. A card's key is its chord's root counted from home, as if home were C, so on the
early levels the key you press is the chord's own root. From level 6 home moves to another key every case, but the cards
stay on their keys: a role is a role in any key.

| Role (default name) | Chord | Key | Picture |
|---|---|---|---|
| HOME, the alibi | major one | C4 | a house |
| GETAWAY | major four | F4 | an arrow |
| MOTIVE, the tension | major five | G4 | a lightning bolt |
| SECRET | minor six | A4 | a question mark, dark corner (minor) |
| LOOKOUT | minor two | D4 | question mark, dark corner |
| HIDEOUT (home in a minor key) | minor one | C4 | a house, dark corner |
| COVER-UP | minor four | F4 | an arrow, dark corner |
| STASH | major flat six | G#4 | a question mark |
| BACK DOOR | major flat seven | A#4 | a question mark |
| SNITCH (tips off the motive) | major two (the five of the five) | D4 | a question mark |
| MOLE (points at the secret) | major three (the five of the six) | E4 | a question mark |

No level uses two cards on one key (a test checks it). Each case reskins home, the getaway and the motive (in the orange
juice case the motive is THE FACTORY; at the red light it is THE LIGHTS); the others keep their names.

## The level ladder (default)

| Level | Cards | What is new | Progressions (examples) | Cases to pass |
|---|---|---|---|---|
| 1 | home, getaway, motive | the first card is pinned for you | I-IV-V, I-V-I, I-IV-V-I | 4 |
| 2 | + secret | a minor chord (first card still pinned) | I-V-vi-IV, I-vi-IV-V, vi-IV-I-V | 5 |
| 3 | + lookout | the two-five-one family; nothing pinned for you now | ii-V-I, I-vi-ii-V | 5 |
| 4 | hideout, cover-up, motive, stash, back door | a minor key (a memo first) | i-iv-V-i, i-bVI-bVII-i, i-bVII-bVI-V | 5 |
| 5 | home, snitch, mole, getaway, motive, secret | secondary dominants (the tip-offs) | I-II-V-I, I-III-vi-IV | 5 |
| 6 | as level 3 | home moves every case (a memo first) | levels 2 and 3, in any key | 5 |
| 7 | as level 4 | the minor key, in any key; 5-chord cases | | 5 |
| 8 | as level 5 | the synthesizer case, in any key | | 6 |

Passing a level saves it and opens the next. 31 progressions in all (`CD_PROG` in `app/eo_chorddet.h`). The same
progression never comes twice running, nor the same case.

## Cases (default: seven, plus the last level's)

The Orange Juice Case, The Red Light Case, The Elevator Case, The Sock Case, The Twelve Notes Case, The FM-2 Case, The Big
Major Case, and The Synthesizer Case, kept for level 8. Each has an opener, a verdict, three card names and an absurd
photo. A case is picked at random each round (not the one before).

## Asides and the wall-breaks

About one right pin in five (never two within four pins) he says an aside instead of the pin line, tiered by level:
everyday plots on levels 1 to 3 (432 Hz, "sus", who decided the keys light up), the cast on 4 to 6 (the cat's perfect
pitch, the alien's snack runs, the gap on his board where someone should be, the number in the corner, "WHO DESIGNED THIS
SLOP?" answered warmly under his breath), and the synthesizer and "Not you. NEVER YOU." on 7 and 8. About one right pin in
four that is not an aside is an outburst ("YES. YES. Pin it.").

## Sound

Chords use Chord Dogtor's four chord voices (three are used) and the drone as the bass. Home's note sounds alone first.
A chord lasts about 1.15 s at normal speed (the speed setting changes it, kept between 0.6 and 2.2 s). Level up is a quick
three-note rising stinger. No new samples.

## Open questions for the owner

- The three sizes: is the tiny mutter readable on the device? Is the smash zoom too often or too long?
- The level ladder, the cases and the card names (all defaults).
- Should the slots light as chords play while you listen (it helps counting but tells you how many there are)?
- A boss round for the Arcade (the design doc marks the game boss-capable) is not built.
- The raccoon's character art is reused from the cast (pose 0, and pose 1 for outbursts); the zoom reads his face from
  the 96 x 72 cast picture scaled three times, so it is chunky on purpose.
