#!/bin/sh
# Renders each Pitch Please level to a WAV with a perfect test player holding every bar's root (the hook "ppauto"), so the
# full arrangement can be listened to. Needs the host build (./build.sh --host). Output: level01.wav .. level12.wav in OUT.
#   tools/pitch_render/render_all.sh [OUT]      (about 15 s of real time for all twelve)
set -e
export EO_SIM_FX=6
cd "$(dirname "$0")/../.."
OUT="${1:-/tmp/pitch_render}"
mkdir -p "$OUT"
for f in tools/pitch_render/render[0-9][0-9].txt; do
    app/build/host/earolympics_host "$f" "$OUT" > "$OUT/$(basename "$f" .txt).log" 2>&1
done
echo "wrote $OUT/level01.wav .. level12.wav"
