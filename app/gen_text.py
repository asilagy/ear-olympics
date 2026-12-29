#!/usr/bin/env python3
# SPDX-License-Identifier: MPL-2.0
# Copyright (C) 2026 asilagy
"""Move the games' words out of the app image, into the resource region beside the art (gen_res.py calls this on every build).

The game headers in GROUPS keep their words where they are written, as ordinary C strings. This makes a copy of each header in
{gen}/text/ in which every string is replaced by its place in its game's block of text, EO_TX(n), and app.c includes the copies. Each
game's block is packed on its own (raw DEFLATE, as the sprites are) into the TEXT item of eo_res.bin, and eo_tx_load (eo_res.h) unpacks
it into one shared buffer, eo_tx_ram, when the game is opened. Nothing has to be done for a new line: write it in the header as always,
and the next build packs it. A new game: add a line to GROUPS, include its headers in app.c as "text/NAME", and add its state and its
place on the select to eo_text_of_state and eo_text_of_sel in app.c.

EO_TX(n) is a plain constant address in the buffer, so tables of strings work as before, but it only holds that game's words while the
game is the one that was loaded: a game may not show another game's lines, and nothing outside a game may show its lines.

PLAIN is for words that cannot use the buffer: the prologue and the cutscenes borrow it while they play (eo_prologue.h, eo_cs.h). They are the TEXTP item, not packed,
and their strings become EO_TP(n): on the FM-1 the place in flash where the text is read directly; in the simulator a buffer that
eo_res_refresh fills from the region, or with # when the region is missing.

Left as they are: #include lines, a string that fills a char array (char x[] = "..."), and a _Static_assert's message. A sizeof of a string is refused."""
import re
from pathlib import Path

HERE = Path(__file__).resolve().parent
GROUPS = [                                       # (the name in EO_TXG_*, the game's headers)
    ("VAN", ["eo_interval.h", "eo_van_game.h", "eo_van_jam.h", "eo_van_hard.h"]),
    ("WN", ["eo_wn_game.h"]),
    ("CD", ["eo_cd_game.h", "eo_chorddet.h"]),
    ("TT", ["eo_tt_game.h"]),
    ("BS", ["eo_bs_game.h"]),
    ("TS", ["eo_ts_game.h"]),
    ("PP", ["eo_pp_chat.h", "eo_pp_ads.h"]),
    ("SR", ["eo_sr_game.h"]),
    ("TE", ["eo_te_game.h"]),
]
PLAIN = ["eo_prologue.h", "eo_prologue_scenes.h", "eo_prologue_play.h", "eo_cs.h", "eo_cs_places.h", "eo_cs_lines.h", "eo_cs_scenes.h", "eo_cs_sound.h", "eo_cs_play.h"]
ROOM = 33_536                                    # the buffer is never smaller than this (the prologue borrows it: eo_prologue.h); a game with more words makes it bigger
TOKEN = re.compile(r"""/\*.*?\*/|//[^\n]*|^[ \t]*\#[ \t]*include[^\n]*|'(?:[^'\\\n]|\\.)*'|"(?:[^"\\\n]|\\.)*\"""", re.S | re.M)
SPACE = re.compile(r"(?:\s|/\*.*?\*/|//[^\n]*)*", re.S)
ARRAY = re.compile(r"\bchar\s+\w+\s*(?:\[[^\]]*\]\s*)+(?:PLAT_POOL\s*)?=\s*(?:\{[^{};]*)?$")
ASSERT = re.compile(r"\b_Static_assert\s*\([^;]*$")
SIMPLE = {"n": 10, "t": 9, "r": 13, "0": 0, "a": 7, "b": 8, "f": 12, "v": 11, "\\": 92, '"': 34, "'": 39, "?": 63}


class TextError(Exception):
    pass


def literal(body, where):
    """the bytes of a C string between its quotes"""
    out, i = bytearray(), 0
    while i < len(body):
        if body[i] != "\\":
            out += body[i].encode("utf-8")
            i += 1
            continue
        m = re.match(r"\\x([0-9a-fA-F]+)|\\([0-7]{1,3})", body[i:])
        if m:
            v = int(m[1], 16) if m[1] else int(m[2], 8)
            if v > 255:
                raise TextError(f"{where}: the escape {m[0]} does not fit a byte")
            out.append(v)
            i += len(m[0])
        elif body[i + 1] in SIMPLE:
            out.append(SIMPLE[body[i + 1]])
            i += 2
        else:
            raise TextError(f"{where}: unknown escape \\{body[i + 1]}")
    if 0 in out:
        raise TextError(f"{where}: a 0 byte inside a string")
    return bytes(out)


def build(files, here=None, macro="EO_TX"):
    """-> (the block of text of these headers, {file name: its copy})"""
    blob, at, copies = bytearray(), {}, {}
    for name in files:
        src = ((here or HERE) / name).read_text(encoding="utf-8")
        out, i = [], 0
        while True:
            m = TOKEN.search(src, i)
            if not m:
                out.append(src[i:])
                break
            out.append(src[i:m.start()])
            i = m.end()
            if m[0][0] != '"':
                out.append(m[0])
                continue
            where = f"app/{name}:{src.count(chr(10), 0, m.start()) + 1}"
            before = re.sub(r"/\*.*?\*/", " ", src[max(0, m.start() - 400):m.start()], flags=re.S)
            if ARRAY.search(before) or ASSERT.search(before):
                out.append(m[0])
                continue
            if re.search(r"\bsizeof\s*\(?\s*$", before):
                raise TextError(f"{where}: sizeof a string (put it in a char array first)")
            data, lines = literal(m[0][1:-1], where), 0
            while True:                          # "one " "string" in pieces
                gap = SPACE.match(src, i)
                n = TOKEN.match(src, gap.end())
                if not n or n[0][0] != '"':
                    break
                data += literal(n[0][1:-1], where)
                lines += gap[0].count("\n")
                i = n.end()
            if data not in at:
                at[data] = len(blob)
                blob += data + b"\0"
            out.append(f"{macro}({at[data]}u)" + "\n" * lines)
        copies[name] = ('#include "eo_text.h"\n' f'#line 1 "app/{name}"\n' + "".join(out))
    return bytes(blob), copies


def build_all(here=None):
    """-> {"groups": [(name, its block)], "plain": the PLAIN headers' block, "copies": {file name: its copy}}"""
    groups, copies = [], {}
    for name, files in GROUPS:
        blob, c = build(files, here)
        groups.append((name, blob))
        copies.update(c)
    plain, c = build(PLAIN, here, "EO_TP")
    copies.update(c)
    return {"groups": groups, "plain": plain, "copies": copies}


def buffer_size(groups):
    """the size of the shared buffer: the longest game's words, or ROOM"""
    return max([ROOM] + [(len(b) + 7) // 8 * 8 for _, b in groups])


HEADER = """/* generated by app/gen_text.py: where the games' words are (the TEXT and TEXTP items of the resource region). */
#pragma once
enum {{ {names}, EO_TXG_N }};
#define EO_TXG_LENS {{ {lens} }}    /* each game's words, unpacked */
#define EO_TX_CAP {cap}u                       /* the buffer: one game's words at a time */
#define EO_TP_LEN {plain}u
#ifndef EO_TX_ONLY_LEN                           /* (a test that only wants the sizes) */
#include "plat.h"
static char eo_tx_ram[EO_TX_CAP] __attribute__((aligned(8))) PLAT_POOL;   /* filled by eo_tx_load (eo_res.h) when a game is opened */
#define EO_TX(o) ((const char *)(eo_tx_ram + (o)))
#ifdef PLAT_HOST
static char eo_tp_ram[EO_TP_LEN];                /* filled from the region by eo_res_refresh */
#define EO_TP(o) ((const char *)(eo_tp_ram + (o)))
#else
#include "app.h"
#include "eo_res_map.h"
#include "fm1_xip.h"                             /* the flash as the chip reads it; 32: the region's own header */
#define EO_TP(o) ((const char *)FM1_XIP(APP_RES_BASE + 32u + EO_RES_OFF_TEXTP + (o)))
#endif
#endif
"""


def write(gen, text, put):
    """the copies and their header into GEN/text (put(path, bytes) writes a file when it changed)"""
    d = Path(gen) / "text"
    d.mkdir(parents=True, exist_ok=True)
    groups, copies = text["groups"], text["copies"]
    put(Path(gen) / "eo_text.h", HEADER.format(names=", ".join("EO_TXG_" + n for n, _ in groups), lens=", ".join(f"{len(b)}u" for _, b in groups),
                                               cap=buffer_size(groups), plain=len(text["plain"])).encode())
    for name, copy in copies.items():
        put(d / name, copy.encode("utf-8"))
    for old in d.glob("*.h"):                    # a header that is no longer packed
        if old.name not in copies:
            old.unlink()
