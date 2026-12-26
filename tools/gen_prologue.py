#!/usr/bin/env python3
# SPDX-License-Identifier: MPL-2.0
# Copyright (C) 2026 asilagy
"""The prologue's data (app/eo_prologue.h draws and plays it live): app/res/eo_prologue.h, which app/gen_res.py packs into the resource region.

    python3 tools/gen_prologue.py FILM_SOURCE_DIR       (the locked film's scripts: gen10, gen16, eons, looks, mix, score, spr .py)

The film is drawn by Python scripts that are not in this repo (the project's files, story/locked-final-painted/source). They build
their noise, stars, buildings and score from seeded random numbers, so this copies those numbers out rather than making new ones: the
FM-1's film has the film's own hills, stars and notes. Run it again only if the film changes, and commit the header.
Needs numpy and Pillow."""
import math
import sys
from pathlib import Path

import numpy as np
from PIL import Image, ImageDraw, ImageFont

ROOT = Path(__file__).resolve().parent.parent
FACE = ROOT / "base/assets/fonts/BarlowSemiCondensed-SemiBold.ttf"


def film(src):
    """the film's own tables, made the way its scripts make them"""
    ns = {"__name__": "eons"}
    exec((src / "eons.py").read_text(), ns)
    looks = (src / "looks.py").read_text()
    a, b = looks.index("def tile("), looks.index("def fbm(")
    nz = {"np": np, "Image": Image, "R0": np.random.default_rng(3)}
    exec(looks[a:b], nz)
    score = {"__name__": "score"}
    exec((src / "score.py").read_text(), score)
    return ns, nz["FB"], score


def font(px, letters):
    """a face at px, the letters used only: per letter the advance, the box (left, top, width, rows) and 4-bit alphas, two to a byte"""
    f = ImageFont.truetype(str(FACE), px)
    index, data = bytearray(95), bytearray()
    boxes = []
    for i in range(95):
        ch = chr(32 + i)
        if ch not in letters:
            continue
        im = Image.new("L", (px * 2, px * 2))
        ImageDraw.Draw(im).text((8, 0), ch, font=f, fill=255)
        box = im.getbbox() or (8, 0, 8, 0)
        index[i] = len(boxes) + 1
        w, h = box[2] - box[0], box[3] - box[1]
        boxes.append((round(f.getlength(ch) * 4), box[0], box[1], w, h, len(data)))
        a = (np.asarray(im)[box[1]:box[3], box[0]:box[2]].astype(int) + 8) // 17
        for row in a:
            row = list(row) + [0] * (w & 1)
            data += bytes(row[k] << 4 | row[k + 1] for k in range(0, len(row), 2))
    head = b"".join(bytes([adv, x, y, w, h, off & 255, off >> 8]) for adv, x, y, w, h, off in boxes)
    return bytes([len(boxes), 0]) + bytes(index) + head + bytes(data)


def notes(score):
    """the score and what mix.py plays around it, as one list: start (1/100 s), length (1/100 s), pitch (1/8 Hz), loudness, instrument"""
    STR, FLU, CHO, HARP, BELL = range(5)
    V = 149.8
    out = []
    R = score["R"]
    for a, ln, nm, o, v, inst in score["N"]:
        hz = 432 * R[nm][0] * 2.0 ** o
        g = v * (400 / max(hz, 400)) ** .35 * (1.3 if a < 125 else 1.05)
        out.append((a, ln, hz, g * {"strings": 1, "flute": 1, "choir": 1, "harp": 1}[inst], {"strings": STR, "flute": FLU, "choir": CHO, "harp": HARP}[inst]))

    def harp(a, hz, g, ln=2.7):
        out.append((a, ln, hz, g, HARP))
    # tones(): the plucks when Do, Mi and Sol arrive
    for a, hz in ((26.63, 216), (52.6, 1080), (102.4, 1296)):
        harp(a, hz, .7 * .9, 3.5)
    # nature(): joy going up, the minor chord inside the rain, the two fish
    for i in range(34):
        hz = [540, 864, 1080, 1080, 1728, 2160][min(5, i // 6)] * (1 if i % 3 else .8 if i // 6 in (0, 2, 3, 5) else 1.25)
        out.append((63.2 + i * .27, 1.6, hz, (.022 + .0006 * i) * 1.7, BELL))
    r = np.random.default_rng(1)
    for i in range(46):
        a = 78.2 + 13 * (i / 46) ** .8 + r.random() * .2
        harp(a, [1728, 1036.8, 1036.8, 864, 518.4, 432][min(5, int(i / 46 * 3) + int(r.integers(0, 4)))], .35 * 1.7, 1.6)
    for a, hz in ((94.8, 864.), (94.95, 1080.), (96.5, 1728.), (96.65, 2160.)):
        harp(a, hz, .75 * 1.7, 2.5)
    # chord(): the soft bells over what the three left behind
    for i, (q, hz) in enumerate(((0, 216), (.22, 432), (.44, 540), (.66, 648), (.88, 864), (3.4, 1296), (5.2, 1080), (7.2, 864), (9.0, 1296))):
        harp(138.5 + q, hz, (.7 if i < 5 else .28) * 2.0, 4)
    # clock(): the harp that runs faster and faster as the world goes on
    q, j = 2.0, 0
    while q < 16.9:
        harp(V + q, [216, 324, 432, 540, 648, 864, 648, 540][j % 8], .42 * 1.1, 1.2)
        q += max(.13, .9 * math.exp(-(q - 2) * .13))
        j += 1

    # ending(): the black screen's theme comes back in the new tuning
    def E(n, o):
        return 440 * 2 ** (R[n][1] / 12 + o)
    L = .85

    def ch(a, ln, v, *ns):
        for n, o in ns:
            out.append((V + a, ln, E(n, o), v * 1.35 * L, STR))

    def fl(v, *ns):
        for a, ln, n, o in ns:
            out.append((V + a, ln, E(n, o), v * 1.35 * L, FLU))

    def hp(a, step, v, *ns):
        for k, (n, o) in enumerate(ns):
            harp(V + a + k * step, E(n, o), v * 1.2 * L, 3)
    ch(35.0, 4.2, .8, ('r', -2), ('l', -2)); ch(38.9, 3.3, .85, ('r', -3), ('l', -3), ('t', -2)); fl(.45, (39.2, 1.9, 'r', 0), (41.1, 1.4, 't', -1))
    ch(42.3, 3.9, 1., ('d', -3), ('d', -2), ('s', -2), ('m', -1)); ch(45.8, 3.2, 1., ('l', -3), ('m', -2), ('d', -1), ('m', -1))
    ch(48.6, 3.2, 1., ('f', -3), ('d', -2), ('l', -2), ('d', -1)); ch(51.3, 2.9, 1.05, ('s', -3), ('d', -2), ('f', -2), ('s', -1))
    fl(.65, (42.5, 1.7, 'd', 0), (44.2, .9, 'r', 0), (45.1, .7, 'm', 0), (45.8, 1.7, 's', 0), (47.5, 1.1, 'm', 0), (48.6, 1.7, 'l', 0), (50.3, 1.0, 'd', 1), (51.3, 2.8, 'd', 1))
    hp(42.4, .3, .5, ('d', -2), ('s', -2), ('m', -1), ('s', -1), ('d', 0), ('m', 0), ('s', 0)); hp(45.9, .3, .5, ('l', -3), ('m', -2), ('d', -1), ('m', -1), ('l', -1), ('d', 0), ('m', 0))
    hp(48.7, .3, .5, ('f', -3), ('d', -2), ('f', -2), ('l', -2), ('d', -1), ('f', -1), ('l', -1))
    for n, o in (('m', 0), ('s', 0), ('d', 1)):
        out.append((V + 45.8, 2.8, E(n, o), .8 * L, CHO))
    for n, o in (('d', 0), ('f', 0), ('l', 0)):
        out.append((V + 48.6, 2.8, E(n, o), .85 * L, CHO))
    ch(54.4, 5.6, 1., ('d', -2), ('f', -1), ('s', -1), ('d', -1)); hp(54.6, .16, .8, ('d', -1), ('d', 0), ('f', 0), ('s', 0), ('d', 1))
    out.sort(key=lambda n: n[0])
    b = bytearray()
    for a, ln, hz, g, inst in out:
        gain = min(255, max(1, round(g * (1000 if inst == BELL else 100))))
        b += bytes(v for x in (round(a * 100), min(1023, round(ln * 100)) | inst << 12, round(hz * 8)) for v in (x & 255, x >> 8)) + bytes([gain, 0])
    return bytes(b)


def art(eo):
    """the small figures of history: width, height, two colours, then 2 bits a pixel (0 clear, 1 body, 2 light)"""
    names = ['lizard', 'saur', 'rex', 'deer', 'ape', 'man', 'mammoth', 'tent', 'fire', 'temple', 'house', 'castle']
    col = {}
    for k, im in eo["SP"].items():
        px = im.load()
        L = eo["ART"][k].strip('\n').split('\n')
        c = {}
        for y, l in enumerate(L):
            for x, ch in enumerate(l):
                if ch != '.':
                    c[ch] = px[x * 2, y * 2][:3]
        col[k] = (c['#'], c.get('o', c['#']))
    head, data = bytearray(), bytearray()
    for n in names:
        L = eo["ART"][n].strip('\n').split('\n')
        w = max(map(len, L))
        head += bytes([w, len(L)]) + bytes(col[n][0]) + bytes(col[n][1]) + bytes([len(data) & 255, len(data) >> 8])
        for l in L:
            v = [{'.': 0, '#': 1}.get(c, 2) for c in l.ljust(w, '.')]
            v += [0] * (-len(v) % 4)
            data += bytes(v[i] << 6 | v[i + 1] << 4 | v[i + 2] << 2 | v[i + 3] for i in range(0, len(v), 4))
    return bytes(head) + bytes(data)


def main():
    src = Path(sys.argv[1])
    eo, FB, score = film(src)
    q = FB.reshape(128, 2, 128, 2).mean((1, 3))
    # the film's own seeded layouts (gen16.py and gen10.py)
    R = np.random.default_rng(6)
    stars = np.stack([R.integers(3, 237, 70), R.integers(2, 112, 70), R.random(70) * 100], 1)
    rs = np.random.default_rng(9)
    [(rs.integers(4, 236), rs.integers(4, 104)) for _ in range(40)]
    spr = [rs.random() for _ in np.linspace(6, 234, 24)]
    ct = np.random.default_rng(2).random((64, 64)) ** 1.7
    th = [np.random.default_rng(100 + i).random() for i in range(34)]
    xx = np.arange(240, dtype='f4')

    def mount(i):
        b, am = ((122, 18), (134, 13))[i]
        return b - am * (FB[30 + i * 70, ((xx * (.8 + .3 * i)).astype(int) + 40 * i) % 256] * 2 - 1) * 1.5
    m = np.stack([mount(0), mount(1)])
    print("mountains", m.min(), m.max())
    layout = bytes(v for x, y, z in stars for v in (int(x), int(y), int(z))) + bytes(int(v * 255.9) for v in spr) + bytes(int(v * 255.9) for v in th) \
        + bytes(int(np.clip((v - 90) * 4, 0, 255)) for v in m.ravel())
    items = [
        ("NOISE", bytes(np.clip(q * 255 + .5, 0, 255).astype('u1').ravel()), "the noise every hill, cloud and river is made of, 128 x 128, wrapping"),
        ("CITY", bytes(np.clip(ct * 255 + .5, 0, 255).astype('u1').ravel()), "the heights of the city's blocks, 64 x 64"),
        ("LAYOUT", layout, "70 stars (x, y, phase), 24 flowers, 34 buildings, the two mountain ranges (240 columns each, (y - 90) x 4)"),
        ("ART", art(eo), "history's figures"),
        ("F26", font(26, set("0123456789PLAYand forgot")), "the tuning number, PLAY, \"and forgot\" (the captions use FONT_V)"),
        ("F38", font(38, set("EAR OLYMPICSThe world kept going,the sacred harmony.")), "the lines that matter, the title"),
        ("NOTES", notes(score), "the score: start and length in 1/100 s (instrument in the top bits), pitch in 1/8 Hz, loudness, 0"),
    ]
    out = ["/* generated by tools/gen_prologue.py from the locked film's scripts: do not edit by hand.",
           " * The prologue's tables (app/eo_prologue.h). In the resource region, not in the app image (app/gen_res.py). */", "#pragma once", "#include <stdint.h>"]
    for n, b, what in items:
        print(f"{n:8} {len(b):6,} B  {what}")
        out.append(f"#define EO_PL_{n}_BYTES {len(b)}")
        out.append(f"static const uint8_t EO_PL_{n}[EO_PL_{n}_BYTES] = {{ /* {what} */")
        out += ["    " + ", ".join(map(str, b[i:i + 32])) + "," for i in range(0, len(b), 32)]
        out.append("};")
    print("total", sum(len(b) for _, b, _ in items))
    (ROOT / "app/res/eo_prologue.h").write_text("\n".join(out) + "\n")


if __name__ == "__main__":
    main()
