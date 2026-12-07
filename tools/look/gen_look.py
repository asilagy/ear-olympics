#!/usr/bin/env python3
# SPDX-License-Identifier: MPL-2.0
# Copyright (C) 2026 asilagy
"""Turn the Pitch Live look-test pictures (tools/look/) into app/res/eo_look.h, for the resource region.

    python3 tools/look/gen_look.py

poses/pose1..6.png   SpeakHer's six expressions (idle, playing, surprised, grooving, excited, cringe) on one aligned canvas
                     (grooving is un-tilted: the game tilts her in code)
room_pixel.png       66 x 108 room (drawn at 2x); the mug is cut out of it into its own sprite, drawn in front of her
How she is stored: the BODY once, small (80 x 125, drawn about 1.6x larger), and one small FACE patch per expression (brows, eyes,
mouth), plus the two sound arcs of "playing". All of her shares one 15-colour palette (slot 0 is clear). The indicator light above
her eyes and the three lights on her display are painted by the game, in any colour."""
import colorsys
from pathlib import Path
import numpy as np
from PIL import Image
from scipy import ndimage as ndi
from scipy.cluster.vq import kmeans2

HERE = Path(__file__).resolve().parent
OUT = HERE.parent.parent / "app" / "res" / "eo_look.h"
BOX = (30, 108, 330, 578)                # the body on the aligned canvas (x0, y0, x1, y1)
FACE = (58, 150, 274, 276)               # brows, eyes, mouth
IND = (168, 147)                         # the indicator light, canvas pixels
DOTS = [(138, 405), (160, 405), (182, 405)]   # the display's three lights (x, y)
STORE_H = 160                            # stored at 4/5 of the size she is drawn (drawn 5/4); run-length coded 4-bit pictures


def rgb565(c):
    return ((int(c[0]) & 0xF8) << 8) | ((int(c[1]) & 0xFC) << 3) | (int(c[2]) >> 3)


def rle_pic(idx):
    """One picture, run-length coded: u16 width, u16 height, a u16 offset per row, then runs (colour << 4 | (length - 1)), a row at a time."""
    h, w = idx.shape
    rows, offs = [], []
    pos = 0
    for r in range(h):
        offs.append(pos)
        out = []
        x = 0
        while x < w:
            v = int(idx[r, x])
            n = 1
            while x + n < w and int(idx[r, x + n]) == v and n < 16:
                n += 1
            out.append(v << 4 | (n - 1))
            x += n
        rows.append(out)
        pos += len(out)
    head = [w & 255, w >> 8, h & 255, h >> 8]
    for o in offs:
        head += [o & 255, o >> 8]
    return head + sum(rows, [])


def pack4(idx):
    flat = idx.reshape(-1)
    if len(flat) % 2:
        flat = np.append(flat, 0)
    return [int(flat[i] << 4 | flat[i + 1]) for i in range(0, len(flat), 2)]


def sat(c):
    r, g, b = [v / 255 for v in c]
    return colorsys.rgb_to_hsv(r, g, b)[1]


def load_pose(i):
    im = Image.open(HERE / "poses" / f"pose{i}.png").convert("RGBA")
    a = np.array(im)
    if i == 4:                           # the grooving picture sat 17 px left of the others and a hair turned: line it up with idle (measured on the grille and display)
        a = np.stack([ndi.shift(ndi.rotate(a[:, :, c].astype(float), -0.5, reshape=False, order=1, cval=0), (0, -17), order=1, cval=0) for c in range(4)], -1)
        a = np.clip(np.round(a), 0, 255).astype(np.uint8)
    # the indicator light and its outline are painted over with the casing colour (the game paints that light)
    yy, xx = np.mgrid[0:a.shape[0], 0:a.shape[1]]
    ring = (((xx - IND[0]) ** 2 + (yy - IND[1]) ** 2) > 30 ** 2) & (((xx - IND[0]) ** 2 + (yy - IND[1]) ** 2) < 36 ** 2) & (a[:, :, 3] > 128)
    casing = np.median(a[ring][:, :3], axis=0).astype(np.uint8)
    inside = ((xx - IND[0]) ** 2 + (yy - IND[1]) ** 2) <= 26 ** 2
    smudge = (xx >= IND[0] - 46) & (xx <= IND[0] - 25) & (yy >= IND[1] - 17) & (yy <= IND[1] + 17)   # the grey curved line left of the light
    inside = inside | smudge
    a[inside, :3] = casing
    a[inside, 3] = 255
    return Image.fromarray(a)


def main():
    s = STORE_H / (BOX[3] - BOX[1])
    bw = round((BOX[2] - BOX[0]) * s)
    poses = {i: load_pose(i) for i in range(1, 7)}
    def shrink(p):                       # LANCZOS, then thin dark strokes (brows, eye rims) are pulled toward the darkest pixel of their block, so they don't fade
        big = np.array(p.crop(BOX)).astype(float)
        mean = np.array(p.crop(BOX).resize((bw, STORE_H), Image.LANCZOS)).astype(float)
        f = big[:, :, :3].copy()
        k = int(round(BOX[3] - BOX[1]) / STORE_H) + 1
        mn = ndi.minimum_filter(f.sum(-1), size=k)
        idx = np.array(Image.fromarray(np.where(f.sum(-1) == mn, 255, 0).astype(np.uint8)).resize((1, 1)))   # placeholder (unused)
        darkest = np.stack([ndi.minimum_filter(f[:, :, c], size=k) for c in range(3)], -1)
        dk = np.array(Image.fromarray(darkest.astype(np.uint8)).resize((bw, STORE_H), Image.BOX)).astype(float)
        lum = dk.sum(-1) / 3
        w = np.clip((110 - lum) / 110, 0, 1)[:, :, None] * 0.7          # only where the block holds near-black ink
        out = mean.copy()
        out[:, :, :3] = mean[:, :, :3] * (1 - w) + dk * w
        return np.clip(np.round(out), 0, 255).astype(np.uint8)
    small = {i: shrink(p) for i, p in poses.items()}
    fx, fy = round((FACE[0] - BOX[0]) * s), round((FACE[1] - BOX[1]) * s)
    fw, fh = round((FACE[2] - FACE[0]) * s), round((FACE[3] - FACE[1]) * s)
    order = [1, 2, 3, 4, 5, 6]           # idle, playing, surprised, grooving, excited, cringe
    # the sound arcs of "playing": where it differs from idle, below the face and above the foot, left and right
    d = (np.abs(small[2][:, :, :3].astype(int) - small[1][:, :, :3].astype(int)).sum(-1) > 110) & (small[1][:, :, 3] > 128)
    d[: fy + fh + 1] = False
    d[int(STORE_H * 0.72):] = False
    arcs = []
    for lo, hi in ((0, bw // 2), (bw // 2, bw)):
        ys, xs = np.where(d[:, lo:hi])
        arcs.append((xs.min() + lo - 1, ys.min() - 1, xs.max() + lo + 2, ys.max() + 2))
    aw = max(a[2] - a[0] for a in arcs)
    ah = max(a[3] - a[1] for a in arcs)
    ay = min(a[1] for a in arcs)
    arcs = [(a[0], ay, a[0] + aw, ay + ah) for a in arcs]
    # one palette for all of her: 15 colours from the body, the faces and the arcs
    pieces = [small[1][small[1][:, :, 3] > 128][:, :3]]
    for i in order:
        pieces.append(small[i][fy:fy + fh, fx:fx + fw, :3].reshape(-1, 3))
    for a in arcs:
        pieces.append(small[2][a[1]:a[3], a[0]:a[2], :3].reshape(-1, 3))
    px = np.vstack(pieces).astype(float)
    sa = np.array([sat(p) for p in px])
    cent, _ = kmeans2(np.vstack([px[::2]] + [px[sa > 0.2]] * 3), 15, minit="++", seed=3)
    cent = np.round(cent).astype(int)
    pk = small[2][fy:fy + fh, fx:fx + fw, :3].reshape(-1, 3).astype(int)           # the tongue and the o: make sure pink is in the palette
    pk = pk[(pk[:, 0] > 190) & (pk[:, 0] - pk[:, 1] > 60) & (pk[:, 2] > 80) & (pk[:, 0] - pk[:, 2] > 40)]
    if len(pk) and (((cent - pk.mean(0)) ** 2).sum(-1) ** .5).min() > 35:
        used = np.bincount((((px[::3, None, :] - cent[None]) ** 2).sum(-1)).argmin(-1), minlength=len(cent))
        cent[used.argmin()] = np.round(pk.mean(0)).astype(int)

    def quant(rgb, alpha=None):
        idx = ((rgb[:, :, None, :3].astype(int) - cent[None, None]) ** 2).sum(-1).argmin(-1) + 1
        return np.where(alpha > 128, idx, 0).astype(np.uint8) if alpha is not None else idx.astype(np.uint8)

    body = quant(small[1], small[1][:, :, 3])
    faces = [quant(small[i][fy:fy + fh, fx:fx + fw], small[i][fy:fy + fh, fx:fx + fw, 3]) for i in order]
    for f in faces[1:]:                  # the rim of every face is the idle one's: a tilted pose brings its own casing edge, which showed as a ridge
        f[:, :3] = faces[0][:, :3]
        f[:, -3:] = faces[0][:, -3:]
        f[:2, :] = faces[0][:2, :]
        f[:8, :8] = faces[0][:8, :8]       # the corner bolts too
        f[:8, -8:] = faces[0][:8, -8:]
    arcp = [quant(small[2][a[1]:a[3], a[0]:a[2]], small[2][a[1]:a[3], a[0]:a[2], 3]) for a in arcs]
    pal = [(0, 0, 0)] + [tuple(c) for c in cent]
    # where the lights are, in stored pixels
    lx = [round((x - BOX[0]) * s) for x, _ in DOTS]
    ly = round((DOTS[0][1] - BOX[1]) * s)
    ix, iy = round((IND[0] - BOX[0]) * s), round((IND[1] - BOX[1]) * s)

    defs = [("EO_LOOK_BODY_W", bw), ("EO_LOOK_BODY_H", STORE_H), ("EO_LOOK_FACE_N", len(order)), ("EO_LOOK_FACE_W", fw), ("EO_LOOK_FACE_H", fh),
            ("EO_LOOK_FACE_X", fx), ("EO_LOOK_FACE_Y", fy), ("EO_LOOK_ARC_W", aw), ("EO_LOOK_ARC_H", ah), ("EO_LOOK_ARC_Y", ay),
            ("EO_LOOK_ARC_X0", arcs[0][0]), ("EO_LOOK_ARC_X1", arcs[1][0]), ("EO_LOOK_LX0", lx[0]), ("EO_LOOK_LX1", lx[1]), ("EO_LOOK_LX2", lx[2]),
            ("EO_LOOK_LY", ly), ("EO_LOOK_IX", ix), ("EO_LOOK_IY", iy)]
    foff, o_ = [], 0
    for f_ in faces:
        foff.append(o_)
        o_ += len(rle_pic(f_))
    aoff, o_ = [], 0
    for a_ in arcp:
        aoff.append(o_)
        o_ += len(rle_pic(a_))
    defs += [(f"EO_LOOK_FACE_OFF{k}", v) for k, v in enumerate(foff)] + [(f"EO_LOOK_ARC_OFF{k}", v) for k, v in enumerate(aoff)]
    arrs = [("EO_LOOK_BODY_PAL", "uint16_t", [rgb565(c) for c in pal]), ("EO_LOOK_BODY", "uint8_t", rle_pic(body)),
            ("EO_LOOK_FACE", "uint8_t", sum([rle_pic(f) for f in faces], [])), ("EO_LOOK_ARC", "uint8_t", sum([rle_pic(a) for a in arcp], []))]

    # the room, with the mug cut out; the mug as its own small sprite (tinted purple a little to sit in the room)
    room = np.array(Image.open(HERE / "room_pixel.png").convert("RGB"))
    seeds_cols = [(0xF0, 0x8A, 0x3C), (0xF9, 0x97, 0x00), (0xFF, 0xD2, 0x3F)]
    reg = np.zeros(room.shape[:2], bool)
    for c in seeds_cols:
        reg |= (room == np.array(c)).all(-1)
    reg[:, 34:] = False
    reg[:70] = False
    seed = reg.copy()
    lab, n = ndi.label(ndi.binary_dilation(seed, iterations=2))
    big = np.argmax(ndi.sum(seed, lab, range(1, n + 1))) + 1
    mask = ndi.binary_dilation(lab == big, iterations=1)              # the orange mug and its outline
    ys, xs = np.where(mask)
    y0, y1, x0, x1 = ys.min(), ys.max() + 1, xs.min(), xs.max() + 1
    mw, mh = x1 - x0, y1 - y0
    tint = np.array([0x8A, 0x3F, 0xB0])
    mugrgb = room[y0:y1, x0:x1].astype(float)
    dark = (mugrgb.sum(-1) < 120)
    mugrgb = np.where(dark[..., None], mugrgb, mugrgb * 0.72 + tint * 0.28)
    mm = mask[y0:y1, x0:x1]
    mcols = sorted({tuple(int(v) for v in p) for p in mugrgb[mm]}, key=lambda c: sum(c))
    assert len(mcols) <= 15, len(mcols)
    mi = {c: k + 1 for k, c in enumerate(mcols)}
    mug = np.array([[mi[tuple(int(v) for v in mugrgb[y, x])] if mm[y, x] else 0 for x in range(mw)] for y in range(mh)], dtype=np.uint8)
    mpal = [(0, 0, 0)] + mcols + [(0, 0, 0)] * (15 - len(mcols))
    floor_y = 87
    for y, x in zip(*np.where(mask)):                                  # paint the hole with the wall above it, or the floor below it
        yy = y
        step = -1 if y < floor_y else 1
        while 0 <= yy < room.shape[0] and mask[yy, x]:
            yy += step
        room[y, x] = room[min(max(yy, 0), room.shape[0] - 1), x]
    cols = sorted({tuple(int(v) for v in p) for p in room.reshape(-1, 3)}, key=lambda c: sum(c))
    assert len(cols) <= 16, len(cols)
    cols += [(0, 0, 0)] * (16 - len(cols))
    ix_ = {c: i for i, c in enumerate(cols)}
    ridx = np.array([[ix_[tuple(int(v) for v in p)] for p in r] for r in room], dtype=np.uint8)
    defs += [("EO_LOOK_MUG_W", mw), ("EO_LOOK_MUG_H", mh)]
    arrs += [("EO_LOOK_MUG_PAL", "uint16_t", [rgb565(c) for c in mpal]), ("EO_LOOK_MUG", "uint8_t", pack4(mug))]

    lines = ["/* SPDX-License-Identifier: MPL-2.0 */",
             "/* RESOURCE SOURCE: not compiled into the app; app/gen_res.py packs it into the resource region (see app/eo_res.h). */",
             "/* The Pitch Live look test (the hidden screen, FX on the select): the mug (the room is drawn in code), and SpeakHer as one body plus a face per",
             "   expression. Generated by tools/look/gen_look.py from the pictures beside it. 4 bits a pixel, one 16-colour palette per picture. */"]
    lines += [f"#define {k} {v}" for k, v in defs]
    for name, typ, vals in arrs:
        body_ = ",".join(f"0x{v:04X}" if typ == "uint16_t" else str(v) for v in vals)
        lines.append(f"static const {typ} {name}[{len(vals)}] = {{{body_}}};")
    OUT.write_text("\n".join(lines) + "\n")
    print({n: len(v) * (2 if t == "uint16_t" else 1) for n, t, v in arrs}, "total", sum(len(v) * (2 if t == "uint16_t" else 1) for n, t, v in arrs))
    print(dict(defs))
    # a picture of the result for a look: every expression rebuilt from the arrays
    def render(i):
        img = np.zeros((STORE_H, bw, 4), np.uint8)
        P = np.array(pal + [(0, 0, 0)] * (16 - len(pal)), dtype=np.uint8)
        img[:, :, :3] = P[body]
        img[:, :, 3] = np.where(body > 0, 255, 0)
        m = faces[i] > 0
        img[fy:fy + fh, fx:fx + fw, :3][m] = P[faces[i]][m]
        img[fy:fy + fh, fx:fx + fw, 3][m] = 255
        if i == 1:
            for a, pa in zip(arcs, arcp):
                m = pa > 0
                img[a[1]:a[3], a[0]:a[2], :3][m] = P[pa][m]
                img[a[1]:a[3], a[0]:a[2], 3][m] = 255
        return Image.fromarray(img, "RGBA")
    sheet = Image.new("RGBA", ((bw + 6) * 6, STORE_H), (97, 39, 151, 255))
    for i in range(6):
        sheet.alpha_composite(render(i), (i * (bw + 6), 0))
    sheet.resize((sheet.size[0] * 3, sheet.size[1] * 3), Image.NEAREST).convert("RGB").save("/tmp/look_rebuilt.png")
    Image.fromarray(mug.astype(np.uint8) * 16).save("/tmp/mug_idx.png")


main()
