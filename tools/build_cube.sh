#!/bin/bash
# Builds the core and its test programs for aarch64 Linux handhelds (H700 and similar).
# Needs zig. Output: build/cube/yap8c_libretro.so and build/cube/yap8c-bench/. With the word core, only the first.
set -eu
cd "$(dirname "$0")/.."
OUT=build/cube/yap8c-bench; OBJ=build/cube/obj
mkdir -p "$OUT" $OBJ/gnu $OBJ/musl
FLAGS="-mcpu=cortex_a53 -std=c++17 -O3 -fPIC -w -fno-strict-aliasing -fwrapv -DNDEBUG -DYAP8C_SPREAD_ON
 -DLUA_USE_LONGJMP -DLUA_USE_ULONGJMP -Ithird_party/z8lua -Ithird_party/eris -Ithird_party/lodepng -Isrc"
GNU="aarch64-linux-gnu.2.28"; MUSL="aarch64-linux-musl"
export FLAGS OBJ
touch -r "$(ls -t src/*.h src/box/*.h third_party/z8lua/*.h third_party/lodepng/*.h tools/build_cube.sh | head -1)" $OBJ/newest # headers changed: rebuild all
compile() { # abi target files...
    local abi=$1 target=$2; shift 2
    printf '%s\n' "$@" | ABI=$abi TARGET=$target xargs -P 6 -I{} sh -c 'o=$OBJ/$ABI/$(basename "$1" | tr . _).o; [ "$o" -nt "$1" ] && [ "$o" -nt $OBJ/newest ] && exit 0; case $1 in src/box/*.c) zig cc -target $TARGET $(echo "$FLAGS" | sed s/-std=c++17//) -c "$1" -o "$o";; *) zig c++ -target $TARGET $FLAGS -x c++ -c "$1" -o "$o";; esac' _ {}
}
CORE="$(ls src/*.cpp third_party/z8lua/*.c) third_party/lodepng/lodepng.cpp"
BOX="src/box/box_core.c src/box/box_fast.c src/box/runtime.c src/box/box.cpp src/files.cpp"
if [ "${1:-}" = core ]; then compile gnu $GNU $BOX src/libretro/libretro.cpp
else compile gnu $GNU $CORE ${BOX% *} tools/boxed.cpp src/libretro/libretro.cpp & compile musl $MUSL $CORE tests/state.cpp tools/bench.cpp third_party/eris/eris.c; wait; fi
names() { for f in "$@"; do echo "$OBJ/$ABI/$(basename "$f" | tr . _).o"; done; }
# nodelete: zig libraries only clean up when the program exits, so they must stay loaded.
ABI=gnu; zig c++ -target $GNU -shared -s -Wl,-z,defs -Wl,-z,nodelete -Wl,--version-script=src/libretro/link.T -o build/cube/yap8c_libretro.so $(names $BOX src/libretro/libretro.cpp) -lm
[ "${1:-}" != core ] || exit 0
zig c++ -target $GNU -s -o $OUT/boxed $(names $CORE $BOX tools/boxed.cpp | sort -u) -lm
ABI=musl
zig c++ -target $MUSL -static -s -o $OUT/state_test $(names $CORE tests/state.cpp)
zig c++ -target $MUSL -static -s -o $OUT/bench $(names $CORE tools/bench.cpp third_party/eris/eris.c)
zig c++ -target $GNU -mcpu=cortex_a53 -std=c++17 -O2 -w -s -o $OUT/host tests/host.cpp -ldl
cp tests/lua/torture.lua "$OUT/"
