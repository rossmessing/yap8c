#!/bin/bash
# Packs the builds of .github/workflows/build.yml for people to download: tools/package.sh IN OUT
# IN has a folder for each build, OUT gets the zips and SHA256SUMS.txt. With TAG=v0.1 it makes sure that the core says so too.
set -eu
cd "$(dirname "$0")/.."
IN=$1; mkdir -p "$2"; OUT=$(cd "$2" && pwd)
V=$(sed -n 's/^display_version = "\(.*\)"/\1/p' dist/yap8c_libretro.info)
grep -q "\"$V %08x\"" src/libretro/libretro.cpp || { echo "libretro.cpp and the .info file name different versions"; exit 1; }
[ -z "${TAG:-}" ] || [ "$TAG" = "v$V" ] || { echo "The tag is $TAG, but the core is $V"; exit 1; }
T=$(mktemp -d); trap 'rm -r "$T"' EXIT
start() { # NAME TEXT: a folder with what belongs into every zip
    D=$T/yap8c-$V-$1; mkdir -p "$D/licences"
    { echo "yap8c $V, a PICO-8 core for RetroArch"; echo; cat "dist/install/$2.txt"; echo
      echo "yap8c is not affiliated with or endorsed by Lexaloffle. It comes without games. Buy PICO-8: https://www.lexaloffle.com/pico-8.php"
      echo "Licence: GPL-3.0-or-later. The source of this version: https://github.com/rossmessing/yap8c/tree/${TAG:-$(git rev-parse HEAD)}"; } > "$D/README.txt"
    cp LICENSE "$D/licences/yap8c.txt"
    cp third_party/lodepng/LICENSE "$D/licences/LodePNG.txt"
    cp third_party/wabt/LICENSE "$D/licences/wabt.txt"
    cp third_party/box_libraries/*.txt "$D/licences/"
    sed -n '/^\* Copyright (C) 1994/,/^\*\*\*\*/p' third_party/z8lua/lua.h | sed '$d; s/^\* \{0,1\}//' > "$D/licences/Lua.txt"
    grep -q "Permission is hereby granted" "$D/licences/Lua.txt"
    sed -n '/^## Licence and credits/,$p' README.md > "$D/licences/credits.md"
    [ "$1" = android ] || cp dist/yap8c_libretro.info "$D/"
}
pack() { (cd "$T" && rm -f "$OUT/$(basename "$D").zip" && zip -qrX "$OUT/$(basename "$D").zip" "$(basename "$D")"); }
start windows-x64 windows; cp "$IN/windows-x64/yap8c_libretro.dll" "$D/"; pack
start mac mac; cp "$IN/apple/yap8c_libretro.dylib" "$D/"; pack
start linux linux; for a in x86_64 aarch64; do mkdir "$D/$a"; cp "$IN/portable/$a/yap8c_libretro.so" "$D/$a/"; done; pack
start android android; for a in arm64-v8a armeabi-v7a x86_64; do mkdir "$D/$a"; cp "$IN/android/$a/yap8c_libretro_android.so" "$D/$a/"; done; pack
start muos-h700 muos; cp "$IN/portable/muos/yap8c_libretro.so" "$D/"; cp dist/install/muos.sh "$D/install.sh"; pack
cd "$OUT"; if command -v sha256sum > /dev/null; then sha256sum yap8c-*.zip; else shasum -a 256 yap8c-*.zip; fi | tee SHA256SUMS.txt
