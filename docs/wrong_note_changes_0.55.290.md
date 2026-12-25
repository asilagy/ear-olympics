# Wrong Note: changes in 0.55.290

Host simulator only; not run on an FM-1.

- Every melody note lights its key as it sounds, in both plays and in the replays after a miss. One exception (default):
  PLAY on a name question leaves the changed note dark, because that key is the answer.
- No root note before the melody. On levels 10 to 12 the new root still sounds once before play 2 (default), so the move
  can be heard.
- The hedgehog is twice as big, up close behind his desk; the numbered boxes sit on the desk and the clipboard is
  narrower. No new art.
- Tests: `app/tests/wn_lights.txt` is new; `wn_shift.txt` also checks the lights and the root before play 2.
