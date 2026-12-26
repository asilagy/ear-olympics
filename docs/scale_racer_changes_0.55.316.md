# Scale Racer: changes in 0.55.316 (first build)

Host simulator only; not run on an FM-1. Device size not measured. Built on claude/intro-retime 0.55.310, then moved onto 0.55.315 (the prologue and the bigger app slot). Merged in 0.55.317 (docs/merge_changes_0.55.317.md).

- New game, the eleventh and last select tile: Scale Racer, the snail's scale and mode game (state ST_SR = 21, select slot
  SEL_SR = 107). Eight levels, from major and minor to all eleven scales as licks. You co-drive: he calls the road before the
  run, you pick it from two to four signs on F4 G4 A4 B4. A miss is a wrong turn to your place and an action replay; turbo laps
  with a snail-cam replay, backward laps, and the glacier, his rival. Design: docs/SCALE-RACER.md. Lines (59, all drafts):
  docs/SCALE-RACER-LINES.md.
- Files: app/eo_scaleracer.h (scales, levels, round maker, pure C), app/eo_sr_game.h (round, screen, lines). app.c: the usual
  hooks, the select's eleventh page, test hooks. Its words go to the resource region (gen_text.py FILES). Tweet Sheet's HOME now
  returns to its own page (9) instead of "the last".
- Save: byte 1 of the newer games' field (`gx[1]`), the last spare byte. No new bytes in the record.
- No new art: the places, signs, strip and glacier are drawn in code; the snail uses his cast picture (both poses).
- Size (host measure, x86 -Os, test hooks included): about 13.8 KB code, 1.3 KB tables, 5.0 KB words in the resource region,
  about 0.3 KB pool.
- Tests: tests/host/scaleracer_test.c (every level, 4,000 seeds), app/tests/sr_round.txt, sr_teach.txt, sr_fun.txt,
  sr_levelup.txt; intro.txt checks the eleventh page; ts_fun.txt no longer turns past Tweet Sheet's page.
