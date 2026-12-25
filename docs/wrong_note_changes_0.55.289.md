# Wrong Note: changes in 0.55.289 (branch claude/wrong-note, from claude/intro-retime at 0.55.288)

Verified in the host simulator only (`./build.sh --host`, `tests/run_tests.sh`): all 187 checks pass, seven of them new.
No device build was made (it needs Docker on the Mac).

## What was added
- `app/eo_wrongnote.h`: the 12 levels, ten public-domain tune openings, his own dull melody generator and the puzzle
  maker (pure C).
- `app/eo_wn_game.h`: the round, the screen, his lines and the keys (included into app.c after Van).
- `tests/host/wrongnote_test.c`: every level, every root C4 to G4, 500 seeds: lengths, the kind of change, late
  changes, the moving root, every note on the keyboard, no tune twice running.
- `app/tests/wn_round.txt`, `wn_teach.txt`, `wn_levelup.txt`, `wn_name.txt`, `wn_shift.txt`, `wn_slip.txt`: the
  title, a round, a miss, a level passed and saved, a name question, the moving root, a slip, and the last level's
  sign-off. Screenshots land in `app/build/host/wn_*.png`.
- `docs/WRONG-NOTE.md` (design draft) and `docs/WRONG-NOTE-LINES.md` (dialogue sheet, draft).

## Shared files (kept small for the merge)
- `app/app.c`: the state `ST_WN` (added at the end of the enum, so the other states keep their numbers), seven
  prototypes, one branch each in the key lights, the input, the drawing and the frame tick, PLAY lit, the cat and
  dog animations skipped, the sixth select tile (was COMING SOON), the include, and test hooks in `app_expect`.
- `app/app.h`: EO_VERSION 0.55.289. If claude/intro-retime has moved on by the merge, take the next free number.
- `app/tests/intro.txt`: the sixth tile now starts Wrong Note instead of doing nothing.

## Save
- Levels passed are kept in `set.van_hx[2]` (the settings record's last spare byte; Pitch Please uses `van_hx[0]`).
  The record's size is unchanged, so no settings migration. If another change claims `van_hx[2]`, move this.

## Size (host build: a proxy; the device numbers need a device build)
- Resource region: unchanged (no new art or sound; the hedgehog's cast portrait is reused).
- App slot: about 3.1 KB of text (109 strings) and about 0.5 KB of tables; code about 7.5 KB on the x86-64 host,
  likely less on the FM-1's chip.
- RAM: about 200 B, in the pool, plus 1 byte.
