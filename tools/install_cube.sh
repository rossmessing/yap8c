#!/bin/bash
# Installs the built core on a muOS handheld, next to the cores already there.
# tools/install_cube.sh, with the ssh connection in build/cube/ssh.sock open.
# Changes no muOS files: the core list goes in muOS's place for a user's own copy,
# made from the built-in list. Run again after a muOS update to pick up its new list.
# To undo, delete the three files named below.
set -eu
cd "$(dirname "$0")/.."
cube() { ssh -S build/cube/ssh.sock -o BatchMode=yes root@muos.local "$@"; }
T=build/cube/install; mkdir -p $T
cp build/cube/yap8c_libretro.so dist/yap8c_libretro.info $T/
COPYFILE_DISABLE=1 tar --no-xattrs -C $T -cf - yap8c_libretro.so yap8c_libretro.info | cube 'set -eu
T=/tmp/yap8c-install; mkdir -p $T; tar -C $T -xf -
CORE=/opt/muos/share/core/yap8c_libretro.so
INFO=/opt/muos/share/emulator/retroarch/info/yap8c_libretro.info
LIST=/mnt/mmc/MUOS/info/manifest/core.json
FROM=/opt/muos/share/info/manifest/core.json
if [ -f $LIST ] && ! jq -e ".[\"PICO-8\"].libretro.yap8c" $LIST >/dev/null; then echo "$LIST exists and is not ours: adding to it"; FROM=$LIST; cp $LIST $LIST.before-yap8c; fi
jq --indent 4 ".[\"PICO-8\"].libretro.yap8c = {\"name\": \"yap8c\", \"core\": \"yap8c_libretro.so\"}" $FROM > $T/core.json
[ "$(jq length $T/core.json)" = "$(jq length $FROM)" ]
cp $T/yap8c_libretro.so $CORE.new; chmod 755 $CORE.new; mv $CORE.new $CORE
cp $T/yap8c_libretro.info $INFO
cp $T/core.json $LIST; sync
ls -la $CORE $INFO $LIST'
