#!/usr/bin/env python3
# SPDX-License-Identifier: MPL-2.0
# Copyright (C) 2026 asilagy
"""tools/size_report.py, tested on small firmware files this script builds by hand (so it needs no compiler and no JieLi
toolchain, and runs the same on a Mac). The files have known sections and symbols; the report must say exactly what is in them.

    python3 tests/size_report_test.py        (tests/run_tests.sh runs it)"""
import struct
import subprocess
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "tools"))
import size_report                                   # noqa: E402

FAILS = []


def check(what, ok, detail=""):
    print(f"  {'ok  ' if ok else 'FAIL'} {what}" + ("" if ok else f"  {detail}"))
    if not ok:
        FAILS.append(what)


def make_elf(is64, big_endian, symbols):
    """a minimal ELF: .text .ram_text .data .bss .pool, a symbol table, and one load segment per section that is stored.
    symbols: (name, kind, section index or 0xfff1 for absolute, value, size). Section order: 1 .text 2 .ram_text 3 .data 4 .bss
    5 .pool 6 .symtab 7 .strtab 8 .shstrtab."""
    e = ">" if big_endian else "<"
    names = [".text", ".ram_text", ".data", ".bss", ".pool", ".symtab", ".strtab", ".shstrtab"]
    shstr = b"\0" + b"".join(n.encode() + b"\0" for n in names)
    nameix, at = {}, 1
    for n in names:
        nameix[n] = at
        at += len(n) + 1
    strtab, symix = b"\0", {}
    for s in symbols:
        symix[s[0]] = len(strtab)
        strtab += s[0].encode() + b"\0"
    symw = 24 if is64 else 16
    symtab = b"\0" * symw
    for name, kind, shndx, value, size in symbols:
        info = (1 << 4) | kind                      # global
        symtab += (struct.pack(e + "IBBHQQ", symix[name], info, 0, shndx, value, size) if is64
                   else struct.pack(e + "IIIBBH", symix[name], value, size, info, 0, shndx))
    # section: name, type, flags, addr, size, stored bytes (None: nothing in the file)
    secs = [(".text", 1, 6, 0x02000120, 0x862BC, 0x862BC), (".ram_text", 1, 6, 0x01C00000, 0x47A0, 0x47A0),
            (".data", 1, 3, 0x01C08000, 0xCF4, 0xCF4), (".bss", 8, 3, 0x01C08D00, 0x16D7C, 0),
            (".pool", 8, 3, 0x01C20000, 0x51D9C, 0)]
    ehsize, phw, shw = (64, 56, 64) if is64 else (52, 32, 40)
    body = b""                                      # file contents after the headers; only the small tables are really stored
    blobs = {".symtab": symtab, ".strtab": strtab, ".shstrtab": shstr}
    phnum = 3                                       # .text at its address; .ram_text and .data stored after .text (their LMA)
    off = ehsize + phw * phnum
    offs = {}
    for n, blob in blobs.items():
        offs[n] = off + len(body)
        body += blob
    shoff = off + len(body)
    shoff += -shoff % 8
    body += b"\0" * (shoff - off - len(body))
    loads = [(0x02000120, 0x02000120, 0x862BC), (0x01C00000, 0x02000120 + 0x862BC, 0x47A0),
             (0x01C08000, 0x02000120 + 0x862BC + 0x47A0, 0xCF4)]
    ph = b""
    for vaddr, paddr, size in loads:
        ph += (struct.pack(e + "IIQQQQQQ", 1, 5, 0, vaddr, paddr, 0, size, 4) if is64
               else struct.pack(e + "IIIIIIII", 1, 0, vaddr, paddr, 0, size, 5, 4))
    sh = b"\0" * shw
    for n, typ, flags, addr, size, stored in secs:
        sh += (struct.pack(e + "IIQQQQIIQQ", nameix[n], typ, flags, addr, 0, size, 0, 0, 4, 0) if is64
               else struct.pack(e + "IIIIIIIIII", nameix[n], typ, flags, addr, 0, size, 0, 0, 4, 0))
    for n, typ, blob in ((".symtab", 2, symtab), (".strtab", 3, strtab), (".shstrtab", 3, shstr)):
        link = 7 if n == ".symtab" else 0
        sh += (struct.pack(e + "IIQQQQIIQQ", nameix[n], typ, 0, 0, offs[n], len(blob), link, 0, 1, symw if n == ".symtab" else 0)
               if is64 else struct.pack(e + "IIIIIIIIII", nameix[n], typ, 0, 0, offs[n], len(blob), link, 0, 1,
                                        symw if n == ".symtab" else 0))
    if is64:
        head = (b"\x7fELF" + bytes([2, 2 if big_endian else 1, 1]) + b"\0" * 9
                + struct.pack(e + "HHIQQQIHHHHHH", 2, 0xF3, 1, 0x02000120, ehsize, shoff, 0, ehsize, phw, phnum, shw, 9, 8))
    else:
        head = (b"\x7fELF" + bytes([1, 2 if big_endian else 1, 1]) + b"\0" * 9
                + struct.pack(e + "HHIIIIIHHHHHH", 2, 0x61, 1, 0x02000120, ehsize, shoff, 0, ehsize, phw, phnum, shw, 9, 8))
    return head + ph + body + sh


FUNC, OBJECT, NOTYPE = 2, 1, 0
SYMS = [
    ("van_tick", FUNC, 1, 0x02000200, 1000),             # Van
    ("van_answer.constprop.3", FUNC, 1, 0x02000600, 500),  # (the compiler's suffix is ignored)
    ("sim_band", FUNC, 1, 0x02000800, 700),              # Simoné
    ("FONT_M_DATA", OBJECT, 1, 0x02000A00, 2000),        # a font
    ("plat_battery", FUNC, 1, 0x02001200, 300),          # the platform
    ("mystery", FUNC, 1, 0x02001400, 100),               # no family: "other"
    ("alias_of_mystery", FUNC, 1, 0x02001400, 100),      # the same place and size: counted once
    ("memcpy", FUNC, 1, 0x02001500, 64),                 # the C library
    ("eo_audio_block", FUNC, 2, 0x01C00100, 400),        # RAM code: stored in the flash too
    ("eo_table", OBJECT, 3, 0x01C08010, 50),             # initialised data: stored in the flash too
    ("fb", OBJECT, 4, 0x01C08D10, 115200),               # .bss: not in the flash
    ("empty_label", NOTYPE, 1, 0x02001600, 0),           # size 0: ignored
    ("_data_start", NOTYPE, 0xFFF1, 0x01C08000, 0),
    ("_bss_end", NOTYPE, 0xFFF1, 0x01C08000 + 96880, 0),
    ("_pool_start", NOTYPE, 0xFFF1, 0x01C20000, 0),
    ("_pool_end", NOTYPE, 0xFFF1, 0x01C20000 + 335260, 0),
]
FLASH_SYMS = {"van": 1500, "sim": 700, "font": 2000, "plat": 300, "other": 100, "clib": 64, "eo": 450}
TOP = [
    "FLASH  image 560,128 B of the app slot's 581,564 B: 21,436 B left (96.3 % used)",
    "RAM    .data + .bss 96,880 B of 98,304 B: 1,424 B left",
    "POOL   335,260 B of 344,064 B: 8,804 B left (the build wants 8 KB spare)",
]


def families(report):
    """family label -> (bytes, symbols) from the FLASH BY FAMILY lines"""
    got = {}
    after = report.split("FLASH BY FAMILY")[1].split("BIGGEST")[0].splitlines()[1:]
    for ln in after:
        if ln.strip() and "symbols" in ln and not ln.strip().startswith("("):
            parts = ln.split()
            got[ln.split("symbols")[1].strip()] = (int(parts[0].replace(",", "")), int(parts[4]))
    return got


def main():
    with tempfile.TemporaryDirectory() as tmp:
        tmp = Path(tmp)
        for is64 in (False, True):
            for big in (False, True):
                kind = f"{'64' if is64 else '32'}-bit {'big' if big else 'little'}-endian"
                d = tmp / f"{int(is64)}{int(big)}"
                d.mkdir()
                elf = d / "earolympics.elf"
                elf.write_bytes(make_elf(is64, big, SYMS))
                (d / "sizes.json").write_text('{"flash": 560128, "ram": 96880, "pool": 335260, "ramtext": 18336, "app_slot": 581564}')
                rep = size_report.build_report(elf)
                lines = rep.splitlines()
                check(f"{kind}: the three top lines are exact", lines[2:5] == TOP, "\n".join(lines[2:5]))
                if not (is64 or big):
                    print(rep)
                check(f"{kind}: the sections are listed with their sizes",
                      any(l.split()[1:3] == [".text", "000862bc"] for l in lines) and
                      any(l.split()[1:3] == [".pool", "00051d9c"] for l in lines))
                ram_text = [l for l in lines if " .ram_text " in l][0].split()
                check(f"{kind}: RAM code is stored in the flash after .text (its LMA)",
                      ram_text[3] == f"{0x01C00000:016x}" and ram_text[4] == f"{0x02000120 + 0x862BC:016x}", " ".join(ram_text))
                fam = families(rep)
                check(f"{kind}: families add up, aliases and size-0 labels left out",
                      sum(b for b, _ in fam.values()) == sum(FLASH_SYMS.values()) and
                      fam.get("Name That Interval, Van (van_, int_)") == (1500, 2) and
                      fam.get("fonts") == (2000, 1) and fam.get("other") == (100, 1) and fam.get("C library") == (64, 1),
                      str(fam))
                check(f"{kind}: the unnamed part of the image is a row of its own",
                      f"{560128 - 5114:>11,} B" in rep and "not named by any symbol" in rep)
                check(f"{kind}: input, draw and main belong to the app core",
                      size_report.family("input").startswith("app core") and size_report.family("draw").startswith("app core")
                      and size_report.family("main").startswith("app core") and size_report.family("drawing_x") == "other")
                check(f"{kind}: .bss symbols are not counted as flash", "fb " not in rep.split("BIGGEST")[1])
        # no sizes.json: the image from the .bin next to it, the slot from the linker script, RAM and pool from the symbols
        d = tmp / "nosizes"
        d.mkdir()
        (d / "earolympics.elf").write_bytes(make_elf(False, False, SYMS))
        (d / "earolympics.bin").write_bytes(b"\xff" * 560128)
        check("without sizes.json: same three lines from the .bin, the script and the symbols",
              size_report.build_report(d / "earolympics.elf").splitlines()[2:5] == TOP)
        # a full pool and a full flash are flagged
        d = tmp / "full"
        d.mkdir()
        (d / "earolympics.elf").write_bytes(make_elf(False, False, SYMS))
        (d / "sizes.json").write_text('{"flash": 575000, "ram": 98400, "pool": 340000, "app_slot": 581564}')
        top = size_report.build_report(d / "earolympics.elf")
        check("a nearly full image, RAM and pool are flagged",
              "over 85% of the slot" in top and "OVER" in top and "LESS THAN THE SPARE" in top)
        # a file that is not an ELF, and a missing file, are told plainly (exit status 2), not a traceback
        bad = tmp / "bad.elf"
        bad.write_bytes(b"MZ not an elf")
        r = subprocess.run([sys.executable, str(ROOT / "tools/size_report.py"), "--elf", str(bad), "--no-write"],
                           capture_output=True, text=True)
        check("a file that is not an ELF: a plain message, exit 2", r.returncode == 2 and "cannot read" in r.stdout, r.stdout)
        r = subprocess.run([sys.executable, str(ROOT / "tools/size_report.py"), "--elf", str(tmp / "nothing.elf"), "--no-write"],
                           capture_output=True, text=True)
        check("no build yet: says to run ./build.sh, exit 2", r.returncode == 2 and "./build.sh" in r.stdout, r.stdout)
        # the host simulator's own file, when it is an ELF (Linux): the sections must match the system's objdump
        host = ROOT / "app/build/host/earolympics_host"
        if host.exists() and host.read_bytes()[:4] == b"\x7fELF":
            r = subprocess.run(["objdump", "-h", str(host)], capture_output=True, text=True)
            if r.returncode == 0:
                want = {}
                for ln in r.stdout.splitlines():
                    p = ln.split()
                    if len(p) >= 7 and p[0].isdigit():
                        want[p[1]] = int(p[2], 16)
                rep = size_report.build_report(host)
                got = {l.split()[1]: int(l.split()[2], 16) for l in rep.splitlines() if l[:3].strip().isdigit()}
                check("the host simulator's sections match objdump -h", all(got.get(k) == v for k, v in want.items()),
                      str({k: (v, got.get(k)) for k, v in want.items() if got.get(k) != v}))
    print("FAIL: " + ", ".join(FAILS) if FAILS else "all ok")
    return 1 if FAILS else 0


if __name__ == "__main__":
    sys.exit(main())
