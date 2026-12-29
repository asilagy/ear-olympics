#!/usr/bin/env python3
# SPDX-License-Identifier: MPL-2.0
# Copyright (C) 2026 asilagy
"""Pack Ear Olympics' read-only art and sound into one file for the FM-1's resource region.

    python3 gen_res.py GEN_DIR          (the build runs this: fm1.toml gen = ["gen_res.py {gen}"])

It reads the five SOURCE headers in app/res/ (they are no longer compiled into the app) and writes two files into GEN_DIR:

    eo_res.bin      the payload fm1.toml resources points at: every array, little-endian, each starting on a 4-byte
                    boundary, in the order of ITEMS below. (The base tool adds the 32-byte header and the CRC.)
    eo_res_map.h    where each array starts (EO_RES_OFF_*), how long the payload is (EO_RES_LEN), and the sizes
                    (EO_CAST_N ...) that the source headers #define. app/eo_res.h turns these into pointers.

The sprites (the cast, Van and Meow's extra poses, Dogtor) are stored compressed, one picture at a time: see ZITEMS below.
After the arrays come the words (gen_text.py, which also writes GEN_DIR/text/), each string with its 0 byte: TEXT, the games', compressed one
game at a time with the same kind of directory as the sprites, and TEXTP, the prologue's captions, plain.

The story's items (MORE below: the prologue's and the cutscenes' art and scores) do not go in the region but in the second art area: two
more places in the flash, a file each, which the update loader writes too (fm1.toml extras) and app/eo_more.h checks and reads:

    eo_more_a.bin, eo_more_b.bin    a 32-byte header (magic "EOS1", the payload's length and CRC-32, the header's CRC-32), then the payload
    eo_more_data.h                  the same bytes for the simulator, which has no loader to write them

The numbers are checked as they are read: an array that does not have the size its declaration says, or a row table that does
not end where its picture ends, stops the build with a message rather than packing a broken picture. tools/budget.py and
tests/res_test.py import this file, so the size they report is the size that is built."""
import re
import struct
import sys
import zlib
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import gen_text                                  # noqa: E402  (the words: the last two items, TEXT and TEXTP)

HERE = Path(__file__).resolve().parent
RES = HERE / "res"
ALIGN = 4                                        # every array starts on a 4-byte boundary (the 16-bit tables are read in place)

# (map name, source file, C symbol, how to store it): "u8", "u16" or "char" (rows of letters, each followed by a 0 byte, as C does)
ITEMS = [
    ("CAST_PAL", "eo_cast.h", "EO_CAST_PAL", "u16"),
    ("CAST", "eo_cast.h", "EO_CAST", "u8"),
    ("PRES_PAL", "eo_title.h", "EO_PRES_PAL", "u16"),
    ("PRES_ROW", "eo_title.h", "EO_PRES_ROW", "u16"),
    ("PRES_RLE", "eo_title.h", "EO_PRES_RLE", "u8"),
    ("TITLE_PAL", "eo_title.h", "EO_TITLE_PAL", "u16"),
    ("TITLE_ROW", "eo_title.h", "EO_TITLE_ROW", "u16"),
    ("TITLE_RLE", "eo_title.h", "EO_TITLE_RLE", "u8"),
    ("DOG", "eo_dog.h", "EO_DOG", "char"),
    ("VAN", "eo_van.h", "EO_VAN", "u8"),                     # Van's 7 poses and Meow's 4 extra ones (cast palettes), then his room
    ("MEOWX", "eo_van.h", "EO_MEOWX", "u8"),
    ("ROOM_PAL", "eo_van.h", "EO_ROOM_PAL", "u16"),
    ("ROOM_ROW", "eo_van.h", "EO_ROOM_ROW", "u16"),
    ("ROOM_RLE", "eo_van.h", "EO_ROOM_RLE", "u8"),
    ("LOOK_BODY_PAL", "eo_look.h", "EO_LOOK_BODY_PAL", "u16"),      # the Pitch Live look test (hidden screen): SpeakHer once (body) plus face and arc patches, the room, the mug
    ("LOOK_BODY", "eo_look.h", "EO_LOOK_BODY", "u8"),
    ("LOOK_FACE", "eo_look.h", "EO_LOOK_FACE", "u8"),
    ("LOOK_ARC", "eo_look.h", "EO_LOOK_ARC", "u8"),
    ("LOOK_MUG_PAL", "eo_look.h", "EO_LOOK_MUG_PAL", "u16"),
    ("LOOK_MUG", "eo_look.h", "EO_LOOK_MUG", "u8"),
    ("PL_NOISE", "eo_prologue.h", "EO_PL_NOISE", "u8"),                  # the prologue: noise, city, stars and hills, figures, two faces, the score (tools/gen_prologue.py)
    ("PL_CITY", "eo_prologue.h", "EO_PL_CITY", "u8"),
    ("PL_LAYOUT", "eo_prologue.h", "EO_PL_LAYOUT", "u8"),
    ("PL_ART", "eo_prologue.h", "EO_PL_ART", "u8"),
    ("PL_F26", "eo_prologue.h", "EO_PL_F26", "u8"),
    ("PL_F38", "eo_prologue.h", "EO_PL_F38", "u8"),
    ("PL_NOTES", "eo_prologue.h", "EO_PL_NOTES", "u8"),
    ("CS_FACE", "eo_cs.h", "EO_CS_FACE", "u8"),                          # the cutscenes: the captions' letters, pictures, boxes, clouds, scores (tools/gen_cutscenes.py)
    ("CS_PICS", "eo_cs.h", "EO_CS_PICS", "u8"),
    ("CS_BOX", "eo_cs.h", "EO_CS_BOX", "u8"),
    ("CS_SKY", "eo_cs.h", "EO_CS_SKY", "u8"),
    ("CS_NOTES", "eo_cs.h", "EO_CS_NOTES", "u8"),
]
SIZE = {"u8": 1, "u16": 2, "char": 1}
# The pictures are stored compressed, each on its own (raw DEFLATE, RFC 1951), so the game can unpack just the one it is drawing:
# app/eo_res.h and app/eo_inflate.h. In the payload such an item is a directory, then the streams:
#     u32 start[n + 1]     each picture's stream, in bytes from the start of the item (the last entry is the item's end)
#     the n streams, one after another (no padding between them)
# n pictures of PICTURE bytes each (CAST: 11 characters x 2 poses; VAN: 7; MEOWX: 4; DOG: 7 poses of rows of letters).
ZITEMS = ("CAST", "VAN", "MEOWX", "DOG")
# The big stills' colour runs: one DEFLATE stream each, no directory; the map says how long it is (EO_RES_Z_*) and what it unpacks to
# (EO_RAW_*). Their row tables stay as they are: they say where each row's runs start once unpacked.
STILLS = ("PRES_RLE", "TITLE_RLE", "ROOM_RLE")
# THE SECOND ART AREA: two pieces of flash above the update's own staging. Not 0xE7000..0xE9FFF between them: M-VAVE's firmware keeps its
# Bluetooth calibration there (fm1-base docs/bt/BLE-HW-FACTS.md section 15), and never past 0xFBFFF: the saved settings are at 0xFC000.
# (name, address, 4 KiB sectors, what it holds). New story art goes in B first; everything else keeps going in the region.
MORE = [
    ("A", 0xE5000, 2, ("PL_F38", "PL_LAYOUT", "PL_ART")),
    ("B", 0xEA000, 18, ("PL_NOISE", "PL_CITY", "PL_F26", "PL_NOTES", "CS_FACE", "CS_PICS", "CS_BOX", "CS_SKY", "CS_NOTES")),
]
MORE_MAGIC, MORE_HEAD, SECTOR = 0x31534F45, 32, 0x1000            # "EOS1"
MORE_ITEMS = {i for _, _, _, items in MORE for i in items}
NUM = re.compile(r"(?<![\w.])(0[xX][0-9a-fA-F]+|\d+)(?![\w.])")


class ResError(Exception):
    pass


def defines(text):
    """the single-line #define EO_x values of a header: name -> (the text, an integer when it is one)"""
    out = {}
    for m in re.finditer(r"^[ \t]*#[ \t]*define[ \t]+(EO_\w+)[ \t]+([^\n]*?)[ \t]*(?:/\*.*)?$", text, re.M):
        v = m.group(2).strip()
        n = re.fullmatch(r"(0[xX][0-9a-fA-F]+|\d+)[uU]?", v)
        out[m.group(1)] = (v, int(n.group(1), 0) if n else None)
    return out


def dim_value(expr, defs, where):
    """a declared size ([EO_CAST_W * EO_CAST_H / 2], [241] ...) as an integer"""
    e = expr
    for name in sorted(defs, key=len, reverse=True):
        if defs[name][1] is not None:
            e = re.sub(rf"\b{name}\b", str(defs[name][1]), e)
    e = re.sub(r"(?<=\d)[uU]\b", "", e)
    if not re.fullmatch(r"[0-9+\-*/() ]+", e):
        raise ResError(f"{where}: cannot work out the size [{expr}]")
    return int(eval(e.replace("/", "//"), {"__builtins__": {}}))        # (digits and + - * / only)


def find_array(text, symbol, defs, where):
    """-> (dims, body) of `static const TYPE SYMBOL[..]... = { body };`"""
    m = re.search(rf"static\s+const\s+(?:unsigned\s+)?\w+\s+{symbol}((?:\[[^\]]*\])+)\s*=\s*\{{", text)
    if not m:
        raise ResError(f"{where}: no array {symbol}")
    dims = [dim_value(d, defs, f"{where} {symbol}") for d in re.findall(r"\[([^\]]*)\]", m.group(1))]
    i, depth = m.end(), 1
    while depth and i < len(text):
        depth += (text[i] == "{") - (text[i] == "}")
        i += 1
    if depth:
        raise ResError(f"{where}: {symbol} is not closed")
    return dims, text[m.end():i - 1]


def read_item(name, fname, symbol, kind):
    """one array -> (its bytes, its element count, its dims)"""
    where = f"app/res/{fname}"
    text = (RES / fname).read_text()
    defs = defines(text)
    dims, body = find_array(text, symbol, defs, where)
    count = 1
    for d in dims:
        count *= d
    if kind == "char":                                   # rows of letters: each string is one row, then C's 0 byte
        rows = re.findall(r'"((?:[^"\\]|\\.)*)"', body)
        if any("\\" in r for r in rows):
            raise ResError(f"{where}: {symbol} has an escape in a row (not supported)")
        width = dims[-1] - 1
        bad = [i for i, r in enumerate(rows) if len(r) != width]
        if bad:
            raise ResError(f"{where}: {symbol} row {bad[0]} is {len(rows[bad[0]])} wide, not {width}")
        if len(rows) * dims[-1] != count:
            raise ResError(f"{where}: {symbol} has {len(rows)} rows, its size says {count // dims[-1]}")
        return b"".join(r.encode("ascii") + b"\0" for r in rows), count, dims
    vals = [int(v, 0) for v in NUM.findall(re.sub(r"/\*.*?\*/", "", body, flags=re.S))]
    if len(vals) != count:
        raise ResError(f"{where}: {symbol} holds {len(vals)} numbers, its size says {count}")
    top = 0xFF if kind == "u8" else 0xFFFF
    if max(vals) > top:
        raise ResError(f"{where}: {symbol} has a number above {top:#x}")
    return struct.pack("<%d%s" % (len(vals), "B" if kind == "u8" else "H"), *vals), count, dims


def check_rows(items):
    """a picture's row table: starts at 0, rises, ends where its colour runs end (a broken one would crash the drawing)"""
    for pre, nrows in (("PRES", 240), ("TITLE", 240), ("ROOM", 144)):
        rows = struct.unpack("<%dH" % (len(items[pre + "_ROW"][0]) // 2), items[pre + "_ROW"][0])
        rle = items[pre + "_RLE"][0]
        if rows[0] != 0 or rows[-1] != len(rle) or any(b < a or (b - a) % 2 for a, b in zip(rows, rows[1:])):
            raise ResError(f"{pre}: the row table does not fit its picture ({len(rows)} rows, {len(rle)} bytes)")
        if len(rows) != nrows + 1:
            raise ResError(f"{pre}: this picture has {nrows} rows (the row table has {len(rows) - 1})")


def check_room(rle, pixels):
    """Van's room is unpacked at the end of the buffer it is then painted into from the start (eo_van_game.h van_room_ix_build): the
    painting must never catch up with the runs still to be read"""
    done = 0
    for i in range(0, len(rle), 2):
        done += rle[i + 1]
        if done > pixels - len(rle) + i + 2:
            raise ResError(f"ROOM: its colour runs cannot be unrolled in place (run {i // 2})")
    if done != pixels:
        raise ResError(f"ROOM: its colour runs fill {done} dots, not {pixels}")


def picture_bytes(name, defs):
    """the size of one picture of a compressed item, from the source headers' own numbers"""
    if name == "DOG":
        return (int(defs["EO_DOG_W"]) + 1) * int(defs["EO_DOG_H"])       # rows of letters, each with C's 0 byte
    return int(defs["EO_POSE_BYTES"])


def deflate(raw):
    """raw DEFLATE of raw: the smallest of a few zlib settings (all plain zlib: the same bytes' meaning on any machine)"""
    best = None
    for strategy in (zlib.Z_DEFAULT_STRATEGY, zlib.Z_FILTERED):
        c = zlib.compressobj(9, zlib.DEFLATED, -15, 9, strategy)
        z = c.compress(raw) + c.flush()
        if best is None or len(z) < len(best):
            best = z
    if zlib.decompress(best, -15) != raw:
        raise ResError("a block did not unpack to what it was packed from")
    return best


def pack_pictures(name, raw, size):
    """one item's pictures -> the directory and the streams (see ZITEMS)"""
    if not raw or len(raw) % size:
        raise ResError(f"{name}: {len(raw)} bytes is not a whole number of {size}-byte pictures")
    return pack_blocks([raw[i:i + size] for i in range(0, len(raw), size)])


def pack_blocks(blocks):
    """blocks, each compressed on its own -> the directory and the streams"""
    n = len(blocks)
    streams = [deflate(b) for b in blocks]
    starts = [(n + 1) * 4]
    for z in streams:
        starts.append(starts[-1] + len(z))
    return struct.pack("<%dI" % (n + 1), *starts) + b"".join(streams)


def pack_more(items):
    """the second art area -> {piece: {"at", "sectors", "file" (header and payload), "payload", "offsets"}}"""
    out = {}
    for name, at, sectors, wanted in MORE:
        for pad in range(0, 256, ALIGN):                 # (nearly always 0)
            payload, offsets = bytearray(pad), {}
            for i in wanted:
                payload += b"\0" * (-len(payload) % ALIGN)
                offsets[i] = len(payload)
                payload += items[i][0]
            payload += b"\0" * (-len(payload) % ALIGN)
            head = struct.pack("<3I16x", MORE_MAGIC, len(payload), zlib.crc32(payload))
            data = head + struct.pack("<I", zlib.crc32(head)) + bytes(payload)
            # the update loader wipes what looks like an update's record ("AT" 0xF06 bytes into a sector): move everything on a little
            if all(data[s + 0xF06:s + 0xF08] != b"AT" for s in range(0, len(data), SECTOR)):
                break
        else:
            raise ResError(f"second art area {name}: every shift leaves an update record's mark in it")
        if len(data) > sectors * SECTOR:
            raise ResError(f"second art area {name}: {len(data):,} B do not fit its {sectors * SECTOR:,} B")
        out[name] = {"at": at, "sectors": sectors, "file": data, "payload": bytes(payload), "offsets": offsets}
    return out


def build():
    """-> dict with 'more' (pack_more's), 'payload' (bytes), 'offsets' ({name: offset}), 'sizes' ({name: bytes in the payload}), 'raw_sizes' ({name: bytes
    unpacked}), 'defines' (the #defines copied)"""
    items, defs = {}, {}
    for name, fname, symbol, kind in ITEMS:
        data, count, dims = read_item(name, fname, symbol, kind)
        items[name] = (data, count, dims)
    check_rows(items)
    for fname in sorted({i[1] for i in ITEMS}):
        defs.update({k: v[0] for k, v in defines((RES / fname).read_text()).items()})
    raw_sizes = {n: len(items[n][0]) for n in items}
    for name in ZITEMS:
        items[name] = (pack_pictures(name, items[name][0], picture_bytes(name, defs)), items[name][1], items[name][2])
    check_room(items["ROOM_RLE"][0], 240 * 144)
    for name in STILLS:
        items[name] = (deflate(items[name][0]), items[name][1], items[name][2])
    payload, offsets = bytearray(), {}
    for name, _, _, _ in ITEMS:
        if name in MORE_ITEMS:
            continue
        payload += b"\0" * (-len(payload) % ALIGN)
        offsets[name] = len(payload)
        payload += items[name][0]
    payload += b"\0" * (-len(payload) % ALIGN)
    try:
        text = gen_text.build_all()
    except gen_text.TextError as e:
        raise ResError(str(e))
    words = [b for _, b in text["groups"]]
    for name, data, raw in (("TEXT", pack_blocks(words), sum(map(len, words))), ("TEXTP", text["plain"], len(text["plain"]))):
        offsets[name] = len(payload)
        payload += data
        payload += b"\0" * (-len(payload) % ALIGN)
        raw_sizes[name] = raw
        items[name] = (data, len(data), [len(data)])
    return {"text": text, "more": pack_more(items), "payload": bytes(payload), "offsets": offsets, "sizes": {n: len(items[n][0]) for n in items}, "raw_sizes": raw_sizes,
            "defines": defs, "dims": {n: items[n][2] for n in items}}


def map_header(b):
    lines = ["/* generated by app/gen_res.py from app/res/eo_*.h: where each array is in the resource region's payload. */",
             "#pragma once", "/* sizes copied from the source headers */"]
    lines += [f"#define {k} {v}" for k, v in sorted(b["defines"].items())]
    lines += [f"#define EO_DOG_POSES {b['dims']['DOG'][0]}", "/* where each array starts, in bytes from the payload's start (CAST, VAN, MEOWX, DOG and TEXT: a directory of compressed blocks, see gen_res.py) */"]
    lines += [f"#define EO_RES_OFF_{n} {o}u" for n, o in b["offsets"].items()]
    lines += [f"#define EO_RES_Z_{n} {b['sizes'][n]}u\n#define EO_RAW_{n} {b['raw_sizes'][n]}u" for n in STILLS]
    lines += ["/* the second art area (app/eo_more.h): each piece's place, its payload's length and CRC-32, and where each array starts in it */"]
    for n, m in b["more"].items():
        lines += [f"#define EO_MORE_{n} {m['at']:#x}u", f"#define EO_MORE_{n}_SECTORS {m['sectors']}u", f"#define EO_MORE_{n}_LEN {len(m['payload'])}u",
                  f"#define EO_MORE_{n}_CRC {zlib.crc32(m['payload']):#010x}u"]
        lines += [f"#define EO_MORE_OFF_{i} {o}u" for i, o in m["offsets"].items()]
    lines += [f"#define EO_RES_LEN {len(b['payload'])}u      /* the payload: the build checks it against the base tool's */", ""]
    return "\n".join(lines)


def more_header(b):
    """the second art area for the simulator"""
    out = ["/* generated by app/gen_res.py: the second art area's files, for the simulator (app/eo_more.h). Never in the FM-1's image. */", "#pragma once"]
    for n, m in b["more"].items():
        d = m["file"]
        rows = [",".join(map(str, d[i:i + 40])) for i in range(0, len(d), 40)]
        out.append(f"static const uint8_t EO_MORE_{n}_DATA[{len(d)}] = {{\n" + ",\n".join(rows) + "};")
    return "\n".join(out) + "\n"


def write_if_changed(path, data):
    old = path.read_bytes() if path.exists() else None
    if old != data:
        path.write_bytes(data)


def main(argv):
    if len(argv) != 2:
        print(__doc__)
        return 2
    out = Path(argv[1])
    out.mkdir(parents=True, exist_ok=True)
    try:
        b = build()
    except ResError as e:
        print(f"gen_res: {e}", file=sys.stderr)
        return 1
    write_if_changed(out / "eo_res.bin", b["payload"])
    write_if_changed(out / "eo_res_map.h", map_header(b).encode())
    for n, m in b["more"].items():
        write_if_changed(out / f"eo_more_{n.lower()}.bin", m["file"])
    write_if_changed(out / "eo_more_data.h", more_header(b).encode())
    gen_text.write(out, b["text"], write_if_changed)
    z_raw, z_now = sum(b["raw_sizes"][n] for n in ZITEMS + STILLS), sum(b["sizes"][n] for n in ZITEMS + STILLS)
    print(f"gen_res  {len(b['payload']):,} B of art and words for the resource region (the pictures: {z_raw:,} B packed to {z_now:,} B; the words: {b['raw_sizes']['TEXT'] + b['raw_sizes']['TEXTP']:,} B packed to {b['sizes']['TEXT'] + b['sizes']['TEXTP']:,} B)")
    print("gen_res  the second art area: " + ", ".join(f"{len(m['file']):,} of {m['sectors'] * SECTOR:,} B at {m['at']:#x}" for m in b["more"].values()))
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
