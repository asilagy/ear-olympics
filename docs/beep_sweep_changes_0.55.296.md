# Beep Sweep: changes in 0.55.296 (branch claude/beep-sweep, on claude/intro-retime after Tuna Tuner 0.55.295)

Merged into claude/intro-retime after Tuna Tuner (0.55.295), on the owner's yes (25 Dec); Tweet Sheet comes next.

Verified in the host simulator only (`./build.sh --host`, `tests/run_tests.sh`): all 206 checks pass, six of them new. No device build was made (it needs Docker
on the Mac), so nothing here has run on an FM-1.

## What is new
- **Beep Sweep**, the crab's game (THE SEEKER), as the 9th page of the select. Hear the treasure tone, then dig (any key) when
  it comes back in the sweep. Three kinds of sweep (beeps, a pitch bend, sample and hold), 8 levels, the level-4 "good
  energy" spot (a decoy 32 cents off that his detector pings at). A wrong dig or none replays the sweep with the treasure lit.
  Design draft: docs/BEEP-SWEEP.md. Lines (all draft): docs/BEEP-SWEEP-LINES.md.
- **Detune and glides in the sequencer (shared, small):** each sequenced note can have a detune in cents at its start and its
  end (`seq_c0`, `seq_c1`, used only when a sequence is staged with `seq_fine_stage = 1`); the melody voice's pitch follows it
  (`eo_fine`). Every other game's sequences are unchanged (the flag is cleared at each start).
- **Saving:** his levels passed are byte 2 of the newer games' bytes (`set.gx[2]`, added by Tuna Tuner). No change to the
  record's layout; a 52-byte record from before those bytes still loads, with no Beep Sweep levels.

## Files
- New: app/eo_beepsweep.h (levels, sweep generator; pure C), app/eo_bs_game.h (the round, the beach, his lines, test hooks),
  tests/host/beepsweep_test.c (every level, 13 tones x 400 seeds), app/tests/bs_round, bs_teach, bs_near, bs_kinds,
  bs_levelup (.txt), docs/BEEP-SWEEP.md, docs/BEEP-SWEEP-LINES.md, this note.
- Changed: app/tests/intro.txt (the 9th page), app/app.c (the detune in the sequencer and one line of the render; the ST_BS
  hooks, the select's 9th page, test hooks), app/app.h (version).

## Merge notes
- Merged after Tuna Tuner. Shared lines most likely to collide with Tweet Sheet: the `ST_...` enum, `SEL_N` and the select
  tables. Back to the select, he puts the cursor on his page (`sel_cur = 8` in bs_end): change it if the page moves.

## Size (host simulator, -Os, test hooks included)
- x86 code about 13.4 KB, read-only data about 3.7 KB, pointer tables about 0.6 KB, RAM about 0.6 KB. The device build will
  differ; measure with `./build.sh` and `python3 tools/size_report.py` on the Mac.
- Resource region unchanged (no new art: the crab is his cast portrait). tools/budget.py: 174,512 bytes of region room.
