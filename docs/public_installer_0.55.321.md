# The public install page: 0.55.321

The game is the same as 0.55.317. New: anyone can install it on an FM-1 from Chrome or Edge.

- **The page:** https://asilagy.github.io/ear-olympics/install/. It says that this is an early test build, what to save first, how to go
  back to M-VAVE's firmware and what to do when something goes wrong. The front page links to it once Andrew has tried it on a real FM-1.
- **The package:** the first one with a public identity, FM-1_29055321. fm1-base allows two digits per version part, so
  `tools/release_package.py` makes the identity itself (one, two and three digits).
- **Left out:** the option to install m-bootloader too. Nobody has tried it with this firmware.
- **Publishing:** `tools/publish_installer.sh` for the install page, `tools/publish_emulator.sh` for the rest. Neither undoes the other.

## Checked, on a computer

- The page pressed through in Chrome against a simulated FM-1 whose writing part is the real update loader: coming from M-VAVE's
  firmware, from a build of our own, and with the cable pulled partway and the install resumed. The app and the art arrive whole; the boot
  head, the panel calibration and the saves do not change.
- The package against fm1-base's package check, and fm1-base's own tests of its installer and backup pages.

## Not checked

- This page and this package on a real FM-1. What M-VAVE's firmware does before the update loader takes over is played by the test, not run.
- Putting M-VAVE's firmware back from this page.
