# Wrong Note: changes in 0.55.298

Host simulator, and the firmware builds; not run on an FM-1.

- **The new ladder, all 12 levels** (docs/WRONG-NOTE.md): his own melodies with uneven rhythms from level 2, two wrong notes, two
  notes traded, 4 and 8 bar melodies answered by bar, ALL CLEAR, a note early or late, the moving root, and a final inspection
  that mixes them. Naming the changed note is gone.
- **He introduces himself** before the first melody, and whenever level 1 starts: nine cards. A key goes on, PLAY skips.
- **He talks before some melodies**, two cards at a time: 15 chats, and every new level opens with its news and a second thought.
- Two more stories (the stapler, level 5; the elevator, level 8) that a melody interrupts mid-sentence.
- A miss on a long melody replays only the wrong bars, each as it was and as it became.
- Saved progress is kept. `van_hx[2]` now also holds "he has introduced himself" in its top bit.
- The sequencer's arrays hold 84 notes (`SEQ_CAP`); `SEQ_MAX` stays 24, because Copycat and Simone decide by it.
- Size: flash 553.6 KB of 581.6 KB (about 8.2 KB more than 0.55.297, 28 KB left), RAM 576 bytes more.
