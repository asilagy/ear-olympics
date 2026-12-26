#!/usr/bin/env python3
# SPDX-License-Identifier: MPL-2.0
"""Build the browser emulator and the site around it, without any firmware package: app/build/site.

  tools/emulator_site.py [VERSION]        (default: app/app.h's EO_VERSION; needs Emscripten's emcc, not Docker)

fm1-base's release build takes at most two digits per version part, because they go into the FM-1's package identity.
The emulator has no such identity, so this sets the version directly and any EO_VERSION works. tools/publish_emulator.sh
runs this and pushes the result."""
import re
import shutil
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
APP, BASE = ROOT / "app", ROOT / "base"
sys.path.insert(0, str(BASE / "tools"))
import build  # noqa: E402
import make_site  # noqa: E402

CLOSED = """<!doctype html>
<html lang="en"><head><meta charset="utf-8"><meta name="viewport" content="width=device-width, initial-scale=1">
<title>Install: not open yet</title>
<style>body{font:17px/1.6 system-ui,sans-serif;max-width:40rem;margin:3rem auto;padding:0 1rem;color:#1e2b5a;background:#fbf8f1}a{color:#c23a22}</style>
</head><body>
<h1>Installing isn't open yet</h1>
<p>Ear Olympics is still being tested on real FM-1s, so the installer is closed for now. You can play it in your
browser instead.</p>
<p><a href="../emu/">Try it in the browser</a> &middot; <a href="../">Back to the front page</a></p>
</body></html>
"""


def main():
    version = sys.argv[1] if len(sys.argv) > 1 else \
        re.search(r'#define EO_VERSION "([^"]+)"', (APP / "app.h").read_text(encoding="utf-8"))[1]
    shutil.rmtree(APP / "build" / "emu", ignore_errors=True)        # nothing left from an older emulator
    build.VERSION = version
    sys.argv = ["build.py", str(APP), "--web"]
    build.main()

    conf, out = build.read_conf(APP / "fm1.toml"), APP / "build" / "site"
    shutil.rmtree(out, ignore_errors=True)
    (out / "install").mkdir(parents=True)
    (out / "install" / "index.html").write_text(CLOSED, encoding="utf-8")
    # the front page is written by hand (app/site/index.html, with its clips, pictures and lettering); landing.md is the
    # older text, which fm1-base's own site builder still reads
    front = (APP / "site" / "index.html").read_text(encoding="utf-8").replace("{{VERSION}}", version)
    (out / "index.html").write_text(front, encoding="utf-8")
    shutil.copytree(APP / "site" / "img", out / "img")
    shutil.copytree(APP / "site" / "clips", out / "clips")
    (out / "manual").mkdir()
    make_site.page(APP / "docs" / "MANUAL.md", out / "manual" / "index.html", conf, False)
    shutil.copytree(APP / "docs" / "img", out / "manual" / "img")
    shutil.copytree(APP / "build" / "emu", out / "emu", ignore=shutil.ignore_patterns("o2", "web"))
    shutil.copytree(BASE / "web" / "fonts", out / "fonts")
    shutil.copytree(APP / "site" / "fonts", out / "fonts", dirs_exist_ok=True)
    if (APP / "web" / "words").is_dir():
        shutil.copytree(APP / "web" / "words", out / "words")
    for p, html in make_site.tool_pages(APP, conf).items():
        (out / p).parent.mkdir(parents=True, exist_ok=True)
        (out / p).write_text(html, encoding="utf-8")
    (out / ".nojekyll").write_text("")
    print(f"site     {out}  (emulator only, {version})")


if __name__ == "__main__":
    main()
