#!/bin/sh
# SPDX-License-Identifier: MPL-2.0
# Publish the site with ONLY the browser emulator open: like fm1-base's tools/publish_site.sh, but there is no firmware
# download and the install page is a note that installing is not open yet. Use this until the firmware is ready for
# other people's FM-1s; then use base/tools/publish_site.sh.
#   tools/publish_emulator.sh [VERSION]      (default: app/app.h's EO_VERSION. Needs Emscripten; no Docker.
#                                             PYTHON defaults to base/.venv/bin/python)
# It adds a commit to gh-pages, so an earlier site can be brought back; the screen reader's older words files stay.
set -e
cd "$(dirname "$0")/.."
ROOT="$(pwd)"
PY="${PYTHON:-$ROOT/base/.venv/bin/python}"
V="${1:-$(sed -n 's/^#define EO_VERSION "\([^"]*\)".*/\1/p' app/app.h)}"
"$PY" tools/emulator_site.py "$V"
REMOTE="$(git remote get-url origin)"
SHA="$(git rev-parse --short HEAD)"
PAGES="$ROOT/app/build/gh-pages"
rm -rf "$PAGES"
git clone -q --depth 1 --branch gh-pages "$REMOTE" "$PAGES"
cd "$PAGES"
git ls-files | grep -v '^words/' | while IFS= read -r f; do rm -f "$f"; done
cp -R "$ROOT/app/build/site/." .
git add -A
git commit -q -m "Emulator-only site for earolympics $V (from $SHA)"
git push -q origin gh-pages
REPO="$(printf %s "$REMOTE" | sed -E 's#(git@github.com:|https://github.com/)##; s#\.git$##')"
gh api -X POST "repos/$REPO/pages/builds" >/dev/null 2>&1 || echo "(could not ask GitHub Pages to build now; a push normally starts it by itself)"
echo "pushed the emulator-only site for earolympics $V to gh-pages"
