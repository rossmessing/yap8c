#!/bin/bash
# cube_film.sh DIR NAME...: records the pictures official PICO-8 shows for DIR/NAME.p8 (counted clock) to DIR/NAME.ref.raw
# WATCH_SECONDS: how long. WATCH_KEYS: keys to press (sdl_watch.c). BESIDE: carts that the named ones load.
R=$(cd "$(dirname "$0")/.." && pwd); cd "$1" || exit 1; shift
cube() { ssh -S "$R/build/cube/ssh.sock" -o BatchMode=yes root@muos.local "$@"; }
COPYFILE_DISABLE=1 tar --no-xattrs -cf - $(for n in "$@" $BESIDE; do echo $n.p8; done) $(ls *.lua 2>/dev/null) | cube 'mkdir -p /tmp/watch/f; cd /tmp/watch/f; tar -xf -
. /opt/muos/script/var/display.sh; . /opt/muos/script/var/launch.sh; . /opt/muos/script/var/func.sh; SETUP_SDL_ENVIRONMENT skip_blitter
for n in '"$*"'; do echo $n; done | xargs -P 3 -I{} sh -c "mkdir -p h{}/carts; cp *.p8 h{}/carts/; cp *.lua h{}/carts/ 2>/dev/null; WATCH_KEYS='"$WATCH_KEYS"' LD_PRELOAD=/tmp/watch/sdl_watch.so WATCH_SECONDS='"${WATCH_SECONDS:-6}"' WATCH_OUT={}.ref.raw timeout 40 /tmp/pico-8/pico8_64 -home h{} -windowed 0 -run h{}/carts/{}.p8 > {}.log 2>&1"
tar -cf - *.ref.raw *.log | gzip -1; rm -f *.ref.raw *.log' | tar -xzf -
