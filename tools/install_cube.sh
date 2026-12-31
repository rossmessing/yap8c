#!/bin/bash
# Installs the built core on a muOS handheld, with dist/install/muos.sh, which says what it changes.
# tools/install_cube.sh, with the ssh connection in build/cube/ssh.sock open.
set -eu
cd "$(dirname "$0")/.."
cube() { ssh -S build/cube/ssh.sock -o BatchMode=yes root@muos.local "$@"; }
T=build/cube/install; mkdir -p $T
cp build/cube/yap8c_libretro.so dist/yap8c_libretro.info $T/; cp dist/install/muos.sh $T/install.sh
COPYFILE_DISABLE=1 tar --no-xattrs -C $T -cf - yap8c_libretro.so yap8c_libretro.info install.sh |
    cube 'set -eu; T=/tmp/yap8c-install; mkdir -p $T; tar -C $T -xf -; sh $T/install.sh'
