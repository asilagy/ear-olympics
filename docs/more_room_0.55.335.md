# More room for the story: 0.55.335 (branch claude/more-room, on top of claude/cutscenes 0.55.334)

Nothing looks, sounds or plays differently. What changed is where things are kept and how tightly.

| Place | 0.55.334: free | 0.55.335: free |
| --- | --- | --- |
| Code (the app slot, up to 0xADFFF, was 0xA4FFF) | 540 B | 68,380 B |
| Art and words (the region, 0xAE000 to 0xDBFFF) | 644 B | 61,072 B |
| The story's art (new: the second art area) | - | 11,972 B (of 81,920 B) |

## What was done

1. **Screens compiled small.** `app/size_fns.py` (fm1.toml `ir_pass`) marks the screens, menus and rules "as small as possible" in the compiler. The sound (`app_render`, `app_tick` and all they reach), the prologue, the cutscenes, the loops that run once a pixel, and fm1-base are left as they were. 32,468 B saved. It stops the build if it cannot find the sound.
2. **The second art area.** 80 KB above the update's staging: 0xE5000 to 0xE6FFF and 0xEA000 to 0xFBFFF (not 0xE7000 to 0xE9FFF, M-VAVE's Bluetooth calibration). It holds the prologue's and the cutscenes' art and scores (`MORE` in `app/gen_res.py`; read through `app/eo_more.h`). The update package carries it (fm1.toml `extras`).
3. **Three stills packed tighter.** Van's room, the title and ASILAGY PRESENTS: 27,410 B less, the same dots. The two of the movie unpack where the games' words go; Van's room unpacks in its own buffer in his game, and where the select's pad keeps its echoes in a cutscene. No new memory.
4. **The wall** moved from 0xA5000 to 0xAE000, so code and art have about the same room.

## When the story's art is missing

The games do not need it. The hidden keys then show STORY NOT INSTALLED on the select instead of playing.

On 2026-12-28 an update left an FM-1 without its art, though the package carried it; why is still not known. So there is now `tools/install.py`, the install command from here on: it installs as before, then asks the FM-1 about each part (the art and words, the story's two pieces) and sends any that is missing, out of the same package. No second file is needed. `--check` does only that second half.

## Checked, on a computer

- All 233 simulator scripts, and 1,973 pictures and sound files identical to 0.55.334 (but the version number on Van's title).
- The two pieces: every single wrong bit of the header and 400 of the payload noticed; sent over USB onto a flash that fails at each step; refused while a game plays, for another build, and over another firmware's saves (`tests/res/more_test.c`). The installer against a pretend FM-1 (`tests/install_test.py`), `tests/size_fns_test.py`, `app/tests/story.txt`.
- The real update loader's code, 0.55.334 to this and back, on a pretend flash: everything arrives; the saves, the panel and Bluetooth calibrations and the start-up area are untouched.
- The FM-1 build and the web emulator build pass their checks.

## Not checked: only an FM-1 can

- The install itself, above all the second art area arriving.
- That the screens are still quick (the drawing around the pixel loops is smaller, so it may be a little slower), and that no sound crackles.
- The short wait while a still unpacks: at the start of the movie, before the title, and when Van's game opens.

M-VAVE's own firmware lists 0xEA000 to 0xFBFFF as a user area. Anything it kept there is replaced by the first install of this version.
