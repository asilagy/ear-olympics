# Transpose Echo: changes in 0.55.311 (the goat's game, first build)

Host simulator only; not run on an FM-1. Branch claude/transpose-echo, on claude/intro-retime 0.55.310. Not merged.

- New game, the eleventh select page: the goat sings the echo a fourth up himself, strains on one note, and you spot him by
  playing what it should be; later you finish his rep, then sing the whole echo. A miss: he belts on from your note into a
  bleat, then the mountain echoes it right, quieter, keys lit. Muscle confusion (other intervals) from level 6. Vocal age,
  progressive overload, trust rounds. 10 levels. Design: docs/TRANSPOSE-ECHO.md; lines: docs/TRANSPOSE-ECHO-LINES.md (55,
  all drafts).
- Files: app/eo_transecho.h (levels, phrases, his mistakes; pure C), app/eo_te_game.h (round, screen, lines).
- Save: new settings field gx2[4] (record 56 -> 60 bytes); gx2[0] is this game's levels passed. A 56-byte record still loads.
- Sequencer: a per-sequence loudness (seq_vol_stage), for the quieter echo.
- Tweet Sheet: HOME goes back to page 9 by number (it was "the last page", now the goat's).
- Tests: tests/host/transecho_test.c (every level, 4,000 seeds each) and app/tests/te_round, te_teach, te_take, te_trust,
  te_conf, te_streak, te_save; intro.txt checks the eleventh tile; ts_fun.txt no longer counts on page 9 being last.
- Size (host simulator measure, x86 -Os): about 9.4 KB code, 0.75 KB tables, 3.9 KB words in the art area, 0.4 KB pool.
