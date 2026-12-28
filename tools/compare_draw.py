#!/usr/bin/env python3
"""compare_draw.py ref.txt our.txt [scene]: compares screens printed by tests/ref/draw*.p8."""
import sys
def read(p):
    out = {}
    for l in open(p, errors="replace"):
        w = l.split()
        if len(w) == 3 and len(w[2]) == 128 and w[1].isdigit():
            b = w[2]  # each group of 8 hex digits is a little-endian word
            out.setdefault(w[0], {})[int(w[1])] = "".join(b[i:i+8][::-1] for i in range(0, 128, 8))
    return out
ref, our = read(sys.argv[1]), read(sys.argv[2])
bad = 0
for n in ref:
    d = [(x, y) for y in ref[n] for x in range(128) if ref[n][y][x] != our.get(n, {}).get(y, " " * 128)[x]]
    bad += bool(d)
    if d: print(f"{n:14}{len(d):6} pixels differ, first {d[:3]}, x {min(p[0] for p in d)}-{max(p[0] for p in d)} y {min(p[1] for p in d)}-{max(p[1] for p in d)}")
    if len(sys.argv) > 3 and sys.argv[3] == n:
        x0, x1, y0, y1 = (list(map(int, sys.argv[4:8])) + [0, 63, 0, 40])[:4]
        for y in range(y0, y1 + 1):
            print(f"{y:3} " + ref[n][y][x0:x1+1].replace("0", ".") + "  " + our[n][y][x0:x1+1].replace("0", "."))
print(f"{len(ref) - bad} of {len(ref)} scenes identical")
sys.exit(bad > 0 or not ref)
