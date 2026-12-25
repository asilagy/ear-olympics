# Tweet Sheet: changes in 0.55.307 (the fun pass)

Host simulator only; not run on an FM-1. Branch claude/tweet-sheet-fun, on claude/intro-retime 0.55.303. Not merged.

- A wrong key: the bird flies to your wire, says its animal noise at your pitch (WOOF!, BLUB, NEIGH!, COO?) in a bubble, hops
  home and sings the right note; a line set for each bird. Replaces the soft wrong note and the shared wrong lines.
- Seat swaps: from level 3, about one phrase in three, the next two birds change seats mid-phrase (never the last note, no
  note twice in a row); SWAPPED! READ AGAIN; keys wait 0.52 s while they fly.
- The pigeon: from level 2, about one phrase in four, one note (never the first) is a real pigeon; six escalating lines over
  his visits (kept between visits, not saved); coo voice; lines for a miss on his note.
- A conversation of several lines now goes on while you read (it stopped at its first line before).
- Lines: docs/TWEET-SHEET-LINES.md, renumbered (all drafts). Design: docs/TWEET-SHEET.md, "The fun pass".
- Size (host simulator measure, x86 -Os): about +2.0 KB code, +0.2 KB tables, +1.3 KB words in the art area, a few bytes of pool.
- Tests: app/tests/ts_fun.txt (the pigeon, a swap, a miss on the pigeon); ts_teach.txt follows the hop. All 221 tests pass.
