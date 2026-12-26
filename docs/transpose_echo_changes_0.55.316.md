# Transpose Echo: changes in 0.55.316 (the goat's game, first build)

Host simulator only; not run on an FM-1. Branch claude/transpose-echo, on claude/intro-retime 0.55.315. Merged in 0.55.317 (docs/merge_changes_0.55.317.md).

- New game, the eleventh select page: the goat yodels a short melody, a bell gives you a different start note, and you
  play the whole melody back from there. A miss: he belts on from your note into a bleat, then the mountain echoes it
  right, quieter, keys lit. From level 3 he sometimes goes first and strains on a note for you to spot. Vocal age,
  progressive overload. 10 levels; the start note moves a step, then a third or fourth, then a fourth or fifth, then
  anywhere. Design: docs/TRANSPOSE-ECHO.md; lines: docs/TRANSPOSE-ECHO-LINES.md (53, all drafts).
- Rebuilt the same day around the owner's core (a given start note, not only up a fourth); the first version's
  "fourth up, spot one note, finish the rep" ladder became the occasional "he goes first" round.
- Files: app/eo_transecho.h (levels, melodies, the start note, his mistakes; pure C), app/eo_te_game.h (round, screen, lines).
- Save: new settings field gx2[4] (record 56 -> 60 bytes); gx2[0] is this game's levels passed. A 56-byte record still loads.
- Sequencer: a per-sequence loudness (seq_vol_stage), for the quieter echo.
- Tweet Sheet: HOME goes back to page 9 by number (it was "the last page", now the goat's).
- Tests: tests/host/transecho_test.c (every level, 4,000 seeds each) and app/tests/te_round, te_teach, te_spot, te_streak,
  te_save; intro.txt checks the eleventh tile; ts_fun.txt no longer counts on page 9 being last.
