#!/usr/bin/env python3
# SPDX-License-Identifier: MPL-2.0
# Copyright (C) 2026 asilagy
"""app/size_fns.py on a small made-up program, in the compiler's own words: what is made small, and what must not be."""
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "app"))
import size_fns                                  # noqa: E402

fails = 0


def check(name, ok):
    global fails
    print(("  ok   " if ok else "  FAIL ") + name)
    fails += not ok


def fn(name, calls="", attr=0, more=""):
    return f"define internal void @{name}(i32 %x) #{attr}{more} {{\nentry:\n" + "".join(f"  call void @{c}(i32 1)\n" for c in calls.split()) + "  ret void\n}\n"


IR = (fn("app_render", "voice cold_shared") + fn("app_tick", "seq") + fn("voice", "deep") + fn("deep") + fn("seq") + fn("cold_shared") +
      "define internal void @hands_over(i32 %x) #0 {\n  store void (i32)* @job, void (i32)** @slot\n  ret void\n}\n" +
      fn("job") + fn("app_frame", "draw spr_paint cold_shared") + fn("draw", "menu") + fn("menu") + fn("spr_paint", "a_px") + fn("a_px") +
      fn("cs_frame", "cs_help") + fn("cs_help") + fn("pl_frame") + fn("fm1_main", "app_frame") + fn("in_ram", more=' section ".app_ram"') +
      fn("left", attr=1) + fn("twin.12") +
      '\nattributes #0 = { nounwind optsize "frame"="all" }\nattributes #1 = { noinline optnone }\n').replace('@voice(i32 %x) #0 {\nentry:\n', '@voice(i32 %x) #0 {\nentry:\n  call void @hands_over(i32 1)\n')
OURS = {n.split(".")[0] for n in size_fns.functions(IR)} - {"fm1_main"}
out, small, n = size_fns.run(IR, OURS)
groups = {int(a): b for a, b in size_fns.GROUP.findall(out)}
is_small = {m[1]: "minsize" in groups[int(re.search(r" #(\d+)", m[0])[1])] for m in size_fns.HEAD.finditer(out)}
got = {k for k, v in is_small.items() if v}
check("the screens, the menus and a compiler's own copy of a function are made small", got == {"app_frame", "draw", "menu", "twin.12"} and small == 4)
check("the sound and all it reaches is not: calls, calls' calls, a pointer handed over", not got & {"app_render", "app_tick", "voice", "deep", "seq", "hands_over", "job"})
check("nor what the sound and a screen share", "cold_shared" not in got)
check("nor the pixel loops, the films, the platform, code in RAM, or what is marked optnone", not got & {"spr_paint", "a_px", "cs_frame", "cs_help", "pl_frame", "fm1_main", "in_ram", "left"})
check("the small ones keep every other mark they had", all(g.replace("minsize ", "", 1).split() == groups[0].split() for i, g in groups.items() if i > 1))
check("not one instruction changes", re.sub(r" #\d+", "", re.sub(r"^attributes .*\n", "", out, flags=re.M)).strip() == re.sub(r" #\d+", "", re.sub(r"^attributes .*\n", "", IR, flags=re.M)).strip())
try:
    size_fns.run(IR.replace("@app_tick(", "@app_tock("), OURS)
    check("a program whose sound it cannot find is refused", False)
except size_fns.PassError:
    check("a program whose sound it cannot find is refused", True)
own = size_fns.own_names(ROOT / "app")
check("it knows our own functions from the platform's", {"app_render", "app_tick", "app_frame", "sel_scene", "van_room", "eo_inflate", "cs_enter", "pl_enter", "input"} <= own and not own & {"plat_data", "ota_read", "lcd_blit"})
check("fm1.toml uses it", re.search(r'^ir_pass\s*=\s*"size_fns\.py"', (ROOT / "app/fm1.toml").read_text(), re.M))
sys.exit(1 if fails else 0)
