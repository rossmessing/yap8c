#!/bin/bash
# keep_answers.sh [FILE.tgz]: packs everything PICO-8 told us, and our recordings, into one file outside build/, which someone
# may delete at any time. They took hours to collect. The file goes to reference/, which git ignores: PICO-8's output and
# other people's carts must not be published. To get it back: tar -xzf FILE -C build
cd "$(dirname "$0")/.." || exit 1
to=${1:-reference/answers-$(date +%Y%m%d).tgz}; mkdir -p "$(dirname "$to")"; to=$(cd "$(dirname "$to")" && pwd)/$(basename "$to")
cd build || exit 1
{ ls -d carts plays snd/ref probes/*.{p8,ref,keys} snd/*.p8 pace/*.{p8,ref} replay/*.{txt,their,p8,d,cdata,keys,steps} replay/again.json; } 2> /dev/null > check/keep.txt
COPYFILE_DISABLE=1 tar --no-xattrs -czf "$to.part" -T check/keep.txt && mv "$to.part" "$to" && ls -lh "$to" | awk '{print $5, $NF}'
