#!/usr/bin/env python3
# SPDX-License-Identifier: MPL-2.0
"""Build the public install page around a release package: app/build/installer (install/, firmware/, backup/).

  tools/installer_site.py [VERSION]       (after tools/release_package.py; default: app/app.h's EO_VERSION)

The page is fm1-base's own installer (base/web/installer.html), with our words where a stranger needs them: that this is
an early test build, what an install replaces, what to save first, and what to do when something goes wrong. It leaves
out the m-bootloader option, which has not been tried with this firmware. tools/publish_installer.sh runs this and
pushes the result; the front page and the emulator are published separately (tools/publish_emulator.sh)."""
import json
import re
import shutil
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
APP, BASE = ROOT / "app", ROOT / "base"
sys.path.insert(0, str(BASE / "tools"))
sys.path.insert(0, str(ROOT / "tools"))
import build  # noqa: E402
import make_site  # noqa: E402
from fm1_resources import payload_of  # noqa: E402
from release_package import app_version, digits  # noqa: E402

NAME = "Ear Olympics"

# our words over the page's, by its own keys, in both of its languages
WORDS = {
    "en": {
        "confirmbak": f"Already playing {NAME}? Save your levels and settings to a file first.",
        "backuplink": f"Back up {NAME}",
        "bakok": "I've saved what I want to keep, or have nothing to keep.",
        "confirm1": "This replaces the firmware on your FM-1 with an early test build. While it is written, the FM-1's "
                    "screen shows UPDATING and a bar, or stays dark. Don't unplug the USB cable or switch the FM-1 off "
                    "until this page says Done. It can take several minutes.",
    },
    "ja": {
        "confirmbak": f"すでに {NAME} を使っている場合は、先にレベルと設定をファイルに保存してください。",
        "backuplink": f"{NAME} をバックアップする",
        "bakok": "残したいものは保存した（または残したいものはない）",
        "confirm1": "FM-1 のファームウェアを、開発中のテスト版に置き換えます。書き込み中、FM-1 の画面には UPDATING と進み具合が出るか、"
                    "暗いままになります。このページに「完了しました」と出るまで、USB ケーブルを抜いたり電源を切ったりしないでください。"
                    "数分かかることがあります。",
    },
}
# what the page does not have: a key, then English and Japanese
MORE = {
    "earlyh": ("Early test build.", "開発中のテスト版です。"),
    "early1": (f"{NAME} isn't finished, and very few FM-1s have run it so far. Installing it replaces the firmware on "
               "your FM-1. You can put M-VAVE's own firmware back from this page.",
               f"{NAME} は未完成で、まだごく少数の FM-1 でしか動かしていません。インストールすると FM-1 のファームウェアが置き換わります。"
               "M-VAVE の純正ファームウェアには、このページから戻せます。"),
    "early2": ("If an install goes badly wrong, the FM-1 may not start. Getting it back then takes a Mac and some "
               "Terminal commands. Install it only if you're OK with that.",
               "書き込みに大きく失敗すると、FM-1 が起動しなくなることがあります。その場合の復旧には Mac とターミナルの操作が必要です。"
               "それでもよい場合だけインストールしてください。"),
    "beforeh": ("Before you install", "インストールの前に"),
    "before1": ("Save any sounds, songs or settings you want to keep from the firmware your FM-1 runs now, with that "
                "firmware's own tools. This page can't back them up, and they may be lost.",
                "今のファームウェアで作った音色、曲、設定で残したいものは、そのファームウェアのツールで保存してください。"
                "このページではバックアップできず、消えることがあります。"),
    "before2": ("Download M-VAVE's own firmware file now, so your way back is ready:",
                "純正ファームウェアのファイルを先にダウンロードして、戻せるようにしておいてください:"),
    "before3": ("Charge the FM-1, and close other apps and browser tabs that use MIDI.",
                "FM-1 を充電し、MIDI を使う他のアプリやブラウザのタブを閉じてください。"),
    "wrongh": ("If something goes wrong", "うまくいかないとき"),
    "wrong1": ("It stops partway: replug the USB cable and press Install again. The FM-1 waits in update mode.",
               "途中で止まった: USB を挿し直して、もう一度「インストール」を押してください。FM-1 は書き込みモードのまま待っています。"),
    "wrong2": ("The screen says ART NOT INSTALLED: press Install again.",
               "画面に ART NOT INSTALLED と出る: もう一度「インストール」を押してください。"),
    "wrong3": ("The screen says SAFE MODE: press PLAY to try again. If it comes back, install again, or put the stock "
               "firmware back below.",
               "画面に SAFE MODE と出る: PLAY を押すともう一度起動します。また出る場合は、もう一度インストールするか、下の手順で純正ファームウェアに戻してください。"),
    "wrong4": ("It won't start at all:", "まったく起動しない:"),
}
STOCK = "https://yms-file-store.oss-cn-hongkong.aliyuncs.com/software/firmware/FM-1.fwsc"
RESCUE = "https://github.com/hugelton/felucca-bsp/tree/main/tools"


def once(html, old, new):
    """a change to fm1-base's page; stops when the page is not as this file knows it"""
    if html.count(old) != 1:
        raise SystemExit(f"base/web/installer.html has changed: {old[:70]!r} is there {html.count(old)} times")
    return html.replace(old, new)


def line(key, tag="p", rest=""):
    return f'<{tag}><span data-t="{key}"></span>{rest}</{tag}>'


def our_words(html):
    for lang, words in WORDS.items():
        start = html.index(f"\n  {lang}: {{")
        end = html.index("\n  },", start)
        block = html[start:end]
        for key, text in words.items():
            block, n = re.subn(r'(?<=[ \n])' + key + r': "(?:[^"\\]|\\.)*"', lambda _: f"{key}: {json.dumps(text, ensure_ascii=False)}", block)
            if n != 1:
                raise SystemExit(f"base/web/installer.html has changed: {lang} {key} is there {n} times")
        more = "".join(f"\n    {k}: {json.dumps(v[lang == 'ja'], ensure_ascii=False)}," for k, v in MORE.items())
        html = html[:start] + block + more + html[end:]
    html = once(html, '  <p data-t="intro">',
                '  <div class="backup"><p><strong data-t="earlyh"></strong> <span data-t="early1"></span></p>'
                + line("early2") + "</div>\n"
                '  <h2 data-t="beforeh"></h2>\n  <ol>'
                + line("before1", "li") + line("before2", "li", f' <a href="{STOCK}">FM-1.fwsc</a>') + line("before3", "li")
                + '</ol>\n  <h2 data-t="install">Install</h2>\n  <p data-t="intro">')
    # (the line on an FM-1 that won't start moves from above the button into "If something goes wrong")
    html, n = re.subn(r'  <p class="small"><span data-t="brick"></span>\s*<a href="[^"]*" data-t="bricklink">[^<]*</a></p>\n',
                      "", html)
    if n != 1:
        raise SystemExit("base/web/installer.html has changed: the line on recovering an FM-1")
    return once(html, '  <h2 data-t="stockh">',
                '  <h2 data-t="wrongh"></h2>\n  <ul>' + "".join(line(k, "li") for k in ("wrong1", "wrong2", "wrong3"))
                + line("wrong4", "li", f' <a href="{RESCUE}" data-t="bricklink"></a>') + '</ul>\n  <h2 data-t="stockh">')


def main():
    version = sys.argv[1] if len(sys.argv) > 1 else app_version()
    conf = build.read_conf(APP / "fm1.toml")
    pkg = APP / "build" / f"earolympics-{version}.fwsc"
    res = pkg.with_name(pkg.stem + "-res.bin")
    raw = pkg.read_bytes()
    product = make_site.product_of(raw)
    if product != conf["id_prefix"] + digits(version) or b"FELUCCA-LOADER-1" not in raw:
        raise SystemExit(f"{pkg}: identity {product!r}, or no update loader: run tools/release_package.py {version}")
    payload_of(res.read_bytes())                    # (its own checks: header, length, CRC)

    out = APP / "build" / "installer"
    shutil.rmtree(out, ignore_errors=True)
    for d in ("install", "firmware"):
        (out / d).mkdir(parents=True)
    for f in (pkg, res, *sorted((BASE / "LICENSES").glob("*.txt"))):
        shutil.copy(f, out / "firmware" / f.name)
    meta = json.dumps({"version": version, "product": product, "pkg": f"../firmware/{pkg.name}", "backup": True,
                       "res": f"../firmware/{res.name}", "boot": None})
    lib = "\n".join(make_site.strip_module((BASE / "web" / f).read_text(encoding="utf-8"))
                    for f in ("fm1ports.js", "fm1pkg.js", "fm1ota.js"))
    html = our_words((BASE / "web" / "installer.html").read_text(encoding="utf-8"))
    html = make_site.fill(html, {"RES": conf["resources_what"], "RES_JA": "絵とゲームの文章", "NAME": NAME,
                                 "REPO": conf["repo"], "REPO_SHORT": conf["repo"].split("//")[1],
                                 "LICENSE": conf["licence"], "CREDITS": ""}, "the install page")
    for mark, text in (("/*LIB*/", lib), ("/*META*/", meta), ("/*APP*/", "null")):
        html = once(html, mark, text)
    (out / "install" / "index.html").write_text(html, encoding="utf-8")
    for p, page in make_site.tool_pages(APP, conf).items():
        (out / p).parent.mkdir(parents=True, exist_ok=True)
        (out / p).write_text(page, encoding="utf-8")
    print(f"installer  {out}  ({version}, {product})")


if __name__ == "__main__":
    main()
