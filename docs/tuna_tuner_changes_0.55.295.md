# Tuna Tuner: changes in 0.55.295 (merged into claude/intro-retime from claude/tuna-tuner, on Wrong Note 0.55.294)

Verified in the host simulator only (`./build.sh --host`, `tests/run_tests.sh`). No device build was made (it needs
Docker on the Mac), so nothing here has run on an FM-1. Built at the same time as Beep Sweep and Tweet Sheet on their own
branches: the version number and the select page are assigned at merge time.

## What was added
- `app/eo_tunatuner.h`: the 10 levels, the round maker (the root, each line's interval and how far out it starts), the
  window check, the knob's steps (1, 3 or 6 cents a click by speed) and where partials meet for the beat (pure C).
- `app/eo_tt_voice.h`: the strings: the root and up to four lines at any pitch, held or plucked, mixed into the output
  once a sample (`eo_tt_next`, one term in `rend_part`).
- `app/eo_tt_game.h`: the round, the lesson on a miss, the drift on level 10, the screen (the lake, the dock, the lines
  shaking at the beat on levels 1 to 3, the tuner after PLAY, the tuna cutaway), his lines and the keys.
- `tests/host/tunatuner_test.c`: every level, 3,000 seeds: roots C4 to G4 and never twice running, the intervals, the
  start ranges (never in tune before a turn, sharp and flat both), the window's edges, the knob steps, the beat partials.
- `app/tests/tt_round.txt`, `tt_teach.txt`, `tt_levelup.txt`, `tt_save.txt`: the select's eighth page, the title, the
  root alone then the line, the voices following the knob (checked on the voices' own pitch), slow and fast turns, the
  output level, a right answer, a miss and its two-part lesson, a key playing it again, a level passed and saved, the
  memo, two lines on two knobs, the drift on level 10, a slip, the last level, the save across a restart and a 52-byte
  record from before loading. Screenshots land in `app/build/host/tt_*.png`.
- `docs/TUNA-TUNER.md` (design draft) and `docs/TUNA-TUNER-LINES.md` (dialogue sheet, all draft).

## Shared files (kept small for the merge)
- `app/app.c`: the settings field `gx[4]` and `SET_V6_SIZE` (the load accepts the 52-byte record), the include of the
  string voices and one term in the output mix, the state `ST_TT` (17, at the end of the enum), six prototypes, one
  branch each in the key lights, PLAY lit, the input (K1 to K4), the drawing and the frame tick, the cat and dog
  animations skipped, `app_backup_playing` counts the strings, the select's eighth page (`SEL_TT`, `SEL_N` 8, its blurb,
  the bear on it), the include, and test hooks in `app_expect`.
- `app/app.h`: EO_VERSION 0.55.295 (the branch was built as 0.55.294 and renumbered at the merge: Wrong Note took 0.55.294).
- `app/tests/intro.txt`: the eighth page starts Tuna Tuner and HOME comes back to it (Chord Detective's step there is
  now one page, as the cursor no longer stops at its page).

## Save
- `settings_t` gets `uint8_t gx[4]` at the end: the newer games' progress, a byte each. Tuna Tuner uses `gx[0]` (levels
  passed). `gx[1]` to `gx[3]` are spare for Beep Sweep, Tweet Sheet and the next game, so they need no migration of
  their own: whichever merges first adds the field, the others take a spare byte. The record grows from 52 to 56 bytes; a
  52-byte record loads with `gx` zero (host test `tt_save`).

## Size (host build: a proxy; the device numbers need a device build)
- Resource region: unchanged (no new art or sound; the bear's two cast poses are reused).
- App slot, measured the way Chord Detective was (the host unit at -Os, before and after): about 8.6 KB of x86-64 code,
  about 3.1 KB of read-only data (2.9 KB of it his 87 strings), about 0.4 KB of initialised data. Likely less code on
  the FM-1's chip. Before this, the slot had roughly 100 KB free less Wrong Note (about 11 KB) and Chord Detective
  (about 16 KB); this adds about 12 KB more.
- RAM: about 0.4 KB, in the pool (the game's state and the voices' phases).
