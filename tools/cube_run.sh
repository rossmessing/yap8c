#!/bin/bash
# Runs the benchmark and the PICO-8 CPU calibration on a handheld, over an SSH
# connection already opened at build/cube/ssh.sock.
cd "$(dirname "$0")/.." || exit 1
export COPYFILE_DISABLE=1
cube() { ssh -S build/cube/ssh.sock -o BatchMode=yes root@muos.local "$@"; }
tar --no-xattrs -C build/cube -cf - yap8c-bench | cube 'tar -C /tmp -xf - && sh /tmp/yap8c-bench/run.sh' 2>&1 | tee build/cube/results.txt
echo ======
tar --no-xattrs -C build/ref -cf - pico-8 | cube 'tar -C /tmp -xf - && cd /tmp/pico-8 && timeout 60 ./pico8_64 -home /tmp/pico-8/home -x calibrate.p8 2>&1; echo "exit $?"' | tee build/cube/pico8-cpu.txt
