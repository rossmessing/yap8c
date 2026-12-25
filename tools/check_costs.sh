#!/bin/bash
# Runs the cost probes in yap8c and compares them with the numbers brought back from PICO-8.
cd "$(dirname "$0")/.." && shopt -s nullglob
mkdir -p build/costs
for p in build/probes/{core,co,gfx,mix,lib-?,lib2-?,gfx2-?}.p8; do
    ./build/yap8c_run "$p" 60000 > "${p%.p8}.our" 2>/dev/null &
done
wait
for s in core co gfx mix lib lib2 gfx2; do
    for w in ref our; do
        files=(build/probes/$s-?.$w); [ ${#files[@]} -gt 0 ] || files=(build/probes/$s.$w)
        cat "${files[@]}" > build/costs/$s.$w
    done
    echo "== $s"; python3 tools/calibrate.py compare $s build/costs/$s.ref build/costs/$s.our
done
