# The resource region (Ear Olympics 0.23.0)

The FM-1's flash has a parking area for data a game does not need in order to start. Ear Olympics keeps its read-only art
there, and since 0.55.299 the games' words (eight games as of 0.55.317; Pitch Please's chat and ads since 0.55.314), so the app image holds code, fonts, tables and the older games' words.

| Where | What | Size |
| --- | --- | --- |
| App slot, up to 0xADFFF (692,156 B; 655,292 B before 0.55.335, 630,716 B before 0.55.332, 581,564 B before 0.55.315) | code, fonts, cat head, game tables | image 631,028 B in 0.55.336 (91.2%): 61,128 B left (68,380 B in 0.55.335) |
| Resource region, 0xAE000 to 0xDBFFF (from 0xA5000 before 0.55.335, 0x9F000 before 0.55.332, 0x97000 before 0.55.315) | cast sprites, title and presents art, Dogtor sprites, the words (packed since 0.55.331) | 127,968 B of 188,384 B (67.9%): 60,416 B left in 0.55.336 (61,072 B in 0.55.335); after a 32-byte header (the intro recording, 35,642 B, left in 0.55.272: the theme is played from notes) |
| Second art area, 0xE5000 to 0xE6FFF and 0xEA000 to 0xFBFFF (since 0.55.335; `app/eo_more.h`, `MORE` in `app/gen_res.py`) | the story: the prologue's and the cutscenes' art and scores | 7,832 of 8,192 B and 68,076 of 73,728 B in 0.55.336 (6,012 B left). **Never use 0xE7000 to 0xE9FFF:** M-VAVE's Bluetooth calibration |
| Panel calibration, 0xDC000 | the platform's; never moved | where the region stops |

`python3 tools/budget.py` prints these numbers from the code (the packer's own sizes).

## The wall between the two (0.55.315, moved again in 0.55.332 and 0.55.335)

`app_end` in `app/fm1.toml` is where the app slot stops, and `APP_RES_BASE` in `app/app.h` is where the region starts. They are the
same address, 0xAE000. To move the wall, change both and `APP_RES_SECTORS` (so that the region still ends at 0xDC000), on a 4 KiB
(0x1000) boundary, then the numbers in `tests/res_test.py`. What one side gains, the other loses. An install writes both sides
again, and never touches the saved settings (0xFC000) or the panel calibration (0xDC000), which sit above both.
Changes and measurements: docs/slot_changes_0.55.315.md.

## How it works

1. `app/res/eo_*.h` are the **source** of the art and sound. They are no longer compiled into the app.
2. At build time `app/gen_res.py` (fm1.toml `gen`) packs them into `app/build/gen/eo_res.bin` and writes `eo_res_map.h` (where each array starts).
3. fm1-base (fm1.toml `resources`) stamps the file's length and CRC-32 into the firmware and puts the file in the update package; the update loader writes it into the region after the app. The file `app/build/earolympics-res.bin` beside the package is for writing it by hand (`base/tools/fm1_resources.py`).
4. At boot the base checks that the region holds exactly this build's file. `plat_res()` then returns a pointer into flash (or nothing).
5. `app/eo_res.h` turns that pointer into the old array names (`EO_PRES_RLE`...), so the drawing and sound code reads them as before. The sprites (the cast, Van's poses and Meow's extras, Dogtor) are the exception: they are stored compressed, one picture each (raw DEFLATE; `ZITEMS` in `app/gen_res.py`), and `EO_CASTP(who, pose)`, `EO_VANP(i)`, `EO_MEOWXP(i)` and `EO_DOGP(pose)` unpack the picture asked for into a cache of six in the big-buffer pool (20 KB) with the decoder in `app/eo_inflate.h`. A pointer from them is good until six other pictures have been asked for, so take it where you draw and do not keep it across a frame.

`backup = true` is required by the base (the resource write reuses the restore's transfer). That also gives the FM-1 a backup and restore of the saved settings over USB (`base/tools/fm1_backup.py`); the panel calibration is never part of it.

## When the region is missing

An install that did not write it, a torn write, or another build's file: the app skips the power-on movie, draws no cast or Dogtor art, plays no intro music, and the game select says ART NOT INSTALLED / Run the install tool again. Copycat, Simoné Says and Chord Dogtor still play. The games whose words are in the region do not open, and one that is open goes back to the select. Writing the region later (`fm1_resources.py`, or `fm1_install.py` again) brings the art back without a restart.

## The games' words (0.55.299)

Name That Interval, Wrong Note, Chord Detective, Tuna Tuner, Beep Sweep, Tweet Sheet, Scale Racer and Transpose Echo keep their words in the region, and since 0.55.314 Pitch Please its chat and ads (`app/eo_pp_chat.h`, `app/eo_pp_ads.h`, cut from `app.c` for this) and the prologue its captions. **Nothing changes in how a line is written:** it stays an ordinary string in the game's header. On every build `app/gen_text.py` copies those headers to `app/build/gen/text/`, puts each string in one block (the `TEXT` item) and leaves its address in the copy. `app.c` includes the copies. This freed 51,852 B of the app slot.

**Since 0.55.331 they are stored compressed.** Each game's words are one DEFLATE stream (`GROUPS` in `app/gen_text.py`), and `eo_tx_load` (`app/eo_res.h`) unpacks them into one shared buffer, `eo_tx_ram`, when the game is opened: 90,162 B of words take 39,768 B. The buffer is 33,536 B of the big-buffer pool, but it costs nothing there, because the prologue's bigger tables (which had their own room before) now borrow it: no game is open while the prologue plays. The prologue's own captions (`PLAIN`, 1,660 B) stay uncompressed for that reason.

- **A new line is packed by the next build.** If one game's words grow past 33,536 B (Name That Interval has 32,132), the buffer grows with them and takes pool.
- **Only the open game's words are there.** A game may not show another game's lines, and the select and the menus may not show a game's. `app/tests/words_swap.txt` opens them all in turn.

- **A new game:** add a line to `GROUPS` in `app/gen_text.py`, include its headers in `app.c` as `"text/NAME"`, and add its state and its place on the select to `eo_text_of_state` and `eo_text_of_sel` in `app.c`.
- **Not moved:** the words in `app.c` itself (Copycat, Simoné, Dogtor, the menus, the rest of Pitch Please), a string that fills a char array, and a `_Static_assert`'s message.
- **An install writes the region whenever a line has changed,** because the region's file is then a new one.
- **The captions' address is fixed.** On the FM-1 the app checks at start that the region is where the addresses say. If not, it says ART NOT INSTALLED.

## Adding art or sound

Put it in a header in `app/res/` in the same shape, add it to `ITEMS` in `app/gen_res.py` (and, for the story, to a piece of `MORE`) and a pointer in `app/eo_res.h` (a new sprite kind: also `ZITEMS` and `eo_pic`), then run `tests/run_tests.sh`. It checks every array byte for byte against what the C compiler reads (a compressed picture: unpacked with the game's own decoder first), and `tools/budget.py` shows the room left. Anything the game needs before the region can be read (fonts, tables) stays in the app.

**Changing the intro music.** Since 0.55.272 it is not in the region at all: the movie plays the theme from notes (`app/eo_theme.h`, `app/gen_theme.py`), see docs/THEME.md. The old 4-bit recording, its player and its generator are in git at 0.55.271.

**Fonts.** `font_trim = true` in `app/fm1.toml` stores each letter as its lit box only. Van's own font is made by hand: `python3 app/gen_vfont.py`, then commit `app/eo_font_v.h`.

**Memory.** The big-buffer pool carries a 20,736 B picture cache (6 pictures). Working variables of new code go in the pool (`static PLAT_POOL ...`); numbers in decimal, not hex (the build's register check).

## What is verified where

| Checked | Where |
| --- | --- |
| The packed file matches the source arrays byte for byte (the sprites after unpacking each picture) | tests/res/res_layout.c (native) |
| The decoder against zlib: every block type, cut-short and damaged streams, never writes outside its buffer | tests/host/inflate_test.c (native) |
| The picture cache: every picture right whatever the order, a blank for what is missing or damaged, the region away and back | tests/res/pic_cache_test.c (native) |
| Region address, sector count, no overlap with the store or panel, payload fits | tests/res_test.py, tools/budget.py |
| Every screen is pixel-identical to before the move (117 screenshots) | simulator |
| Movie, music, select, games, backup and restore, and the missing-region fallback | app/tests/res_region.txt and the older scripts |
| **The flash layout, the real image size, RAM left for the backup buffer, boot time, the install writing the region, a backup and restore on hardware, how long unpacking a picture takes on the chip and the big-buffer pool left with the picture cache (20 KB)** | **only on the FM-1** |

## Install and what to check on the device

```
cd ~/ear-olympics && git fetch origin
git checkout claude/intro-retime
git pull origin claude/intro-retime
git submodule update --init --recursive
./build.sh
base/.venv/bin/python tools/install.py
```

1. `./build.sh` ends with a list of checks. Look for `gen_res  127,968 B` (0.55.336), a line `res  ... at 0xae000`, two lines `extra`, and no `FAIL`. A `SRAM headroom` failure means the backup buffer did not fit.
2. After the install (the installer may say it is writing resources), power-cycle. The movie should play exactly as before: presents card, music, cast, title.
3. If the screen says ART NOT INSTALLED or STORY NOT INSTALLED, run `base/.venv/bin/python tools/install.py --check` (stop any sound first: skip the movie with any key).
4. Play Copycat and Dogtor for a minute: the cat, Dogtor and Simone's art should draw with no tearing.
5. Run `python3 tools/budget.py`; it now also reads `app/build/earolympics.bin` for the true image size.
6. Settings still save and load (change the root, press SAVE, power-cycle).
