#!/bin/sh
# SPDX-License-Identifier: MPL-2.0
# Copyright (C) 2026 asilagy
# Ear Olympics' tests, from the repo root: tests/run_tests.sh
#   1. the music, natively: tests/host/*.c (the melody generator, many seeds), built with the system C compiler
#   2. the whole app in fm1-base's host simulator: app/tests/*.txt scripts, with screenshots in app/build/host/
#   3. the resource region (the art and sound kept outside the app's image): the packed file against the source headers,
#      byte for byte (tests/res/res_layout.c), and its set-up and flash-layout rules (tests/res_test.py). The flash itself
#      can only be checked on the device: docs/RESOURCE-REGION.md
# Needs the build tools for the second part (BUILDING.md).
set -u
cd "$(dirname "$0")/.."
FAIL=0
export EO_SIM_FX=6      # her tricks off in the scripted tests (the simulator otherwise plays like the device)
mkdir -p app/build/host
for c in tests/host/*.c; do
    name=$(basename "$c" .c)
    if cc -std=c99 -Wall -Wextra -Werror -O2 -o "app/build/host/$name" "$c" 2> "app/build/host/$name.cc.log" &&
       "app/build/host/$name" > "app/build/host/$name.log" 2>&1; then
        echo "  ok   $name"
    else
        echo "  FAIL $name (see app/build/host/$name.cc.log and $name.log)"
        cat "app/build/host/$name.cc.log" "app/build/host/$name.log" | head -10 | sed 's/^/       /'
        FAIL=1
    fi
done
./build.sh --host > app/build.log 2>&1 || { echo "  FAIL build (see app/build.log)"; tail -15 app/build.log; exit 1; }
for t in app/tests/*.txt; do
    name=$(basename "$t" .txt)
    case "$name" in device_*) run="env -u EO_SIM_FX" ;; *) run="" ;; esac   # (device_*: the simulator as the device plays it)
    if $run app/build/host/earolympics_host "$t" app/build/host > "app/build/host/$name.log" 2>&1; then
        echo "  ok   $name"
    else
        echo "  FAIL $name (see app/build/host/$name.log)"
        grep -E "FAIL|EXPECTATIONS" "app/build/host/$name.log" | head -10 | sed 's/^/       /'
        FAIL=1
    fi
done
# the resource region: the packed file against the source headers (C's own reading of them), then the set-up and layout rules
if cc -std=c99 -Wall -Wextra -Werror -Iapp/build/gen -o app/build/host/res_layout tests/res/res_layout.c 2> app/build/host/res_layout.cc.log &&
   app/build/host/res_layout app/build/gen/eo_res.bin app/build/gen/eo_more_a.bin app/build/gen/eo_more_b.bin > app/build/host/res_layout.log 2>&1; then
    echo "  ok   res_layout"
else
    echo "  FAIL res_layout (see app/build/host/res_layout.cc.log and res_layout.log)"
    cat app/build/host/res_layout.cc.log app/build/host/res_layout.log | head -10 | sed 's/^/       /'
    FAIL=1
fi
# the picture cache (app/eo_res.h eo_pic): the sprites unpacked a picture at a time, against the source headers' pictures
if cc -std=c99 -Wall -Wextra -Werror -DPLAT_HOST -Ibase/include -Iapp/build/gen -Iapp -o app/build/host/pic_cache_test tests/res/pic_cache_test.c 2> app/build/host/pic_cache_test.cc.log &&
   app/build/host/pic_cache_test app/build/gen/eo_res.bin > app/build/host/pic_cache_test.log 2>&1; then
    echo "  ok   pic_cache_test"
else
    echo "  FAIL pic_cache_test (see app/build/host/pic_cache_test.cc.log and pic_cache_test.log)"
    cat app/build/host/pic_cache_test.cc.log app/build/host/pic_cache_test.log | head -10 | sed 's/^/       /'
    FAIL=1
fi
# the second art area (app/eo_more.h): checked, and sent over USB onto a flash that fails at every step
if cc -std=c99 -Wall -Wextra -Werror -DPLAT_HOST -Ibase/include -Iapp/build/gen -Iapp -o app/build/host/more_test tests/res/more_test.c 2> app/build/host/more_test.cc.log &&
   app/build/host/more_test app/build/gen/eo_more_a.bin app/build/gen/eo_more_b.bin > app/build/host/more_test.log 2>&1; then
    echo "  ok   more_test"
else
    echo "  FAIL more_test (see app/build/host/more_test.cc.log and more_test.log)"
    cat app/build/host/more_test.cc.log app/build/host/more_test.log | head -10 | sed 's/^/       /'
    FAIL=1
fi
# which functions the device build makes small (app/size_fns.py), and the installer (tools/install.py) against a pretend FM-1
for t in size_fns_test install_test; do
    if python3 tests/$t.py > app/build/host/$t.log 2>&1; then
        echo "  ok   $t"
    else
        echo "  FAIL $t (see app/build/host/$t.log)"
        grep -E "FAIL|Error" app/build/host/$t.log | head -10 | sed 's/^/       /'
        FAIL=1
    fi
done
if python3 tests/res_test.py > app/build/host/res_test.log 2>&1; then
    echo "  ok   res_test"
else
    echo "  FAIL res_test (see app/build/host/res_test.log)"
    grep FAIL app/build/host/res_test.log | head -10 | sed 's/^/       /'
    FAIL=1
fi
# the dev size report (tools/size_report.py), on small firmware files the test builds by hand: it needs no toolchain
if python3 tests/size_report_test.py > app/build/host/size_report_test.log 2>&1; then
    echo "  ok   size_report_test"
else
    echo "  FAIL size_report_test (see app/build/host/size_report_test.log)"
    grep FAIL app/build/host/size_report_test.log | head -10 | sed 's/^/       /'
    FAIL=1
fi
# the flash budget: a summary, never a failure (tools/budget.py has the table and the plans)
if command -v python3 > /dev/null; then
    python3 tools/budget.py > app/build/budget.txt 2>&1 || true
    echo "  info budget: $(grep 'DATA TOTAL' app/build/budget.txt | sed 's/  */ /g')"
    echo "  info budget: $(grep 'RESOURCE REGION: payload' app/build/budget.txt | sed 's/  */ /g')"
    grep -E "OVER|near its ceiling|over 85%|DOES NOT FIT|LAYOUT" app/build/budget.txt | sed 's/^/       WARN /'
fi
exit $FAIL
