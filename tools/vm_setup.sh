#!/bin/bash
# Makes the small Linux machine that tools/vm_steady.sh and tools/fuzz.py run PICO-8 in, on a Mac with an ARM
# processor and Homebrew's colima. You need your own copy of PICO-8: unpack its Raspberry Pi version to build/ref/pico-8.
set -eu
cd "$(dirname "$0")/.."
[ -f build/ref/pico-8/pico8_64 ] || { echo "No build/ref/pico-8/pico8_64"; exit 1; }
mkdir -p build/vm; cp tools/sdl_watch.c tools/palette32.h build/vm/
I=${COLIMA_HOME:-$HOME/.colima}/_lima/colima-yap8c
if colima status -p yap8c > /dev/null 2>&1; then :
elif [ -d "$I" ]; then # colima itself can't restart it: it takes the 20 GB disk for a 10 GB one and stops
    sed -i '' 's/^disk: .*/disk: 20GiB/' "$I/lima.yaml"
    LIMA_HOME=${I%/*} limactl start --tty=false colima-yap8c
else colima start -p yap8c --runtime none --activate=false --vm-type vz --cpu 6 --memory 2 --disk 20 --mount "$PWD/build:w"
fi
colima ssh -p yap8c -- sh -c "command -v gcc > /dev/null && ldconfig -p | grep -q libSDL2-2 || { sudo apt-get update -qq; sudo apt-get install -y -qq --no-install-recommends libsdl2-2.0-0 gcc libc6-dev; }
cd '$PWD/build/vm' && gcc -O2 -shared -fPIC sdl_watch.c -o sdl_watch.so -ldl"
