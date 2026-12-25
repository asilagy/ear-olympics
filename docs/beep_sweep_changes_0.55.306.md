# Beep Sweep: the fun pass, 0.55.306 (branch claude/beep-sweep-fun, from claude/intro-retime at 0.55.302)

Not merged: it waits on the owner's yes. Host simulator only (all 223 checks pass, four of them new); nothing has run on an FM-1. The version is a placeholder until the merge.

## What is different
- **His hunches:** from level 2 he sometimes hops mid-sweep and shouts THIS ONE! at a decoy. He is always wrong. Trusting him
  digs up an angry jellyfish; ignoring him gets lines where he keeps score on himself. The crab is wrong, your ear catches him.
- **The dig ladder:** each wrong dig of a visit turns up something stranger (bottle cap, flip-flop, a 440 tuning fork, a message
  in a bottle in his own handwriting, his cousin Gary, a jet ski). A miss is a joke you get to see.
- **The streak and the jackpot:** finds in a row escalate his praise (a dolphin, a dolphin with a degree, out of animals); five in a
  row is a jackpot chest that counts twice; a miss after three or more gets "The dolphin has left the beach."
- Lines and design: docs/BEEP-SWEEP.md (The fun pass) and docs/BEEP-SWEEP-LINES.md (BS-100 to BS-135, all drafts). The ring
  line (BS-094) is gone.

## Files
- app/eo_beepsweep.h: bs_add_hunch and the sweep's hunch window. app/eo_bs_game.h: the hunch, the ladder, the streak, new
  drawings (440 fork, bottle, Gary, jet ski, jellyfish, chest), test hooks. app/app.h: version.
- Tests: tests/host/beepsweep_test.c (hunches on every level: never the treasure, never close enough to count), new scripts
  app/tests/bs_hunch.txt, bs_streak.txt, bs_chain.txt.

## Size (host simulator, test hooks included)
- About 3.2 KB more x86 code, 1.5 KB more read-only data, 0.3 KB pointer tables; his new words (about 1.5 KB) go to the art area
  with the other games' words. Device RAM: the game's own state grows by a few bytes (the simulator's extra 1.5 KB of RAM is its
  copy of the words). No new art.

## Ideas not built
- **The seagull:** once a visit a seagull swoops through mid-sweep and squawks a pitch; if it's the treasure tone, it counts, and
  he has a feud with the seagull from then on.
- **Wrong-way detector:** a level where his detector is set to "vibes" and beeps louder the further you are; the joke and the
  lesson are that loud is not the same as right.
- **Hum it back:** after a find he hums the tone back, badly (a few cents off), and asks "Nailed it?"; you press YES or NO.
  Catching his flat hum is a pitch-matching mini-round.
- **Tide in:** from level 6 the tide washes over the beach mid-sweep and the beeps go muffled for a moment.
- **Callbacks across games:** the raccoon's "Relative to what?" answering his "It's all relative, man", Gary turning up on
  another game's beach, the 440 tuning fork on the raccoon's board.
- **A treasure collection:** the chests and odd finds stack up beside his umbrella between visits (saved), so a beginner sees
  their haul grow.
