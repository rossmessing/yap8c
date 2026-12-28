#!/bin/bash
# Plays every cart in build/carts in two processes, as two players online do, and compares their states byte by byte. See twin.cpp.
# check_twins.sh          both on this computer
# check_twins.sh vm       the guest in the Linux machine of vm_setup.sh (needs zig): other compiler options, library and addresses
# check_twins.sh intel    the guest as a program for Intel Macs
cd "$(dirname "$0")/.." || exit 1; [ -d build/carts ] || { echo "no carts in build/carts"; exit 77; }
T=build/twins; rm -rf $T/st; mkdir -p $T/st
SRC="third_party/z8lua/*.c src/*.cpp tools/twin.cpp third_party/lodepng/lodepng.cpp"
FLAGS="-std=c++17 -O2 -w -fno-strict-aliasing -fwrapv -Isrc -Ithird_party/z8lua -Ithird_party/lodepng -DLUA_USE_LONGJMP -DLUA_USE_ULONGJMP"
GUEST=build/yap8c_twin; in=()
case $1 in
    vm) GUEST=$T/linux; in=(colima ssh -p yap8c --); zig c++ -target aarch64-linux-musl -fPIE -pie $FLAGS -x c++ $SRC -o $GUEST || exit 1;; # -pie: real cores are at high addresses too
    intel) GUEST=$T/intel; clang++ -arch x86_64 $FLAGS -x c++ $SRC -o $GUEST || exit 1;;
esac
find "$PWD/build/carts" \( -name '*.p8' -o -name '*.png' \) ! -name Splore.p8 -print0 | sort -z > $T/list
xargs -0 -P 4 -n 10 build/yap8c_twin host $T/st < $T/list > /dev/null
"${in[@]}" sh -c "cd '$PWD'; xargs -0 -P 4 -n 10 $GUEST guest $T/st" < $T/list > $T/out.txt 2> /dev/null
rm -r $T/st
grep -v "states the same" $T/out.txt
awk '/states the same/ {s += $1; b += $5} END {print s + 0 " states the same, " b + 0 " carts not"; exit b > 0 || !s}' $T/out.txt
