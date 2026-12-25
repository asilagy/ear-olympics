# Tuna Tuner, the fun pass: changes in 0.55.305 (branch claude/tuna-fun, from claude/intro-retime at 0.55.302; merged after Chord Detective 0.55.304)

Host simulator only (`./build.sh --host`, `tests/run_tests.sh`); not run on an FM-1. The version number is assigned at
the merge. Design: docs/TUNA-TUNER.md ("The fun pass"); lines: docs/TUNA-TUNER-LINES.md (all draft).

## What changed (app/eo_tt_game.h)
- He is the one who's wrong: every round he claims he tuned it perfectly; a right answer thanks you for saving him,
  with how far off he was.
- A miss is a joke: he serenades the tuna with it as you left it, held (2.6 s), swaying, notes off his head; the tuna
  surfaces, drawn twice the old size, and winces (up to 25 cents), clamps its fins over its ears (up to 60) or faints
  belly up (past 60); a breath; then the right version (2 s) and the tuna recovers. The tuna waves a fin on a right
  answer. (Was: the right version first, plucked, then yours.)
- Trust rounds: about one in five from level 2 (not a level's first round, never two within three, not on level 10) he
  really did tune it right; leaving it alone is right, turning it out breaks it.
- Level 1's first round explains the idea in one line. The tuner after PLAY is more compact so four lines clear the tuna.
- app/app.c: test hooks only (tttrust, ttnotrust, tttrustnow, ttturned, ttface, ttmistune80, ttmistune15). app/app.h:
  EO_VERSION 0.55.305.

## Tests
- `app/tests/tt_teach.txt` (the serenade held first, the breath, the fix, the tuna's faces, the faint at 80 cents) and
  the new `app/tests/tt_trust.txt` (a trust round left alone is right, a trust round turned out breaks, an ordinary round).

## Size (host build, -Os, before and after: a proxy)
- About 2.7 KB more x86-64 code, 0.8 KB more read-only data, about 0.7 KB more words in the resource region (the words
  live there since 0.55.299). RAM: 5 bytes in the pool. No new art.
