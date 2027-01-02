#!/bin/bash
# Builds yap8c and runs every check that needs no new answers from PICO-8, in about a minute: check.sh [NAME...]
# NAME is one or more of: tests probes sweep draw costs sound exact carts twins games heard pace fuzz boxed spread. A check without stored answers is
# reported as NOT CHECKED, never as passed. The full output of each is in build/check/NAME.txt.
cd "$(dirname "$0")/.." || exit 1
O=build/check; mkdir -p $O
all="tests probes sweep draw costs sound exact carts twins games heard pace fuzz boxed spread"
[ $# -gt 0 ] || set -- $all
for n in "$@"; do [[ " $all " == *" $n "* ]] || { echo "no check called $n. There are: $all"; exit 1; }; done
[ -f build/CMakeCache.txt ] || cmake -S . -B build > $O/build.txt
cmake --build build -j8 > $O/build.txt 2>&1 || { grep -E "error|Error" $O/build.txt | head; echo "build FAILED"; exit 1; }
grep "warning:" $O/build.txt
bad=0 skipped=0
one() {
    local t=$SECONDS
    case $1 in
        tests) ctest --test-dir build -j4 --output-on-failure;;
        probes) tools/check_probes.sh;;
        sweep) tools/sweep.sh;;
        draw) tools/check_draw.sh;;
        costs) tools/check_costs.sh;;
        sound) tools/check_sound.sh;;
        exact) tools/exact_sound.py;;
        heard) python3 tools/replay_sound.py --again;;
        twins) tools/check_twins.sh;;
        fuzz) tools/check_fuzz.sh;;
        boxed) tools/make_box.py --check || exit 1; dirs=tests; [ -d build/carts ] && dirs="tests build/carts"; TICKS=300 WRECKS=10 tools/check_boxed.sh $dirs && FAST=1 TICKS=300 WRECKS=2 tools/check_boxed.sh $dirs;;
        spread) [ -d build/carts ] || exit 77; (cd build/carts && ls | grep "\.p8" | tr '\n' '\0' | IDLE=1 xargs -0 -n 6 -P 5 ../yap8c_spread 900) | grep -v ^same | grep . && exit 1; echo "spread out, every game shows the same pictures, none much later";;
        pace) python3 tools/check_pace.py;;
        games) python3 tools/replay.py --again;;
        carts) [ -d build/carts ] || exit 77; tools/check_carts.sh build/carts 600;;
    esac > $O/$1.txt 2>&1 < /dev/null
    echo "$? $((SECONDS - t))" > $O/$1.code
}
report() {
    local code time; read -r code time < $O/$1.code
    case $code in 0) word=ok;; 77) word="NOT CHECKED"; skipped=1;; *) word=FAILED; bad=1;; esac
    printf '%-7s %s (%s s): %s\n' $1 "$word" $time "$(grep -a . $O/$1.txt | grep -av '^Total Test' | tail -1 | cut -c1-170)"
    [ $code = 0 ] || [ $code = 77 ] || grep -a -i "worse\|fail\|crash\|run tools\| differ" $O/$1.txt | head -12 | sed 's/^/        /' | cut -c1-180
}
for n in "$@"; do rm -f $O/$n.code; (one $n) & [ $n = carts ] || [ $n = games ] || [ $n = sound ] || [ $n = heard ] || [ $n = fuzz ] && wait; done; wait # the big ones one after another
for n in "$@"; do [ -f $O/$n.code ] || echo "77 0" > $O/$n.code; report $n; done
[ $bad = 0 ] && { [ $skipped = 0 ] && echo "all ok" || echo "ok, but not everything was checked"; }
exit $bad
