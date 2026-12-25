#!/bin/bash
# Compares the sound engine with the recordings tools/cube_sound.sh made: check_sound.sh [NAME...]
cd "$(dirname "$0")/../build/snd" || exit 1
[ $# -gt 0 ] || set -- wave buzz det1 det2 filt fx cust rand keys eff phase slide tune inst
for n in "$@"; do ../yap8c_sfx $n.p8 ref/$n > out_$n.txt & done; wait
for n in "$@"; do tail -n1 out_$n.txt; done
