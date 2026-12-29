#!/usr/bin/env python3
# SPDX-License-Identifier: MPL-2.0
# Copyright (C) 2026 asilagy
"""tools/install.py's second half against a pretend FM-1: a package is made here with the base's own tool, from the files gen_res.py wrote;
the pretend FM-1 asks for each part as app/eo_more.h and fm1-base's res.c do. (The update itself is fm1_install.py's, tested in fm1-base.)"""
import io
import struct
import sys
import zlib
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "tools"))
import install                                   # noqa: E402
import fm1pkg_make                               # noqa: E402  (install.py put base/tools on the path)
B, I = install.B, install.I
fails = 0


def check(name, ok, why=""):
    global fails
    print(("  ok   " if ok else "  FAIL ") + name + ("" if ok else f": {why}"))
    fails += not ok


GEN = ROOT / "app/build/gen"
art = (GEN / "eo_res.bin").read_bytes()
head = struct.pack("<3I16x", install.R.MAGIC, len(art), zlib.crc32(art))
region = head + struct.pack("<I", zlib.crc32(head)) + art
more = [(GEN / "eo_more_a.bin").read_bytes(), (GEN / "eo_more_b.bin").read_bytes()]
raw = fm1pkg_make.ufw(b"\1" * 0x5000, b"\2" * 512, "FM-1_2900", region, 0xAE000, [(more[0], 0xE5000), (more[1], 0xEA000)])


class Fm1:
    """answers an offer as the firmware does; holds: the parts it has already; refuse: part -> code; deaf: says nothing"""
    lost = False

    def __init__(self, holds=(), refuse=None, deaf=False):
        self.have, self.refuse, self.deaf, self.q, self.got, self.todo = set(holds), refuse or {}, deaf, [], {}, None
        self.asked = 0

    def drain(self):
        self.q.clear()

    def ask(self, addr, n):
        body = bytes([0, 0x59, 0x30, 8, 0, 0, 0]) + addr.to_bytes(4, "little") + n.to_bytes(3, "little")
        self.q.append(b"\xF0" + I.pack7(body + bytes([~sum(body[6:]) & 0xFF])) + b"\xF7")

    def send(self, pkt):
        u = I.unpack7(pkt[1:-1])
        if self.deaf:
            return True
        if u[2] == 0x30:                         # an answer
            if self.todo:
                part, n, crc, at = self.todo
                k = u[11] | u[12] << 8
                self.got[part] = self.got.get(part, b"") + bytes(u[14:14 + k])
                self.step(part, n, crc, at + k)
            return True
        nums = struct.unpack_from("<%dI" % (u[3] // 4), bytes(u), 6)
        part = "art" if u[2] == 0x44 else nums[0] if u[2] == 0x70 else None
        n, crc = nums[-2:]
        self.todo = None
        if part in self.refuse:
            self.ask(0xCF000000 | self.refuse[part], 8)
        elif part in self.have:
            self.ask(0xC0000000, 8)
        else:
            self.asked += 1
            self.step(part, n, crc, 0)
        return True

    def step(self, part, n, crc, at):
        if at < n:
            self.todo = (part, n, crc, at)
            self.ask(at, min(256 if part != "art" else 512, n - at))
        else:
            self.todo = None
            good = zlib.crc32(self.got[part]) == crc
            if good:
                self.have.add(part)
            self.ask(0xC0000000 if good else 0xCF000016, 8)

    def read(self, timeout):
        return self.q.pop(0) if self.q else None


def run(dev):
    out = io.StringIO()
    return install.check(dev, raw, out), out.getvalue()


check("the package's three parts are found, where they go", [(t, at, d[:len(w)] == w) for (t, at, d), w in zip(install.parts(raw), [region, *more])] ==
      [(101, 0xAE000, True), (102, 0xE5000, True), (102, 0xEA000, True)])
d = Fm1(holds=("art", 0, 1))
check("an FM-1 with everything is sent nothing", run(d)[0] == 0 and d.asked == 0)
d = Fm1()
check("one with nothing is sent it all, byte for byte", run(d)[0] == 0 and d.got == {"art": art, 0: more[0][32:], 1: more[1][32:]})
d = Fm1(holds=("art", 0))
check("one that lacks the story's big piece is sent just that", run(d)[0] == 0 and list(d.got) == [1])
lacks, text = run(Fm1(holds=("art",), refuse={0: 10, 1: 20}))
check("refusals are told in words, and counted", lacks == 2 and "press HOME" in text and "another version" in text, text)
B.DELAY["first"] = B.DELAY["idle"] = 0.0
lacks, text = run(Fm1(deaf=True))
check("an FM-1 that says nothing (an older version) is not taken for one that has it all", lacks == 3 and "NOT on the FM-1" in text, text)
bad = bytearray(raw)
bad[raw.index(more[1][40:80]) + 5] ^= 1
try:
    install.requests(bytes(bad))
    check("a damaged package is refused", False, "it was taken")
except install.R.ResError:
    check("a damaged package is refused", True)
sys.exit(1 if fails else 0)
