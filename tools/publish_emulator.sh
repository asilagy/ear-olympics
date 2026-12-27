#!/bin/sh
# SPDX-License-Identifier: MPL-2.0
# Publish the front page, the manual and the browser emulator. The install page with its firmware and the backup page
# stay as they are on the site: tools/publish_installer.sh puts a new version there. (Not base/tools/publish_site.sh: it
# would replace the front page with the old landing.md, and it can't take our version numbers.)
#   tools/publish_emulator.sh [VERSION]      (default: app/app.h's EO_VERSION. Needs Zig (base/tools/setup_toolchain.sh --only zig); no Docker.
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
git ls-files | grep -v -E '^(words|install|firmware|backup)/' | while IFS= read -r f; do rm -f "$f"; done
cp -R "$ROOT/app/build/site/." .
git add -A
git commit -q -m "Front page and emulator for earolympics $V (from $SHA)"
git push -q origin gh-pages
REPO="$(printf %s "$REMOTE" | sed -E 's#(git@github.com:|https://github.com/)##; s#\.git$##')"
gh api -X POST "repos/$REPO/pages/builds" >/dev/null 2>&1 || echo "(could not ask GitHub Pages to build now; a push normally starts it by itself)"
echo "pushed the front page and emulator for earolympics $V to gh-pages"
