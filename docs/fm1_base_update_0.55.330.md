# fm1-base updated: 0.55.330 (test branch claude/fm1-base-update)

The games are the same as 0.55.321. What is underneath is new: fm1-base goes from 2bb8e74f to a40f9e8 (307 commits).

| App image | Bytes | Free in the app slot |
| --- | --- | --- |
| 0.55.321 | 597,808 | 32,908 |
| 0.55.330 | 566,688 | 64,028 |

- **UPKR** (`boot_pack = "upkr"` in app/fm1.toml): the code and data copied to RAM at the start are stored packed. About 8 KB. The build
  needs the upkr tool: BUILDING.md, step 7.
- **Faster math** (`FM_COPEX` in app/app.h): sine, exp, log, tan and square root by one CPU instruction instead of polynomials copied in at
  each use. About 26 KB. Take the line out to go back; the rest of the update stays.
- **The screen's own setup** (`lcd_panel`, now on by default in fm1-base): newer FM-1s need it for right colours.
- From fm1-base too: the sound chip started before the screen (no pop), safer restarts and flash writes.
- The web emulator is now built with Zig, not Emscripten.

Not used yet: the second art area (fm1.toml `extras`, 0xE5000 to 0xFBFFF). Keep out of 0xE7000 to 0xE9FFF, where M-VAVE's firmware keeps its
Bluetooth calibration (base/docs/bt/BLE-HW-FACTS.md, section 15): that leaves 80 KB.

## Checked, on a computer

- All 244 tests. The 1,617 test screenshots and sound files are the same as 0.55.321's, but for the version number on Van's title.
- The install page pressed through against a simulated FM-1: from M-VAVE's firmware, from a build of our own, and cut off and resumed. The
  saves, the panel calibration and the boot head are left alone.

## Not checked: only an FM-1 can

- That it starts (the unpacking), the sound with the new math (the simulator keeps the old), the second core, the screen's colours, saves kept.
