#!/bin/bash
# Compares the sound engine with what PICO-8 exported (carts from sound_carts.py, recordings from ask_sound.sh):
# check_sound.sh [NAME...]. For each set: how many sounds are the same, sample by sample, and how different the
# others sound at worst, in decibels beyond what random noise alone makes (HEARD in sfx.cpp). Fails when a set does worse
# than the numbers below. After an improvement, change them. What each sound does is in build/snd/out_NAME.txt.
cd "$(dirname "$0")/.."; D=build/snd
[ -d $D/ref ] || { echo "no recordings: run tools/ask_sound.sh"; exit 77; }
known="wave 56 1.0 buzz 56 1.2 det1 56 1.0 det2 56 1.0 filt 27 .4 fx 63 .1 cust 48 .5 rand 9 1.3 keys 64 .1 eff 41 .1 phase 56 .2 slide 40 .1 tune 61 1.1 inst 63 .2"
known="$known among0 63 .1 among1 63 .1 among2 63 .1 among3 63 .1 among4 63 .1 among5 63 .1 among7 63 .1 filters1 64 .1 filters2 46 .1 inside1 40 .1 inside2 40 .1 inside3 40 .1 inside4 36 .1 loops 55 .1 mixed1 64 .1 mixed2 64 .1 mixed3 64 .1 mixed4 64 .1 mixed5 64 .1 mixed6 64 .1 pairs1 64 .1 pairs2 64 .1 pairs3 64 .1 pairs4 64 .1 pairs5 63 .1" # every atom, pair, filter and instrument
live=0; [ $# -gt 0 ] || python3 tools/live_compare.py --check > $D/live.txt || live=1 # what sfx() and music() do as a cart runs
[ $# -gt 0 ] && rm -f $D/live.txt; [ -f $D/live.txt ] && cat $D/live.txt
[ $# -gt 0 ] || set -- $(echo $known | tr ' ' '\n' | grep '[a-z]')
printf '%s\n' "$@" | HEARD=1 xargs -P 7 -I{} sh -c "build/yap8c_sfx $D/{}.p8 $D/ref/{} < /dev/null > $D/out_{}.txt"
for n in "$@"; do echo "== $n"; cat $D/out_$n.txt; done | awk -v known="$known" '
    BEGIN {k = split(known, a, " "); for (i = 1; i <= k; i += 3) {same[a[i]] = a[i + 1]; loud[a[i]] = a[i + 2]}}
    /^==/ {n = $2; worst = 0; at = ""}
    / heard: now/ {gsub(/[(),]/, ""); d = $4 - $5; e = $7 - $8; if (e > d) d = e; if (d > worst) {worst = d; at = " (sound " $1 ")"}}
    / sounds match/ {
        seen++; w = ""
        if ((n in same) && ($2 < same[n] || worst > loud[n])) {bad++; w = "  WORSE THAN KNOWN: " same[n] ", " loud[n] " dB"}
        printf "%-6s %2d of %2d the same, others up to %.1f dB off%s%s\n", n, $2, $4, worst, at, w}
    END {exit bad > 0 || !seen}' && [ $live = 0 ]
