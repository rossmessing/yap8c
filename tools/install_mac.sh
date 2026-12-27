#!/bin/bash
# Builds the core for this Mac, tries it, and puts it into RetroArch. Needs a cart to try: tools/install_mac.sh CART
set -eu
cd "$(dirname "$0")/.."
pgrep -x RetroArch > /dev/null && { echo "Close RetroArch first."; exit 1; }
make -j6 OBJ_DIR=build/mac/obj TARGET=build/mac/yap8c_libretro.dylib > build/mac.log 2>&1 || { tail build/mac.log; exit 1; }
cmake --build build --target yap8c_host > /dev/null
build/yap8c_host build/mac/yap8c_libretro.dylib "$1" 1200 || { echo "Not installed: the new core failed."; exit 1; }
R="$HOME/Library/Application Support/RetroArch/cores"
cp build/mac/yap8c_libretro.dylib "$R/yap8c.new" && mv "$R/yap8c.new" "$R/yap8c_libretro.dylib"
echo "Installed."
