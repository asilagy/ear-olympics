#!/bin/sh
# SPDX-License-Identifier: MPL-2.0
# Build this version's release package and publish the install page for it: install/, firmware/ and backup/ on the
# gh-pages branch. The front page, the manual and the emulator stay as they are (tools/publish_emulator.sh).
#   tools/publish_installer.sh            (app/app.h's EO_VERSION; needs what ./build.sh needs. PYTHON defaults to
#                                          base/.venv/bin/python)
# Commit and push first: strangers get this build, so it must be one that GitHub has. It adds a commit to gh-pages, so an earlier
# site can be brought back.
set -e
cd "$(dirname "$0")/.."
ROOT="$(pwd)"
PY="${PYTHON:-$ROOT/base/.venv/bin/python}"
[ -z "$(git status --porcelain)" ] || { echo "publish_installer.sh: commit your changes first"; exit 1; }
git fetch -q origin
[ -n "$(git branch -r --contains HEAD)" ] || { echo "publish_installer.sh: push this commit first"; exit 1; }
V="$(sed -n 's/^#define EO_VERSION "\([^"]*\)".*/\1/p' app/app.h)"
"$PY" tools/release_package.py "$V"
"$PY" tools/installer_site.py "$V"
REMOTE="$(git remote get-url origin)"
SHA="$(git rev-parse --short HEAD)"
PAGES="$ROOT/app/build/gh-pages"
rm -rf "$PAGES"
git clone -q --depth 1 --branch gh-pages "$REMOTE" "$PAGES"
cd "$PAGES"
rm -rf install firmware backup
cp -R "$ROOT/app/build/installer/." .
git add -A
git commit -q -m "Install page for earolympics $V (from $SHA)"
git push -q origin gh-pages
REPO="$(printf %s "$REMOTE" | sed -E 's#(git@github.com:|https://github.com/)##; s#\.git$##')"
gh api -X POST "repos/$REPO/pages/builds" >/dev/null 2>&1 || echo "(could not ask GitHub Pages to build now; a push normally starts it by itself)"
echo "pushed the install page for earolympics $V to gh-pages"
