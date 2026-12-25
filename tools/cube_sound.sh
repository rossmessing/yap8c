#!/bin/bash
# Runs build/snd/NAME.p8 in PICO-8 on the handheld, silently and off screen. Brings back
# the sounds each one exports and what it played (NAME.raw), into build/snd/ref.
cd "$(dirname "$0")/.." || exit 1; mkdir -p build/snd/ref build/cube
[ build/cube/sdl_tap.so -nt tools/sdl_tap.c ] || zig cc -target aarch64-linux-gnu.2.28 -shared -fPIC -O2 -s -o build/cube/sdl_tap.so tools/sdl_tap.c -lpthread
cube() { ssh -S build/cube/ssh.sock -o BatchMode=yes root@muos.local "$@"; }
cp build/cube/sdl_tap.so build/snd/
COPYFILE_DISABLE=1 tar --no-xattrs -C build/snd -cf - sdl_tap.so $(for n in "$@"; do echo $n.p8; done) | cube 'mkdir -p /tmp/pico-8/snd && tar -C /tmp/pico-8/snd -xf -'
cube 'cd /tmp/pico-8/snd; . /opt/muos/script/var/display.sh; . /opt/muos/script/var/launch.sh; . /opt/muos/script/var/func.sh; SETUP_SDL_ENVIRONMENT skip_blitter; rm -rf out-*
for n in '"$*"'; do (mkdir -p out-$n/h; LD_PRELOAD=./sdl_tap.so TAP_OUT=out-$n/$n.raw ../pico8_64 -home out-$n/h -windowed 0 -run $n.p8 > out-$n/$n.log 2>&1 & p=$!
 for i in $(seq 50); do sleep 1; grep -q "^done" out-$n/$n.log && break; kill -0 $p 2>/dev/null || break; done; kill $p 2>/dev/null; mv out-$n/h/carts/*.wav out-$n/ 2>/dev/null; rm -rf out-$n/h; echo "$n: $(tail -1 out-$n/$n.log) ($i s)" >&2) & done; wait
tar -cf - out-* | gzip -1; rm -r out-*' 2>&1 >build/snd/ref.tgz | grep -v "^$"
tar -C build/snd/ref --strip-components 1 -xzf build/snd/ref.tgz
