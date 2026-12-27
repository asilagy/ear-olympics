# The dialogue is compressed: 0.55.331 (branch claude/dialogue-compression, on top of the fm1-base update 0.55.330)

No line changed. The words of the nine games that keep them in the art and words area are now stored compressed, and a game's are unpacked
when it is opened. A line added later is compressed by the next build, with nothing extra to do.

| | 0.55.330 | 0.55.331 |
| --- | --- | --- |
| Words, as stored | 91,228 B | 41,428 B |
| Art and words area | 233,988 B, 15,836 B left | 184,188 B, 65,636 B left |
| App image | 566,688 B, 64,028 B left | 569,236 B, 61,480 B left |
| RAM | 76,348 B | 76,364 B |
| Big-buffer pool | 325,972 B | 326,008 B |

- How it works, and how to add a game: docs/RESOURCE-REGION.md, "The games' words".
- The unpacked words need 33,536 B while a game is open. The prologue's tables used to have that room to themselves; they share it now.
- Not in this change: the words still in app.c (Copycat, Simone Says, Chord Dogtor, the menus, the rest of Pitch Please), which are in the
  code's area. Moving them the same way would free room for code.

## Checked, on a computer

- Every simulator script; every screenshot and sound file is the same as 0.55.330's, but for the version number on Van's title.
- New: words_swap.txt opens the nine games one after another, plays the prologue, and opens Van's again. The packed words are unpacked with the
  game's own decoder and compared with the headers; damaged words are refused (the game does not open) and never shown.

## Not checked: only an FM-1 can

- How long opening a game takes. A guess: about 10 ms for Name That Interval, the longest, and less for the others.
- The prologue, picture and sound, after a game and before one, now that they share memory.
