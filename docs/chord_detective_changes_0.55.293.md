# Chord Detective: changes in 0.55.293 (branch claude/chord-detective, from claude/intro-retime at 0.55.292)

Verified in the host simulator only (`./build.sh --host`, `tests/run_tests.sh`). No device build was made (it needs
Docker on the Mac), so nothing here has run on an FM-1.

## What was added
- `app/eo_chorddet.h`: the roles, the 8 levels, 31 progressions, 8 cases, the voicings (voice leading) and the case
  maker (pure C).
- `app/eo_cd_game.h`: the round, the board, the three text sizes, the smash zoom, the mode-7 whip along the string, his
  lines and the keys (included into app.c after Wrong Note).
- `tests/host/chorddet_test.c`: every level, 2,000 seeds: the cards (no two on one key, every chord has its card), the
  voicings (in range, close, the right notes, no voice leaping more than a fifth, the bass on the root), home moving on
  levels 6 to 8 to every key, no progression or case twice running, every progression and case coming up.
- `app/tests/cd_round.txt`, `cd_teach.txt`, `cd_levelup.txt`: the select's seventh page, the title, a case (the opener,
  the chords heard and not clipping, a right pin, the case solved, the whip), a wrong pin and the lesson, the smash zoom,
  every line fitting its box, a level passed and saved, the minor-key memo, home moving on level 6, the last level's
  sign-off. Screenshots land in `app/build/host/cd_*.png`.
- `docs/CHORD-DETECTIVE.md` (design draft) and `docs/CHORD-DETECTIVE-LINES.md` (dialogue sheet, draft).

## Shared files (kept small for the merge)
- `app/app.c`: the state `ST_CD` (16, added at the end of the enum, so the other states keep their numbers), six
  prototypes, one branch each in the key lights, PLAY lit, the input, the drawing and the frame tick, the cat and dog
  animations skipped, the select's seventh page (`SEL_N`, `SEL_CD`, its blurb, the page dots and arrows now count 7), the
  include, and test hooks in `app_expect`.
- `app/app.h`: EO_VERSION 0.55.293. If claude/intro-retime has moved on by the merge, take the next free number.
- `app/tests/intro.txt`: the seventh page starts Chord Detective and HOME comes back to it.

## Save
- Levels passed are kept in `set.van_hx[1]`, the settings record's last spare byte (Pitch Please uses `van_hx[0]`, Wrong
  Note `van_hx[2]`). The record's size is unchanged, so no migration. A value over 8 is reset to 0 on entry. After this the
  record has no spare bytes left: the next game needs a new settings field (and a migration).

## Size (host build: a proxy; the device numbers need a device build)
- Resource region: unchanged (no new art or sound; the raccoon's cast picture is reused, tinted red at draw time).
- App slot: about 4.2 KB of strings (170) and about 0.8 KB of tables; code about 12.4 KB on the x86-64 host at -Os
  (Wrong Note measures 5.5 KB the same way), likely less on the FM-1's chip.
- RAM: about 0.9 KB, all in the pool (the game's state and the whip's row buffer), plus a few bytes.
