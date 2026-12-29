#!/usr/bin/env python3
# SPDX-License-Identifier: MPL-2.0
# Copyright (C) 2026 asilagy
"""Make the games' screens small, and leave everything that must be quick as it was (fm1.toml ir_pass).

    size_fns.py IN.ll OUT.ll [UNIT]      (the device build runs this between the two halves of the compiler)

The compiler's -Os still copies small functions into the places that call them. Most of our code is screens, menus and rules, which run
a few dozen times a second at most: there the copies only cost flash. This pass marks those functions `minsize` (the compiler's own word for
"as small as you can"). It changes no source and no meaning: only how the same code is laid out.

What is NOT touched:
  - the sound: app_render and app_tick, and every function they can reach (called, or handed over as a pointer: the second core's jobs too)
  - the prologue and the cutscenes (pl_*, cs_*): they were made quick by hand and carry their own marks
  - the loops that run once a pixel or once a byte (QUICK, below), and whatever those reach
  - the platform (fm1-base, the chip's drivers: every function app/ does not define), code that runs from RAM (it has a section), and functions marked optnone

If it cannot find app_render and app_tick it stops the build: better no build than a slow sound."""
import re
import sys

ROOTS = ("app_render", "app_tick")
# once a pixel, or once a byte: the picture and text painters and the unpacker (app.c, eo_inflate.h)
QUICK = re.compile(r"^(spr_|look_px|look_rle|cv_|mrect|mtext|mdisc|mell|eo_inf|eo_pic$)|_px$")
OWN = re.compile(r"^(pl_|cs_)")                  # their own marks
DEFINE = re.compile(r'^define [^\n]*?@("[^"]+"|[\w.$]+)\((?:.*?)^\}', re.M | re.S)
HEAD = re.compile(r'^define [^\n]*?@("[^"]+"|[\w.$]+)\([^\n]*$', re.M)
GROUP = re.compile(r"^attributes #(\d+) = \{(.*)\}$", re.M)


class PassError(Exception):
    pass


def functions(ir):
    """name -> its whole definition"""
    return {m[1].strip('"'): m[0] for m in DEFINE.finditer(ir)}


def reach(fns, roots):
    """every function that roots can get to: called, or named (a pointer handed to the second core)"""
    seen, todo = set(), [r for r in roots if r in fns]
    while todo:
        f = todo.pop()
        if f in seen:
            continue
        seen.add(f)
        todo += [r for r in re.findall(r"@([\w.$]+)", fns[f]) if r in fns and r not in seen]
    return seen


def kept(fns, ours):
    """the functions left as they are. ours: the names the app's own sources define"""
    missing = [r for r in ROOTS if r not in fns]
    if missing:
        raise PassError("no " + " or ".join(missing) + " in this unit: which functions make the sound cannot be told")
    plain = {n.split(".")[0] for n in ours}
    keep = {f for f in fns if f.split(".")[0] not in plain or OWN.match(f) or 'section "' in fns[f].split("\n", 1)[0]}
    # what they reach is kept only from the sound and the painters: the platform calls app_frame, which is the screens
    return keep | reach(fns, ROOTS) | reach(fns, [f for f in fns if QUICK.match(f)])


def run(ir, ours):
    """-> (the new IR, how many functions were made small, how many there are)"""
    fns = functions(ir)
    keep = kept(fns, ours)
    groups = {int(n): body for n, body in GROUP.findall(ir)}
    fresh, small = {}, 0

    def mark(m):
        nonlocal small
        name, line = m[1].strip('"'), m[0]
        a = re.search(r" #(\d+)(?= |$)", line)
        if name in keep or not a or int(a[1]) not in groups:
            return line
        body = groups[int(a[1])]
        if re.search(r"\b(optnone|minsize)\b", body):
            return line
        g = fresh.setdefault(int(a[1]), max(groups) + 1 + len(fresh))
        small += 1
        return f"{line[:a.start()]} #{g}{line[a.end():]}"

    out = HEAD.sub(mark, ir)
    if fresh:
        out = out.rstrip("\n") + "\n" + "".join(f"attributes #{new} = {{ minsize {groups[old].strip()} }}\n" for old, new in fresh.items())
    return out, small, len(fns)


def own_names(app):
    """every function name the app's sources could define (a word before a bracket at the start of a line's declaration)"""
    names = set()
    for p in [*app.glob("*.c"), *app.glob("*.h")]:
        names |= set(re.findall(r"^[A-Za-z_][^\n;={}]*?\b(\w+)\([^\n]*$", p.read_text(), re.M))
    return names


def main(argv):
    from pathlib import Path
    if len(argv) not in (3, 4):
        print(__doc__)
        return 2
    try:
        out, small, n = run(Path(argv[1]).read_text(), own_names(Path(__file__).resolve().parent))
    except PassError as e:
        print(f"size_fns: {e}", file=sys.stderr)
        return 1
    Path(argv[2]).write_text(out)
    print(f"size_fns {small} of {n} functions made small (the sound, the cutscenes, the pixel loops and the platform left as they were)")
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
