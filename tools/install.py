#!/usr/bin/env python3
# SPDX-License-Identifier: MPL-2.0
# Copyright (C) 2026 asilagy
"""Install Ear Olympics on the connected FM-1, and make sure its art and its story arrived.

    base/.venv/bin/python tools/install.py [PACKAGE.fwsc] [--check] [--yes] [--port NAME]

PACKAGE: app/build/earolympics.fwsc when left out (what ./build.sh made). It holds everything: the game, the art and words, the story.
It does what base/tools/fm1_install.py does, then asks the FM-1 about each part outside the game itself (the art and words; the
story's two pieces). The FM-1 answers at once for a part it holds, and is sent one it lacks. --check: only that second half, for an FM-1
that runs this package already (its screen says ART NOT INSTALLED or STORY NOT INSTALLED)."""
import argparse
import struct
import sys
import time
import zlib
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "base/tools"))
import fm1_backup as B                           # noqa: E402
import fm1_install as I                          # noqa: E402
import fm1_resources as R                        # noqa: E402
from fm1pkg_make import enc                      # noqa: E402

RES_TYPE, XRES_TYPE, AT = 101, 102, 0x14         # the package's entries for data outside the app (fm1pkg_make.py)
MORE_CMD, MORE_MAGIC, HEAD = 0x70, 0x31534F45, 32    # app/eo_more.h
ERRORS = {**R.ERRORS, 10: "a game is playing: press HOME to stop it, then run this again with --check",
          20: "the FM-1 runs another version than this package", 24: "another firmware's saves are where the story goes; nothing was changed there"}


def parts(raw):
    """what a package holds outside the app -> [(type, flash address, bytes)] in its order"""
    img = I.logical_image(raw)
    head = bytearray(img[:0x40])
    enc(head, 0, 0x40)
    out = []
    for i in range(struct.unpack_from("<H", head, 8)[0]):
        e = bytearray(img[0x40 + i * 0x50:0x90 + i * 0x50])
        enc(e, 0, 0x50)
        kind, off, n = struct.unpack_from("<H", e)[0], *struct.unpack_from("<2I", e, 8)
        if kind in (RES_TYPE, XRES_TYPE):
            out.append((kind, struct.unpack_from("<I", e, AT)[0], bytes(img[off:off + n])))
    return out


def requests(raw):
    """-> [(name, the frame that offers it, the payload)] for each part"""
    out, piece = [], 0
    for kind, at, data in parts(raw):
        if kind == RES_TYPE:
            payload, crc = R.payload_of(data)
            out.append(("the art and words", B.frame(R.RES_REQ, struct.pack("<2I", len(payload), crc)), payload))
            continue
        magic, n, crc = struct.unpack_from("<3I", data)
        payload = data[HEAD:HEAD + n]
        if magic != MORE_MAGIC or len(payload) != n or zlib.crc32(payload) != crc:
            raise R.ResError(f"the package's part for {at:#x} is damaged")
        out.append((f"the story, part {piece + 1}", B.frame(MORE_CMD, struct.pack("<3I", piece, n, crc)), payload))
        piece += 1
    return out


def check(link, raw, out=sys.stdout):
    """offer the FM-1 every part -> how many it still lacks"""
    lacks = 0
    for name, ask, payload in requests(raw):
        link.drain()
        link.send(ask)
        try:
            code = B.serve(link, payload, out)
            why = ERRORS.get(code, f"code {code}")
        except I.InstallError as e:
            code, why = 1, str(e)
        print(f"\r{name}: " + ("on the FM-1" if not code else f"NOT on the FM-1 ({why})") + "\033[K", file=out, flush=True)
        lacks += bool(code)
    return lacks


def find(backend, port):
    for _ in range(20):                          # (it may still be starting)
        try:
            return B.find(backend, port)
        except I.InstallError:
            time.sleep(0.5)
    return None


def main(argv=None, backend=None, out=sys.stdout):
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("package", nargs="?", default=str(ROOT / "app/build/earolympics.fwsc"))
    ap.add_argument("--check", action="store_true", help="do not install: only send what the FM-1 lacks")
    ap.add_argument("--yes", action="store_true", help="do not ask first")
    ap.add_argument("--port", metavar="NAME", help="MIDI port to use (part of its name)")
    a = ap.parse_args(argv)
    try:
        raw = Path(a.package).read_bytes()
        requests(raw)                            # (a damaged one is refused before anything starts)
    except OSError as e:
        print(f"cannot read {a.package}: {e.strerror}" + ("" if Path(a.package).exists() else " (did ./build.sh finish?)"), file=sys.stderr)
        return 2
    except (R.ResError, struct.error) as e:
        print(f"{a.package}: {e}", file=sys.stderr)
        return 2
    if backend is None:
        try:
            backend = I.MidoBackend()
        except ImportError:
            print("needs mido and python-rtmidi: cd base && .toolchain/uv/uv sync --frozen --group device", file=sys.stderr)
            return 2
    if not a.check:
        rc = I.main([a.package, "--no-resources"] + ["--yes"] * a.yes + ["--classic"] * I.is_alsa() + (["--port", a.port] if a.port else []), backend=backend, out=out)
        if rc:
            return rc
    print("checking that everything arrived ...", file=out, flush=True)
    dev = find(backend, a.port)
    if not dev:
        print("the FM-1 did not answer. Switch it off and on, then run this again with --check", file=sys.stderr)
        return 3
    try:
        lacks = check(dev.link, raw, out)
    finally:
        dev.link.close()
    print("all there" if not lacks else "something is missing: run this again with --check", file=out)
    return 1 if lacks else 0


if __name__ == "__main__":
    sys.exit(main())
