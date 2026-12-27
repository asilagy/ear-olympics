#!/usr/bin/env python3
# SPDX-License-Identifier: MPL-2.0
"""Build the firmware package that the public installer gives out: app/build/earolympics-VERSION.fwsc and its -res.bin.

  tools/release_package.py [VERSION]      (default: app/app.h's EO_VERSION; needs what ./build.sh needs)

fm1-base's own release build (tools/build.py --release) takes at most two digits per version part, and ours has three in
the last one. So this makes the package identity itself: fm1.toml's id_prefix, then six digits, 1 + 2 + 3 of them
(0.55.321 is FM-1_29055321). A development build is FM-1_2900, so the two are told apart."""
import os
import re
import shutil
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
APP, BASE = ROOT / "app", ROOT / "base"
sys.path.insert(0, str(BASE / "tools"))
import build  # noqa: E402
import make_site  # noqa: E402


def app_version():
    return re.search(r'#define EO_VERSION "([^"]+)"', (APP / "app.h").read_text(encoding="utf-8"))[1]


def digits(version):
    """0.55.321 -> 055321: every version its own six digits, a later one always the larger number"""
    m = re.fullmatch(r"(\d)\.(\d{1,2})\.(\d{1,3})", version)
    if not m:
        raise SystemExit(f"version {version}: expected X.YY.ZZZ")
    return "%d%02d%03d" % tuple(map(int, m.groups()))


def main():
    upkr = BASE / ".toolchain/upkr/bin/upkr"        # (as build.sh: fm1.toml boot_pack, BUILDING.md)
    if upkr.exists():
        os.environ.setdefault("UPKR", str(upkr))
    version = sys.argv[1] if len(sys.argv) > 1 else app_version()
    if version != app_version():
        raise SystemExit(f"app/app.h says {app_version()}, not {version}: the FM-1 shows the one in app.h")
    conf = build.read_conf(APP / "fm1.toml")
    build.firmware_json.require(conf, True, APP / "fm1.toml", APP)
    product, touch_app = conf["id_prefix"] + digits(version), build.touch_app

    def named():                    # build.main() calls this once it has set a development build's identity
        build.PRODUCT, build.VERSION = product, version
        return touch_app()
    build.touch_app = named
    sys.argv = ["build.py", str(APP)]
    build.main()

    out = APP / "build"
    dev, pkg = out / "earolympics.fwsc", out / f"earolympics-{version}.fwsc"
    if make_site.product_of(dev.read_bytes()) != product:
        raise SystemExit(f"{dev}: identity {make_site.product_of(dev.read_bytes())}, not {product}")
    shutil.move(dev, pkg)           # not left under the development build's name
    shutil.move(out / "earolympics-res.bin", out / f"earolympics-{version}-res.bin")
    print(f"release  {pkg}  identity {product}")


if __name__ == "__main__":
    main()
