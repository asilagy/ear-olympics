#!/usr/bin/env python3
# SPDX-License-Identifier: MPL-2.0
# Copyright (C) 2026 asilagy
"""Tune the intro theme's settings (app/eo_theme.h) against the original recording.

    python3 theme_tune.py Ear_olympics.wav [sweeps] [--start best.json] [--score-only]

It builds tools/theme_render.c, then searches one setting at a time (a step up, a step down, keep whichever scores better, the
steps getting smaller each sweep). It minimises the spectral score plus half the balance error (below). The spectral score: both are set to the same loudness, cut into 13 frequency bands over time
(2048-point frames, from 0.4 s to 8.2 s, before the fade), and the mean difference in dB is taken: 0 would be a perfect match
of the balance over time, not of the sounds themselves. The balance error: each part rendered alone, its loudness in the five
sections of the brief's table, compared with the table within each row (mean |dB|). It writes the best settings to theme_best.json as it goes.
The recording (48 kHz, 24-bit stereo) is not in the repo."""
import json
import os
import subprocess
import sys
import tempfile
import wave
from multiprocessing import Pool
from pathlib import Path

import numpy as np
from scipy.signal import resample_poly, stft

HERE = Path(__file__).resolve().parent
EDG = np.array([40, 80, 160, 320, 640, 1000, 1500, 2200, 3200, 4500, 6500, 9000, 13000, 20000])
SR = 48000
BIN = str(Path(tempfile.gettempdir()) / "theme_render")
REF = None
REFB = None


def load_wav(p):
    w = wave.open(str(p))
    raw = w.readframes(w.getnframes())
    b = np.frombuffer(raw, dtype=np.uint8).reshape(-1, 3).astype(np.int32)
    v = b[:, 0] | (b[:, 1] << 8) | (b[:, 2] << 16)
    v = np.where(v >= 1 << 23, v - (1 << 24), v)
    return (v.reshape(-1, 2).astype(np.float64) / (1 << 23)).mean(1)


def bands(m):
    f, t, Z = stft(m, SR, nperseg=2048, noverlap=1536)
    P = np.abs(Z) ** 2
    B = np.stack([P[(f >= EDG[i]) & (f < EDG[i + 1])].sum(0) for i in range(len(EDG) - 1)])
    return t, 10 * np.log10(B + 1e-12)


def render(params, path):
    args = [BIN, path] + ["%s=%.6g" % kv for kv in params.items()]
    subprocess.run(args, check=True, capture_output=True)
    x = np.fromfile(path, dtype=np.float32).astype(np.float64)
    return resample_poly(x, 160, 147)


def score(params, verbose=False):
    fd, path = tempfile.mkstemp(suffix=".f32")
    os.close(fd)
    try:
        x = render(params, path)
    finally:
        os.unlink(path)
    n = min(len(REF), len(x))
    ref, x = REF[:n], x[:n]
    g = np.sqrt((ref ** 2).mean() / max((x ** 2).mean(), 1e-20))
    t, B = bands(x * g)
    A = REFB[:, :B.shape[1]]
    m = (t > 0.4) & (t < 8.2)
    d = (A - B)[:, m]
    if verbose:
        print("gain to match: %.2f dB" % (20 * np.log10(g)))
        print("per band, ref - theme (dB):", np.round(d.mean(1), 1))
        print("per band, mean |dB|:       ", np.round(np.abs(d).mean(1), 1))
    return float(np.abs(d).mean()), float(g)


def init(ref):
    global REF, REFB
    REF = ref
    REFB = bands(ref)[1]


# what is searched, and how: (name, kind) kind "log" multiplies, "lin" adds the step x scale
KEYS = []
for p in ("lead", "brass", "bass"):
    KEYS += [(p + ".sus", "lin", 0.15), (p + ".dec", "log", 0), (p + ".fc", "log", 0), (p + ".fenv", "log", 0),
             (p + ".fdec", "log", 0), (p + ".q", "log", 0), (p + ".gain", "log", 0), (p + ".track", "lin", 0.15),
             (p + ".send", "log", 0)]
KEYS += [("bass.hp", "lin", 25.0), ("brass.hp", "lin", 40.0), ("lead.hp", "lin", 40.0)]
KEYS += [("brass.sq", "lin", 0.15), ("brass.det", "lin", 4.0), ("lead.det", "lin", 4.0), ("bass.sq", "lin", 0.15)]
KEYS += [("kit." + k, "log", 0) for k in ("kf0", "kf1", "kfd", "kdec", "kclick", "kgain", "sf", "sdec_t", "stone", "snf", "snq",
                                          "sdec_n", "sgain", "hf", "hdec", "hgain", "odec", "ogain", "cf", "cdec", "cgain", "send")]


# the brief's balance table: each part group's loudness (dBFS) in five sections of the V3 preview. Only the differences
# within a row count (the four-part score folds the original's extra layers into fewer parts)
SECTIONS = [(0.830, 2.280), (2.290, 3.910), (3.950, 5.330), (5.919, 7.055), (7.470, 8.200)]
TABLE = np.array([[-25.2, -18.1, -28.2, -23.5], [-22.6, -28.2, -28.2, -23.3], [-24.4, -17.6, -27.7, -24.1],
                  [-21.2, -29.3, -27.9, -28.1], [-23.0, -17.6, -27.9, -23.3]])
KIT0 = {k: 0.0 for k in ("kit.kgain", "kit.sgain", "kit.hgain", "kit.ogain", "kit.cgain")}
W_BAL = 0.5


def balance(params, verbose=False):
    """mean |error| (dB) of each part's loudness in each section, against the table, within each row"""
    solo = [dict(params, **{"brass.gain": 0.0, "bass.gain": 0.0}, **KIT0), dict(params, **{"lead.gain": 0.0, "bass.gain": 0.0}, **KIT0),
            dict(params, **{"lead.gain": 0.0, "brass.gain": 0.0}, **KIT0), dict(params, **{"lead.gain": 0.0, "brass.gain": 0.0, "bass.gain": 0.0})]
    lev = np.zeros((5, 4))
    for j, p in enumerate(solo):
        fd, path = tempfile.mkstemp(suffix=".f32")
        os.close(fd)
        try:
            x = render(p, path)
        finally:
            os.unlink(path)
        for i, (a, b) in enumerate(SECTIONS):
            seg = x[int(a * SR):int(b * SR)]
            lev[i, j] = 10 * np.log10((seg ** 2).mean() + 1e-20)
    d = (lev - lev.mean(1, keepdims=True)) - (TABLE - TABLE.mean(1, keepdims=True))
    if verbose:
        print("balance error per section (lead brass bass kit, dB; + is too loud):")
        for i in range(5):
            print("   ", " ".join("%+5.1f" % v for v in d[i]))
    return float(np.abs(d).mean())


def ev(params):
    return score(params)[0] + W_BAL * balance(params)


def main():
    if len(sys.argv) < 2:
        sys.exit(__doc__)
    subprocess.run(["cc", "-std=c99", "-O2", "-o", BIN, str(HERE / "theme_render.c"), "-lm"], check=True)
    ref = load_wav(sys.argv[1])
    sweeps = int(sys.argv[2]) if len(sys.argv) > 2 and sys.argv[2].isdigit() else 4
    params = {}
    if "--start" in sys.argv:
        params = json.load(open(sys.argv[sys.argv.index("--start") + 1]))
    init(ref)
    if "--score-only" in sys.argv:
        print("score %.3f, balance %.3f" % (score(params, True)[0], balance(params, True)))
        return
    pool = Pool(2, initializer=init, initargs=(ref,))
    best = ev(params)
    print("start %.3f" % best, flush=True)
    fac = 1.4
    for sw in range(sweeps):
        for name, kind, lin in KEYS:
            cur = params.get(name)
            if cur is None:
                cur = current(name)
            if kind == "log":
                cands = [cur * fac, cur / fac] if cur != 0 else [0.05]
            else:
                st = lin * (fac - 1) / 0.4
                lo = 3.0 if name.endswith("det") and cur > 0 else 0.0   # (a detuned pair stays a pair: below 3 cents it locks into one tone)
                cands = [cur + st, max(lo, cur - st) if name.endswith(("sq", "det")) else cur - st]
            trial = [dict(params, **{name: c}) for c in cands]
            sc = pool.map(ev, trial)
            i = int(np.argmin(sc))
            if sc[i] < best - 1e-3:
                best = sc[i]
                params[name] = cands[i]
                print("%d %-12s %9.4g  %.3f" % (sw, name, cands[i], best), flush=True)
                json.dump(params, open("theme_best.json", "w"), indent=1)
        fac = 1 + (fac - 1) * 0.65
        print("sweep %d done: %.3f" % (sw, best), flush=True)
    print("score %.3f, balance %.3f" % (score(params, True)[0], balance(params, True)))


DEF = None


def current(name):
    """the value compiled into app/eo_theme.h"""
    global DEF
    if DEF is None:
        DEF = {}
        out = subprocess.run([BIN, "/dev/null", "--dump"], capture_output=True, text=True).stdout
        for line in out.splitlines():
            k, v = line.split("=")
            DEF[k] = float(v)
    return DEF[name]


if __name__ == "__main__":
    main()
