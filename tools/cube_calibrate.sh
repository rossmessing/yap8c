#!/bin/bash
# Captures CPU costs from the user's own PICO-8, already copied to the handheld.
# Runs together: virtual cycles do not depend on how busy the device is.
cd "$(dirname "$0")/.." || exit 1
D=build/probes
cube() { ssh -S build/cube/ssh.sock -o BatchMode=yes root@muos.local "$@"; }
COPYFILE_DISABLE=1 tar --no-xattrs -C $D -cf - $(cd $D && ls *.p8) | cube 'mkdir -p /tmp/pico-8/probes && tar -C /tmp/pico-8/probes -xf -'
cube 'cd /tmp/pico-8 && for f in '"$*"'; do (timeout 50 ./pico8_64 -home /tmp/pico-8/home-$f -x probes/$f.p8 > probes/$f.ref 2>&1) & done; wait; cd probes && tar -cf - *.ref' | tar -C $D -xf -
for f in "$@"; do echo "$f: $(tail -1 "$D/$f.ref")"; done
