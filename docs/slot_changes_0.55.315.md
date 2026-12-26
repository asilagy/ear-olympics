# 48 KB more room for code: 0.55.315

The simulator, the real FM-1 build and a rehearsal of the installer's own code on a computer; not run on an FM-1.

- **What changed:** the wall between the app slot and the art region moved up 48 KB, from 0x93000 / 0x97000 to 0x9F000: 16 KB from the unused gap that sat between them and 32 KB from the art region. No game, picture, word or sound changed.
- **App slot:** 577,676 B of 630,716 B, 53,040 B left (3,880 B in 0.55.314).
- **Art region:** 225,304 B of 249,824 B, 24,520 B left (57,288 B in 0.55.314).
- **Saves and the panel calibration** sit above both areas and stay where they are.
- **Going back:** installing 0.55.314 again works, and it erases what is left of the bigger app first.

## Checked

- All 221 simulator scripts and the native tests pass. The FM-1 build passes its own size and layout checks.
- The update loader's own code (fm1-base, built for a computer) installed the real 0.55.315 package over the real 0.55.314 one, and back: the app and the art arrived whole, and the boot head, the calibration and the saves did not change.
- fm1-base's tests of `app_end`, the region's place and the store's places pass, and felucca-bsp's loader bounds test with the wall at 0x9F000 reports every write in bounds.
- M-VAVE's own V16 firmware has an app area up to 0xA9000 (felucca-bsp's tools/fm1_rescue.py), so an app past the old wall is not new to this hardware.

## Not checked

- Anything on a real FM-1. The game does not reach past the old wall yet (it is 577,676 B), so this version tests the new layout and the install, not code running from the new room. The next version that grows by more than about 4 KB does.

## Where more room can come from (measured with trial builds unless marked)

| What | Gives | Costs |
| --- | --- | --- |
| Compile the screens and menus for size, and leave the sound code, the prologue and the platform as they are (fm1.toml `ir_pass`) | 35,840 B of code | screens draw a little slower; by how much is not known |
| The same for everything (`unity_opt = "z"`; Andrew ruled this out in December, when it was guessed at 8 to 20 KB) | 89,024 B of code | the sound code too: it may drop out |
| `boot_pack = true` | 6,860 B of code | a slightly longer start |
| A second art area at 0xE5000 to 0xFBFFF (a newer fm1-base has `extras` for it) | up to 92 KB of art and words | updating fm1-base (277 commits) and testing everything again; not tried |
| Compress the words | about 25 KB (an old estimate) | a big job |

Running code from the art region is possible in principle, but needs a second program linked at a fixed place. Moving the wall gives the same bytes without that.
