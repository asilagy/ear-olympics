#!/usr/bin/env python3
# SPDX-License-Identifier: MPL-2.0
# Copyright (C) 2026 asilagy
"""Make app/res/eo_intro.h, the intro music, from the original recording.

    python3 gen_intro.py Ear_olympics.wav [--check]

Run by hand (the build does not run it); the result is committed. The recording (48 kHz, stereo, 24 bit) is not in the repo.

What it does: the two channels are averaged into one, taken down to 8 kHz with a low-pass filter, set to the loudness the
old version had (the 8 kHz mu-law copy, read from the header being replaced, unless there is none), and stored as 4-bit IMA
ADPCM: half a byte a sample, 36 KB instead of 71 KB. The player (app/eo_adpcm.h) unpacks it as it plays.

The data: 3 bytes (the first sample, 16 bits little-endian, and the step index), then one 4-bit code per further sample, two to
a byte, the low half first. EO_INTRO_N is the number of samples; EO_INTRO_SUM is a checksum of every unpacked sample, made here
by this file's own decoder, and tests/host/adpcm_test.c unpacks it again with the player's code: the two have to agree.

Run again later, it takes the loudness from git's old mu-law header if you put that back; otherwise the recording's own level
is used (peak at most 0.98), which is within a decibel or so of the old one (the run that made this file printed the gain it used).

--check only reads the header that is there and says how it compares with the recording; it writes nothing."""
import re
import sys
import wave
from pathlib import Path

import numpy as np
from scipy.signal import resample_poly

HERE = Path(__file__).resolve().parent
OUT = HERE / "res" / "eo_intro.h"
RATE = 8000

STEP = [7, 8, 9, 10, 11, 12, 13, 14, 16, 17, 19, 21, 23, 25, 28, 31, 34, 37, 41, 45, 50, 55, 60, 66, 73, 80, 88, 97, 107, 118, 130,
        143, 157, 173, 190, 209, 230, 253, 279, 307, 337, 371, 408, 449, 494, 544, 598, 658, 724, 796, 876, 963, 1060, 1166, 1282,
        1411, 1552, 1707, 1878, 2066, 2272, 2499, 2749, 3024, 3327, 3660, 4026, 4428, 4871, 5358, 5894, 6484, 7132, 7845, 8630,
        9493, 10442, 11487, 12635, 13899, 15289, 16818, 18500, 20350, 22385, 24623, 27086, 29794, 32767]
INDEX = [-1, -1, -1, -1, 2, 4, 6, 8]


def step_decode(pred, ix, code):
    """one code -> (next sample, next index): the same arithmetic as app/eo_adpcm.h"""
    st = STEP[ix]
    d = st >> 3
    if code & 1:
        d += st >> 2
    if code & 2:
        d += st >> 1
    if code & 4:
        d += st
    pred = pred - d if code & 8 else pred + d
    pred = max(-32768, min(32767, pred))
    ix = max(0, min(88, ix + INDEX[code & 7]))
    return pred, ix


def encode(x):
    """int16 samples -> bytes (header, then the codes)"""
    pred, ix = int(x[0]), 0
    codes = []
    for v in x[1:]:
        st = STEP[ix]
        diff = int(v) - pred
        code = 8 if diff < 0 else 0
        diff = abs(diff)
        if diff >= st:
            code |= 4
            diff -= st
        if diff >= st >> 1:
            code |= 2
            diff -= st >> 1
        if diff >= st >> 2:
            code |= 1
        pred, ix = step_decode(pred, ix, code)
        codes.append(code)
    if len(codes) % 2:
        codes.append(0)
    first = int(x[0]) & 0xFFFF
    out = [first & 0xFF, first >> 8, 0]
    for i in range(0, len(codes), 2):
        out.append(codes[i] | (codes[i + 1] << 4))
    return bytes(out)


def decode(data, n):
    """bytes -> n int16 samples"""
    pred = data[0] | (data[1] << 8)
    if pred >= 32768:
        pred -= 65536
    ix = data[2]
    out = [pred]
    for k in range(n - 1):
        b = data[3 + (k >> 1)]
        pred, ix = step_decode(pred, ix, (b >> 4) if (k & 1) else (b & 15))
        out.append(pred)
    return out


def checksum(samples):
    s = 0
    for k, v in enumerate(samples):
        s = (s * 31 + (v & 0xFFFF) + k) & 0xFFFFFFFF
    return s


def read_wav24(path):
    w = wave.open(str(path))
    ch, sw, fr, n = w.getnchannels(), w.getsampwidth(), w.getframerate(), w.getnframes()
    raw = np.frombuffer(w.readframes(n), dtype=np.uint8)
    if sw != 3:
        raise SystemExit(f"{path}: expected 24-bit, got {8 * sw}-bit")
    v = raw.reshape(-1, 3).astype(np.int32)
    s = v[:, 0] | (v[:, 1] << 8) | (v[:, 2] << 16)
    s = np.where(s >= 1 << 23, s - (1 << 24), s).astype(np.float64) / (1 << 23)
    return s.reshape(-1, ch).mean(axis=1), fr


def old_header():
    """the mu-law samples of the header being replaced, as floats (for the loudness), or None"""
    if not OUT.exists():
        return None
    t = OUT.read_text()
    if "G.711" not in t:
        return None
    nums = re.findall(r"\b(\d{1,3})\b", t.split("{", 1)[1])
    u = (~np.array([int(a) for a in nums], dtype=np.int32)) & 0xFF
    ex, ma = (u >> 4) & 7, u & 15
    mag = (((ma << 3) + 0x84) << ex) - 0x84
    return np.where(u & 0x80, -mag, mag).astype(np.float64) / 32768.0


def main():
    args = [a for a in sys.argv[1:] if not a.startswith("--")]
    if len(args) != 1:
        raise SystemExit(__doc__)
    x, fr = read_wav24(args[0])
    y = resample_poly(x, RATE // np.gcd(RATE, fr), fr // np.gcd(RATE, fr), window=("kaiser", 8.0))
    y = y[:int(len(x) * RATE / fr)]                    # the length the old copy had: 71,279 samples
    ref = old_header()
    gain = 1.0
    if ref is not None:
        m = min(len(ref), len(y))
        gain = float(np.dot(ref[:m], y[:m]) / np.dot(y[:m], y[:m]))
        r = float(np.corrcoef(ref[:m], y[:m])[0, 1])
        print(f"old copy: {len(ref)} samples; new: {len(y)}; match {r:.4f}; gain {gain:.3f}")
    peak = float(np.max(np.abs(y)) * gain)
    if peak > 0.98:
        gain *= 0.98 / peak
    x16 = np.clip(np.round(y * gain * 32768.0), -32768, 32767).astype(np.int16)
    data = encode(x16)
    dec = decode(data, len(x16))
    err = x16.astype(np.float64) - np.array(dec, dtype=np.float64)
    snr = 10 * np.log10(np.sum(x16.astype(np.float64) ** 2) / np.sum(err ** 2))
    print(f"{len(x16)} samples -> {len(data)} bytes; signal to noise {snr:.1f} dB; peak {int(np.max(np.abs(x16)))}")
    if "--check" in sys.argv:
        return
    lines = []
    for i in range(0, len(data), 24):
        lines.append(" " + ",".join(str(b) for b in data[i:i + 24]))
    OUT.write_text(
        "/* SPDX-License-Identifier: MPL-2.0 */\n"
        "/* RESOURCE SOURCE: not compiled into the app; app/gen_res.py packs it into the resource region (see app/eo_res.h). */\n"
        "/* The intro music: 8 kHz mono, 4-bit IMA ADPCM (made by app/gen_intro.py from Ear_olympics.wav), played by app_render\n"
        "   through app/eo_adpcm.h. 3 bytes (first sample, step index), then two 4-bit codes a byte, the low half first. */\n"
        f"#define EO_INTRO_N {len(x16)}u\n"
        f"#define EO_INTRO_LEN {len(data)}u\n"
        f"#define EO_INTRO_SUM {checksum(dec)}u\n"
        "#define EO_INTRO_RATE 8000.0f\n"
        "static const uint8_t EO_INTRO[EO_INTRO_LEN] = {\n" + ",\n".join(lines) + "\n};\n")
    print("wrote", OUT)


if __name__ == "__main__":
    main()
