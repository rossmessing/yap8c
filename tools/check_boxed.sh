#!/bin/bash
# The machine in its box (src/box) has to do exactly the same as the plain one, in every cart of these folders, and nothing in a
# damaged state may get out of it: check_boxed.sh FOLDER... [TICKS=600] [WRECKS=0]. Lists what differs, and sums up the rest.
cd "$(dirname "$0")/.." || exit 1
mkdir -p build/boxed; rm -f build/boxed/*.txt
export TICKS=${TICKS:-600} WRECKS=${WRECKS:-0} SEED=${SEED:-1} PROGRAM=${PROGRAM:-build/yap8c_boxed}
find -L "$@" \( -name '*.p8' -o -name '*.png' \) -print0 | xargs -0 -P 6 -I{} bash -c '
o="build/boxed/$(basename "$1").txt"; perl -e "alarm 300; exec @ARGV" $PROGRAM "$1" $TICKS $WRECKS $SEED > "$o" 2>&1 || echo "BAD $? $1" >> "$o"
# order.p8 prints tables in the order of their addresses, which PICO-8 changes on every run, and boot.p8 how much memory is used:
# in the box that is nearer to PICO-8
[[ "$1" =~ /(order|boot).p8$ ]] && grep -q "printh differs" "$o" && echo "$1: as expected" > "$o"; true' _ {}
cat build/boxed/*.txt > build/boxed/all; grep -a -B2 "^BAD" build/boxed/all
awk '/: same,/ {n++; for (i = 1; i < NF; ++i) {if ($i == "plain") {p += $(i + 1)} if ($i == "box") {b += $(i + 1); r += log($(i + 1)); } if ($i == "plain") r -= log($(i + 1))}}
/^BAD/ {bad++} /wrecks:/ {w += $2 + $4 + $7; g += $4; if ($(NF - 1) > l) l = $(NF - 1)}
END {printf "%d carts the same, %d not. The box takes %+.0f%%", n, bad, (exp(r / n) - 1) * 100; if (w) printf ". %d damaged states, %d games started again, longest wait %d ms", w, g, l; print ""; exit bad > 0 || !n}' build/boxed/all
