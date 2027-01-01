# Scene 7, The First Jam, on the FM-1: 0.55.336 (branch claude/more-room, on top of 0.55.335)

The locked scene 7 (v8, 2:10) plays on the FM-1, picture and sound, on the 6th lowest key, from the power-on title or the game select. Scenes 2 to 6
stay on the five lowest keys and the prologue on the highest. Any key or button leaves, knob 1 skips five seconds, REC shows the speed.

## What is new in it

- Drawn live as the others: `cs_scene7` in app/eo_cs_scenes.h. New pictures: its title's letters and the raccoon with the magnifying glass. The worried crab is drawn by code.
- New instruments in app/eo_cs_sound.h: the snail's moog, a hum that glides, the goat's whistle, the band's parts.
- Captions at 19 pixels, as in the other scenes. A line too long for the screen takes two rows.
- The sprites' cache holds 8 pictures, not 6 (app/eo_res.h). Eight of them play at once in the second jam; with room for six, every strip of each picture unpacked them all again, and the shot took about 7 times as long to draw. This takes 6,912 B of the big-buffer pool.
- To make the data again: as in cutscenes_changes_0.55.332.md, with s7 (the locked scene 7) beside s2 to s6 in STORY_DIR.

## Room

| | 0.55.335 | 0.55.336 |
| --- | --- | --- |
| App image, of 692,156 B | 623,776 B, 68,380 B left | 631,028 B, 61,128 B left |
| Art and words, of 188,384 B | 127,312 B, 61,072 B left | 127,968 B, 60,416 B left |
| Second art area, 8,192 + 73,728 B | 69,948 B, 11,972 B left | 75,908 B, 6,012 B left |
| RAM, of 98,304 B | 76,892 B | 76,908 B |
| Big-buffer pool, of 344,064 B | 327,712 B | 334,624 B |

The scene takes 7,252 B of code and 6,616 B of art, notes and words: 13,868 B in all. Another scene with as much art will not fit in the second art area: some of it
has to go into the main one (MORE in app/gen_res.py).

## Checked, on a computer

- All 233 simulator scripts and the native tests pass. app/tests/cutscenes.txt plays scene 7 and looks at each of its 21 shots.
- Scenes 2 to 6: sound recorded from two stretches of each, and a picture from every shot the tests look at, are identical to 0.55.335's.
- About 35 moments beside the locked video, and the loudness second by second.

## Small differences from the video

- The bolt takes another path. Long captions take two rows.
- The video shows the far hills behind the temple; scene 5 erased them and scene 6 has them gone, so they are gone here. To fix in the video with the other locked scenes.

## Not checked

- Nothing here has run on an FM-1, and nobody has listened to it there. Speed: the second jam and the magnifying glass are the heaviest shots (REC shows the numbers).
