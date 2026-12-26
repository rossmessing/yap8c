#!/bin/bash
# vm_steady.sh DIR OUT NAME...: runs DIR/NAME.p8 in the user's own PICO-8 inside the Linux machine "yap8c"
# (tools/vm_setup.sh) with a counted clock (sdl_watch.c), and leaves what each printed in OUT/NAME.ref.
# DIR and OUT are under build/. DIR/NAME.keys, if there, holds the keys to press. WATCH_SECONDS: how long (40).
R=$(cd "$(dirname "$0")/.." && pwd); cd "$R" || exit 1
D=$(cd "$1" && pwd); mkdir -p "$2"; O=$(cd "$2" && pwd); shift 2
printf '%s\n' "$@" | colima ssh -p yap8c -- env B="$R/build" D="$D" O="$O" S="${WATCH_SECONDS:-40}" J="${JOBS:-6}" sh -c '
w=$(mktemp -d); cd $w; export B D O S
xargs -P $J -I{} sh -c "mkdir -p h{}; cp $D/{}.p8 .; WATCH_KEYS=\"\$(cat $D/{}.keys 2>/dev/null)\" LD_PRELOAD=$B/vm/sdl_watch.so SDL_VIDEODRIVER=dummy WATCH_SECONDS=$S WATCH_OUT=/dev/null timeout 60 $B/ref/pico-8/pico8_64 -home h{} -windowed 0 -run {}.p8 > {}.ref 2>&1; cp {}.ref $O/"
cd /; rm -r "$w"'
