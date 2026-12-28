#!/bin/bash
# same_as.sh [COMMIT]: does yap8c still show the same pictures as at COMMIT (the last one, unless named)?
# Builds that version in build/same, and lets both play everything in build/replay (see replay.py). For changes that should
# change nothing. For the others, replay.py --again tells whether they brought it closer to PICO-8.
cd "$(dirname "$0")/.." || exit 1
C=$(git rev-parse --short "${1:-HEAD}^{commit}") || exit 1
export D=$PWD/build/same OLD=$PWD/build/same/$C
ls build/replay/*.txt > /dev/null 2>&1 || { echo "no recordings: see tools/replay.py"; exit 77; }
if [ ! -x $OLD/yap8c_replay ]; then
    mkdir -p $D; rm -rf $D/src-$C; mkdir $D/src-$C; git archive $C | tar -x -C $D/src-$C
    { cmake -S $D/src-$C -B $OLD && cmake --build $OLD -j8 --target yap8c_replay; } > $D/build.txt 2>&1 || { tail -3 $D/build.txt; exit 1; }
    rm -r $D/src-$C
fi
cmake --build build -j8 --target yap8c_replay > /dev/null || exit 1
one() {
    n=$1; c=build/replay/$n.p8
    [ -d build/replay/$n.d ] && c=build/replay/$n.d/$(sed -n 's/^cart //p' build/replay/$n.txt)
    [ -f "$c" ] || exit 0
    m=--show; grep -q "stop watching" "$c" && m=--free
    for v in $OLD build; do PICS=/dev/null COUNT=0 perl -e 'alarm 60; exec @ARGV' $v/yap8c_replay $m "$c" build/replay/$n.txt < /dev/null 2> /dev/null; done > $D/$n.both
    # each half is what one version printed
    awk -v n="$n" '/^pic / {p[++k] = $2} END {h = k / 2; if (k % 2) {print "differs", n, "in the number of pictures"; exit}
        for (i = 1; i <= h; i++) if (p[i] != p[h + i]) {print "differs", n, "from picture", i, "of", h; exit} print "same", n, h}' $D/$n.both
    rm $D/$n.both
}
export -f one
ls build/replay | sed -n 's/\.txt$//p' | xargs -P 6 -I{} bash -c 'one {}' | awk '
    /^differs/ {print; bad++} /^same/ {p += $NF; good++} END {print good + 0 " recordings the same (" p + 0 " pictures), " bad + 0 " not"; exit bad > 0}'
