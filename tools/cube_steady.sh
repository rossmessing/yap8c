#!/bin/bash
# cube_steady.sh NAME...: like cube_calibrate.sh, but with SDL's clock counted instead of real
# (sdl_watch.c), so the result does not depend on how busy the handheld is.
cd "$(dirname "$0")/.." || exit 1
D=build/probes
cube() { ssh -S build/cube/ssh.sock -o BatchMode=yes root@muos.local "$@"; }
COPYFILE_DISABLE=1 tar --no-xattrs -cf - -C "$PWD/$D" $(for n in "$@"; do echo $n.p8; done) | cube 'mkdir -p /tmp/watch/s; cd /tmp/watch/s; tar -xf -
. /opt/muos/script/var/display.sh; . /opt/muos/script/var/launch.sh; . /opt/muos/script/var/func.sh; SETUP_SDL_ENVIRONMENT skip_blitter
for n in '"$*"'; do echo $n; done | xargs -P 3 -I{} sh -c "LD_PRELOAD=/tmp/watch/sdl_watch.so WATCH_SECONDS=40 WATCH_OUT=/dev/null timeout 40 /tmp/pico-8/pico8_64 -home h{} -windowed 0 -run {}.p8 > {}.ref 2>&1"
tar -cf - '"$(for n in "$@"; do echo $n.ref; done | tr '\n' ' ')" | tar -C $D -xf -
