# Smoother cutscenes: 0.55.333 (branch claude/cutscenes)

On a real FM-1, 0.55.332's scenes played but were choppy, most of all on cuts and camera pans. The pictures and the sound are the same; how they are made changed.

- **Cuts and pans go up whole.** The FM-1 has no room for a whole picture beside a wide view, so each one was sent in 30 strips as it was drawn, and a cut could be seen wiping down the screen. Shots that keep no wide view now build the picture in that memory (rows 0 to 199) and send it when it is finished (`cs_picture`, `CS_HELD`). The captions' last 40 rows follow. The shots that still go up in strips are listed in `CS_FILM` (`kept`): the wide views of the temple, scene 2's skip and dream, and the titles.
- **The sound is made on the second core**, one audio block (5.8 ms) ahead (`cs_ahead`, `cs_render` in app/eo_prologue_sound.h), so the first core only draws. If the second core is off, the first makes it as before. The prologue still uses one core.
- **The giant Key** is worked out a row at a time instead of 37 layers for every dot. The wide views' light and clouds are worked out at every fourth dot and drawn out between.
- **Characters**: each of their 16 colours is lit once a strip instead of once a dot, and what is off the screen is skipped.

## Measured, on a computer

Time to draw a picture against 0.55.332: wide shots with the Key 2.4 to 6.6 times faster, Meow's walk down the line in scene 6 about 2.5 times, shots with talking characters from no change to about 2 times. These timings vary by some 30% from run to run, and an FM-1 will differ.

## Checked, on a computer

- 357 pictures, three in each of the 119 shots, against 0.55.332: 303 identical, the others (wide views) off by at most 0.12 of 255 on average.
- 40 seconds of scenes 2 and 6: the sound is identical, sample for sample.
- app/tests/cutscenes.txt now also looks at every shot of every scene, and checks that nothing writes over a held picture (`cs_spoilt`). It passes with the memory checker (AddressSanitizer) too.
- All the other simulator scripts and native tests.

## Room

App image 654,480 B of 655,292 B: **812 B left** (6,012 B in 0.55.332). Art and words are the same file as 0.55.332's (4,056 B left). RAM 76,604 B of 98,304 B, pool 327,660 B of 344,064 B. The next thing that adds code must first make room.

## Not checked: only an FM-1 can

- Pictures a second, and the sound from the second core. REC during a scene shows both.
