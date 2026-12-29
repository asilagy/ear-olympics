#!/usr/bin/env python3
# SPDX-License-Identifier: MPL-2.0
# Copyright (C) 2026 asilagy
"""The resource region's set-up, checked without a device (tests/run_tests.sh runs it after the host build):
  - the configuration the base needs is all there (fm1.toml backup, gen, resources; app.h APP_RES_BASE, APP_RES_SECTORS, the backup hooks)
  - the region's place in the flash obeys the base's rules (the same checks device/res.c and tools/build.py make on the device build)
  - the packer is steady (the same file every time), the file fits, and what it wrote to the build folder is what it builds
  - the packer refuses a broken header (a short array, a row table that does not fit) instead of packing it
  - the art and sound headers are not compiled into the app any more (that would put them back in the image)
Only the device can say that the flash really holds it: see docs/RESOURCE-REGION.md."""
import re
import shutil
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "tools"))
import budget                                    # noqa: E402  (also puts app/ on the path for gen_res)
import gen_res                                   # noqa: E402
sys.path.insert(0, str(ROOT / "base/tools"))
import fm1pkg_make                               # noqa: E402  (the base's own sum for the app slot)

fails = 0


def check(name, ok, why=""):
    global fails
    print(("  ok   " if ok else "  FAIL ") + name + ("" if ok else f": {why}"))
    fails += not ok


toml = (ROOT / "app/fm1.toml").read_text()
apph = (ROOT / "app/app.h").read_text()
appc = (ROOT / "app/app.c").read_text()

# 1. the configuration
check("fm1.toml: backup = true", re.search(r"^backup\s*=\s*true", toml, re.M), "the resource write is the restore's transfer")
check("fm1.toml: gen runs the packer", re.search(r'^gen\s*=\s*\[\s*"gen_res\.py \{gen\}"', toml, re.M))
check("fm1.toml: resources = the packed file", re.search(r'^resources\s*=\s*"\{gen\}/eo_res\.bin"', toml, re.M))
check("app.h: APP_RES_BASE and APP_RES_SECTORS", budget.RES_BASE is not None and budget.RES_SECTORS is not None)
for need in ("APP_BACKUP_OBJS", "APP_BACKUP_MAGIC", "APP_BACKUP_VERSION", "app_backup_playing", "app_backup_flush",
             "app_backup_hold", "app_backup_restored"):
    check(f"app.h: {need}", need in apph)
    if need.startswith("app_"):
        check(f"app.c defines {need}", re.search(rf"^\w[\w ]*\b{need}\(", appc, re.M))
check("the backup leaves out the panel's calibration", re.search(r"APP_BACKUP_OBJS\s*\{OBJ_SETTINGS\}", apph))

# 2. the region's place in the flash
check("the region sits in the data area, whole sectors, clear of the store, below the panel object",
      not budget.layout_errors(), "; ".join(budget.layout_errors()))
check("the region is 0xAE000..0xDBFFF", (budget.RES_LO, budget.RES_HI) == (0xAE000, 0xDC000), f"{budget.RES_LO:#x}..{budget.RES_HI:#x}")
check("the app's area ends exactly where the region starts (fm1.toml app_end, app.h APP_RES_BASE)", budget.APP_END == budget.RES_LO,
      f"{budget.APP_END:#x} and {budget.RES_LO:#x}")
check("the app slot is 692,156 bytes, as fm1-base works it out", budget.SLOT == fm1pkg_make.app_slot(budget.APP_END) == 692_156, str(budget.SLOT))
check("the saved settings and the panel calibration are where they were, above both areas", budget.store_map() == [0xFC000, 0xDC000],
      str([hex(v) for v in budget.store_map()]))
check("the panel object is at 0xDC000 and the region ends there", 0xDC000 in budget.store_map() and budget.RES_HI == 0xDC000)
check("the region holds 188,384 bytes after its header", budget.RES == 188_384, str(budget.RES))

# 3. the packer
a, b = gen_res.build(), gen_res.build()
check("the packer makes the same file every time", a["payload"] == b["payload"])
check("the payload fits the region", len(a["payload"]) <= budget.RES, f"{len(a['payload']):,} B of {budget.RES:,} B")
check("every array starts on a 4-byte boundary", all(o % 4 == 0 for o in a["offsets"].values()))
built = ROOT / "app/build/gen/eo_res.bin"
check("app/build/gen/eo_res.bin is what the packer builds now", built.exists() and built.read_bytes() == a["payload"],
      "run ./build.sh --host")
mapfile = ROOT / "app/build/gen/eo_res_map.h"
check("eo_res_map.h is what the packer writes now", mapfile.exists() and mapfile.read_text() == gen_res.map_header(a),
      "run ./build.sh --host")
check("the sizes (unpacked) are what the cast, title and dog should be",
      (a["raw_sizes"]["CAST"], a["raw_sizes"]["PRES_RLE"], a["raw_sizes"]["TITLE_RLE"], a["raw_sizes"]["DOG"]) ==
      (76032, 9196, 25042, 21952), str(a["raw_sizes"]))
check("the intro recording is gone (the theme is played from notes since 0.55.272)", "INTRO" not in a["raw_sizes"])
check("the sprites are stored compressed: each item is a directory and its streams, and smaller than the pictures",
      all(a["sizes"][n] < a["raw_sizes"][n] for n in gen_res.ZITEMS),
      str({n: (a["raw_sizes"][n], a["sizes"][n]) for n in gen_res.ZITEMS}))
import struct, zlib                               # noqa: E402,E401
for n, pics in (("CAST", 22), ("VAN", 7), ("MEOWX", 4), ("DOG", 7)):
    blob = a["payload"][a["offsets"][n]:a["offsets"][n] + a["sizes"][n]]
    st = struct.unpack("<%dI" % (pics + 1), blob[:(pics + 1) * 4])
    ok = st[0] == (pics + 1) * 4 and st[-1] == len(blob) and all(x <= y for x, y in zip(st, st[1:]))
    pic = (49 * 64) if n == "DOG" else 3456
    ok = ok and all(len(zlib.decompress(blob[st[i]:st[i + 1]], -15)) == pic for i in range(pics))
    check(f"{n}: {pics} pictures, a stream each, every one unpacks to {pic} bytes", ok)

for n in gen_res.STILLS:
    blob = a["payload"][a["offsets"][n]:a["offsets"][n] + a["sizes"][n]]
    raw = gen_res.read_item(*next(i for i in gen_res.ITEMS if i[0] == n))[0]
    check(f"{n}: one stream, that unpacks to the source's colour runs", zlib.decompress(blob, -15) == raw and a["raw_sizes"][n] == len(raw))
for runs, why in ((b"\1\2" * 5310, "too few dots"), (b"\1\xff" * 100 + b"\1\1" * 9060, "the painting would catch up")):
    try:
        gen_res.check_room(runs, 34560)
        check(f"a room that cannot be unrolled in place is refused ({why})", False, "it was packed")
    except gen_res.ResError:
        check(f"a room that cannot be unrolled in place is refused ({why})", True)

# the second art area (gen_res.py MORE, fm1.toml extras, app/eo_more.h)
extras = re.search(r"^extras\s*=\s*\[(.*?)\]", toml, re.M)
want = [f"{{gen}}/eo_more_{n.lower()}.bin@{m['at']:#x}" for n, m in a["more"].items()]
check("fm1.toml extras: the two pieces, where gen_res.py puts them", extras and [x.lower() for x in re.findall(r'"([^"]*)"', extras[1])] == [w.lower() for w in want], str(want))
for n, m in a["more"].items():
    end = m["at"] + m["sectors"] * 0x1000
    check(f"piece {n}: between the update's staging and the saves, clear of the Bluetooth calibration", 0xE5000 <= m["at"] and end <= 0xFC000 and (end <= 0xE7000 or m["at"] >= 0xEA000))
    check(f"piece {n}: fits", len(m["file"]) <= m["sectors"] * 0x1000, str(len(m["file"])))
    check(f"piece {n}: the base's package maker takes it", bool(fm1pkg_make.extra_region(m["file"], m["at"])))
    check(f"piece {n}: header", struct.unpack_from("<3I", m["file"]) == (gen_res.MORE_MAGIC, len(m["payload"]), zlib.crc32(m["payload"])) and
          struct.unpack_from("<I", m["file"], 28)[0] == zlib.crc32(m["file"][:28]))
    check(f"piece {n}: no update record's mark", all(m["file"][s + 0xF06:s + 0xF08] != b"AT" for s in range(0, len(m["file"]), 0x1000)))
    f = ROOT / f"app/build/gen/eo_more_{n.lower()}.bin"
    check(f"piece {n}: the built file is what the packer builds now", f.exists() and f.read_bytes() == m["file"], "run ./build.sh --host")
check("a story item is in the second area or the region, never both", not set(a["offsets"]) & gen_res.MORE_ITEMS and
      set(a["offsets"]) | gen_res.MORE_ITEMS >= {i[0] for i in gen_res.ITEMS})

# the games' words (gen_text.py): put back into the copies, they give the headers again
import gen_text                                  # noqa: E402
text = gen_text.build_all()
item = a["payload"][a["offsets"]["TEXT"]:a["offsets"]["TEXT"] + a["sizes"]["TEXT"]]
st = struct.unpack("<%dI" % (len(text["groups"]) + 1), item[:(len(text["groups"]) + 1) * 4])
check("the words in the payload, unpacked a game at a time, are the words in the headers",
      st[-1] == len(item) and [zlib.decompress(item[x:y], -15) for x, y in zip(st, st[1:])] == [b for _, b in text["groups"]])
check("the prologue's words are in the payload as they are",
      a["payload"][a["offsets"]["TEXTP"]:a["offsets"]["TEXTP"] + len(text["plain"])] == text["plain"])
check("the words are stored packed: under 60% of their size", a["sizes"]["TEXT"] < 0.6 * a["raw_sizes"]["TEXT"], f'{a["sizes"]["TEXT"]:,} of {a["raw_sizes"]["TEXT"]:,} B')
cap = gen_text.buffer_size(text["groups"])
check("the buffer holds the longest game's words", all(len(b) <= cap for _, b in text["groups"]) and cap % 8 == 0 and
      f"#define EO_TX_CAP {cap}u" in (ROOT / "app/build/gen/eo_text.h").read_text(), str(cap))
check("every game's words are asked for by its state and by the select (app.c)",
      all(len(re.findall(rf"\bEO_TXG_{n}\b", appc)) == 2 for n, _ in gen_text.GROUPS))
home = {f: b for (n, files), (_, b) in zip(gen_text.GROUPS, text["groups"]) for f in files}
for name, copy in text["copies"].items():
    blob, macro = (home[name], "EO_TX") if name in home else (text["plain"], "EO_TP")
    where = [int(x) for x in re.findall(macro + r"\((\d+)u\)", copy)]
    check(f"{name}: only its own kind of address", ("EO_TP(" if macro == "EO_TX" else "EO_TX(") not in copy)
    src = re.sub(r"/\*.*?\*/|//[^\n]*|^[ \t]*#[ \t]*include[^\n]*", " ", (ROOT / "app" / name).read_text(), flags=re.S | re.M)
    kept = "".join(re.findall(r'"((?:[^"\\\n]|\\.)*)"', re.sub(r"/\*.*?\*/|//[^\n]*|^[ \t]*#[^\n]*", " ", copy, flags=re.S | re.M)))
    written = b"".join(gen_text.literal(x, name) for x in re.findall(r'"((?:[^"\\\n]|\\.)*)"', src))
    packed = b"".join(blob[o:blob.index(b"\0", o)] for o in where)
    check(f"{name}: {len(where)} strings, each at the start of a line of the block, none lost ({len(kept)} bytes stay in the app)",
          all(o == 0 or blob[o - 1] == 0 for o in where) and len(packed) + len(gen_text.literal(kept, name)) == len(written))
    check(f"app.c takes {name} from text/, not the original", f'#include "{name}"' not in appc)
with tempfile.TemporaryDirectory() as d:
    p = Path(d) / "x.h"
    for body, what in (('int n = sizeof("abc");', "sizeof a string"), ('const char *s = "a\\qb";', "an unknown escape")):
        p.write_text(body)
        try:
            gen_text.build(["x.h"], Path(d))
            check(f"{what} is refused", False, "it was packed")
        except gen_text.TextError:
            check(f"{what} is refused", True)
    p.write_text('char b[4] = "abc"; const char *s = "one " /* x */\n "two\\"";')
    check("a char array keeps its string; pieces are joined", gen_text.build(["x.h"], Path(d))[0] == b'one two"\0')

# 4. the packer refuses broken headers
real = gen_res.RES
with tempfile.TemporaryDirectory() as d:
    tmp = Path(d)
    for f in real.glob("eo_*.h"):
        shutil.copy(f, tmp / f.name)
    gen_res.RES = tmp
    try:
        def broken(fname, old, new):
            p = tmp / fname
            text = p.read_text()
            p.write_text(text.replace(old, new, 1))
        # a palette with a colour missing
        broken("eo_title.h", "0x0000,0xEE10,0xFC63,", "0x0000,0xFC63,")
        try:
            gen_res.build()
            check("a palette with a colour missing is refused", False, "it was packed")
        except gen_res.ResError as e:
            check("a palette with a colour missing is refused", "EO_PRES_PAL" in str(e), str(e))
        shutil.copy(real / "eo_title.h", tmp / "eo_title.h")
        # a Dogtor row one pixel short
        broken("eo_dog.h", '"................................................"', '"..............................................."')
        try:
            gen_res.build()
            check("a Dogtor row one pixel short is refused", False, "it was packed")
        except gen_res.ResError as e:
            check("a Dogtor row one pixel short is refused", "wide" in str(e), str(e))
        shutil.copy(real / "eo_dog.h", tmp / "eo_dog.h")
        # a row table that no longer ends where its picture ends
        broken("eo_title.h", "9196};", "9194};")
        try:
            gen_res.build()
            check("a row table that does not fit its picture is refused", False, "it was packed")
        except gen_res.ResError as e:
            check("a row table that does not fit its picture is refused", "row table" in str(e), str(e))
        shutil.copy(real / "eo_title.h", tmp / "eo_title.h")
        check("the untouched copy still packs", gen_res.build()["payload"] == a["payload"])
    finally:
        gen_res.RES = real

# an update record's mark in a piece: everything moves on until there is none
probe = {i: (b"\0" * 4, 1, [1]) for i in gen_res.MORE_ITEMS}
probe["PL_F38"] = (b"\0" * (0xF06 - 32) + b"AT" + b"\0" * 2, 1, [1])
moved = gen_res.pack_more(probe)["A"]
check("a piece with the mark is moved on, and its map with it", moved["file"][0xF06:0xF08] != b"AT" and
      moved["payload"][moved["offsets"]["PL_F38"]:].startswith(probe["PL_F38"][0]))

# 5. the source headers stay out of the image
for h in ("eo_cast.h", "eo_title.h", "eo_dog.h", "eo_van.h"):
    check(f"app.c does not include {h} (it lives in app/res/ now)", f'"{h}"' not in appc and not (ROOT / "app" / h).exists())

print("RES SET-UP FAILED" if fails else "the resource region's set-up checks out (the flash itself: only on the device)")
sys.exit(1 if fails else 0)
