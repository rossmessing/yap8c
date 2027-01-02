#!/bin/sh
# Installs yap8c on a muOS handheld, next to the cores already there. Run it on the device, with the core and its .info beside it.
# Changes no muOS files: the core list goes in muOS's place for a user's own copy,
# made from the built-in list, or added to a list that you already have. Run again after a muOS update to pick up its new list.
# To undo, delete the three files named below. ROOT is only for trying this script elsewhere.
set -eu
cd "$(dirname "$0")"
ROOT=${ROOT:-}
CORE=$ROOT/opt/muos/share/core/yap8c_libretro.so
INFO=$ROOT/opt/muos/share/emulator/retroarch/info/yap8c_libretro.info
LIST=$ROOT/mnt/mmc/MUOS/info/manifest/core.json
FROM=$ROOT/opt/muos/share/info/manifest/core.json
[ -f "$FROM" ] || { echo "No $FROM. Is this muOS, in a version with a list of cores there? Nothing was changed."; exit 1; }
if [ -f "$LIST" ] && ! jq -e '.["PICO-8"].libretro.yap8c' "$LIST" >/dev/null; then echo "$LIST exists and is not ours: adding to it"; FROM=$LIST; cp "$LIST" "$LIST.before-yap8c"
elif [ -f "$LIST.before-yap8c" ] && [ -f "$LIST" ]; then FROM=$LIST; fi # somebody else's list with ours added: keep it
# "governor" asks for full clock, as muOS does for mGBA: otherwise light games run at the lowest one, and sound stops for a moment
# whenever one suddenly gets busy. muOS uses it when the core is chosen for a folder or game, and it can be changed there.
NEW=$(mktemp)
jq --indent 4 '.["PICO-8"].libretro.yap8c = {"name": "yap8c", "core": "yap8c_libretro.so", "governor": "performance"}' "$FROM" > "$NEW"
[ "$(jq length "$NEW")" = "$(jq length "$FROM")" ]
cp yap8c_libretro.so "$CORE.new"; chmod 755 "$CORE.new"; mv "$CORE.new" "$CORE"
cp yap8c_libretro.info "$INFO"
mkdir -p "$(dirname "$LIST")"; cp "$NEW" "$LIST"; rm "$NEW"; sync
ls -la "$CORE" "$INFO" "$LIST"
