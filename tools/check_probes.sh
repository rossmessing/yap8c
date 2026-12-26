#!/bin/bash
# Runs every cart in tests/ref that has a stored PICO-8 answer (build/probes/NAME.ref, made by
# cube_steady.sh) and counts the printed lines that differ. The answers stay out of the repository.
cd "$(dirname "$0")/.." || exit 1
one() {
  n=$1; r=build/probes/$n.ref; o=$(mktemp); a=$(mktemp)
  [ -f build/probes/$n.keys ] && export KEYS=$(cat build/probes/$n.keys)
  perl -e 'alarm 60; exec @ARGV' build/yap8c_run build/probes/$n.p8 2400 < /dev/null 2> /dev/null | grep -a -v '^finished' > $o
  grep -a -v '^RUNNING\|^watch:\|^finished' $r > $a
  # text, table and boolean keys come in a different order on every run of PICO-8
  [ $n = order ] && for f in $o $a; do grep -E '^(big|big20|quarter|tenth|neg|down|mix):' $f > $f.x; mv $f.x $f; done
  echo "$n $(wc -l < $a) $(diff $a $o | grep -c '^<')"; rm -f $o $a
}
export -f one
for p in tests/ref/*.p8; do n=$(basename $p .p8); [ -s build/probes/$n.ref ] && [ -f build/probes/$n.p8 ] && echo $n; done |
  xargs -P 6 -I{} bash -c 'one {}' | sort | awk '
  # known: raw timings and loads (boot, clk*, cost5, bulk2, fb*), error wording and unused results (quirks3, quirks4), one edge point (steps)
  BEGIN {split("boot 84 bulk2 1 mapn 6 pcmd 2 clk30 45 clk60 45 cost5 62 fb06 1 fb07 1 quirks3 5 quirks4 8 steps 1", k, " "); for (i = 1; i in k; i += 2) known[k[i]] = k[i + 1]}
  {t += $2; if ($3 > known[$1]) {bad++; print $1 ": " $3 " of " $2 " lines differ, known " known[$1] + 0}}
  END {print NR " carts, " t " lines: " (bad ? bad " worse than known" : "nothing new"); exit bad > 0}'
