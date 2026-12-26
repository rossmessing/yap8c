#!/bin/bash
# same_order.sh NAME...: compares the order of updates and draws with captures from PICO-8.
cd "$(dirname "$0")/.." || exit 1
for i in "$@"; do a=$(grep -aA1 "^ u" build/probes/$i.ref | grep -v finished); b=$(build/yap8c_run build/probes/$i.p8 400 2>/dev/null | grep -A1 "^ u" | grep -v finished); [ "${a% cost*}" = "${b% cost*}" ] && echo -n "$i same; " || { echo; echo "$i"; echo "$a"; echo "$b"; }; done; echo
