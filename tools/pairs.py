#!/usr/bin/env python3
"""pairs.py out.ppm NAME.pic...: picture pairs saved by frames.cpp (PICO-8 left, ours right), three pairs a row."""
import re, sys, os
C = [int(x, 16) for x in re.findall(r"0x([0-9a-f]{6})", open(os.path.join(os.path.dirname(os.path.abspath(__file__)), "palette32.h")).read())]
P = [bytes((c >> 16, c >> 8 & 255, c & 255)) for c in C]
d = [p for f in sys.argv[2:] for b in [open(f, "rb").read()] for p in (b[:16384], b[16384:32768])]
W, rows = 3 * (130 + 132), []
for r in range(0, len(d), 6):
    for y in range(132):
        line = b""
        for i, p in enumerate(d[r:r + 6]):
            line += b"".join(P[v & 31] for v in p[y * 128:y * 128 + 128]) if y < 128 else b"\x80" * 384
            line += b"\xff\0\xff" * 4 if i % 2 else b"\x80" * 6
        rows.append(line.ljust(3 * W, b"\0"))
open(sys.argv[1], "wb").write(b"P6 %d %d 255\n" % (W, len(rows)) + b"".join(rows))
