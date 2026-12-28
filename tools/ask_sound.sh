#!/bin/bash
# ask_sound.sh NAME...: exports the sounds of build/snd/NAME.p8 (from sound_carts.py) in the user's own PICO-8, in the Linux
# machine of vm_setup.sh, to build/snd/ref/NAME_0.wav ... PICO-8 exports the same samples every time, noise included.
# From the carts of live_carts.py it brings back what they print, as build/snd/ref/NAME.log.
# cube_sound.sh does it on a handheld, and also records what a cart plays while it runs, for live_compare.py.
R=$(cd "$(dirname "$0")/.." && pwd); D=$R/build/snd; mkdir -p "$D/ref"
printf '%s\n' "$@" | colima ssh -p yap8c -- env B="$R/build" D="$D" xargs -P 5 -I{} sh -c '
w=$(mktemp -d); cd $w; mkdir h; cp $D/{}.p8 . || exit
LD_PRELOAD=$B/vm/sdl_watch.so SDL_VIDEODRIVER=dummy WATCH_SECONDS=30 WATCH_OUT=/dev/null timeout 80 $B/ref/pico-8/pico8_64 -home h -windowed 0 -run {}.p8 > log 2>&1
grep -a "^f[0-9]\|^done" log > {}.log; [ -s {}.log ] && grep -q "^f0" {}.log && cp {}.log $D/ref/
n=0; for f in $(find . -name "{}_*.wav"); do cp $f $D/ref/; n=$((n+1)); done; echo "{}: $n sounds, $(grep -c . {}.log) lines"; cd /; rm -r $w'
