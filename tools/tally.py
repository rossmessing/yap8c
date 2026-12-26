#!/usr/bin/env python3
"""tally.py index.txt results.txt: sums up the three-way comparison of real carts."""
import sys, collections
name = {l.split("\t")[0]: l.rstrip("\n").split("\t")[2] for l in open(sys.argv[1]) if "\t" in l}
R = collections.defaultdict(dict)
for l in open(sys.argv[2]):
    w = l.split()
    if len(w) == 15 and w[3] == "ref": R[w[0]][w[2]] = dict(tier=int(w[1]), ref=int(w[4]), same=int(w[8]), other=int(w[6]), typ=int(w[12]), most=int(w[14]))
c = collections.Counter()
for k in sorted(R):
    r = R[k]; y, p, a = r.get("yap8c"), r.get("picante8"), r.get("again")
    if not y or not p: print("incomplete", k, name.get(k)); continue
    steady = y["same"] == y["ref"] or (a and a["same"] == a["ref"])
    group = "nothing to compare" if y["ref"] < 2 else "changes between runs of PICO-8" if not steady else "random numbers differ" if y["tier"] > 2 else "fair"
    for n, v in (("yap8c", y), ("Picante8", p)): c[group, n, "same" if v["same"] == v["ref"] else "differs"] += 1
    if y["same"] != y["ref"]: print(f'{k} {group:32} tier {y["tier"]} yap8c {y["same"]}/{y["ref"]} typ {y["typ"]} most {y["most"]} | Picante8 {p["same"]}/{p["ref"]} | again {a and a["same"]} | {name.get(k)}')
for k, v in sorted(c.items()): print(*k, v)
