# Tweet Sheet: changes in 0.55.297 (first build)

Host simulator only; not run on an FM-1. Device size not measured. Merged into claude/intro-retime after Tuna Tuner
(0.55.295) and Beep Sweep (0.55.296).

- New game, the tenth and last select tile: Tweet Sheet, the birds' sight-reading game (state ST_TS = 19). Ten levels, keys
  C, G, F and D, the wire sags on level 4 and swings on level 10. Design: docs/TWEET-SHEET.md. Lines (45, all drafts):
  docs/TWEET-SHEET-LINES.md.
- Files: app/eo_tweetsheet.h (levels, key signatures, phrase generator, pure C), app/eo_ts_game.h (round, screen, lines).
  app.c: the usual hooks, the select's tenth page, test hooks; app/tests/intro.txt checks the tenth page. Its phases are
  named TW_* (Tuna Tuner already uses TS_* names for its line sets).
- Save: byte 3 of the newer games' field (`gx[3]`), no new bytes in the record.
- No new art: the noteheads, wires, clef and signs are drawn in code; the trio uses its cast picture.
- Size (host simulator measure, x86 -Os, test hooks included): about 9.4 KB code, 3.4 KB text, 1 KB tables, 0.2 KB pool.
- Tests: tests/host/tweetsheet_test.c (every level, 3,000 seeds), app/tests/ts_round.txt, ts_teach.txt, ts_levelup.txt.
  All 210 tests pass.
