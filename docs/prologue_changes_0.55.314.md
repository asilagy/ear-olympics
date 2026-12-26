# The prologue plays in the game: 0.55.314

Host simulator, and the firmware builds and passes its size checks; not run on an FM-1. The point of this version is to see how it runs there.

- **Hidden:** press the highest key on the power-on title or on the game select. The locked film (v16, painted) plays from the start.
- **To leave:** any other key or button. It also ends by itself after 3 min 33 s. Both go to the game select.
- **REC** shows a readout: pictures a second, the slowest picture, and how busy the sound keeps the chip. REC again hides it.
- **Knob 1** skips five seconds a click, both ways.
- **It is not a video file.** The FM-1 redraws every scene and plays the score on its own synth. If a picture is late, the picture waits and the sound goes on.
- **What differs from the film:** soft light, hills and buildings are drawn at half size, so the city's edges and small windows are softer; the grain in the opening is not dot for dot the same; letters sit up to a pixel or two from where they were. The sound is remade, not a recording: close in level and tone, a little brighter and hissier at 2:29 to 2:37.
- **Room:** about 71 KB of code in the app and 35 KB of art and score in the resource region. To make it fit, Pitch Please's chat and ads moved to the resource region: the words are the same, but Pitch Please now needs that region, as Van's and the later games do.
- **Left:** the app has under 4 KB free (581,564 B); the resource region about 57 KB.

Where it is: `app/eo_prologue*.h` (drawing, scenes, sound, the keys), `app/res/eo_prologue.h` (art and score, made by `tools/gen_prologue.py` from the film's own scripts), `app/tests/prologue.txt`.
