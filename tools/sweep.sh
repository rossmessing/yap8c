#!/bin/bash
# sweep.sh: tries everything there is, to find what nobody wrote down, and shows where yap8c parts from PICO-8: the carts of
# sweep_carts.py (registers, text codes, stat) and syntax_carts.py (odd ways of writing things).
# ASK=1: in the user's own PICO-8 first (see vm_setup.sh). Without it, the answers that it gave before are used.
cd "$(dirname "$0")/.." || exit 1
D=build/sweep Y=build/syntax
carts=$(python3 tools/sweep_carts.py $D) && lines=$(python3 tools/syntax_carts.py $Y) || exit 1
if [ -n "$ASK" ]; then
    WATCH_SECONDS=400 tools/vm_steady.sh $D $D/out $carts || exit 1
    WATCH_SECONDS=6 JOBS=8 tools/vm_steady.sh $Y $Y/out $lines || exit 1 # it needs a while to start
fi
[ -f $D/out/stats.ref ] && [ -f $Y/out/y000.ref ] || { echo "no answers from PICO-8 yet: run ASK=1 tools/sweep.sh"; exit 77; }
# Known, and left as they are: the frame rate and clock (9, 80 to 95), what only the web player has (103, 106), codes cut off by the end of
# the text (PICO-8 reads what lies behind it), outlines of custom letters wider than they are set to be, dget() before
# cartdata() (PICO-8 stops), and '...' outside a function.
known='^[<>] (s (9|8[0-9]|9[0-5]|103|106) |c 1 0 |c end0 5 1 |c end1 0 |r 0x5f58.0000 255 |r 0x5f59.0000 [12] )'
bad=0 all=0
for n in $carts; do build/yap8c_run $D/$n.p8 90000 > $D/$n.our 2> $D/$n.err & done; wait
for n in $carts; do
    grep -a '^[rcs] ' $D/out/$n.ref > $D/$n.a; grep -a '^[rcs] ' $D/$n.our > $D/$n.b
    all=$((all + $(wc -l < $D/$n.a)))
    diff -a $D/$n.a $D/$n.b | grep -a '^[<>]' | grep -a -v -E "$known" > $D/$n.diff && { bad=1; echo "$n differs:"; head -${LINES_EACH:-6} $D/$n.diff | cut -c1-150; }
done
for n in $lines; do
    build/yap8c_run $Y/$n.p8 120 > $Y/$n.our 2> $Y/$n.err
    grep -a '^r ' $Y/out/$n.ref > $Y/a; grep -a '^r ' $Y/$n.our > $Y/b
    all=$((all + 1))
    cmp -s $Y/a $Y/b || case "$(cat $Y/$n.p8)" in *'p(dget(0)) '*|*'p(...)
'*) ;; *) bad=1; echo "$n differs: $(sed -n 9p $Y/$n.p8 | cut -c1-150)"; diff -a $Y/a $Y/b | head -${LINES_EACH:-6};; esac
done
[ $bad = 0 ] && echo "$all answers: nothing new" || echo "$all answers, and some differ (see above)"
exit $bad
