# Tweet Sheet: design draft (first build 0.55.297, fun pass 0.55.304)

The birds' game (THE ENSEMBLE). Sight reading: a phrase of little birds sits on the telephone wires, which are a treble
staff, and you play the notes left to right. Untimed. Everything here is a **draft** for Andrew to shape: the levels, the
defaults and every line. Host simulator only; not run on an FM-1.

## The round

1. **The root first.** The phrase's root (the tonic of its key) sounds alone, its key softly lit. Every phrase is heard from
   its root, so the game stays relative to a root even though the staff is absolute. PLAY while reading plays the root again
   (a reference, never a hint).
2. **Read.** A white arrow above the wires and a white ring mark the note to play. A right key chirps that note in its bird's
   voice and the arrow moves on. Notes already played dim.
3. **A wrong key.** Your note plays short and soft, then the right note plays in its bird's voice (every mistake plays the
   right answer). A red hollow circle beside the note shows where your key would sit on the wires. The right key then glows
   until you press it, and only then. The phrase goes on.
4. **The birds sing it.** After the last note the trio sings the whole phrase back, each note in its bird's voice, landing on
   the root. Then their line.
5. **Counting.** Only a phrase read with no miss counts toward the level ("CLEAN"). A phrase with a miss is finished but "NOT
   COUNTED". The level passes after its number of clean phrases.

## The fun pass (0.55.304)

Andrew's direction after trying it: it worked but wasn't fun; surprise the player, give it personality, buck the ear-training
tropes, and make it funny, not just "pay attention". Three changes, all drafts:

1. **A miss is a joke you get to see.** A wrong key no longer buzzes. The bird whose note it was flies to *your* wire, says
   its animal noise at your pitch, in a speech bubble (the dog barks WOOF!, the fish goes BLUB, the horse whinnies NEIGH!,
   the pigeon coos COO?), then hops home and sings the right note. It went where you sent it, proudly; nobody is wrong. You
   see where your key sits on the staff and hear the difference, which is the lesson, and the line is in that bird's voice.
2. **The sheet is not fixed.** From level 3, about one phrase in three, two birds change seats in the middle of the phrase
   (never the last note): they fly over each other, the music changes, SWAPPED! READ AGAIN shows, and the bird that moved
   explains why ("I go first. That's my rule."). Keys wait while they fly. It breaks the trope that the exercise holds still,
   and makes you read the wires, not remember them.
3. **A running gag: the pigeon.** From level 2, about one phrase in four, a real grey pigeon lands as one of the notes and
   coos when played. The trio, three birds who think they are a dog, a fish and a horse, is sure *he* is the strange one,
   and warms to him a little more each visit ("He thinks he's a bird." / "We don't judge." ... "That we like him."). He
   sings in the phrase sung back, and has his own lines when you miss his note.

Cost: about 2 KB of app code and 1.3 KB of words (in the art area, with the other games' words). No new art.

## The screen

- An evening sky, two telephone poles, five wires (E4 G4 B4 D5 F5) 12 pixels apart, a drawn treble clef with its curl on G4,
  and a short ledger wire for C4. The noteheads are little round birds (11 by 9 pixels): cream with ears (the dog), blue with
  a fin (the fish), orange with a saddle (the horse). Their colour also picks their voice: the dog a square wave, the fish a
  bell, the horse the warm voice.
- Key signatures: a drawn sharp on the top wire (and C# for D), a drawn flat on the middle wire.
- The trio sits on a lower "bench" wire at the bottom left, using their existing cast picture (no new art). A small mark over
  the one talking, and their name in their colour in the line box.
- The wrong-key hop and the swap are drawn in code; the pigeon is a grey notehead with a dark head and a green and purple neck.
- Readability: no letter names anywhere (that is the skill). The staff spacing is the largest that fits above the trio and
  the 3-line text box. Contact sheet: `ts_*.png` from `tests/run_tests.sh`.

## Levels (defaults picked: 10 levels, C4 to G5, four keys)

| Level | Key | Notes | Length | Moves | New | Clean phrases |
| --- | --- | --- | --- | --- | --- | --- |
| 1 | C | C4 D4 E4 | 3 | steps | middle C on its ledger, the bottom wire | 4 |
| 2 | C | C4 to G4 | 4 | steps | up to G4 | 5 |
| 3 | C | C4 to G4 | 5 | thirds | skip a wire; start on any chord note | 5 |
| 4 | C | C4 to G4 | 5 | thirds | **the wire sags** (the twist): read the wires, not the screen | 5 |
| 5 | C | C4 to C5 | 5 | thirds | A4 B4 C5 | 5 |
| 6 | C | C4 to C5 | 6 | up to a fifth | leaps | 5 |
| 7 | C | C4 to G5 | 6 | thirds | the top of the wires, D5 to G5 | 6 |
| 8 | G | C4 to G5 | 6 | thirds | key of G: every F is F# | 6 |
| 9 | F | C4 to G5 | 6 | up to a fifth | key of F: every B is Bb | 6 |
| 10 | C, G, F or D | C4 to G5 | 7 | up to a fifth | a new key each phrase; **the wire swings** in the wind | 6 |

Phrases never repeat a note, start on the root (levels 1, 2, 8, 9) or a note of its chord, and end on its chord. The level
twist from the bible (the wire sags, so the staff lines drift like the root) is level 4 (a still sag) and level 10 (the
wire swings 4 to 16 pixels and back every 2.4 seconds). The notes move with the wire, so you read them against the wires.

## The trio

Three birds drawn as a dog, a fish and a horse. Each is sure it is that animal. Nobody corrects anybody, ever.

**The rule (draft, for the trio):** each bird explains everything through the animal it is sure it is, with total
confidence, and the other two always back it up. Like Van's rule, it shapes every line: a dog sniffs the music, a fish swims
it, a horse runs it, and the answer from the others is always "yes, and".

- **The dog: loyalty and bravery.** Eager, loud, proud of you, proud of everything. Guards things. Says it isn't scared
  (it isn't). Makes rules for itself ("I go first"). Underneath: it would stand between you and anything.
- **The fish: forgiveness and generosity.** Calm, warm, gives things away (worms, notes). Forgives mistakes before they
  happen. Thinks in rivers and currents. Underneath: it lets things go, and gives first.
- **The horse: endurance and resilience.** Plain, steady, few words, practical about hooves and fences. Never in a hurry,
  never quits. Underneath: it keeps going, round again, and one day running might be flying (a quiet nod to Pegasus).
- **Together:** they never compete. The arc is that their three different voices sound best together: the singing back uses
  all three voices, the level-up is a chord sung a note each, and the last lines say it.

The ideals are never named. They show in a handful of quiet cards (TS-038 to TS-044), one line each, after a clean phrase.

## Save

Tweet Sheet's levels passed are byte 3 of the newer games' field at the end of the settings record (`gx[3]`; Tuna Tuner
has byte 0 and Beep Sweep byte 2). A record saved before that field existed still loads, with Tweet Sheet at level 1.

## Open for Andrew

- The trio's rule, their voices, and every line (docs/TWEET-SHEET-LINES.md).
- Names: they have none yet; the line box calls them DOG, FISH, HORSE (what they say they are).
- Level count and order; whether bass clef should come later; whether accidentals outside the key belong here.
- Whether a missed phrase should count after all on the early levels, and whether PLAY should replay the root.
- The wire's sag and swing amounts, and whether the swing is too hard to read on the real screen.
- Device: the staff's readability on the 240 by 240 screen, and frame rate while the wire swings.
