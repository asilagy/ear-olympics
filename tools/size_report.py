#!/usr/bin/env python3
# SPDX-License-Identifier: MPL-2.0
# Copyright (C) 2026 asilagy
"""Dev size report for Ear Olympics: how full the FM-1's flash and RAM are, and what is using the flash.

    python3 tools/size_report.py                  # after ./build.sh: reads app/build/earolympics.elf
    python3 tools/size_report.py --elf FILE.elf   # any ELF (the host test uses the host simulator's)

It reads the ELF file by itself (no objdump, no nm, no JieLi toolchain), so it runs anywhere Python does. The numbers at the
top (FLASH, RAM, POOL) are the ones the device build checks: the build's own app/build/sizes.json when it is there, and the
linker script's sizes (base/device/app.ld). The report is also saved to app/build/size_report.txt.

tools/budget.py is the other half: it counts the art and sound data and the plan. This one counts what the compiled firmware
holds. Exit status is 0 unless the ELF cannot be read (2)."""
import argparse
import json
import re
import struct
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
SLOT_DEFAULT = 0x8DFBC                       # the app slot (fm1-base device/app.ld), when neither sizes.json nor the script says
POOL_SPARE_DEFAULT = 8192                    # what the build insists on being left in the pool (build.py; fm1.toml pool_spare)
WATCH = 0.85                                 # the working rule (tools/budget.py): keep the image under 85% of the slot

SHF_ALLOC, SHF_EXEC = 2, 4
SHT_PROGBITS, SHT_SYMTAB, SHT_NOBITS = 1, 2, 8


class Elf:
    """just enough of an ELF file: its sections, its load segments and its symbols (32 or 64 bit, either byte order)"""

    def __init__(self, data):
        if data[:4] != b"\x7fELF":
            raise ValueError("not an ELF file")
        self.d = data
        self.is64 = data[4] == 2
        self.e = "<" if data[5] == 1 else ">"
        e = self.e
        if self.is64:
            phoff, shoff = struct.unpack_from(e + "QQ", data, 0x20)
            phentsize, phnum, shentsize, shnum, shstrndx = struct.unpack_from(e + "HHHHH", data, 0x36)
        else:
            phoff, shoff = struct.unpack_from(e + "II", data, 0x1C)
            phentsize, phnum, shentsize, shnum, shstrndx = struct.unpack_from(e + "HHHHH", data, 0x2A)
        self.sections = []
        for i in range(shnum):
            at = shoff + i * shentsize
            if self.is64:
                name, typ, flags, addr, off, size, link, info, align, ent = struct.unpack_from(e + "IIQQQQIIQQ", data, at)
            else:
                name, typ, flags, addr, off, size, link, info, align, ent = struct.unpack_from(e + "IIIIIIIIII", data, at)
            self.sections.append(dict(nameix=name, type=typ, flags=flags, addr=addr, off=off, size=size, link=link,
                                      align=align))
        strs = self.sections[shstrndx] if shnum else None
        for s in self.sections:
            s["name"] = self._cstr(strs["off"] + s["nameix"]) if strs else ""
        self.loads = []
        for i in range(phnum):
            at = phoff + i * phentsize
            if self.is64:
                typ, _fl, off, vaddr, paddr, filesz, memsz, _al = struct.unpack_from(e + "IIQQQQQQ", data, at)
            else:
                typ, off, vaddr, paddr, filesz, memsz, _fl, _al = struct.unpack_from(e + "IIIIIIII", data, at)
            if typ == 1:                                  # PT_LOAD
                self.loads.append((vaddr, paddr, memsz))

    def _cstr(self, off):
        end = self.d.index(b"\0", off)
        return self.d[off:end].decode("latin-1")

    def lma(self, sec):
        """where a section is stored in the file's image (its load address); the same as its address when it is not moved"""
        if not sec["flags"] & SHF_ALLOC:
            return 0
        for vaddr, paddr, memsz in self.loads:
            if vaddr <= sec["addr"] < vaddr + max(memsz, 1):
                return paddr + sec["addr"] - vaddr
        return sec["addr"]

    def symbols(self):
        """(name, value, size, kind, section index) for every symbol in the symbol table"""
        out = []
        e = self.e
        for s in self.sections:
            if s["type"] != SHT_SYMTAB:
                continue
            strtab = self.sections[s["link"]]
            width = 24 if self.is64 else 16
            for i in range(s["size"] // width):
                at = s["off"] + i * width
                if self.is64:
                    name, info, _other, shndx, value, size = struct.unpack_from(e + "IBBHQQ", self.d, at)
                else:
                    name, value, size, info, _other, shndx = struct.unpack_from(e + "IIIBBH", self.d, at)
                out.append((self._cstr(strtab["off"] + name), value, size, info & 15, shndx))
        return out


# Which family a symbol belongs to: the first rule that matches its name (the part before any ".123" the compiler adds).
# This is a first guess from the names in app/; "other" shows what the rules do not know yet, and BIGGEST SYMBOLS names the
# largest, so a rule can be added here when something big sits in "other".
FAMILIES = [
    ("Name That Interval, Van (van_, int_)", r"(van|int|vh)_"),
    ("Simoné Says (sim_, simon_, sk_)", r"(sim|simon|sk)_"),
    ("Copycat and Meow the cat (cc_, cat_, copycat_)", r"(cc|cat|copycat)_"),
    ("Dogtor (dogtor_, dt_, dog_)", r"(dogtor|dt|dog)_"),
    ("Pitch Please (pp_)", r"pp_"),
    ("fonts", r"font_"),
    ("look screens (look_)", r"look_"),
    ("intro movie (mv_, movie_)", r"(mv|movie)_"),
    ("drawing and sprites (cv_, text_, spr_, art_, cast_, draw_)", r"(cv|text|spr|art|cast|draw|wrap|png|himg)_"),
    ("menus, settings, help (sel_, key_, vol_, ann_, store_)", r"(sel|key|vol|ann|controls|settings|set|store|btn|port|enc|note)_"),
    ("app core and sound (app_, eo_, input, draw, main)", r"((app|eo)_|(input|draw|main)$)"),
    ("platform: base, USB, Bluetooth, audio (plat_, fm1_, usb_...)",
     r"(plat|fm1b?|usbh?|ble|bt|bta|hal|boot|crash|sys|sfc|flash|midi|ota|rfm1|dsp|audio|timer|irq|uart|lcd|disp|batt\w*)_"),
]
C_LIB = re.compile(r"(mem(cpy|set|move|cmp)|str(len|cmp|cpy|ncmp)|__\w+|abs|div|mod)$")
FAMILY_RX = [(label, re.compile(rx, re.I)) for label, rx in FAMILIES]


def family(name):
    base = name.split(".")[0]
    if C_LIB.match(base):
        return "C library"
    for label, rx in FAMILY_RX:
        # a family's prefix at the start of the name; the "cat" rule alone also takes a bare EO_CAT-style table
        if rx.match(base) or (label.startswith("Copycat") and base.upper().startswith(("COPYCAT", "EO_CAT"))):
            return label
    return "other"


def ld_memory(path):
    """the linker script's MEMORY regions: name -> (origin, length)"""
    text = re.sub(r"/\*.*?\*/", "", path.read_text(), flags=re.S)
    body = re.search(r"MEMORY\s*\{(.*?)\}", text, re.S)
    mem = {}
    for m in re.finditer(r"(\w+)\s*\([rwx]+\)\s*:\s*ORIGIN\s*=\s*(0[xX][0-9A-Fa-f]+)\s*,\s*LENGTH\s*=\s*(0[xX][0-9A-Fa-f]+|\d+)\s*([KkMm]?)",
                         body.group(1) if body else ""):
        n = int(m.group(3), 0) * {"": 1, "k": 1024, "m": 1 << 20}[m.group(4).lower()]
        mem[m.group(1)] = (int(m.group(2), 16), n)
    return text, mem


def toml_value(name, default=None):
    m = re.search(rf'^\s*{name}\s*=\s*"?([\w.]+)"?', (ROOT / "app/fm1.toml").read_text(), re.M)
    return m.group(1) if m else default


def version():
    m = re.search(r'#\s*define\s+EO_VERSION\s+"([^"]+)"', (ROOT / "app/app.h").read_text())
    return m.group(1) if m else "?"


def kb_or_b(n):
    return f"{n // 1024} KB" if n % 1024 == 0 else f"{n:,} B"


def build_report(elf_path):
    """the report text for the ELF at elf_path"""
    elf = Elf(Path(elf_path).read_bytes())
    syms = elf.symbols()
    where = {n: v for n, v, _s, _k, _x in syms if n}
    out = [f"EAR OLYMPICS dev size report (version {version()})", ""]

    # --- the top: flash, RAM and pool against what the linker script and the build allow
    sizes_file = Path(elf_path).with_name("sizes.json")
    sizes = json.loads(sizes_file.read_text()) if sizes_file.exists() else {}
    packed = toml_value("ram_layout", "fixed") == "packed"
    ld_text, mem = ld_memory(ROOT / "base/device" / ("app_packed.ld" if packed else "app.ld"))
    slot = sizes.get("app_slot")
    if not slot:
        m = re.search(r"_app_xip_end\s*=\s*ORIGIN\(XIP\)\s*\+\s*(0[xX][0-9A-Fa-f]+)", ld_text)
        slot = int(m.group(1), 16) if m else SLOT_DEFAULT
    image = sizes.get("flash")
    if image is None:
        b = Path(elf_path).with_suffix(".bin")
        image = b.stat().st_size if b.exists() else None
    spare = int(toml_value("pool_spare", POOL_SPARE_DEFAULT))
    warns = []
    if "_bss_end" in where and "_data_start" in where:
        ram = sizes.get("ram", where["_bss_end"] - where["_data_start"])
        pool = sizes.get("pool", where.get("_pool_end", 0) - where.get("_pool_start", 0))
        if image is not None:
            left = slot - image
            out.append(f"FLASH  image {image:,} B of the app slot's {slot:,} B: {left:,} B left ({image * 100 / slot:.1f} % used)")
            if image > slot * WATCH:
                warns.append("the image is over 85% of the slot: stop adding data until something is packed or cut")
        else:
            out.append("FLASH  image size unknown (no sizes.json or .bin next to the ELF)")
        if packed and "SRAM" in mem:
            org, size = mem["SRAM"]
            used = where["_pool_end"] - org
            out.append(f"SRAM   {used:,} B of {size:,} B: {size - used:,} B left (the build wants {kb_or_b(spare)} spare)")
            if size - used < spare:
                warns.append("the SRAM left is less than the spare the build insists on")
            out.append(f"       RAM code {sizes.get('ramtext', 0):,} B, .data + .bss {ram:,} B, pool {pool:,} B")
        else:
            ram_max, pool_max = mem.get("RAM", (0, 0))[1], mem.get("POOL", (0, 0))[1]
            out.append(f"RAM    .data + .bss {ram:,} B of {ram_max:,} B: {ram_max - ram:,} B left")
            out.append(f"POOL   {pool:,} B of {pool_max:,} B: {pool_max - pool:,} B left (the build wants {kb_or_b(spare)} spare)")
            if ram > ram_max:
                warns.append("RAM is OVER: .data + .bss do not fit")
            if pool_max - pool < spare:
                warns.append("the pool left is LESS THAN THE SPARE the build insists on")

    else:
        out.append("FLASH / RAM / POOL: only a device build has them (./build.sh); this ELF is not one")
    out += [f"  <-- {w}" for w in warns]

    # --- the sections
    out += ["", "SECTIONS (index, name, size, address VMA, where it is stored LMA, what it holds)"]
    wide = max([len(s["name"]) for s in elf.sections] + [12]) + 1
    for i, s in enumerate(elf.sections):
        if i == 0 or not s["name"]:
            continue
        kind = ""
        if s["flags"] & SHF_ALLOC:
            kind = "BSS" if s["type"] == SHT_NOBITS else ("TEXT DATA" if s["flags"] & SHF_EXEC else "DATA")
        out.append(f"{i:3} {s['name']:<{wide}}{s['size']:08x} {s['addr']:016x} {elf.lma(s):016x} {kind}".rstrip())

    # --- the flash, by family: the symbols that are stored in the image (code, constants, and the load copies of RAM code and data)
    seen, rows = set(), []
    for name, value, size, kind, shndx in sorted(syms, key=lambda t: (t[1], t[0])):
        if not name or size == 0 or kind in (3, 4, 6) or shndx == 0 or shndx >= 0xFF00 or shndx >= len(elf.sections):
            continue
        sec = elf.sections[shndx]
        if not sec["flags"] & SHF_ALLOC or sec["type"] != SHT_PROGBITS or (shndx, value, size) in seen:
            continue
        seen.add((shndx, value, size))
        rows.append((name, size, family(name)))
    total = sum(r[1] for r in rows)
    fam = {}
    for _n, size, f in rows:
        b, c = fam.get(f, (0, 0))
        fam[f] = (b + size, c + 1)
    out += ["", f"FLASH BY FAMILY (code and constants; symbols' sizes: {total:,} B in all"
                + (f"; the image is {image:,} B)" if image is not None else ")")]
    GAP = "not named by any symbol (mostly text strings, some padding)"
    if image is not None and image > total:
        fam[GAP] = (image - total, 0)                 # the image holds more than the named symbols add up to
    base = image if image is not None and image > total else max(total, 1)
    for f, (b, c) in sorted(fam.items(), key=lambda kv: -kv[1][0]):
        out.append(f"{b:>11,} B {b * 100 / base:>6.1f} % {c:>6} symbols  {f}" if c else
                   f"{b:>11,} B {b * 100 / base:>6.1f} %           {f}")
    out.append("            (small functions are folded into app_render and app_frame, so a game can look smaller than it is)")

    # --- the biggest single things (so "other" can be told what it is)
    out += ["", "BIGGEST SYMBOLS IN THE FLASH"]
    for name, size, f in sorted(rows, key=lambda r: (-r[1], r[0]))[:12]:
        out.append(f"{size:>11,} B  {name:<28} {f}")
    return "\n".join(out) + "\n"


def main():
    ap = argparse.ArgumentParser(description="Ear Olympics dev size report")
    name = (toml_value("name", "EarOlympics") or "EarOlympics").lower()
    ap.add_argument("--elf", default=str(ROOT / "app/build" / f"{name}.elf"), help="the ELF to read (default: the device build's)")
    ap.add_argument("--no-write", action="store_true", help="print only; do not save app/build/size_report.txt")
    args = ap.parse_args()
    if not Path(args.elf).exists():
        print(f"size_report: no {args.elf}. Build first with ./build.sh (the device build leaves the ELF there).")
        return 2
    try:
        text = build_report(args.elf)
    except (ValueError, struct.error, IndexError) as e:
        print(f"size_report: cannot read {args.elf}: {e}")
        return 2
    print(text, end="")
    if not args.no_write:
        dest = ROOT / "app/build/size_report.txt"
        dest.parent.mkdir(parents=True, exist_ok=True)
        dest.write_text(text)
        print(f"\n(saved to {dest.relative_to(ROOT)})")
    return 0


if __name__ == "__main__":
    sys.exit(main())
