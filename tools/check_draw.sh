#!/bin/bash
# Compares the screens that the drawing carts of tests/ref print, and the pace of the pace carts, with PICO-8's stored
# answers (ask.sh). check_draw.sh SCENE [X0 X1 Y0 Y1] shows that scene of both, side by side.
cd "$(dirname "$0")/.." || exit 1
P=build/probes; [ -d $P ] || { echo "no answers: run tools/ask.sh"; exit 77; }
bad=0
for n in draw draw2 wrap pace pace60; do
    cmp -s tests/ref/$n.p8 $P/$n.p8 && [ -s $P/$n.ref ] || { echo "$n: no answer to this version of the cart. Run tools/ask.sh"; bad=1; }
done
for n in draw draw2 wrap; do
    ./build/yap8c_run tests/ref/$n.p8 8000 > $P/$n.our 2> $P/$n.err
    python3 tools/compare_draw.py $P/$n.ref $P/$n.our "$@" || bad=1
done
for n in pace pace60; do
    ./build/yap8c_run tests/ref/$n.p8 900 2> /dev/null | cut -c1-60 > $P/$n.our
    if diff <(grep -a ^u $P/$n.ref | cut -c1-60 | head -9) <(head -9 $P/$n.our); then echo "$n same"; else bad=1; fi
done
exit $bad
