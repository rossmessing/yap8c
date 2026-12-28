#!/bin/bash
# Compares what calls and instructions cost in yap8c with what they cost in PICO-8 (carts from calibrate.py, answers from
# ask.sh). Prints those that differ, and fails when one does that we don't know of (KNOWN in calibrate.py). ALL=1 prints all.
cd "$(dirname "$0")/.." && shopt -s nullglob
[ -d build/probes ] || { echo "no answers: run tools/ask.sh"; exit 77; }
C=build/costs; rm -rf $C; mkdir -p $C; bad=0
for s in core co mix lib lib2 gfx gfx2; do python3 tools/calibrate.py write $s $C/$s.p8 || exit 1; done
for p in $C/*.p8; do
    n=$(basename "$p" .p8)
    cmp -s "$p" "build/probes/$n.p8" && [ -s "build/probes/$n.ref" ] || { echo "$n: no answer to this version of the cart. Run tools/ask.sh"; bad=1; }
    ./build/yap8c_run "$p" 60000 > "${p%.p8}.out" 2>/dev/null &
done
wait
for s in core co gfx mix lib lib2 gfx2; do
    for p in $C/$s.p8 $C/$s-?.p8; do
        [ -f "$p" ] || continue; n=$(basename "$p" .p8)
        cat "$C/$n.out" >> $C/$s.our; cat "build/probes/$n.ref" >> $C/$s.ref
    done
    python3 tools/calibrate.py compare $s $C/$s.ref $C/$s.our || bad=1
done
exit $bad
