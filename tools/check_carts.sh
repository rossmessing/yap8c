#!/bin/bash
# Plays every cart in a folder through the core with buttons mashed, saving and loading states on the way, and lists
# those with errors: check_carts.sh FOLDER [TICKS]. Pictures and logs go to build/shots.
cd "$(dirname "$0")/.." || exit 1; mkdir -p build/shots
export TICKS=${2:-1500} CORE=$(ls build/yap8c_libretro.{dylib,so} 2> /dev/null | head -1)
find "$1" \( -name '*.p8' -o -name '*.png' \) -print0 | xargs -0 -P 8 -I{} bash -c '
n=$(basename "$1"); r=$(perl -e "alarm 60; exec @ARGV" ./build/yap8c_host $CORE "$1" $TICKS "build/shots/$n.ppm" 2> "build/shots/$n.log" | tail -1)
e=$(grep -a "\[yap8c\]" "build/shots/$n.log" | grep -a -i "error\|not found\|attempt\|missing\|cart:[0-9]\|needs another\|too \|stopped" | head -1); echo "${r:-CRASH} | $n | $e"' _ {} | sort > build/shots/results.txt
bad=$(grep -v "^ok.*| $" build/shots/results.txt | grep -v "| \(Splore\|intoruins_main\|mot_sorcerergame\).p8") # Splore needs PICO-8's own menu functions, the others their first carts
[ -z "$bad" ] || cut -c1-230 <<< "$bad"
echo "$(grep -c . build/shots/results.txt) carts, $(grep -c . <<< "$bad") with errors"
[ -z "$bad" ] && [ -s build/shots/results.txt ]
