#!/bin/bash
# Plays every cart in a folder through the core and lists those with errors.
# tools/check_carts.sh FOLDER [TICKS]. Pictures and logs go to build/shots.
cd "$(dirname "$0")/.."; mkdir -p build/shots
export TICKS=${2:-1500}
find "$1" \( -name '*.p8' -o -name '*.png' \) -print0 | xargs -0 -P 8 -I{} bash -c '
n=$(basename "$1"); r=$(perl -e "alarm 60; exec @ARGV" ./build/yap8c_host build/yap8c_libretro.dylib "$1" $TICKS "build/shots/$n.ppm" 2> "build/shots/$n.log" | tail -1)
e=$(grep -a "\[yap8c\]" "build/shots/$n.log" | grep -a -i "error\|not found\|attempt\|missing\|cart:[0-9]\|needs another\|too \|stopped" | head -1); echo "${r:-CRASH} | $n | $e"' _ {} | sort > build/shots/results.txt
grep -c . build/shots/results.txt; echo "clean: $(grep -c "^ok.*| $" build/shots/results.txt)"; grep -v "^ok.*| $" build/shots/results.txt | cut -c1-230
