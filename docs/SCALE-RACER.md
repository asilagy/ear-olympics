# Scale Racer: design draft (first build, 0.55.316)

**Status: DRAFT.** Built on the branch `claude/scale-racer` and checked in the host simulator only. Nothing here has run on
an FM-1 yet. Every choice here is a default for Andrew to keep or change. The lines are on their own sheet:
`docs/SCALE-RACER-LINES.md`.

Scale Racer is the snail's game: scale and mode recognition. It sits in the Sol compilation (harmony) beside Chord Dogtor,
Chord Detective and Tweet Sheet. It is about the colour of a whole scale heard from its home note, not about a chord's
quality: the root is held underneath the whole run, so a mode is heard as what it is, a set of notes around one home.

## The snail (THE SWIFT)

From the bible: a snail in a racing helmet, glacially slow, talks triple speed, over-caffeinated, supremely confident. He
doesn't know he is slow. Depth: determinism versus predestination (every round is seeded, and the player naming the root is
the one free choice). No arc, on purpose: he stays the same and is often right ("I've already arrived, you're just catching up").

**His rule (proposal):** everything was always going to happen the way it did, and he knew. He calls every result before it
happens, and when the call is wrong he retells the past so that it was right. He is never embarrassed, because in his telling
he was never wrong. When he *was* right and you weren't, he is smug about it, which is how "often right" shows up in play.

His words are typed out fast (a letter every 9 ms: he talks at triple speed) while he crawls a pixel every 0.7 seconds in his
racing pose, speed lines and all. He uses his existing cast picture (both poses), so there is no new art.

## How it bucks the ear-training trope

The trope is: hear a thing, name the thing, ding or buzz. Here:

1. **You are his co-driver, and he is the one who might be wrong.** Before the run he calls the road ("Sunny Beach. Calling
   it now. I'm basically already there."), and a little red helmet sits on that sign. He is right about two times in five (a
   coin on level 1). You don't take a test: you navigate a very confident snail. Trust him or overrule him.
2. **Every scale is a place with a feel,** so the answer is a mood, not a theory word alone: major is Sunny Beach, minor Gloomy
   Woods, the major pentatonic the Campfire, the minor pentatonic the Blues Bar, harmonic minor Vampire Castle, melodic minor Spy
   HQ, Dorian the Funk Diner, Mixolydian the Roadhouse, Phrygian Desert Canyon, Lydian Outer Space, Locrian the Broken Bridge (no
   solid home). Each place is drawn in code: a sky, a ground and one thing standing there. The sign shows the real name big and
   the place small, so the feel and the name stick together.
3. **A right pick is a joke too.** He arrives (chequered flag, the scale's own chord as a jingle) and either gloats ("Told you.
   I'm never wrong. I'm just early.") or rewrites history ("See, Sunny Beach was a decoy. For the glacier. We were always going to
   Gloomy Woods.").
4. **A miss is a joke you get to see.** A skid and a honk, and he drives proudly to the place *you* picked, looks around ("?!"),
   and has a line for whether he had called it, called your wrong one too ("Same wrong road. Together. As foretold."), or another
   wrong one. Then the **action replay**: the real road plays in its own place, then yours in yours, from the same root, over the
   root. Every mistake plays the right answer, and you hear the two side by side.
5. **Surprises and escalation.**
   - **Turbo laps** (from level 2, about one in four, never a level's first round or two in a row): he has a coffee and the run
     goes by three times as fast. PLAY then replays it at **snail-cam** speed, slower than normal. At any fork PLAY is the slow replay.
   - **Backward laps** (levels 4 to 6, about one in four): he reverses, on purpose, drawn facing the other way, and the scale runs
     down from the octave. From level 7 every lap is a round trip.
   - **The glacier**, his rival, races on the strip at the top and on the road beside him: half a lap every round, whatever you
     do. If you miss a lot it passes him, and after a wrong turn he explains ("It's drafting me. Classic glacier."). If it finishes
     first he has a line for that too, and the level goes on: it is a gag, never a penalty. Every fourth round from level 2 it
     drops by with a running gag that gets warmer, kept per power-on, like the pigeon.
   - **Test drives:** each level that brings new roads opens with his card and a run of each new scale in its own place.
   - **Quiet cards:** four rare lines carry his theme (determinism, and home being the one free choice), never named.

## A round

1. The root alone (0.7 s, its key half lit), his call on screen and a sign with his helmet.
2. The run: every note of the scale, up an octave (or down, or up and back, or a lick), each key lit as it sounds, the root held
   underneath an octave lower. 300 ms a note at normal speed (Copycat's speed knob applies), 105 ms on turbo, 560 ms on the replay.
3. The fork: two to four signs on F4 G4 A4 B4 (the raccoon's answer keys). Their keys glow; his call's a little brighter. PLAY
   replays at snail-cam speed. Untimed.
4. Right: a lap. Wrong: no lap (nothing taken away), and the wrong turn and the replay; any key goes on after it.

## Levels (defaults: 8, from the design doc's table)

| Level | Roads | Signs | Runs | New | Laps |
| --- | --- | --- | --- | --- | --- |
| 1 | major, natural minor | 2 | up | Sunny Beach and Gloomy Woods | 5 |
| 2 | + major pentatonic | 3 | up | the Campfire | 5 |
| 3 | + minor pentatonic | 4 | up | the Blues Bar | 6 |
| 4 | + harmonic and melodic minor | 4 | up, some backward | Vampire Castle and Spy HQ | 6 |
| 5 | + Dorian and Mixolydian | 4 | up, some backward | the Funk Diner and the Roadhouse | 6 |
| 6 | + Phrygian, Lydian, Locrian | 4 | up, some backward | Desert Canyon, Outer Space, the Broken Bridge | 6 |
| 7 | all eleven | 4 | up and back down | round trips | 6 |
| 8 | all eleven | 4 | licks | a short walk over the scale, every note at least once, home at the end | 6 |

On levels that bring roads, half the rounds are one of the new ones, and the other signs come from the new ones first. The same
road never comes twice in a row (on a level of more than two). The signs keep the scales' order, so a road is always further left
than the ones after it. The root is any of C4 to G4 each round. Melodic minor is the same both ways (the jazz form), so it never
turns into natural minor on the way down.

## Save

Scale Racer's levels passed are byte 1 of the newer games' field at the end of the settings record (`gx[1]`; Tuna Tuner has byte
0, Beep Sweep byte 2, Tweet Sheet byte 3). That was the last spare byte: 0.55.317 adds a new field for the next games (`gx2`, Transpose Echo first). A record saved before
still loads, with Scale Racer at level 1.

## Open for Andrew

- His rule, and every line (docs/SCALE-RACER-LINES.md). The places, and whether they help or should be dropped for plain names.
- How often he calls it right (two in five), how often turbo and backward laps come, and whether the glacier should matter.
- Level count and order; whether the pentatonics belong before the modes; more signs than four.
- Note speed, the drone's level (0.45, an octave below the root) and the voice (e-piano).
- Device: readability of the sign's small place names, and how the drone sounds on the speaker.
- Not built (ideas): a photo finish when two roads differ by one note (play both and point at the note); a pit-stop card that
  explains the one note that tells two roads apart; his prediction of *your* answer before you pick ("I already know what you'll
  say"), with lines for when you defy it; the glacier calling a road too (it is never wrong, and it takes ten thousand years);
  a boss lap where the scale changes mode halfway and you name both; a "Relative to what?" reply to the crab in a cross-game scene.
