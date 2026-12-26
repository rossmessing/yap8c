#!/bin/bash
# Plays build/probes/FIRST.p8 in the user's own PICO-8 on the handheld as a normal game, off
# screen, with the other named carts beside it: cube_load.sh SECONDS FIRST [OTHERS...]
cd "$(dirname "$0")/.." || exit 1
cube() { ssh -S build/cube/ssh.sock -o BatchMode=yes root@muos.local "$@"; }
s=$1; shift
COPYFILE_DISABLE=1 tar --no-xattrs -cf - -C "$PWD/build/cube" sdl_tap.so -C "$PWD/build/probes" $(for n in "$@"; do [ -f build/probes/$n.p8 ] && echo $n.p8 || echo $n.p8.png; done) | cube 'mkdir -p /tmp/pico-8/home-keep/carts; tar -C /tmp/pico-8/home-keep/carts -xf -
. /opt/muos/script/var/display.sh; . /opt/muos/script/var/launch.sh; . /opt/muos/script/var/func.sh; SETUP_SDL_ENVIRONMENT skip_blitter
cd /tmp/pico-8/home-keep/carts; LD_PRELOAD=./sdl_tap.so TAP_OUT=/dev/null timeout '$s' /tmp/pico-8/pico8_64 -home /tmp/pico-8/home-keep -windowed 0 -run "$(ls '$1'.p8* | head -1)" 2>&1' | grep -v "^$\|^tap:"
