#!/bin/bash
# Compares our screens and pacing with captures from real PICO-8 (see cube_calibrate.sh).
cd "$(dirname "$0")/.." || exit 1
for f in draw draw2 wrap; do ./build/yap8c_run tests/ref/$f.p8 8000 > build/probes/$f.our 2>build/probes/$f.err; python3 tools/compare_draw.py build/probes/$f.ref build/probes/$f.our "$@"; done
for k in pace pace60; do ./build/yap8c_run tests/ref/$k.p8 900 2>/dev/null | cut -c1-60 > build/probes/$k.our; diff <(grep ^u build/probes/$k.ref | cut -c1-60 | head -9) <(head -9 build/probes/$k.our) && echo "$k same"; done
