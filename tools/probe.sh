#!/bin/bash
# probe.sh LETTERS NAME...: compares what carts in build/probes print here with PICO-8's stored answers
# (NAME.ref, from cube_steady.sh). Only lines matching the pattern LETTERS count.
cd "$(dirname "$0")/.." || exit 1
p=$1; shift; D=build/probes
for n in "$@"; do
  build/yap8c_run $D/$n.p8 ${TICKS:-900} < /dev/null 2> /dev/null > $D/$n.our
  grep -a -E "$p" $D/$n.ref > $D/$n.a; grep -a -E "$p" $D/$n.our > $D/$n.b
  echo "$n: $(wc -l < $D/$n.a) lines, $(diff $D/$n.a $D/$n.b | grep -c '^[<>]') differ"; rm -f $D/$n.a $D/$n.b
done
