#!/usr/bin/env python3
# SPDX-License-Identifier: MPL-2.0
# Copyright (C) 2026 asilagy
"""Make app/eo_theme_data.h, the intro theme's notes, from the brief's JSON.

    python3 gen_theme.py Ear_Olympics_Claude.txt [--check]

Run by hand (the build does not run it); the result is committed. The brief (a text file with the four-part performance as timed MIDI
messages between BEGIN GAME MIDI JSON and END GAME MIDI JSON) is not in the repo.

What it does: reads the 258 note attacks (lead, brass, bass, drums) and the mix moves (volume, and the pitch bends of the three
pitched parts), rounds every time to a millisecond, thins the bend curves (a point is dropped when a straight line from its
neighbours is within TOL cents of it), and writes them as small constant tables. app/eo_theme.h plays them with its own synth.
The pan on the lead (CC10) is not kept: the game's speaker is mono.

Tables: for each note, its start (ms), its length (ms; 0 for a drum hit), its key and its velocity, with the part (0 lead, 1 brass,
2 bass, 3 drums) in the top bit of the key (high) and of the velocity (low). Then one list per curve: times (ms) and values.
--check only reads the file and prints the counts."""
import json
import sys
from pathlib import Path

TOL = 2.0               # cents: how far a thinned bend may be from the original
HOLD = 20               # ms: bend steps further apart than this are a hold and a jump
OUT = Path(__file__).resolve().parent / "eo_theme_data.h"


def load(path):
    t = Path(path).read_text()
    return json.loads(t.split("BEGIN GAME MIDI JSON")[1].split("END GAME MIDI JSON")[0])


def ms(us):
    return int(round(us / 1000.0))


def thin(pts):
    """pts: [(t_ms, v)] -> fewer points; the same straight-line reading as the player's"""
    out = [pts[0]]
    i = 0
    while i < len(pts) - 1:
        j = i + 1
        while j + 1 < len(pts):
            ok = True
            (t0, v0), (t2, v2) = pts[i], pts[j + 1]
            for q in range(i + 1, j + 1):
                tq, vq = pts[q]
                if t2 == t0:
                    ok = False
                    break
                if abs(v0 + (v2 - v0) * (tq - t0) / (t2 - t0) - vq) > TOL or tq == pts[q - 1][0] or tq == t2:
                    ok = False
                    break
            if not ok:
                break
            j += 1
        out.append(pts[j])
        i = j
    return out


# Changes from the brief, asked for by the owner (0.55.264):
#  - the opening slide (the lead's G#5 bent down two semitones at 0.411 s) is a synth tom instead: one hit, key 45, a long decay
#    and an FM pitch drop (app/eo_theme.h plays it);
#  - the final chord's pitch drop (80 bends on the three pitched parts from 7.946 s) is gone: the theme ends firmly on G.
GLISS_US = 411332        # the slide's note-on
GLISS_END_US = 800000    # its bends, and the reset after it, end before this
TOM_KEY, TOM_VEL = 45, 108
FIRM_END_US = 7900000    # no bends from here on


def edit(ev):
    out = []
    for us, s, a, b in ev:
        k, ch = s >> 4, s & 15
        if ch == 0 and k == 14 and us < GLISS_END_US:
            continue                                     # the slide's bends
        if ch == 0 and k in (8, 9) and a == 80 and GLISS_US <= us < GLISS_END_US:
            continue                                     # the slide's note
        if k == 14 and us >= FIRM_END_US:
            continue                                     # the last chord's fall
        out.append([us, s, a, b])
    out.append([GLISS_US, 0x93, TOM_KEY, TOM_VEL])           # the tom, where the slide started (the notes are sorted by time later)
    return out


# The bass, rewritten by the owner from the original (0.55.265): a short, punchy 16th-note pattern accented on every quarter,
# from the first downbeat until the F, which is one sustained note (the brief repeats it five times); a quieter layer on each
# 16th, an octave up, that creeps up a further octave now and then: on the last 16th of every second beat, and on the three
# 16ths leading into the F. The held A under the climb and the two last G hits stay as they are.
SIXTEENTH_MS = 103.80625                # 415225 us a quarter
PAT_FROM, PAT_TO = 8, 37                # the 16ths that play the pattern (0.831 s to 3.844 s)
PAT_LEN = 55                            # ms: short, articulated
PAT_ACC, PAT_SOFT = 112, 76             # velocities: the quarter, the three 16ths after it
LAYER_VEL = 48                          # the octave layer, quieter
F_FROM, F_TO = 3948, 5348               # ms: the F, held
# 0.55.266: the pulse 2.5 dB up (BASS_GAIN in app/eo_theme.h), the held F and A 3 dB down from where they were, the two last Gs
# where they were: so against the pulse, the F and the A are 5.5 dB softer and the Gs 2.5 dB
HELD_SCALE = 10 ** (-5.5 / 20)
LAST_SCALE = 10 ** (-2.5 / 20)
# the brass's swell under the climb, exaggerated (0.55.266): the brief steps its level from 87 down to 52 (-9 dB) between 5.82 and
# 6.64 s and back up at 6.98 s, after its held notes (E4 to 6.64 s, D5 to 6.91 s) have ended. Now it falls smoothly to -22 dB by
# 6.30 s and swells back to full by 6.90 s, so the D5 rises into its release. Points every 20 ms.
SWELL = [(5823, 0.0), (6300, -22.0), (6900, 0.0)]
SWELL_STEP = 20
# 0.55.267: the sustained chord under the climb (the keys' E4 and D5 over the bass's A, 5.609 to 6.905 s) brought forward: the
# brass's level there 4 dB up (the swell drawn on top of it), the held A 4 dB down
SUS_FROM, SUS_TO, SUS_DB = 5609, 6920, 4.0
A_DB = -4.0


def pat_ms(g):
    """the 16th g's start, in ms: 16609/160 ms a 16th, rounded half up (the player does the same sum in whole numbers)"""
    return (g * 16609 * 2 + 160) // 320


def bass_pattern(notes):
    """notes: [t_ms, len, key, vel, ch] -> the bass replaced (ch 2)"""
    keep = [n for n in notes if n[4] != 2 or not (n[0] < F_TO)]
    old = sorted((n for n in notes if n[4] == 2 and n[0] < F_FROM), key=lambda n: n[0])
    out = []
    for g in range(PAT_FROM, PAT_TO + 1):
        t = pat_ms(g)
        key = [n[2] for n in old if n[0] <= t + 2][-1]           # the pitch of the brief's bass note at that 16th
        acc = (g - PAT_FROM) % 4 == 0
        out.append([t, PAT_LEN, key, PAT_ACC if acc else PAT_SOFT, 2, "pat"])
        up = (g - PAT_FROM) % 8 == 7 or g >= PAT_TO - 2
        out.append([t, PAT_LEN - 10, key + (24 if up else 12), LAYER_VEL + (8 if acc else 0), 2, "pat"])   # an octave up; now and then two
    f = [n for n in notes if n[4] == 2 and F_FROM <= n[0] < F_TO]
    assert f and all(n[2] == f[0][2] for n in f), "the F section is not all one note"
    out.append([F_FROM, F_TO - F_FROM, f[0][2], int(round(max(n[3] for n in f) * HELD_SCALE)), 2])
    for n in keep:
        if n[4] == 2:                                              # the held A, and the two last Gs
            n[3] = int(round(n[3] * (HELD_SCALE * 10 ** (A_DB / 20) if n[1] > 1000 else LAST_SCALE)))
    return keep + out


def swell(vol):
    """the brass's level curve with the swell under the climb drawn in (the brief's own points there dropped)"""
    import math
    t0, t1 = SWELL[0][0], SWELL[-1][0]
    base = 87 * 10 ** (SUS_DB / 40.0)
    out = [p for p in vol if p[0] < SUS_FROM] + [(SUS_FROM, int(round(base)))]
    for t in range(t0, t1 + 1, SWELL_STEP):
        for (a, da), (b, db) in zip(SWELL, SWELL[1:]):
            if a <= t <= b:
                x = (t - a) / (b - a)
                d = da + (db - da) * (0.5 - 0.5 * math.cos(math.pi * x))     # eased, so it never lurches
                break
        out.append((t, max(1, min(127, int(round(base * 10 ** (d / 40.0)))))))   # (the level is the square of the value)
    out.append((SUS_TO, 87))                                     # the chord is over: back to the brief's level
    out += [p for p in vol if p[0] > 7100]
    return out


def build(cue):
    ev = edit(cue["events"])
    on = {}
    notes = []
    bend = {0: [(0, 0.0)], 1: [(0, 0.0)], 2: [(0, 0.0)]}
    vol = {0: [(0, 100)], 1: [(0, 87)], 2: [(0, 82)], 3: [(0, 96)]}
    for us, s, a, b in ev:
        k, ch, t = s >> 4, s & 15, ms(us)
        if ch > 3:
            continue
        if k == 9 and b > 0:
            if ch == 3:
                notes.append([t, 0, a, b, ch])
            else:
                on[(ch, a)] = len(notes)
                notes.append([t, 0, a, b, ch])
        elif k == 8 or (k == 9 and b == 0):
            if ch < 3 and (ch, a) in on:
                n = notes[on.pop((ch, a))]
                n[1] = max(1, t - n[0])
        elif k == 11 and a == 7:
            vol[ch].append((t, b))
        elif k == 14:
            bend[ch].append((t, (a | (b << 7)) - 8192))
    assert not on, "a note was never released"
    for ch in bend:
        p = [(t, v * 200.0 / 8192.0) for t, v in bend[ch]]          # cents (the brief's range is +-2 semitones)
        q = []                                                       # a bend holds until the next one: where the next is more than
        for i, (t, v) in enumerate(p):                               # HOLD ms away, it is a hold then a jump, not a slide; closer
            q.append((t, v))                                         # together, the small steps are one glide
            if i + 1 < len(p) and p[i + 1][0] - t > HOLD:
                q.append((p[i + 1][0], v))
        bend[ch] = [(t, int(round(v))) for t, v in thin(q)]
    vol[1] = swell(vol[1])
    for ch in vol:                                                   # a step curve: drop repeats of the same value
        out = [vol[ch][0]]
        for t, v in vol[ch][1:]:
            if v != out[-1][1]:
                out.append((t, v))
        vol[ch] = out
    notes = bass_pattern(notes)
    notes.sort(key=lambda n: n[0])
    return notes, bend, vol, ms(cue["end_us"])


def fmt(vals, per=12):
    return ",\n    ".join(", ".join(str(v) for v in vals[i:i + per]) for i in range(0, len(vals), per))


def pack(notes):
    """the notes the rule does not make -> bytes. Per note: the time since the note before (ms: one byte, or 255 then two bytes,
    little-endian), the key with the part's high bit on top, the velocity with the part's low bit on top, and for a pitched note
    its length (ms: one byte, or 255 then two bytes). A drum hit has no length."""
    out, last = [], 0
    def num(v):
        if v < 255:
            out.append(v)
        else:
            out.extend([255, v & 255, v >> 8])
    for n in notes:
        num(n[0] - last)
        last = n[0]
        out.append(n[2] | ((n[4] >> 1) << 7))
        out.append(n[3] | ((n[4] & 1) << 7))
        if n[4] != 3:
            num(n[1])
    return out


def write(notes, bend, vol, end):
    table = [n[:5] for n in notes]
    data = pack(table)
    L = []
    L.append("/* SPDX-License-Identifier: MPL-2.0 */\n/* Copyright (C) 2026 asilagy */")
    L.append("/* The intro theme's notes and mix moves: made by app/gen_theme.py from the brief's JSON. Do not edit by hand. */")
    L.append("#ifndef EO_THEME_DATA_H\n#define EO_THEME_DATA_H\n")
    L.append("#define EO_TH_NOTES %du       /* every note the player starts */" % len(notes))
    L.append("#define EO_TH_END_MS %du      /* the cue's last event */\n" % end)
    L.append("/* the notes in playing order, packed (app/gen_theme.py's pack(): a time step, the key, the velocity, a length) */")
    L.append("#define EO_TH_TABLE %du       /* notes in it */\n#define EO_TH_BYTES %du" % (len(table), len(data)))
    L.append("static const uint8_t eo_th_s[EO_TH_BYTES] = {\n    %s};" % fmt(data, 16))
    for ch in (0, 1, 2):
        p = bend[ch]
        L.append("#define EO_TH_BN%d %du       /* pitch bend of part %d: points (ms, cents), a straight line between them */" % (ch, len(p), ch))
        L.append("static const uint16_t eo_th_bt%d[EO_TH_BN%d] = {\n    %s};" % (ch, ch, fmt([t for t, _ in p])))
        L.append("static const int16_t eo_th_bv%d[EO_TH_BN%d] = {\n    %s};" % (ch, ch, fmt([v for _, v in p])))
    for ch in (0, 1, 2, 3):
        p = vol[ch]
        L.append("#define EO_TH_VN%d %du       /* volume (CC7) of part %d: from this time on, this value (a step) */" % (ch, len(p), ch))
        L.append("static const uint16_t eo_th_vt%d[EO_TH_VN%d] = {\n    %s};" % (ch, ch, fmt([t for t, _ in p])))
        L.append("static const uint8_t eo_th_vv%d[EO_TH_VN%d] = {\n    %s};" % (ch, ch, fmt([v for _, v in p])))
    L.append("\n#endif")
    OUT.write_text("\n".join(L) + "\n")
    return len(data)


if __name__ == "__main__":
    if len(sys.argv) < 2:
        sys.exit(__doc__)
    notes, bend, vol, end = build(load(sys.argv[1]))
    nb = sum(len(v) for v in bend.values()); nv = sum(len(v) for v in vol.values())
    size = len(pack([n[:5] for n in notes])) + nb * 4 + nv * 3
    print("%d notes (%d drums), %d bend points, %d volume points, end %d ms, about %d bytes" % (
        len(notes), sum(1 for n in notes if n[4] == 3), nb, nv, end, size))
    if "--check" not in sys.argv:
        write(notes, bend, vol, end)
        print("wrote", OUT)
