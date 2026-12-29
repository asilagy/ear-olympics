# The cutscenes on the FM-1: 0.55.332 (branch claude/cutscenes, on top of claude/dialogue-compression 0.55.331)

Scenes 2 to 6 of the story play on the FM-1, picture and sound, hidden like the prologue. On the power-on title or the game select, the five
lowest keys start them, lowest first; the prologue stays on the highest key.

| Key | Scene | Length |
| --- | --- | --- |
| lowest | 2, The skip | 2:56 |
| 2nd | 3, The Silence | 2:34 |
| 3rd | 4, The Key | 2:09 |
| 4th | 5, The First Medallion | 1:59 |
| 5th | 6, Every Ear for Itself | 3:40 |

Any key or button leaves for the select, knob 1 skips five seconds either way, REC shows pictures a second and how busy the sound keeps the chip.

## How

- No video is stored. Each shot is drawn live from the locked scripts' numbers with the games' own characters (app/eo_cs*.h; eo_cs.h explains it).
- The scores' notes are taken out by running the locked scripts with instruments that only write down what they play (tools/gen_cutscene_notes.py), and the prologue's synth plays them (app/eo_cs_sound.h).
- To make the data again: STORY_DIR holds s2 to s6, each a copy of a locked scene. `tools/gen_cutscene_lines.py STORY_DIR`, `tools/gen_cutscene_notes.py STORY_DIR NOTES.json`, `tools/gen_cutscenes.py STORY_DIR NOTES.json`.

## Room

| | 0.55.331 | 0.55.332 |
| --- | --- | --- |
| App image | 569,236 B of 630,716 B, 61,480 B left | 649,280 B of 655,292 B, 6,012 B left |
| Art and words | 184,188 B of 249,824 B, 65,636 B left | 221,192 B of 225,248 B, 4,056 B left |
| RAM | 76,364 B of 98,304 B | 76,540 B |
| Big-buffer pool | 326,008 B of 344,064 B | 326,628 B |

The five scenes take 80,044 B of code and 37,004 B of art, words and notes. The wall between the two areas moved from 0x9F000 to 0xA5000 to fit them.
They borrow memory from Pitch Please's tape echo and guitar while they play, and give it back empty.

## Checked, on a computer

- app/tests/cutscenes.txt: every key from the title or the select, skipping, the readout, leaving, a scene ending by itself, the prologue afterwards, and the lowest key inside a game doing nothing.
- All the other simulator scripts and native tests pass. The prologue's sound, and 24 pictures across it, are identical to 0.55.331's.
- Pictures compared with the locked videos across every scene; loudness second by second, in five bands.

## Small differences from the videos

- Sound is plainer in places: fewer layers in the thunder and the trumpet, a slightly shorter echo.
- In scene 2's dream the gold lines are a little larger and the city's windows smaller; drifting lights and rain fall in other places.
- Scene 3, the second before everything stops: the sky is a little bluer than the video's gray.

## Not checked: only an FM-1 can

- Pictures a second, whether the sound keeps up in the busiest moments, how it sounds on the speaker, and the install with the moved wall.
