#!/usr/bin/env python3
# SPDX-License-Identifier: MPL-2.0
# Copyright (C) 2026 asilagy
"""Turn the Pitch Live look-test pictures (tools/look/*.png) into app/res/eo_look.h, for the resource region.

    python3 tools/look/gen_look.py

room_pixel.png      66 x 108 pixel-art room (drawn at 2x, so it fills the 132 x 216 stage)
her_pixel.png       SpeakHer as pixel art, drawn at 2x
her_smooth_src.png  SpeakHer, smooth (the lineup art), shrunk here to 200 px tall and drawn at 1x

Every picture is 4 bits a pixel with its own 16-colour palette (RGB565). The room uses all 16 slots; SpeakHer's slot 0 is
clear. The three lights on her display and the indicator above her eyes are found here, so the game can paint them in code."""
import colorsys
from pathlib import Path
import numpy as np
from PIL import Image
from scipy import ndimage as ndi
from scipy.cluster.vq import kmeans2

HERE = Path(__file__).resolve().parent
OUT = HERE.parent.parent / "app" / "res" / "eo_look.h"


def rgb565(c):
    return ((int(c[0]) & 0xF8) << 8) | ((int(c[1]) & 0xFC) << 3) | (int(c[2]) >> 3)


def pack4(idx):
    flat = idx.reshape(-1)
    if len(flat) % 2:
        flat = np.append(flat, 0)
    return [int(flat[i] << 4 | flat[i + 1]) for i in range(0, len(flat), 2)]


def sat(c):
    r, g, b = [v / 255 for v in c]
    return colorsys.rgb_to_hsv(r, g, b)[1]


def clear_indicator(idx, cols, cx, cy, r):
    """the sprite's own indicator light (orange, and its outline) is removed: the game paints that light itself, orange or lit"""
    h, w = idx.shape
    ring = [int(idx[y, x]) for y in range(max(0, cy - r - 3), min(h, cy + r + 4)) for x in range(max(0, cx - r - 3), min(w, cx + r + 4))
            if max(abs(x - cx), abs(y - cy)) > r and idx[y, x]]
    casing = max(set(ring), key=ring.count)
    for y in range(max(0, cy - r), min(h, cy + r + 1)):
        for x in range(max(0, cx - r), min(w, cx + r + 1)):
            if idx[y, x] and (x - cx) ** 2 + (y - cy) ** 2 <= r * r:
                idx[y, x] = casing


def lights(rgb, mx, S, H, W):
    """the three display lights (left to right) and the indicator above the eyes, in the picture's own pixels"""
    yy = np.arange(H)[:, None] * np.ones((1, W))
    m = (mx > 215) & (S < 0.25) & (yy > 0.60 * H) & (yy < 0.72 * H)
    lab, n = ndi.label(m)
    sizes = ndi.sum(m, lab, range(1, n + 1))
    cs = sorted((ndi.center_of_mass(m, lab, o + 1) for o in np.argsort(sizes)[::-1][:3]), key=lambda c: c[1])
    t = (S > 0.5) & (mx > 150) & (yy < 0.24 * H) & (yy > 0.05 * H)
    lab2, n2 = ndi.label(t)
    o = int(np.argmax(ndi.sum(t, lab2, range(1, n2 + 1)))) + 1
    ind = ndi.center_of_mass(t, lab2, o)
    return cs, ind


def main():
    A = np.array(Image.open(HERE / "her_smooth_src.png").convert("RGBA"))
    H0, W0 = A.shape[:2]
    rgb0 = A[:, :, :3].astype(int)
    mx0 = rgb0.max(-1)
    S0 = (mx0 - rgb0.min(-1)) / np.maximum(mx0, 1)
    cs, ind = lights(rgb0, mx0, S0, H0, W0)
    defs, arrs = [], []

    # the room: its 16 colours, as they are
    room = np.array(Image.open(HERE / "room_pixel.png").convert("RGB"))
    cols = sorted({tuple(p) for p in room.reshape(-1, 3)}, key=lambda c: sum(int(v) for v in c))
    assert len(cols) <= 16, len(cols)
    cols += [(0, 0, 0)] * (16 - len(cols))
    ix = {c: i for i, c in enumerate(cols)}
    idx = np.array([[ix[tuple(p)] for p in r] for r in room], dtype=np.uint8)
    rh, rw = idx.shape
    defs += [("EO_LOOK_ROOM_W", rw), ("EO_LOOK_ROOM_H", rh)]
    arrs.append(("EO_LOOK_ROOM_PAL", "uint16_t", [rgb565(c) for c in cols]))
    arrs.append(("EO_LOOK_ROOM", "uint8_t", pack4(idx)))

    # her, pixel art: slot 0 is clear
    P = np.array(Image.open(HERE / "her_pixel.png").convert("RGBA"))
    ph, pw = P.shape[:2]
    pcols = sorted({tuple(p[:3]) for p in P.reshape(-1, 4) if p[3]}, key=lambda c: sum(int(v) for v in c))
    assert len(pcols) <= 15, len(pcols)
    pix = {c: i + 1 for i, c in enumerate(pcols)}
    pidx = np.array([[pix[tuple(p[:3])] if p[3] else 0 for p in r] for r in P], dtype=np.uint8)
    pcols = [(0, 0, 0)] + pcols + [(0, 0, 0)] * (15 - len(pcols))
    sx, sy = pw / W0, ph / H0
    defs += [("EO_LOOK_PIX_W", pw), ("EO_LOOK_PIX_H", ph)]
    defs += [(f"EO_LOOK_PIX_LX{i}", round(c[1] * sx)) for i, c in enumerate(cs)]
    defs += [("EO_LOOK_PIX_LY", round(float(np.mean([c[0] for c in cs])) * sy)), ("EO_LOOK_PIX_IX", round(ind[1] * sx)), ("EO_LOOK_PIX_IY", round(ind[0] * sy))]
    clear_indicator(pidx, pcols, round(ind[1] * sx), round(ind[0] * sy), 5)
    arrs.append(("EO_LOOK_PIX_PAL", "uint16_t", [rgb565(c) for c in pcols]))
    arrs.append(("EO_LOOK_PIX", "uint8_t", pack4(pidx)))

    # her, smooth: the lineup art at 200 px tall, 15 colours (more of every shade than the pixel art; no dithering)
    th = 200
    tw = round(W0 * th / H0)
    sm = Image.fromarray(A).resize((tw, th), Image.LANCZOS)
    a = np.array(sm)
    op = a[:, :, 3] > 128
    px = a[op][:, :3].astype(float)
    sa = np.array([sat(p) for p in px])
    samp = np.vstack([px[::2]] + [px[sa > 0.55]] * 4)
    cent, _ = kmeans2(samp, 15, minit="++", seed=3)
    cent = np.round(cent).astype(int)
    d = ((a[:, :, None, :3].astype(int) - cent[None, None]) ** 2).sum(-1)
    sidx = np.where(op, d.argmin(-1) + 1, 0).astype(np.uint8)
    scols = [(0, 0, 0)] + [tuple(c) for c in cent]
    sx, sy = tw / W0, th / H0
    defs += [("EO_LOOK_SMO_W", tw), ("EO_LOOK_SMO_H", th)]
    defs += [(f"EO_LOOK_SMO_LX{i}", round(c[1] * sx)) for i, c in enumerate(cs)]
    defs += [("EO_LOOK_SMO_LY", round(float(np.mean([c[0] for c in cs])) * sy)), ("EO_LOOK_SMO_IX", round(ind[1] * sx)), ("EO_LOOK_SMO_IY", round(ind[0] * sy))]
    clear_indicator(sidx, scols, round(ind[1] * sx), round(ind[0] * sy), 8)
    arrs.append(("EO_LOOK_SMO_PAL", "uint16_t", [rgb565(c) for c in scols]))
    arrs.append(("EO_LOOK_SMO", "uint8_t", pack4(sidx)))

    lines = ["/* SPDX-License-Identifier: MPL-2.0 */",
             "/* RESOURCE SOURCE: not compiled into the app; app/gen_res.py packs it into the resource region (see app/eo_res.h). */",
             "/* The Pitch Live look test (the hidden screen, FX on the select): the pixel room and SpeakHer, pixel and smooth.",
             "   Generated by tools/look/gen_look.py from the pictures beside it. 4 bits a pixel, one 16-colour palette each. */"]
    lines += [f"#define {k} {v}" for k, v in defs]
    for name, typ, vals in arrs:
        body = ",".join(f"0x{v:04X}" if typ == "uint16_t" else str(v) for v in vals)
        lines.append(f"static const {typ} {name}[{len(vals)}] = {{{body}}};")
    OUT.write_text("\n".join(lines) + "\n")
    print("wrote", OUT, OUT.stat().st_size, "bytes of source;", {n: len(v) * (2 if t == "uint16_t" else 1) for n, t, v in arrs})
    print({k: v for k, v in defs})


main()
