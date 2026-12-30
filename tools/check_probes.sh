#!/bin/bash
# Runs every cart in tests/ref and compares what it prints with PICO-8's stored answer (build/probes/NAME.ref, made by
# ask.sh). The answers stay out of the repository. A cart without an answer, or changed since, counts as wrong.
cd "$(dirname "$0")/.." || exit 1
[ -d build/probes ] || { echo "no answers: run tools/ask.sh"; exit 77; }
one() {
  n=$1; p=build/probes/$n; r=$p.ref; o=$(mktemp); a=$(mktemp)
  [ -s $r ] && cmp -s tests/ref/$n.p8 $p.p8 || { echo "$n 0 unasked"; return; }
  [ -f tests/ref/$n.keys ] && export KEYS=$(cat tests/ref/$n.keys)
  perl -e 'alarm 60; exec @ARGV' build/yap8c_run tests/ref/$n.p8 12000 < /dev/null 2> /dev/null | grep -a -v '^finished' > $o
  grep -a -v '^RUNNING\|^watch:\|^finished' $r > $a
  # text, table and boolean keys come in a different order on every run of PICO-8
  [ $n = order ] && for f in $o $a; do grep -E '^(big|big20|quarter|tenth|neg|down|mix):' $f > $f.x; mv $f.x $f; done
  # lines after PICO-8's last one don't count: it was stopped after some seconds
  tail -n 1 $a | grep -a -q '^done' || head -n $(wc -l < $a) $o > $o.x && [ -s $o.x ] && mv $o.x $o
  echo "$n $(wc -l < $a) $(diff -a $a $o | grep -a -c '^[<>]')"; rm -f $o $o.x $a
}
export -f one
for p in tests/ref/*.p8; do n=$(basename $p .p8); case $n in draw|draw2|wrap|pace|pace60) ;; *) echo $n;; esac; done | # those: check_draw.sh
  xargs -P 6 -I{} bash -c 'one {}' | sort | awk '
  # known: raw timings (boot, clk*), error wording and unused results (quirks*), sounds that end where a frame does (ends2)
  BEGIN {split("dead 2 boot 110 clk30 90 clk60 90 quirks 2 quirks3 10 quirks4 16 ends2 6", k, " "); for (i = 1; i in k; i += 2) known[k[i]] = k[i + 1]}
  $3 == "unasked" {bad++; print $1 ": no answer to this version of the cart. Run tools/ask.sh"; next}
  {t += $2; if ($3 > known[$1]) {bad++; print $1 ": " $3 " of " $2 " lines differ, known " known[$1] + 0}}
  END {print NR " carts, " t " lines: " (bad ? bad " worse than known" : "nothing new"); exit bad > 0}'
