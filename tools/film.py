#!/usr/bin/env python3
"""film.py in.raw out.ppm [HOW_MANY]: a contact sheet of pictures recorded by watch.cpp or sdl_watch.c."""
import re, sys
C = [int(x, 16) for x in re.findall(r"0x([0-9a-f]{6})", open(__file__.replace("film.py", "palette32.h")).read())]
P = [bytes((c >> 16, c >> 8 & 255, c & 255)) for c in C]
d = open(sys.argv[1], "rb").read(); n = len(d) // 16384; k = int(sys.argv[3]) if len(sys.argv) > 3 else 12
pick = [i * (n - 1) // max(1, min(k, n) - 1) for i in range(min(k, n))]; per = 6
rows = []
for r in range(0, len(pick), per):
    for y in range(130):
        rows.append(b"".join((b"".join(P[v] for v in d[i*16384+y*128:i*16384+y*128+128]) if y < 128 else b"\x80" * 384) + b"\x80" * 6 for i in pick[r:r+per]) + b"\x80" * 390 * (per - len(pick[r:r+per])))
open(sys.argv[2], "wb").write(b"P6 %d %d 255\n" % (130 * per, len(rows)) + b"".join(rows))
