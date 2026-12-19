#!/usr/bin/env python3
# SPDX-License-Identifier: MPL-2.0
# Copyright (C) 2026 asilagy
"""Make app/eo_thlevel_data.h: the figures (the lead's and the brass's notes, bar by bar) of Pitch Please's Ear Olympics theme level.

    python3 tools/gen_thlevel.py [app/eo_theme_data.h]

Bars 0 to 4 are cut from the intro theme's own notes (read from the packed table in app/eo_theme_data.h, so nothing is typed by
hand): bar 0 G, bar 1 G (the F comes in anticipated at its end), bar 2 F (the A anticipated), bar 3 A (the climb), bar 4 the
two final stabs. Every time is the note's start within its bar in 64ths of a bar (the intro is 144.5 BPM: a bar is 1,663 ms, a
64th 26 ms), its length in tens of ms, its key as the intro plays it (in G; the level moves it for the key it is in).
Bars 5 to 8 are the rising build into the half-step lift: C, C sharp diminished, D, and E flat held (the dominant of A flat).
The figures for them are made here from the chord tones: a lead arpeggio that climbs and gets louder, brass stabs that get closer
together, then a held chord."""
import re
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
SRC = Path(sys.argv[1]) if len(sys.argv) > 1 else HERE.parent / "app" / "eo_theme_data.h"
OUT = HERE.parent / "app" / "eo_thlevel_data.h"
BAR = 1663.0          # ms
T0 = 831.0            # the first downbeat
STARTS = [T0, T0 + BAR, T0 + 2 * BAR, T0 + 3 * BAR, 7472.0]   # the final bar starts with the stab at 7.472 s
Q = BAR / 64.0


def notes():
    t = SRC.read_text()
    m = re.search(r"eo_th_s\[EO_TH_BYTES\] = \{(.*?)\};", t, re.S)
    b = [int(x) for x in re.findall(r"\d+", m.group(1))]
    pos = 0
    out = []
    last = 0

    def num():
        nonlocal pos
        v = b[pos]
        pos += 1
        if v == 255:
            v = b[pos] | (b[pos + 1] << 8)
            pos += 2
        return v

    while pos < len(b):
        last += num()
        k, v = b[pos], b[pos + 1]
        pos += 2
        part = ((k >> 7) << 1) | (v >> 7)
        ln = 0 if part == 3 else num()
        out.append((last, part, k & 127, v & 127, ln))
    return out


def q64(t, start):
    return max(0, min(127, int(round((t - start) / Q))))


def ten(ms):
    return max(1, min(254, int(round(ms / 10.0))))


def theme_bars():
    ns = notes()
    lead = [[] for _ in range(5)]
    brass = [[] for _ in range(5)]
    for t, part, key, vel, ln in ns:
        if part not in (0, 1):
            continue
        for i in range(5):
            end = STARTS[i + 1] if i < 4 else 1e9
            if STARTS[i] - 14 <= t < end - 14 or (i == 4 and t >= STARTS[4] - 14):
                if part == 0:
                    lead[i].append((q64(t, STARTS[i]), ten(ln), key, vel))
                else:
                    brass[i].append((t, q64(t, STARTS[i]), ten(ln), vel, key))
                break
    # the brass's chords: notes starting together are one stab (up to 3 notes)
    bb = []
    for i in range(5):
        stabs = {}
        for t, st, ln, vel, key in brass[i]:
            stabs.setdefault((st, ln), []).append((vel, key))
        ev = []
        for (st, ln), ks in sorted(stabs.items()):
            ks = sorted(ks, key=lambda x: x[1])[:3]
            vel = max(v for v, _ in ks)
            keys = [k for _, k in ks] + [0] * (3 - len(ks))
            ev.append((st, ln, vel, keys))
        bb.append(ev)
    return lead, bb


def drum_bars():
    """one mask a sixteenth for each of the five bars: 1 kick, 2 snare, 4 closed hat, 8 open hat, 16 crash, 32 tom"""
    ns = notes()
    bit = {36: 1, 38: 2, 42: 4, 46: 8, 49: 16, 45: 32}
    sx = BAR / 16.0
    out = [[0] * 16 for _ in range(5)]
    for t, part, key, vel, ln in ns:
        if part != 3 or key not in bit:
            continue
        for i in range(5):
            end = STARTS[i + 1] if i < 4 else 1e9
            if STARTS[i] - 14 <= t < end - 14:
                p = int(round((t - STARTS[i]) / sx))
                if 0 <= p < 16:
                    out[i][p] |= bit[key]
                break
    # the build: four bars into the lift. K 1, S 2, H 4, O 8, C 16, T 32
    K, S, H, O, C, T = 1, 2, 4, 8, 16, 32
    b1 = [K | H, H, H, H, S | H, H, H, H, K | H, H, H, H, S | H, H, H, H]
    b2 = [K | H | C] + [H] * 3 + [K | S | H] + [H] * 3 + [K | H] + [H] * 3 + [K | S | H] + [H] * 3
    b3 = [K | H | C, H, K | H, H, K | S | H, H, S | H, H, K | S, S, K | S, S, K | S, S, K | S, S]
    b4 = [K | S | C] + [S] * 3 + [K | S] + [S] * 3 + [K | S | T] + [S, S, S] + [K | S | T, S | T, S | T, S | T]
    return out + [b1, b2, b3, b4]


def build_bars():
    """(chord tones from the root up: the lead's climbing arpeggio and the brass's voicing), per bar"""
    chords = [(72, 76, 79), (73, 76, 79), (74, 79, 81), (74, 78, 81)]   # C, C sharp dim (C# E G), D sus4 (D G A), D7 (D F# A): the last one is the V7 that brings the tune home to G
    lead, brass = [], []
    for i, (a, b, c) in enumerate(chords):
        tones = [a, b, c, a + 12, b + 12, c + 12, a + 24, b + 24]
        ev = []
        if i < 2:                                   # eighths, climbing through the chord, louder each time
            for n in range(8):
                ev.append((n * 8, 18, tones[n], 70 + 5 * i + 3 * n))
        elif i == 2:                                # a mix of eighths and sixteenths
            for n in range(4):
                ev.append((n * 8, 18, tones[n], 88 + 3 * n))
            for n in range(8):
                ev.append((32 + n * 4, 10, tones[(n + 2) % 8] if n < 6 else tones[7], 96 + 3 * n))
        else:                                       # the last bar: sixteenths, up and up, to the top
            for n in range(16):
                ev.append((n * 4, 10, min(tones[n % 8] + 12 * (n // 8), 96), min(100 + 2 * n, 127)))
        if i == 2:                                  # (the lead's last beat follows the stabs: G falls to F sharp)
            ev = [(st, ln, (k - 1 if st >= 48 and k % 12 == 7 else k), v) for st, ln, k, v in ev]
        lead.append(ev)
        keys = [c - 12, a, b]                       # (the chord, the fifth under: all above the player's notes)
        if i == 3:
            keys = [78, 81, 84]                     # (D7: F sharp, A, C)
        if i == 0:                                  # a stab on each beat
            bv = [(p * 16, 16, 84, keys) for p in range(4)]
        elif i == 1:                                # the dotted pattern: 3 + 3 + 3 + 3 + 4 sixteenths
            bv = [(p, 14, 92, keys) for p in (0, 12, 24, 36, 48)]
        elif i == 2:                                # D+G (the suspended chord) stabs, resolving on the last beat to D+F sharp
            sus, res = [74, 79, 86], [74, 78, 86]
            bv = [(p * 8, 12, 90 + 3 * p, sus) for p in range(6)] + [(44, 8, 104, sus), (48, 14, 114, res), (56, 22, 122, res)]
        else:                                       # the held chord (the suspended chord before the drop), and a stab on the last beat
            bv = [(0, 160, 104, keys), (56, 12, 120, keys)]
        brass.append(bv)
    return lead, brass



def u(l64):
    """a length in 64ths of a bar -> tens of ms (a little short, so the notes breathe)"""
    return max(1, min(254, int(round(l64 * Q / 10.0 * 0.93))))


def stabs_in_rests(lead_ev, keys, vel=108, n=3, ln=6):
    """short punchy brass hits placed in the gaps of the lead (on the off-beat sixteenths first), at least half a beat apart"""
    busy = set()
    for st, l, key, v in lead_ev:
        for p in range(st - 1, st + max(2, int(l * 10 / Q + 0.5)) + 1):
            busy.add(p)
    cand = [p for p in range(8, 48, 8) if p not in busy and p + 2 not in busy]
    cand.sort(key=lambda p: (p % 16 != 8, p))
    out = []
    for p in cand:
        if all(abs(p - q) >= 8 for q in out):
            out.append(p)
        if len(out) >= n:
            break
    return [(p, ln, vel - 3 * (i % 2), keys) for i, p in enumerate(sorted(out))]


def shift(keys, d):
    return [k + d if k else 0 for k in keys]


def triad(r, minor=False):
    return [r, r + (3 if minor else 4), r + 7]


def lead_in(lead_ev, nxt, vel=104):
    """a brass counter line into the next bar's downbeat: up to three stabs rising through the NEXT chord's own inversions (root position, first, second), so every note belongs to the chord: nxt is the chord's root-position triad (all above the player's range)"""
    busy = set()
    for st, l, key, v in lead_ev:
        for p in range(st - 1, st + max(2, int(l * 10 / Q + 0.5)) + 1):
            busy.add(p)
    r, t, f = nxt
    inv = [[r, t, f], [t, f, r + 12], [f, r + 12, t + 12]]
    out = []
    for (p, v), keys in zip(((52, vel - 6), (56, vel), (60, vel + 8)), inv):
        if not any(q in busy for q in range(p, p + 4)):
            out.append((p, 4, v, keys))
    return out


def sung(notes):
    """pitch-wheel life for a lick of long, sustained notes: (start, length in 64ths, end) with end 'fall', 'doit' or '': each note scoops up into pitch from below, then vibrato (6 Hz, growing) from the second half of long ones, then the end gesture; -> (t256, cents)"""
    import math
    pts = []
    last = -1
    def add(t, c):
        nonlocal last
        t = max(last, min(255, int(t)))
        pts.append((t, int(c)))
        last = t
    for st, ln, end in notes:
        a, e = st * 4, (st + ln) * 4
        add(a, -220)
        add(a + 9, 0)
        if ln >= 16:
            t = a + 22
            while t < e - 16:
                x = (t - (a + 22)) / 25.6
                add(t, 18 * min(1.0, 0.4 + x / 3.0) * 2 * math.sin(2 * math.pi * x))
                t += 6
            add(e - 14, 0)
        if end == "fall":
            add(e - 10, 0)
            add(e - 1, -300)
        elif end == "doit":
            add(e - 12, 0)
            add(e - 1, 280)
        elif ln >= 16:
            pass
    return pts


def glides(notes64):
    """pitch-wheel gestures for a lick: each note scoops up into pitch from a whole tone below, the longer ones fall away at the end; (start, length) in 64ths -> (t256, cents)"""
    pts = []
    for i, (st, ln) in enumerate(notes64):
        a, e = st * 4, (st + ln) * 4
        nxt = notes64[i + 1][0] * 4 if i + 1 < len(notes64) else 256
        pts += [(a, -200), (min(a + 10, e - 1), 0)]
        if ln >= 8 and e - 12 > a + 10 and e < nxt:
            pts += [(e - 12, 0), (min(e, 255), -260 if i % 2 else 150)]
    return pts


G_MAJOR = [7, 9, 11, 0, 2, 4, 6]


def third_below(key):
    """the note a diatonic third (two scale steps) under this one, in G major"""
    k = key
    steps = 0
    while steps < 2:
        k -= 1
        if k % 12 in G_MAJOR:
            steps += 1
    return k


def chord_below(key, pcs, lo=3, hi=5):
    """the nearest note of the chord (pitch classes pcs) between lo and hi half steps under key; else the plain scale third"""
    for d in range(lo, hi + 1):
        if (key - d) % 12 in pcs:
            return key - d
    return third_below(key)


def harmonised(ev, pcs):
    """the lead's notes, each with a second voice a chord-tone third under it (a little softer)"""
    out = []
    for st, ln, key, vel in ev:
        out.append((st, ln, key, vel))
        out.append((st, ln, chord_below(key, pcs), int(vel * 0.82)))
    return out


def third_voice(ev, pcs, vel=64):
    """a brass line a third under the harmony: one soft note under each lead note, so the three together are the chord"""
    out = []
    for st, ln, key, v in ev:
        h = chord_below(key, pcs)
        out.append((st, ln, vel, [chord_below(h, pcs), 0, 0]))
    return out


def chops(keys, upto=16):
    """fast, punchy brass chops (a 3+1 sixteenth pattern, short and tight, the beats accented) under a sustained lead"""
    return [(i * 4, 3, 112 if i % 4 == 0 else 98, keys) for i in (0, 3, 4, 7, 8, 11, 12, 15) if i < upto]


def hand_lead(notes):
    return [(st, u(ln), key, vel) for st, ln, key, vel in notes]


# the B section (8 bars: Em C G D | Em C Am D), the development (Am Em Am Bm), and the A bar with a drum fill
B_LEAD = [
    [(0, 28, 83, 96), (32, 12, 79, 80), (44, 8, 83, 84), (52, 12, 86, 92)],
    [(0, 28, 84, 96), (32, 12, 79, 80), (44, 8, 76, 78), (52, 12, 79, 86)],
    [(0, 20, 79, 94), (24, 12, 83, 82), (40, 24, 86, 98)],
    [(0, 28, 86, 96), (32, 12, 81, 80), (44, 8, 78, 78), (52, 12, 81, 90)],
    [(0, 20, 86, 100), (24, 12, 83, 84), (40, 12, 86, 90), (52, 12, 91, 102)],
    [(0, 28, 88, 100), (32, 12, 84, 84), (44, 8, 88, 90), (52, 12, 91, 104)],
    [(0, 20, 88, 100), (24, 12, 84, 84), (40, 12, 81, 86), (52, 12, 84, 96)],
    [(0, 16, 86, 100), (16, 16, 90, 102), (32, 28, 93, 108)],
]
B_CH = [[64, 67, 71], [64, 67, 72], [62, 67, 71], [62, 66, 69], [64, 67, 71], [64, 67, 72], [64, 69, 72], [62, 66, 69]]
DEV_LEAD = [
    [(0, 14, 76, 78), (8, 8, 79, 66), (12, 10, 81, 78), (24, 8, 77, 70), (32, 30, 76, 80)],
    [(0, 14, 79, 82), (8, 8, 83, 70), (12, 10, 84, 82), (24, 8, 81, 74), (32, 30, 79, 84)],
    [(0, 14, 81, 88), (8, 8, 84, 76), (12, 10, 86, 88), (24, 8, 83, 80), (32, 30, 81, 92)],
    [(0, 14, 83, 94), (8, 8, 86, 82), (12, 10, 88, 94), (24, 8, 85, 86), (32, 30, 83, 100)],
]
DEV_CH = [[57, 60, 64], [55, 59, 64], [57, 60, 64], [59, 62, 66]]


def new_figs(lead, brass, dr, fig3):
    K, S, H, O, C, T = 1, 2, 4, 8, 16, 32
    bends = {}
    for i, nts in enumerate(B_LEAD):                              # figures 9 to 16 (the second B is in thirds)
        PCS = [[4, 7, 11], [0, 4, 7], [9, 0, 4], [2, 6, 9]]
        lead.append(harmonised(hand_lead(nts), PCS[i - 4]) if i >= 4 else hand_lead(nts))
        pad = B_CH[i]
        if i < 4:
            brass.append([(0, 150, 62, pad)])
        else:
            brass.append(sorted([(0, 150, 72, pad), (48, 12, 100, pad)] + third_voice(hand_lead(nts), PCS[i - 4])))
        if i < 4:
            dr.append([K | H, 0, H, 0, S | H, 0, H, 0, K | H, 0, H, K, S | H, 0, H, 0])
        elif i < 7:
            dr.append([K | H | (C if i == 4 else 0), H, H, H, S | H, H, H, H, K | H, H, K | H, H, S | H, H, H, S])
        else:
            dr.append([K | H, H, H, H, S | H, H, H, H, K | S | H, S, S | T, S | T, S | T, S | T, T | S, T | S])
        st, ln = nts[0][0], nts[0][1]
        e = (st + ln) * 4                                           # a fall-off at the end of the bar's first long note
        bends[9 + i] = {0: [(max(0, e - 30), 0), (e - 4, -80), (e + 4, -80), (e + 6, 0)]}
    LAD = [(69, 72, 76), (65, 69, 72), (72, 76, 79), (67, 71, 74)]      # the development's chords (Am F C G), the notes of each
    DKEYS = [[57, 60, 64], [53, 57, 60], [60, 64, 67], [55, 59, 62]]
    for i in range(4):                                            # figures 17 to 20: the montage, first time: a climbing ladder in eighths, a pad, a kick and hats
        a_, b_, c_ = LAD[i]
        tones = [a_, b_, c_, a_ + 12, b_ + 12, c_ + 12, b_ + 12, a_ + 12]
        lead.append([(n * 8, u(7), tones[n], 72 + 3 * n + 4 * i) for n in range(8)])
        brass.append([(0, 150, 46 + 4 * i, DKEYS[i])])
        dr.append([K | H | (C if i == 0 else 0), 0, H, 0, K | H, 0, H, 0, K | H, 0, H, 0, K | H, 0, H, 0 if i < 3 else T])
        bends[17 + i] = {}
    lead.append(list(fig3[0]))                                    # 21: the A bar again, with a drum fill instead of its last beat
    brass.append(list(fig3[1]))
    f = list(dr[3])
    f[8:] = [K | H, H, S | H, S, K | S | T, S | T, S | T, K | S | T | C]
    dr.append(f)
    # 22 to 25: the vamp (G F G F) that opens the piece: bass and drums, then a pad under the second time round
    VK = [[62, 67, 71], [60, 65, 69]]
    for i in range(4):
        lead.append([])
        brass.append([] if i < 2 else [(0, 150, 54, VK[i - 2])])
        d = [K | H | (C if i == 0 else 0), 0, 0, 0, H, 0, 0, 0, H | K, 0, 0, 0, H, 0, 0, 0]
        if i >= 2:
            d = [K | H, 0, H, 0, S | H, 0, H, 0, K | H, 0, H, 0, S | H, 0, H, 0]
        if i == 3:
            d[12:] = [S | T, S | T, S | T, S | T | K]
        dr.append(d)
        bends[22 + i] = {}
    # 26 to 29: the theme again, the lead keeps the tune and the brass breaks it up: short punchy hits in the gaps (the last bar is the climb as it was)
    ltheme, btheme = theme_bars()
    PK = [[67, 71, 74], [67, 71, 74], [65, 69, 72]]
    NX = [triad(67), triad(65), triad(69)]
    for i in range(4):
        lead.append(list(ltheme[i]))
        if i == 0:
            brass.append(sorted([(0, 7, 114, PK[0])] + stabs_in_rests(ltheme[0], PK[0], 106, 2, 5) + lead_in(ltheme[0], NX[0])))
        elif i == 1:                                              # the fast figure: hard, short hits on each beat to push it along
            brass.append([(0, 5, 108, PK[1]), (16, 5, 100, PK[1]), (32, 6, 108, PK[1]), (48, 5, 102, PK[1])])
        elif i == 2:                                              # the intro's own held notes under the last beat (E and D under the G): the suspended chord that swells through the next bar
            brass.append([e for e in btheme[2] if e[0] >= 56])
        else:
            brass.append(list(btheme[3]))
        dr.append(list(dr[i]))
        bends[26 + i] = dict(bends.get(i, {}))
    # 30 to 33: the turnaround, new bars after the theme: Em Bm C D, the tune climbing to the D that leads back home
    TURN = [
        [(0, 14, 83, 92), (8, 8, 86, 80), (12, 10, 83, 92), (24, 8, 79, 74), (32, 16, 83, 96)],
        [(0, 14, 86, 94), (8, 8, 83, 80), (12, 10, 78, 86), (24, 8, 83, 76), (32, 16, 86, 98)],
        [(0, 14, 88, 98), (8, 8, 84, 82), (12, 10, 79, 88), (24, 8, 84, 78), (32, 16, 88, 100)],
        [(0, 10, 90, 100), (12, 10, 86, 92), (20, 10, 81, 88), (28, 10, 86, 92), (36, 10, 90, 100), (44, 6, 93, 106)],
    ]
    TCH = [[64, 67, 71], [62, 66, 71], [64, 67, 72], [62, 66, 69]]
    for i in range(4):
        lead.append(hand_lead(TURN[i]))
        NXT = [triad(71, True), triad(72), triad(74), triad(67)][i]
        if i < 3:
            brass.append([(0, 150, 52, TCH[i])] + stabs_in_rests(hand_lead(TURN[i]), TCH[i], 106, 2, 5) + lead_in(hand_lead(TURN[i]), NXT))
        else:                                                     # D+G stabs (the suspended D) that resolve to D+F sharp on the last beat, before the next section
            sus, res = [74, 79, 86], [74, 78, 86]
            brass.append([(0, 150, 52, TCH[i]), (16, 5, 100, sus), (32, 5, 104, sus), (48, 6, 108, sus), (56, 14, 118, res)])
        d = [K | H, H, H, H, S | H, H, H, H, K | H, H, K | H, H, S | H, H, H, S]
        if i == 3:
            d = [K | H, H, H, H, S | H, H, S | H, H, K | S | H, S, S | T, S | T, K | S | T, S | T, S | T, S | T | C]
        dr.append(d)
        bends[30 + i] = {0: [(70, 0), (96, -70), (104, -70), (108, 0)]}
    # 34 to 37: the montage, second time: the same ladder in sixteenths, brass stabs on the off-beats, a backbeat and a fill at the end
    lk = {}
    for i in range(4):
        a_, b_, c_ = LAD[i]
        tones = [a_, b_, c_, a_ + 12, b_ + 12, c_ + 12, b_ + 12, a_ + 12]
        if i < 2:
            lead.append([(n * 4, u(3), tones[n % 8], 84 + 2 * (n % 8) + 3 * i) for n in range(16)])
            brass.append([(p * 16 + 8, 8, 98, DKEYS[i]) for p in range(4)])
        elif i == 2:                                              # C: E, D, C: plain, steady notes (no bends: the feeling is saved for the last note)
            L = [(0, 24, 88, 104), (24, 16, 86, 96), (40, 24, 84, 100)]
            lead.append(hand_lead(L))
            brass.append(chops([67, 72, 76], 16))
        else:                                                     # G: A, then D, held, with one slide up into it and then a slow, growing vibrato
            import math
            L = [(0, 16, 81, 96), (16, 36, 86, 108)]
            lead.append(hand_lead(L))
            brass.append(chops([67, 71, 74], 12) + lead_in(hand_lead(L), triad(72), 112))
            pts = [(0, 0), (63, 0), (64, -500), (78, 0)]
            t = 100
            while t < 196:
                x = (t - 100) / 25.6
                pts.append((t, int(40 * min(1.0, 0.3 + x / 3.2) * math.sin(2 * math.pi * x))))
                t += 6
            pts.append((200, 0))
            lk[34 + i] = {0: pts}
        d = [K | H, H, H, H, S | H, H, H, H, K | H, H, K | H, H, S | H, H, H, H]
        if i == 3:
            d[8:] = [K | S | H, S, S | T, S | T, K | S | T, S | T, S | T, K | S | T | C]
        dr.append(d)
        bends[34 + i] = lk.get(34 + i, {})
    return bends


def cut_bends(nbars):
    """the intro's own bends (the lead's scoops and wobble, the brass's fall, the bass's dive), cut into bars: {bar: {part: [(t256, cents)]}}"""
    t = SRC.read_text()
    out = {}
    for part in range(3):
        mt = re.search(r"eo_th_bt%d\[EO_TH_BN%d\] = \{(.*?)\};" % (part, part), t, re.S)
        mv = re.search(r"eo_th_bv%d\[EO_TH_BN%d\] = \{(.*?)\};" % (part, part), t, re.S)
        ts = [int(x) for x in re.findall(r"\d+", mt.group(1))]
        vs = [int(x) for x in re.findall(r"-?\d+", mv.group(1))]
        for tm, c in zip(ts, vs):
            for i in range(nbars):
                if STARTS[i] <= tm < (STARTS[i + 1] if i < 4 else 1e9):
                    x = int(round((tm - STARTS[i]) / BAR * 256))
                    out.setdefault(i, {}).setdefault(part, []).append((min(255, x), c))
                    break
    return out


def main():
    lead, brass = theme_bars()
    bl, bbr = build_bars()
    lead += bl
    brass += bbr
    dr = drum_bars()
    f3 = (list(lead[3]), list(brass[3]))
    bends = cut_bends(5)
    bends.update(new_figs(lead, brass, dr, f3))
    bends[21] = bends.get(3, {})
    # the ending: one full-length chord on the downbeat of the last bar, left to ring (the intro's own two stabs, the second off the grid, left the bar half empty)
    lead[4] = [(0, 160, 79, 100), (0, 160, 67, 90)]
    brass[4] = [(0, 160, 112, [67, 71, 74]), (0, 160, 100, [55, 62, 79])]
    dr[4] = [1 | 8 | 16] + [0] * 15
    nf = len(lead)
    l_off, b_off = [0], [0]
    lb, bb = [], []
    for bar in lead:
        for st, ln, key, vel in bar:
            lb += [st, ln, key, vel]
        l_off.append(len(lb))
    for bar in brass:
        for st, ln, vel, keys in bar:
            bb += [st, ln, vel] + keys
        b_off.append(len(bb))
    o = []
    o.append("/* SPDX-License-Identifier: MPL-2.0 */")
    o.append("/* Copyright (C) 2026 asilagy */")
    o.append("/* The Ear Olympics theme level's figures: made by tools/gen_thlevel.py from app/eo_theme_data.h. Do not edit by hand. */")
    o.append("#ifndef EO_THLEVEL_DATA_H\n#define EO_THLEVEL_DATA_H\n")
    o.append("#define TWF_N %du            /* figures: 0 to 4 the intro's bars (G, G, F, A, the end), 5 to 8 the build (C, C# dim, D sus, D7), 9 to 16 B, 17 to 20 the montage (1st time), 21 the A bar with a fill, 22 to 25 the vamp, 26 to 29 the theme with the brass punching and the lead out, 30 to 33 the turnaround, 34 to 37 the montage (2nd time) */" % nf)
    bo, bt, bc = [0], [], []
    for f in range(nf):
        for p in range(3):
            for x, c in bends.get(f, {}).get(p, []):
                bt.append(x)
                bc.append(c)
            bo.append(len(bt))
    o.append("/* the pitch bends: per figure and part (0 lead, 1 brass, 2 bass), points (time in 256ths of the bar, cents), a straight line between them */")
    o.append("static const uint16_t eo_twbo[TWF_N * 3u + 1u] = {%s};" % ", ".join(map(str, bo)))
    o.append("static const uint8_t eo_twbt[%d] = {%s};" % (len(bt), ", ".join(map(str, bt))))
    o.append("static const int16_t eo_twbc[%d] = {%s};" % (len(bc), ", ".join(map(str, bc))))
    o.append("/* the lead: per note, start (64ths of a bar), length (10 ms), key, velocity */")
    o.append("static const uint16_t eo_twl_off[TWF_N + 1u] = {%s};" % ", ".join(map(str, l_off)))
    o.append("static const uint8_t eo_twl[%d] = {" % len(lb))
    for i in range(0, len(lb), 16):
        o.append("    " + ", ".join(map(str, lb[i:i + 16])) + ",")
    o.append("};")
    o.append("/* the brass: per stab, start (64ths of a bar), length (10 ms), velocity, up to three keys (0: none) */")
    o.append("static const uint16_t eo_twb_off[TWF_N + 1u] = {%s};" % ", ".join(map(str, b_off)))
    o.append("static const uint8_t eo_twb[%d] = {" % len(bb))
    for i in range(0, len(bb), 18):
        o.append("    " + ", ".join(map(str, bb[i:i + 18])) + ",")
    o.append("};")
    o.append("/* the drums, one mask a sixteenth, per figure: 1 kick, 2 snare, 4 closed hat, 8 open hat, 16 crash, 32 tom */")
    o.append("static const uint8_t eo_twd[TWF_N][16] = {")
    for bar in dr:
        o.append("    {%s}," % ", ".join(map(str, bar)))
    o.append("};\n#endif")
    OUT.write_text("\n".join(o) + "\n")
    print("lead %d notes (%d B), brass %d stabs (%d B)" % (len(lb) // 4, len(lb), len(bb) // 6, len(bb)))
    for i in range(nf):
        print(i, "lead", (l_off[i + 1] - l_off[i]) // 4, "brass", (b_off[i + 1] - b_off[i]) // 6)


if __name__ == "__main__":
    main()
