#!/usr/bin/env python3
# SPDX-License-Identifier: MPL-2.0
# Copyright (C) 2026 asilagy
"""Take the notes out of the six cutscenes' scores, for the FM-1 to play (app/eo_cs_sound.h).

    gen_cutscene_notes.py STORY_DIR OUT.json        (then gen_cutscenes.py STORY_DIR OUT.json)

STORY_DIR holds s2 to s7, each with the locked scene's source folder. The score scripts run as they are, but every instrument is
swapped for one that only writes down what it was asked to play, so nothing is copied by hand. What comes out, for each scene:
the number of pitches, the pitches (1/16 Hz, 16 bits), then the events: hundredths of a second since the last one (255: wait 2.54 s
more), the instrument, and what that instrument reads: G loudness (1/16 octave steps), P pitch, L length (1/100 s, one byte or two),
X anything else."""
import collections
import importlib.util
import json
import math
import os
import sys
from concurrent.futures import ProcessPoolExecutor

import numpy as np

# the same order as the enum in app/eo_cs_sound.h
INST = dict(
    STR="GPLX", CHO="GPLX", FLU="GPL", HARP="GP", TUB="GP", BELL="GP", PING="GP", DIE="GP", RPLK="GP", RBEL="GPL", KEYS="GPL", BASS="GPL", PLUCK="GPL", PZ="GP",
    WPLK="GP", BOX="GPL", RAD="GPL", RADB="GPL", RIDE="GP", BACK="GP", TALK="GP", YELL="GPL", BUBL="GP", BUBH="GP", BEEP="GP", PLOP="GP", WOOF="GP", SERVO="GPL", FAR="GP", WHIS="GPL", BLUB="GP", TOOT="GPL", VAN="GPLX",
    TONE="GPL", SING="GPL", SINK="GPL", RISE="GPL", SUN="GPLX", RING="GPL", YOD="GPL", SYL="GPLX", MOOG="GPL", SAG="GPLX", STRAIN="GPL",
    THUMP="G", TICK="G", BOOM="G", DOOR="G",
    TAP="G", SWISH="GL", STIR="GL", SCRATCH="G", NOISE="GL", SEA="GPLX", RUMBLE="GPLX", RAIN="GLX", BREATH="GL", WHOOSH="GL", GULP="GL", HISS="G",
    ROLL="GLX", CRACK="G", HUM="GL", TUNE="LX", TPT="GPLX", CUT="X", BEND="LX", DULL="L")
NUM = {k: i for i, k in enumerate(INST)}
SCRIPTS = {2: "score26.py", 3: "score3j.py", 4: "score4.py", 5: "score5_v9.py", 6: "score6_v8.py", 7: "score7_v8.py"}
sm = lambda x: (lambda u: u * u * (3 - 2 * u))(np.clip(x, 0, 1))


class Stop(Exception):
    pass


def nib(x):                                             # an attack or a release, 0.02 to 5.8 s
    return int(min(15, max(0, round(math.log(max(x, .001) / .02) / math.log(1.46)))))


class Tape:
    def __init__(self):
        self.ev = []
        self.k = 1.
        self.at = lambda t: t                            # (scene 7: where a time of the script's falls, with the shot that was put in later)
        self.fades = ()                                  # (and parts that creep in: from when, over how long)

    def __call__(self, inst, t, g=1., p=None, l=None, x=None):
        for a, d in self.fades:
            g *= float(sm((t - a) / d)) ** 1.6
        t = self.at(t)
        if g * self.k > 2e-5 or inst in ("HUM", "CUT", "BEND", "DULL", "TUNE"):
            self.ev.append([max(0., float(t)), inst, float(g) * self.k, p, l, x])


def quiet(f):                                           # the ear hears less of the high ones: the scripts' own rule
    return (400 / max(f, 400)) ** .35


def players(E, G):
    """what each of the scripts' instruments becomes: name -> function"""
    hz = lambda n, o: 432 * G["R"][n] * 2. ** o
    fr = lambda s: G["fr"](s)

    def strings(a, b, v, *ns, at=1.2, rel=2.0, det=1.):
        for n, o in ns:
            f = hz(n, o) * det
            E("STR", a, .028 * v * quiet(f), f, b - a, nib(at) << 4 | nib(rel))

    def choir(a, b, v, *ns, at=1.1, rel=1.6):
        for n, o in ns:
            E("CHO", a, .034 * v, hz(n, o), b - a, nib(at) << 4 | nib(rel))

    def flute(v, *ns):
        for a, l, n, o in ns:
            E("FLU", a, .085 * v * quiet(hz(n, o)), hz(n, o), l)

    def harp(a, step, v, *ns):
        for i, (n, o) in enumerate(ns):
            E("HARP", a + i * step, .075 * v * quiet(hz(n, o)), hz(n, o))

    def says(a, text, ci, cps, v, fc, dryness, low=1.):
        SC, busy = [0, 2, 5, 7, 10], -1
        for n, ch in enumerate(text, 1):
            q = a + n / cps
            if ch in " ." or q < busy:
                continue
            f = 440 * 2 ** ((62 + SC[(n * 3 + ci * 2) % 5] + (7 if n % 7 == 0 else 0) - 69) / 12) / low
            keep = min(1., (fc / (3.0 * f)) ** 1.5)                    # what the water lets through of its overtones
            x = (n + ci) % 5 | int(round(keep * 3)) << 3 | min(range(8), key=lambda i: abs((0, .04, .08, .16, .3, .5, .75, 1.1)[i] - dryness / (1.25 - dryness))) << 5
            loud = (.48 if low > 1.5 else .8) * v * (1.25 - dryness) / (1 + (f / fc) ** 4)
            E("VAN", q, loud, f, .11 * low, x)
            busy = q + .108
            if low > 1:
                E("VAN", q, loud * .5, f / 2, .11 * low, (n + ci) % 5 | x & 0xE0)
                busy = q + .108 * low * .55

    def talk(a, n, who, up=0):
        base, v = G["BASE"][who]
        f = 440 * 2 ** ((base + up + (0 if who == "Hedgehog" else [0, 3, 5, 2, 7][n % 5]) - 69) / 12)
        E("FAR" if G.get("_far") else "TALK", a, v * (.2 * float(sm((G["en"] + 5.2 - a) / 1.6)) if G.get("_far") else 1), f)

    def yell(a, n, v, up, l=.10, push=.35):
        E("YELL", a, v, 440 * 2 ** ((47 + up + [0, 3, 5, 2, 7][n % 5] - 69) / 12) * (1.25 if push > .5 else 1.), l)

    def hum(a, b, v, lv):
        t = np.arange(a, b, .01)
        y = np.asarray(lv(t - a)) * v
        i, tol = 0, .025 * y.max()
        E("HUM", a, y[0], l=.03)
        while i < len(t) - 1:                                       # straight lines through its light's level
            j, step = i + 1, 256
            while step:
                k = min(len(t) - 1, j + step)
                if k > j and np.abs(np.interp(t[i:k + 1], [t[i], t[k]], [y[i], y[k]]) - y[i:k + 1]).max() < tol:
                    j = k
                else:
                    step //= 2
            E("HUM", t[i], y[j], l=max(.01, t[j] - t[i]))
            i = j
        E("HUM", b, 0, l=.03)

    def radio(a, b, v, bend=1., fi=.4, fo=.005):
        from vanradio import BS, CH, STEP
        step, t, seq = int(max(0, a - G["M"]["open"]) * 44100 / STEP), 0., [(0, 0)] * 2 + [(1, 5)] * 3 + [(2, 10)] * 2
        note = lambda n: 440 * 2 ** ((n - 69) / 12) * bend
        lv = lambda t: v * .46 * min(1, t / fi + .02) * min(1, max(0, (b - a - t) / fo))
        lp = lambda f: 1 / math.sqrt(1 + (f / 1200) ** 2)
        while t < b - a:
            bar, (prog, tr) = step >> 3 & 3, seq[step // 32 % len(seq)]
            s8 = step & 7
            nxt = lambda at: min(b - a - t, (min(x for x in at if x > s8) - s8) * STEP / 44100)
            if s8 in (0, 3, 6):
                for k in range(4):
                    f = note(CH[prog][bar][k] + tr)
                    E("RAD", a + t, .3 * lv(t + .1) * lp(f), f, nxt((3, 6, 8)))
            if s8 in (0, 4):
                f = note(BS[prog][bar][s8 == 4] + tr)
                E("RADB", a + t, .9 * lv(t + .1) * lp(f), f, nxt((4, 8)))
            t += STEP / 44100
            step += 1

    def keys(a, l, v, notes, roll=.022):
        for j, s in enumerate(notes):
            E("KEYS", a + j * roll, v * (260 / max(fr(s), 260)) ** .4, fr(s), l)

    def mute_trumpet(v, *ph, send=1.25, dry_=.30):
        for k, (s, l, no, how, loud, end) in enumerate(ph):
            nx = ph[k + 1] if k + 1 < len(ph) else None
            joined = nx is not None and nx[0] - (s + l) < .06
            x = "sbt-".index(how) | (("", "f", "w", "g", "v", "vw").index(end) << 2) | (32 if joined else 0) | (64 if k == 0 else 0)
            E("TPT", s, loud * v * dry_, fr(no), l, x)

    def thunder(a, dist, v, seed=1, length=7.):
        r = np.random.default_rng(seed)
        near, far = float(np.clip(1 - (dist - 400) / 900, 0, 1)), float(np.clip((dist - 600) / 2600, 0, 1))
        rolls = [(0, 1., .55)]
        q = .28 + .25 * far
        while q < length - 1.2:
            rolls.append((q, (.95 if q < 1. else .8) * math.exp(-q * .42) * (.55 + .6 * r.random()), .35 + .5 * r.random() + .08 * q))
            q += .22 + .42 * r.random() + .10 * q
        for w, s, l in rolls:
            E("ROLL", a + w, v * .32 * s * float(sm((length - w) / (length * .55))), l=l, x=int(round(far * 15)) << 4 | min(15, int(w * 2.5)))
        if near:
            E("CRACK", a, v * .32 * near)

    def record(play, a, stop, back, up=0.):
        """played on its own, then run like a record: up to speed, and down to a stop"""
        n0 = len(E.ev)
        play()
        got, E.ev[n0:] = E.ev[n0:], []
        t = np.arange(a, back, .002)
        sp = np.clip(1 - (t - stop) / (back - stop), 0, 1) * (np.clip(.25 + .75 * (t - a) / up, 0, 1) if up else 1)
        pos, lv = a + np.cumsum(sp) * .002, .44 + .20 * sm((t - a) / 2.5)
        if up:
            E("BEND", a, l=up, x=1)
        for t0, inst, g, p, l, x in got:
            if t0 < pos[-1]:
                i = int(np.searchsorted(pos, t0))
                E.ev.append([float(t[i]), inst, g * float(lv[i]), p, l, x])
        E("BEND", stop, l=back - stop, x=0)
        E("CUT", back, x=2)

    def far_talk(orig):
        def f():
            G["_far"] = 1
            orig()
            G["_far"] = 0
        return f

    def sing(a, b, v, n, o, cut=False):
        E("SING", a, v, hz(n, o), b - a)

    def back_(a, v, n, o):
        E("BACK", a - 1.1, .075 * v * quiet(hz(n, o)), hz(n, o))

    def her_bell(a, f, v, p):
        E("TUB", a, v, f)
    simple = dict(
        strings=strings, choir=choir, flute=flute, harp=harp, says=says, talk=talk, yell=yell, hum=hum, radio=radio, keys=keys, mute_trumpet=mute_trumpet, thunder=thunder, record=record,
        sing=sing, back=back_, tubular=her_bell,
        thump=lambda a, v: E("THUMP", a, v), tick=lambda a, v: E("TICK", a, v), boom=lambda a, v: E("BOOM", a, v), door=lambda a, v: E("DOOR", a, v),
        noise=lambda a, b, v: E("NOISE", a, v, l=b - a), sea=lambda a, b, v, fc=900, per=3.6, fi=.3, fo=.3: E("SEA", a, v, fc, b - a, nib(fi) << 4 | nib(fo)),
        beep=lambda a, v, f=648: E("BEEP", a, v, f), plop=lambda a, v: E("PLOP", a, v, 190), woof=lambda a: E("WOOF", a, .42, 205),
        bubble=lambda a, note, v, low: E("BUBL" if low else "BUBH", a, v * (1.5 if low else 1), 440 * 2 ** ((note - 69) / 12)),
        crabtalk=lambda *q: None, bell=lambda a, v, n, o: E("BELL", a, .07 * v, hz(n, o)), ping=lambda a, v, k: E("PING", a, v, hz("drsld"[k % 5], 1 + (k % 5 == 4))),
        rumble=lambda a, b, v, fc=95, grit=.35: E("RUMBLE", a, v, fc, b - a, int(round(grit * 20))),
        gulp=lambda a, b, v: E("GULP", a, v, l=b - a), hissing=lambda a, v: E("HISS", a, v), breath=lambda a, l, v: E("BREATH", a, v, l=l), whoosh=lambda a, b, v: E("WHOOSH", a, v, l=b - a),
        rainfall=lambda a, b, v, fi=.5, fo=.02: E("RAIN", a, v, l=b - a, x=nib(fi) << 4 | nib(fo)),
        sink=lambda a, b, v, o: E("SINK", a, .05 * v, 432 * 2. ** o, b - a), rise=lambda a, b, v, o, span: E("RISE", a, .05 * v, 432 * 2. ** o, b - a),
        sun=lambda a, b, v: [E("SUN", a, v * w, hz(n, o), b - a, int(round((G["x0"] - a) * 50))) for n, o, w in (("d", 1, 1.), ("s", 1, .7), ("d", 2, .35))],
        upright=lambda a, l, v, s: E("BASS", a, v, fr(s), l), swish=lambda a, v, l=.42: E("SWISH", a, v, l=l), stir=lambda a, l, v: E("STIR", a, v, l=l), tap=lambda a, v, l=.11: E("TAP", a, v),
        servo=lambda a, l, v, f0=300, f1=380: E("SERVO", a, v, f0, l), box=lambda a, v, n, oc, l=1.5: E("BOX", a, v, hz(n, oc), l), pluck_=lambda a, v, n, oc: E("WPLK", a, v, hz(n, oc)),
        pz=lambda a, v, n, oc: E("PZ", a, v, hz(n, oc)), pluck=lambda a, l, v, n, oc: E("PLUCK", a, v, hz(n, oc), l), scratch=lambda a, k: E("SCRATCH", a, .016))
    return simple, dict(far_talk=far_talk)


def players7(E, G, was):
    """scene 7's own instruments (score7_v8.py, instruments7.py)"""
    m = lambda k: 440 * 2 ** ((k - 69) / 12)

    def says(a, text, ci, cps, v, fc=3600, dryness=.65, low=1.):
        k = len(E.ev)
        was["says"](a, text, ci, cps, v, fc, .65, low)
        for e in E.ev[k:]:                                             # close by: hardly any hall (eo_cs_sound.h: 7)
            e[2], e[5] = e[2] / .6 * dryness, e[5] | 0xE0

    def ha(a, note, up, v, pan=0., cents=0.):
        E("VAN", a, .8 * v, m(note + cents / 100), .11, 1 | 3 << 3 | 0xE0)

    def syl(a, l, who, curve, g=1., nasal=0.):
        base, v = G["BASE"][who]
        x = {0: 0, .9: 1, .6: 2}[nasal]
        E("SYL", a, v * g * (1. if not x else 2.3), m(base - (x == 0)), l, x)

    def talk_held(a, n, who, up, l, g=1.7):
        base, v = G["BASE"][who]
        E("SYL", a, v * g, m(base + up), l, 3)

    def moog(a, sylls, v, base=36, pan=.1, fast=1.):
        for q, k, l in sylls:
            E("MOOG", q, v, m(base + k), l)

    def rhodes_clean(a, l, v, notes, roll=.018, pan_=0.):
        for j, s in enumerate(notes):
            f = G["fr"](s)
            E("KEYS", a + j * roll, .82 * v * (260 / max(f, 260)) ** .3, f, l)

    def hum2(a, b, v, lv, semis, fifth):
        real, G["REAL"][0] = G["REAL"][0], True
        was["hum"](a, b, v, lv)
        s, f = semis[::441], fifth[::441]                              # every 1/100 s: where it begins to glide, and where it has come to
        i = 1
        while i < len(s):
            if abs(s[i] - s[i - 1]) + abs(f[i] - f[i - 1]) > 1e-4:
                j = i
                while j + 1 < len(s) and abs(s[j + 1] - s[j]) + abs(f[j + 1] - f[j]) > 1e-4:
                    j += 1
                E("TUNE", a + i / 100, l=(j - i + 1) / 100, x=int(round(-s[j])) << 1 | int(round(f[j])))
                i = j
            i += 1
        G["REAL"][0] = real

    def bus(fn, fc, fades=(), fx=None):
        k, E.fades = len(E.ev), fades
        fn()
        E.fades = ()
        for e in E.ev[k:]:                                             # the birds' little voices, out of a tiny speaker
            if fx and e[1] == "TALK":
                e[1:5] = "YELL", e[2] * 1.5, e[3] * 1.4, .10

    return dict(
        says=says, ha=ha, syl=syl, talk_held=talk_held, moog=moog, rhodes_clean=rhodes_clean, hum2=hum2, bus=bus, wipe=lambda: wipe(E, 1.6),
        sing=lambda a, b, v, n, o, cut=False, pan=0.: was["sing"](a, b, v, n, o), yell=lambda a, n, v, up, l=.10, push=.35, base=47: was["yell"](a, n, v, up + base - 47, l, push),
        tubular=lambda a, f, v, p: E("TUB", a, v, f), ping=lambda a, v, k, p=0.: was["ping"](a, v, k), bass=lambda a, l, v, s: E("BASS", a, .44 * v, G["fr"](s), l),
        ring=lambda a, b, v: [E("RING", a, v * g, f / 2, b - a) for f, g in ((6912, 1.), (6919, .6), (3456.5, .25))],
        ride=lambda a, v: E("RIDE", a, v, 3120), brush=lambda a, v, l=.22: E("SWISH", a, v, l=l), tap=lambda a, v: E("TAP", a, v),
        yodel=lambda a, l, n, oc, v=1., pn=0.: E("YOD", a, .040 * v, 432 * G["R"][n] * 2. ** (oc - 1), l * .9),
        whistle=lambda a, l, f, v=1., pn=0.: E("WHIS", a, .036 * v, f, l * .85), blub=lambda a, f, v=1., pn=0.: E("BLUB", a, .068 * v, .8 * f), toot=lambda a, l, f, v=1., pn=0.: E("TOOT", a, .047 * v, f, l))


def wipe(E, v=.42 * 4.3):
    """the rainbow's music (wipemusic11.py), at the loudness every scene plays it"""
    m = lambda k: 440 * 2 ** ((k - 69) / 12)
    for i, k in enumerate([69, 67, 69, 74, 79, 81, 86, 91, 93]):
        E("RPLK", .5 + i * .18, v * .9 * .12, m(k))
        E("RBEL", .59 + i * .18, v * .25 * .06, m(k + 12), 1.2)
    for k in (79, 86, 91, 93):
        E("RBEL", 2.15, v * .55 * .06, m(k), 5.)
    for k in (55, 62, 67):
        E("STR", 1.9, v * .5 * .04, m(k), 4.2, nib(.8) << 4 | nib(.7))
    for i, k in enumerate((86, 91, 93, 98)):
        E("RBEL", 3.3 + i * .13, v * .26 * .06, m(k), 2.2)
    rng = np.random.default_rng(3)
    for j in range(10):
        E("RBEL", 4.7 + j * .13, v * .22 * .06, m(int(rng.choice([86, 88, 91, 93, 95, 98]))), 1.4)


def score(n, story):
    folder = f"{story}/s{n}/source"
    os.chdir(folder)
    sys.path.insert(0, folder)
    E, G, seen = Tape(), {"__name__": "score", "np": np}, collections.Counter()
    simple, wrap = players(E, G)
    if n == 7:
        simple.update(players7(E, G, dict(simple)))
        E.at = lambda t: G["warp"](t) if "warp" in G else t

    def add(a, y, g=1., send=.5, p=0.):                             # what the scripts add with no instrument of its own
        f = sys._getframe(1)
        name, line = f.f_code.co_name, f.f_lineno
        L = y.shape[-1] / 44100
        if name != "<module>":
            seen[name] += 1
        elif n == 7 and abs(L - .25) < .01:                          # the snail's slide
            E("BREATH", a, g * .8, l=L)
        elif n == 7 and abs(L - 1.2) < .01:                         # the bear's note sags
            E("SAG", a, g, 108, L, 6)
        elif n == 7 and abs(L - 2.6) < .01:                         # and the Key's hum
            for w, f in ((1., 108), (.55, 162), (.35, 216)):
                E("SAG", a, g * w, f, L, 30)
        elif a == 0 and L > 6:
            wipe(E)
        elif n == 4 and L > 1.2 and abs(L - (G["b"] - G["a"])) < .01:
            E("STRAIN", a, g, 70, L)
        elif n == 4:
            E("TONE", a, g, 648, L)
        elif n == 5 and L < .1:
            E("SCRATCH", a, g)
        elif n == 6 and abs(L - 1.2) < .01:
            j = G["j"]
            E("DIE", a, g * (1 - .6 * (j % 2)), G["f"])
        elif n == 6:
            E("FLU", a, .085 * g, G["f"], max(.04, L - .5 + .28))
        else:
            seen[name, line] += 1

    halls = []

    def hall(w, *_):
        halls.append(1)
        if n == 3 and len(halls) == 1:                              # (scene 3 mixes its first half on its own)
            return w
        raise Stop

    class Names(dict):
        def __setitem__(self, k, v):
            G[k] = simple[k] if callable(v) and k in simple else wrap[k](v) if callable(v) and k in wrap else add if k == "add" else hall if k == "hall" else v

        def __getitem__(self, k):
            return G[k]
    try:
        text = open(SCRIPTS[n]).read()
        if n == 7:                                                  # (its two long running means, the quick way)
            G["mean"] = lambda y, w: (lambda c: (c[w:] - c[:-w]) / w)(np.cumsum(np.pad(y, (w // 2 + 1, w - w // 2 - 1), "edge")))
            text = text.replace("np.convolve(sem,ker,'same')", "mean(sem,wn)").replace("np.convolve(fif,ker,'same')", "mean(fif,wn)")
        exec(compile(text, SCRIPTS[n], "exec"), G, Names())
    except Stop:
        pass
    M = G["M"]
    if n == 2:                                                      # the cuts take the echo too, or they aren't silence
        for t in (M["skip"], M["hear"], M["jolt"], M["again"] + 1.2, M["again"] + 5.8):
            E("CUT", t, x=1)
    if n == 3:
        E("DULL", M["sim2"] + 4., l=2.2)
        E("CUT", G["J"]["STOP"], x=1)
        E("CUT", M["black"], x=3)
    if n == 4:
        E("CUT", M["press"] + G["J"]["PRESS"] + 1.25, x=3)
    return n, sorted(E.ev, key=lambda e: (round(e[0] * 100), e[1] != "CUT")), dict(seen)


def pack(ev):
    pit = sorted({min(65535, round(e[3] * 16)) for e in ev if e[3]})
    while len(pit) > 256:                                           # the two closest become one
        i = min(range(1, len(pit)), key=lambda i: pit[i] / pit[i - 1])
        del pit[i]
    out, now = [len(pit) & 255] + [b for p in pit for b in (p & 255, p >> 8)], 0
    for t, inst, g, p, l, x in ev:
        c = round(t * 100)
        while c - now > 254:
            out.append(255)
            now += 254
        out += [c - now, NUM[inst]]
        now = c
        for a in INST[inst]:
            if a == "G":
                out.append(int(min(255, max(0, round((math.log2(g) + 15) * 16)))) if g > 0 else 0)
            elif a == "P":
                out.append(min(range(len(pit)), key=lambda i: abs(pit[i] - p * 16)))
            elif a == "L":
                c_ = max(1, round(l * 100))
                out += [c_] if c_ < 128 else [128 | c_ >> 8, c_ & 255]
            else:
                out.append(x)
    return out


if __name__ == "__main__":
    os.environ["EO_REPO"] = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
    story, to = os.path.abspath(sys.argv[1]), os.path.abspath(sys.argv[2])
    with ProcessPoolExecutor() as ex:
        got = sorted(ex.map(score, SCRIPTS, [story] * len(SCRIPTS)))
    all_ = []
    for n, ev, seen in got:
        all_.append(pack(ev))
        print(n, len(ev), "events", len(all_[-1]), "bytes; not taken:", seen)
        print("   ", dict(collections.Counter(e[1] for e in ev)))
    json.dump(all_, open(to, "w"))
    json.dump([[n, ev] for n, ev, _ in got], open(to + ".events", "w"), default=float)
