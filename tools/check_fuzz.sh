#!/bin/bash
# Runs made-up carts, and damaged copies of the ones in build/carts, in a build that notices bad memory use. See fuzz.cpp.
# check_fuzz.sh [SEED [SECONDS]]: without a seed always the same ones. Another seed, such as $RANDOM, finds other things.
cd "$(dirname "$0")/.." || exit 1
export ASAN_OPTIONS=detect_leaks=0 # as on a Mac, which can't: the program ends in the middle of things
B=build/asan; O=build/check/fuzz; mkdir -p $O; rm -f $O/*
cmake -S . -B $B -DCMAKE_BUILD_TYPE=RelWithDebInfo -DCMAKE_CXX_FLAGS="-fsanitize=address,undefined -fno-sanitize=function,vptr,alignment -fno-omit-frame-pointer -DYAP8C_GUARD=65536" > /dev/null || exit 1
cmake --build $B -j8 --target yap8c_fuzz > $O/build.txt 2>&1 || { grep error $O/build.txt; exit 1; }
seed=${1:-1} time=${2:-0}
for i in 0 1 2 3; do
    carts=; [ $((i % 2)) = 1 ] && { [ -d build/carts ] || continue; carts=build/carts; }
    n=900; [ $time = 0 ] || n=100000000
    ( SLOW=10 $B/yap8c_fuzz $(((seed * 4 + i) * 1000000)) $n $carts > $O/$i.txt 2> $O/$i.log & p=$!
      [ $time = 0 ] || { sleep $time; kill $p 2> /dev/null; }
      wait $p; c=$?; [ $c = 0 ] || [ $c = 143 ] || echo "ended with $c, seed $(tr '\r' '\n' < $O/$i.log | grep -a -E '^[0-9]+ ' | tail -1)" >> $O/$i.txt ) &
done 2> /dev/null; wait
found=$(cat $O/*.log | tr '\r' '\n' | grep -a -E "runtime error|ERROR: |SUMMARY" | sort -u | head)
cat $O/?.txt
[ -n "$found" ] && echo "$found"
grep -q "ended with" $O/?.txt && found=1 # also when something was too slow
[ -z "$found" ] && echo "nothing found in $(cat $O/*.log | tr '\r' '\n' | grep -a -c -E '^[0-9]+ $') carts"
[ -z "$found" ]
