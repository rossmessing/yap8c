#!/bin/bash
# ask.sh [NAME...]: runs carts of tests/ref, and the cost carts of calibrate.py, in the user's own PICO-8 (see vm_setup.sh)
# and keeps its answers in build/probes, beside the cart as it was asked. Without names: all that have no answer yet or have
# changed since. The checks refuse the others, so that nothing is compared with an answer to another question.
cd "$(dirname "$0")/.." || exit 1
P=build/probes; Q=$(mktemp -d build/ask.XXXX); mkdir -p $P; trap 'rm -r $Q' EXIT
cp tests/ref/*.p8 tests/ref/*.keys $Q/
for s in core co mix lib lib2 gfx gfx2; do python3 tools/calibrate.py write $s $Q/$s.p8 || exit 1; done
if [ $# -eq 0 ]; then
    for f in $Q/*.p8; do n=$(basename $f .p8); cmp -s $f $P/$n.p8 && [ -s $P/$n.ref ] || set -- "$@" $n; done
fi
[ $# -gt 0 ] || { echo "all answers are up to date"; exit 0; }
echo "asking: $*"
WATCH_SECONDS=${WATCH_SECONDS:-150} tools/vm_steady.sh $Q $Q/out "$@" || exit 1
bad=0
for n in "$@"; do
    r=$Q/out/$n.ref
    [ -s $r ] || { echo "$n: PICO-8 said nothing"; bad=1; continue; }
    grep -a -E "^program too |^syntax error|^runtime error|^attempt to" $r | head -1 | sed "s/^/$n: PICO-8 says: /"
    [ -f $P/$n.ref ] && echo "$n: $(wc -l < $r) lines, $(diff -a <(grep -av ^watch: $P/$n.ref) <(grep -av ^watch: $r) | grep -c '^[<>]') not as before"
    cp $Q/$n.p8 $r $P/; [ -f $Q/$n.keys ] && cp $Q/$n.keys $P/
done
exit $bad
