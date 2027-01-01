#!/usr/bin/env python3
# SPDX-License-Identifier: MPL-2.0
# Copyright (C) 2026 asilagy
"""The cutscenes' data (scenes 2 to 7 of the story, app/eo_cs.h), taken from the scripts that made the locked videos.

    python3 tools/gen_cutscenes.py STORY_DIR [NOTES.json]

STORY_DIR holds copies of the six locked scenes' folders as s2 .. s7 (each with its source/ folder), and their scripts must be able to run
(numpy, Pillow, EO_REPO set to this repository). It writes

    app/res/eo_cs.h      pictures, letters and notes, for the resource region (app/gen_res.py packs them)
    app/eo_cs_lines.h    every line that is said: which shot, when, how fast (its strings go to the region too: app/gen_text.py PLAIN)

It is run by hand when a scene changes, not by the build. The notes come from tools/gen_cutscene_notes.py."""
import json
import math
import os
import re
import sys
import zlib
from pathlib import Path

import numpy as np
from PIL import Image, ImageDraw, ImageFont

REPO = Path(__file__).resolve().parents[1]
STORY = Path(sys.argv[1]).resolve()
os.environ["EO_REPO"] = str(REPO)
out = []


def pack(b):
    z = zlib.compressobj(9, zlib.DEFLATED, -15, 9)
    return z.compress(bytes(b)) + z.flush()


def array(name, data, note):
    data = bytes(data)
    out.append(f"/* {note} */\n#define {name}_BYTES {len(data)}\nstatic const uint8_t {name}[{name}_BYTES] = {{\n"
               + "\n".join("    " + ",".join(str(v) for v in data[i:i + 32]) + "," for i in range(0, len(data), 32)) + "\n};\n")
    print(f"{name:14} {len(data):6} bytes")


def directory(items):
    """the resource region's own way to hold several streams: where each starts (32 bits), the end, then the streams"""
    at, head, body = (len(items) + 1) * 4, b"", b""
    for i in items:
        head += (at + len(body)).to_bytes(4, "little")
        body += i
    return head + (at + len(body)).to_bytes(4, "little") + body


sys.path.insert(0, str(STORY / "s6/source"))
os.chdir(STORY / "s6/source")
import scene6_v8 as S6                                               # noqa: E402  (and through it the scripts of scenes 3 to 5)
import key4 as K                                                     # noqa: E402
import react8 as R8                                                  # noqa: E402
import board as BD                                                   # noqa: E402
from cast import cast                                                # noqa: E402
from van import van                                                  # noqa: E402

# ---- the captions' letters: Barlow Semi Condensed at 19, 17 and 15 pixels (0.55.334: the videos' DejaVu Sans Bold at 11 was too small on the FM-1);
# and at 22 for the gold lines and the raccoon's lettering
lines = json.loads((STORY / "lines.json").read_text())               # (tools/gen_cutscene_lines.py wrote it)
CARDS = "Seek out the Medallions 1 of 12 2 of 12 3 of 12 The Ear Olympics ACT 2 A Test of Sorts The trials will begin soon. They aren't ready yet."
said = "".join(q["text"] for sc in lines for q in sc["say"])
loud = "".join(q["text"] for sc in lines for q in sc["say"] if "^" in q["text"])
chars = set(said) | set("abcdefghijklmnopqrstuvwxyz?'.,!: ")
face = b""
wide = {}                                                            # each captions' size: its letters' steps, in 1/16
for px in (19, 17, 15, 22):
    big = px == 22
    f = ImageFont.truetype(str(STORY / "s6/source/bsc600.ttf"), px)
    d0 = ImageDraw.Draw(Image.new("L", (9, 9)))
    index, bits, up = bytearray(96 * 6), b"", 5 if big else f.getmetrics()[0] - 15      # (the big ones' tops are counted from row 5, and their steps in 1/8; the captions' so that all sizes stand 15 rows down)
    for c in sorted((set(loud + CARDS) if big else chars) - set("|_^\n")):
        i = 95 if c == "é" else ord(c) - 32
        im = Image.new("L", (40, 40))
        ImageDraw.Draw(im).text((4, 2), c, font=f, fill=255)
        a = (np.asarray(im).astype(int) * 15 + 127) // 255
        ys, xs = np.where(a > 0)
        x0, x1, y0, y1 = (xs.min(), xs.max() + 1, ys.min(), ys.max() + 1) if len(xs) else (4, 4, 2 + max(up, 0), 2 + max(up, 0))
        b = a[y0:y1, x0:x1].reshape(-1)
        b = list(b) + [0] * (len(b) & 1)
        o = len(bits)
        assert 0 <= x0 + 4 < 16 and 0 <= y0 - 2 - up < 16, (c, x0, y0)
        wide[px, c] = round(d0.textlength(c, font=f) * 16)
        index[i * 6:i * 6 + 6] = bytes([round(d0.textlength(c, font=f) * (8 if big else 16)), (x0 - 4 + 8) | (y0 - 2 - up) << 4, x1 - x0, y1 - y0, o & 255, o >> 8])
        bits += bytes(p << 4 | q for p, q in zip(b[::2], b[1::2]))
    face += bytes(index) + len(bits).to_bytes(2, "little") + bits
array("EO_CS_FACE", face, "letters at 19, 17, 15 and 22 pixels, each: 96 letters (32 to 126, then e acute): step in 1/16 (the last: 1/8), left + 8 and top, width, rows, where; how many bytes; then their dots, 4 bits each")

# ---- pictures: 120 x 97 rooms (4 bits a dot), the temple, the raccoon's easel
pal, pics, rooms = [], [], []


def room(im):
    a = np.asarray(im.convert("RGB")).reshape(-1, 3)
    cols, ix = np.unique(a, axis=0, return_inverse=True)
    assert len(cols) <= 16, len(cols)
    p = np.zeros((16, 3), np.uint8)
    p[:len(cols)] = cols
    ix = ix.reshape(-1)
    return p.tobytes() + bytes(a << 4 | b for a, b in zip(ix[::2], ix[1::2]))


def lake():
    im, d = R8.px((236, 188, 140))
    d.rectangle([0, 16, 120, 40], fill=(214, 196, 170)); d.rectangle([0, 40, 120, 50], fill=(176, 190, 196)); d.rectangle([0, 46, 120, 52], fill=(96, 124, 120))
    for i in range(12): d.rectangle([i * 11 + (i & 1) * 3, 42 - (i * 5 % 7) // 2, i * 11 + (i & 1) * 3 + 4, 48], fill=(70, 98, 92))
    d.rectangle([0, 52, 120, 97], fill=(52, 96, 132)); d.rectangle([34, 84, 120, 88], fill=(120, 84, 52)); d.line([34, 84, 120, 84], fill=(160, 118, 76))
    [d.rectangle([x, 88, x + 2, 97], fill=(86, 60, 38)) for x in (42, 100)]
    return im


def stream():
    im, d = R8.px((58, 44, 92)); d.rectangle([0, 82, 120, 97], fill=(40, 30, 64)); d.line([0, 82, 120, 82], fill=(96, 74, 150))
    d.rectangle([5, 8, 24, 16], fill=(214, 48, 60)); [d.rectangle([x, 11, x + 2, 13], fill=(255, 255, 255)) for x in (8, 13, 18)]
    d.rectangle([80, 8, 116, 76], fill=(30, 24, 48), outline=(110, 88, 168)); return im


for im in (R8.stage(), R8.peaks(), R8.office(), R8.desk(), R8.track(), stream(), R8.wire(), lake()):
    pics.append(pack(room(im)))
# the temple: its stone, and which way each dot faces
a, fx = K.temple()
q = np.concatenate([(a * 255).round().astype(np.uint8), ((fx + 1.0) * 63).round().astype(np.uint8)[..., None]], -1)[58:134, 24:216]
q[..., :3] = (q[..., :3].astype(int) + 4) // 8 * 8 // 1 & 255
q[q[..., 3] == 0] = 0
key, ix = np.unique(q.reshape(-1, 5), axis=0, return_inverse=True)
print("temple colours", len(key), q.shape)
assert len(key) <= 256
pics.append(pack(bytes([len(key) & 255]) + b"".join(bytes([k[0], k[1], k[2], k[4]]) for k in key) + ix.reshape(-1).astype(np.uint8).tobytes()))
# the raccoon beside his board on its easel (as a character's picture: 4 bits a dot, its own colours)
e = np.asarray(S6.EASEL.convert("RGBA")).copy()
many = np.unique(e.reshape(-1, 4), axis=0, return_counts=True)
rare = sorted(range(len(many[0])), key=lambda i: many[1][i])[:max(0, len(many[0]) - 16)]           # (the rarest colours become their nearest neighbours)
for i in rare:
    c = many[0][i].astype(int); near = min((j for j in range(len(many[0])) if j not in rare and many[0][j][3]), key=lambda j: abs(many[0][j].astype(int) - c).sum())
    e[(e == many[0][i]).all(-1)] = many[0][near]
cols, ix = np.unique(e.reshape(-1, 4), axis=0, return_inverse=True)
cols = [tuple(c) for c in cols]; order = [i for i, c in enumerate(cols) if c[3] == 0] + [i for i, c in enumerate(cols) if c[3]]
assert len(order) <= 16, len(order)
ix = np.array([order.index(i) for i in ix.reshape(-1)])
p = np.zeros((16, 3), np.uint8)
for j, i in enumerate(order): p[j] = cols[i][:3] if cols[i][3] else 0
pics.append(pack(p.tobytes() + bytes(x << 4 | y for x, y in zip(ix[::2], ix[1::2]))))
# ---- the three titles: one bit a dot, 240 x 240
from PIL import ImageFont as IF                                      # noqa: E402
TT = str(REPO / "app/site/fonts/TitanOne-400.woff2")
for t in ((("VAN'S", 62, 78), ("PLACE", 62, 134), ("After Diggie's shift", 19, 180)), (("AN ORDINARY", 32, 82), ("DAY", 74, 132), ("so far", 21, 186)), (("TWO", 44, 70), ("MEDALLIONS", 35, 122), ("later", 26, 172))):
    m = Image.new("L", (240, 240)); d = ImageDraw.Draw(m)
    for s, px, y in t: d.text((120, y), s, font=IF.truetype(TT, px), fill=255, anchor="mm")
    pics.append(pack(np.packbits(np.asarray(m) > 110).tobytes()))
# Van's face on the coin, 20 x 16 dots, two bits each
f = S6.face(20); f = np.asarray(f.crop((0, 0, 20, 16))); v = np.where(f[..., 3] == 0, 0, np.where(f[..., 0] == 110, 2, 1)).reshape(-1)
pics.append(pack(v.astype(np.uint8).tobytes()))
# Diggie's eyes, very close (scene 2's first skip): 48 x 39 dots; the first picture whole, the others as what differs from it
sys.path.insert(0, str(STORY / "s2/source"))
import eyes27 as EY                                                 # noqa: E402
seen, order2, frames = {}, [], []
for i in range(83):
    t_ = i / 15
    x_ = 0.0
    for a_, d_, v_ in EY.LOOK: x_ += (v_ - x_) * EY.ease((t_ - a_) / d_) if t_ >= a_ else 0
    kk = (round(x_ * 8) / 8, round(EY.ease((t_ - EY.WIDE[0]) / EY.WIDE[1]) * 4) / 4)
    if kk not in seen:
        seen[kk] = len(frames)
        frames.append(np.asarray(EY.face(*kk).crop((0, 0, 240, 195)).resize((48, 39), 0)))
    order2.append(seen[kk])
cols = np.unique(np.concatenate([f.reshape(-1, 3) for f in frames]), axis=0)
print("eyes: pictures", len(frames), "colours", len(cols))
assert len(cols) <= 16 and len(frames) <= 32
def four(f):
    ix = (f.reshape(-1, 1, 3) == cols[None]).all(-1).argmax(1)
    return np.array([a << 4 | b for a, b in zip(ix[::2], ix[1::2])], np.uint8)
first = four(frames[0])
pics.append(pack(bytes(order2) + bytes(np.concatenate([cols, np.zeros((16 - len(cols), 3), np.uint8)]).astype(np.uint8).tobytes()) + first.tobytes()))
pics += [pack((four(f) ^ first).tobytes()) for f in frames[1:]]
# scene 7's own, after all those: its title (in the captions' letters, as in its video), and the raccoon with a magnifying glass, as the easel's picture is kept
S7 = STORY / "s7/source"
m = Image.new("L", (240, 240)); d = ImageDraw.Draw(m)
for s, px, y in (("THREE", 46, 70), ("MEDALLIONS", 36, 122), ("later", 28, 172)): d.text((120, y), s, font=IF.truetype(str(S7 / "bsc700.ttf"), px), fill=255, anchor="mm")
pics.append(pack(np.packbits(np.asarray(m) > 110).tobytes()))
text = (S7 / "scene7_v8.py").read_text()
G7 = dict(cast=cast, RACC=3, Image=Image, ImageDraw=ImageDraw, np=np)
exec(text[text.index("def glass():"):text.index("RLENS=glass()")], G7)
LENS = G7["glass"]()
g7 = np.asarray(LENS.convert("RGBA")).copy(); g7[g7[..., 3] == 0] = 0
many = np.unique(g7.reshape(-1, 4), axis=0, return_counts=True)
rare = sorted(range(len(many[0])), key=lambda i: many[1][i])[:max(0, len(many[0]) - 16)]           # (as for the easel)
for i in rare:
    c = many[0][i].astype(int); near = min((j for j in range(len(many[0])) if j not in rare and many[0][j][3]), key=lambda j: abs(many[0][j].astype(int) - c).sum())
    print("  ", many[1][i], "dots", tuple(c[:3]), "become", tuple(many[0][near][:3])); g7[(g7 == many[0][i]).all(-1)] = many[0][near]
cols, ix = np.unique(g7.reshape(-1, 4), axis=0, return_inverse=True)
print("the raccoon's glass: colours", len(cols)); assert len(cols) <= 16 and cols[0][3] == 0
p = np.zeros((16, 3), np.uint8); p[:len(cols)] = cols[:, :3]
ix = ix.reshape(-1); pics.append(pack(p.tobytes() + bytes(x << 4 | y for x, y in zip(ix[::2], ix[1::2]))))
print("scene 7's title and glass are pictures", len(pics) - 2, len(pics) - 1)
print("pictures", [len(p) for p in pics])
array("EO_CS_PICS", directory(pics), "8 rooms (16 colours, then 120 x 97 dots of 4 bits), the temple, the raccoon and his easel, 3 titles (1 bit), the coin's face, Diggie's eyes, scene 7's title, the raccoon with his glass: each compressed")

# ---- where each picture of a character begins and ends (its lit box), and what else is drawn from numbers
box = []
for w in range(11):
    for p in (0, 1): box += [cast(w, p).getbbox()]
for p in range(7): box += [van(p).getbbox()]
box += [S6.EASEL.getbbox(), LENS.getbbox()]
array("EO_CS_BOX", [v for b in box for v in b], "the lit box of each picture: 11 characters x 2, Van's 7, the easel, the raccoon with his glass (left, top, right, bottom)")


def grid(n, s):
    r = np.random.default_rng(s); g = r.random((n, n)); g = np.concatenate([g, g[:1]], 0); return (g * 255).astype(np.uint8).tobytes()


r = np.random.default_rng(5); xs, ys = r.integers(0, 240, 46), r.integers(0, 70, 46)
stars = [(int(x), int(y)) for x, y in zip(xs, ys)]
order = [S6.STARS[o] for o in S6.ORDER]
rest = [s for s in stars if s not in order]
die = b"".join(bytes(s) for s in order) + b"".join(bytes(s) for s in rest)
print("stars that go out", len(order), "others", len(rest))
dust = np.mean([K.DUST[i] for i in range(0, len(K.DUST), 7)], 0); dust = np.asarray(Image.fromarray(dust.astype("f4")).resize((15, 12), Image.BOX))
array("EO_CS_SKY", grid(5, 1) + grid(13, 2) + bytes([len(order)]) + bytes([len(rest)]) + die + (np.clip(dust * 255 / .8, 0, 255)).astype(np.uint8).tobytes(),
      "clouds (5 x 6 and 13 x 14), the stars (how many go out, how many do not, then x, y of each in the order they go), and the dust's 15 x 12 clouds")

notes = json.loads(Path(sys.argv[2]).read_text()) if len(sys.argv) > 2 else [[0] * 8] * len(lines)
array("EO_CS_NOTES", directory([pack(bytes(n)) for n in notes]), "the scores (tools/gen_cutscene_notes.py), each packed")

(REPO / "app/res/eo_cs.h").write_text("/* SPDX-License-Identifier: MPL-2.0\n * Copyright (C) 2026 asilagy */\n/* The cutscenes' pictures, letters and notes: generated by tools/gen_cutscenes.py from the locked scenes. Do not edit. */\n"
                                      "#pragma once\n#include <stdint.h>\n\n" + "\n".join(out))

# ---- the lines. A card is shown in the largest size its longest line fits (cs_words in app/eo_cs_scenes.h). A card of one long line is broken in two,
# and a line too long for the smallest size as well. A card that would need the smallest becomes two or three that come one after the other, where
# there is time to read each. The letters keep their time
FITS = 238 * 16


def size(rows, first=0):
    """the largest of the three sizes these lines fit, as cs_words picks it: 0, 1 or 2; 3 when they don't fit the smallest"""
    n = max(first, 2 if len(rows) > 2 else 0)
    while n < 3 and max(sum(wide[(19, 17, 15)[n], c] for c in r["text"] if c not in "|_") for r in rows) > FITS:
        n += 1
    return n


def time(s):
    """how many letters long it is: a bar is a breath of twelve, a low line one of five"""
    return len(s) + 11 * s.count("|") + 4 * s.count("_")


def broken(q):
    """every way to break a line at a space"""
    for m in re.finditer(" ", q["text"]):
        a, b = q["text"][:m.start()], q["text"][m.end():]
        if b and (not a.endswith(":") or a.endswith("):")):
            yield dict(q, text=a), dict(q, text=b, at=q["at"] + time(a) / q["cps"])


def card(rows):
    if len(rows) > 2 or any("^" in r["text"] for r in rows) or not size(rows) or rows[0]["shot"] == "dream":
        return rows
    if len(rows) == 2 and size(rows) < 3:
        return rows
    long = max(range(len(rows)), key=lambda i: len(rows[i]["text"]))
    ways = [rows[:long] + list(w) + rows[long + 1:] for w in broken(rows[long])]
    # the largest letters; then a break at a breath, or where a sentence ends; then the evenest
    return min(ways, key=lambda w: (size(w), next(i for i, e in enumerate(("|", (".", "?", "!", "):"), "")) if w[long]["text"].endswith(e)), max(len(r["text"]) for r in w)))


def said_by(q):
    """when its last letter has come, in seconds"""
    return q["at"] + time(q["text"]) / q["cps"]


def cards(rows):
    """the card, or the cards it becomes"""
    one = card(rows)
    if any("^" in r["text"] for r in rows) or size(one) < 2:
        return one
    for cuts in ([1], [2], [1, 2]):
        if cuts[-1] >= len(rows):
            continue
        at = [0, *cuts, len(rows)]
        parts = [card(rows[a:b]) for a, b in zip(at, at[1:])]
        if all(size(p) < 2 for p in parts) and all(b[0]["at"] - said_by(a[-1]) >= 0.5 for a, b in zip(parts, parts[1:])):
            return parts[0] + [dict(r, card=p[0]["at"]) for p in parts[1:] for r in p]
    print("in the smallest letters:", [r["text"] for r in one], [round(b["at"] - said_by(a), 2) for a, b in zip(rows, rows[1:])])
    return one


for sc in lines:
    say, sc["say"] = sc["say"], []
    while say:
        n = 1
        while n < len(say) and (say[n]["shot"], say[n]["card"]) == (say[0]["shot"], say[0]["card"]):
            n += 1
        done = cards(say[:n])
        assert "^" in done[0]["text"] or size(done[:3]) < 3, ("this card doesn't fit", done)
        sc["say"] += done
        say = say[n:]
t = ["/* SPDX-License-Identifier: MPL-2.0\n * Copyright (C) 2026 asilagy */", "/* What is said in the cutscenes, and when: generated by tools/gen_cutscenes.py from the locked scenes. Do not edit there or here:\n"
     " * a line changes in its scene's script. A bar in a line is a breath of twelve letters, a low line one of five. ^words^ are the raccoon's loud ones. */", "#pragma once", ""]
for sc in lines:
    n = sc["scene"]
    t.append(f"enum {{ " + ", ".join(f"CS{n}_{s.upper()}" for s, _ in sc["shots"]) + f", CS{n}_SHOTS }};")
    t.append(f"static const uint16_t CS{n}_LEN[CS{n}_SHOTS] = {{" + ", ".join(str(round(l * 100)) for _, l in sc["shots"]) + "};      /* each shot's length, in 1/100 s */")
    t.append(f"static const cs_say CS{n}_SAY[] = {{")
    for q in sc["say"]:
        t.append(f'    {{CS{n}_{q["shot"].upper()}, {q["cps"]}, {round(q["card"] * 100)}, {round(q["at"] * 100)}, {json.dumps(q["text"], ensure_ascii=True) if "é" not in q["text"] else json.dumps(q["text"].replace("é", "@E")).replace("@E", chr(92) + "x7F")}}},')
    t.append("};\n")
(REPO / "app/eo_cs_lines.h").write_text("\n".join(t))
