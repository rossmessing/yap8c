#!/usr/bin/env python3
"""replay_sound.py --ask [NAME...]: plays recordings that replay.py has compared once more in PICO-8, and keeps the sound, in
build/replay/sound. NAME is as in build/replay, without an ending; without any, all that have no sound yet.

  replay_sound.py [NAME...]   plays them in yap8c and compares, 46 ms at a time, how loud 24 bands of frequencies are (heard.cpp):
                              the mean difference; how much of it is chance, which is how far PICO-8 is from itself with sound in
                              blocks, and yap8c from itself with other noise; the share that is the same sample by sample; and
                              the stretches that are clearly different. The worst come first.
  replay_sound.py --again     only says which games sound worse than last time, and fails if any do
  replay_sound.py --keep      takes what is there now as the measure for --again (build/replay/sound/again.json)"""
import json, os, re, shutil, subprocess, sys, tempfile
from concurrent.futures import ThreadPoolExecutor
R = os.path.dirname(os.path.dirname(os.path.abspath(__file__))); B = R + "/build"; O = B + "/replay"; S = O + "/sound"

from pictures import pics, compare as match
def carts(name):
    """The cart as replay.py prepared it, its folder if it has one, and whether it presses its own buttons."""
    d = f"{O}/{name}.d"; first = next(l.split(" ", 1)[1].strip() for l in open(f"{O}/{name}.txt") if l.startswith("cart "))
    f = f"{d}/{first}" if os.path.isdir(d) else f"{O}/{name}.p8"
    return f, os.path.isdir(d), os.path.exists(f) and b"stop watching" in open(f, "rb").read()
def names():
    return sorted(f[:-6] for f in os.listdir(O) if f.endswith(".their") and os.path.exists(f"{O}/{f[:-6]}.txt") and os.path.exists(carts(f[:-6])[0]) and len(pics(f"{O}/{f}")) >= 60)

def ask(name):
    """PICO-8 once more, with the timing of keys that gave the pictures we have. And again with its sound in blocks, as on a
    real computer (.their2, .raw2): how much that changes tells how much is chance. So do other random numbers in yap8c."""
    return ask_one(name, "", None) + "; " + ask_one(name, "2", True)

def ask_one(name, second, blocks):
    cart, several, free = carts(name); want = [p[0] for p in pics(f"{O}/{name}.their")]
    end = int(next(l.split()[1] for l in open(f"{O}/{name}.txt") if l.startswith("end "))) / 60
    seconds = int(end * (4 if free else 1) + (25 if several else 5)); best = None
    for late in (None,) if free else (0, "steps", 8, 16, 24, -8, 33, 1, 2, 3, 4, 5, 6):
        if late == "steps" and several: continue
        keys = "" if free else f"WATCH_STEPS={O}/{name}.p8.steps" if late == "steps" else f"WATCH_PLAY={O}/{name}.p8.keys WATCH_LATE={late}"
        t = f"{S}/{name}.new{second}"
        subprocess.run(["colima", "ssh", "-p", "yap8c", "--", "sh", "-c", f"""w=$(mktemp -d); cd $w; mkdir h; [ -d '{O}/{name}.cdata' ] && cp -r '{O}/{name}.cdata' h/cdata
cp {f"'{os.path.dirname(cart)}'/*" if several else f"'{cart}'"} .; {'WATCH_MASK=1' if several else ''} {keys} WATCH_HASH=1 WATCH_SECONDS={seconds} WATCH_OUT=/dev/null WATCH_SOUND=$w/sound {'WATCH_BLOCKS=1' if blocks else ''} LD_PRELOAD={B}/vm/sdl_watch.so SDL_VIDEODRIVER=dummy timeout 100 {B}/ref/pico-8/pico8_64 -home h -root_path $w -windowed 0 -run '{os.path.basename(cart)}' > '{t}' 2>&1; cp sound '{t}.raw'; cd /; rm -r $w"""], stdin=subprocess.DEVNULL, capture_output=True)
        if not os.path.exists(t) or not os.path.exists(t + ".raw"): print(f"{name}: no answer", flush=True); continue
        got = [p[0] for p in pics(t)]; n = next((i for i, (a, b) in enumerate(zip(got, want)) if a != b), min(len(got), len(want)))
        if best is None or n > best[0]: best = (n, late); os.replace(t, f"{S}/{name}.their{second}"); os.replace(t + ".raw", f"{S}/{name}.raw{second}")
        if n >= len(want) - 3: break
    for f in (t, t + ".raw"):
        if os.path.exists(f): os.remove(f)
    if not best: return f"{name}: nothing"
    return f"{name}: {best[0]} of {len(want)} pictures as before" + ("" if best[1] is None else f", keys {best[1]}")

def places(a, b, to):
    """Where the pictures that belong together are in the sound of both."""
    pairs = []; match(a, b, pairs)
    open(to, "w").write("".join(f"{a[i][3]} {b[j][3]}\n" for i, j in pairs)); return len(pairs)

def heard(a, b, to, *more):
    return [[float(x) for x in l.split()] for l in subprocess.run([B + "/yap8c_heard", a, b, to, *more], capture_output=True, text=True).stdout.splitlines()]

def listen(name):
    cart, several, free = carts(name); t = f"{S}/{name}"
    for n in ("", "2"): # the second time with other random numbers for noise
        open(t + ".our" + n, "wb").write(subprocess.run([B + "/yap8c_replay", "--free" if free else "--show", cart, f"{O}/{name}.txt"], capture_output=True, env=dict(os.environ, PICS=os.devnull, COUNT="0", SOUND=t + ".ours" + n, DATE=str(int(os.path.getmtime(f"{O}/{name}.their"))), **({"MASK": "1"} if several else {}), **({"NOISE": "1"} if n else {}))).stdout)
    our, their, their2 = pics(t + ".our"), pics(t + ".their"), pics(t + ".their2")
    if places(our, their, t + ".at") < 3 or places(their, their2, t + ".at2") < 3: return "too few pictures to go by"
    places(our, pics(t + ".our2"), t + ".at3"); z = heard(t + ".ours", t + ".ours2", t + ".at3", "still")
    x, y = heard(t + ".ours", t + ".raw", t + ".at"), heard(t + ".raw", t + ".raw2", t + ".at2")
    open(t + ".heard", "w").write("".join(" ".join(f"{v:g}" for v in l) + "\n" for l in x))
    def total(l):
        l = [q for q in l if max(q[2], q[3]) > 100]
        return sum(q[1] for q in l) / max(len(l), 1), (sum(q[2] ** 2 for q in l) / max(sum(q[3] ** 2 for q in l), 1)) ** .5, len(l)
    def stretches(l): # of a fifth of a second or more that are clearly different
        out = []; run = []
        for q in l + [[0, 0, 0, 0, 0]]:
            if q[1] > 5 and max(q[2], q[3]) > 100: run.append(q); continue
            if len(run) >= 4: out.append((run[0][0] / 22050, run[-1][0] / 22050 + .1, sum(r[1] for r in run) / len(run)))
            run = []
        return out
    (d, loud, n), (d2, _, _) = total(x), total(y)
    if not n: return "silent"
    chance = (d2 ** 2 + total(z)[0] ** 2) ** .5
    parted = [p[0] for p in match(our, their)]; until = int(our[parted[0]][3]) / 22050 if parted else 1e9 # from there on they may well play something else
    return d, chance, loud, sum(q[1] == 0 for q in x if max(q[2], q[3]) > 100) / n, sorted(stretches(x), key=lambda b: (b[0] - b[1]) * b[2]), len(stretches(y)), until

os.makedirs(S, exist_ok=True); a = sys.argv[1:]; again = a[:1] == ["--again"]; keep = a[:1] == ["--keep"]; a = a[again or keep:]; MARKS = S + "/again.json"
if again and not os.path.exists(MARKS): print("nothing to compare with: run tools/replay_sound.py --ask, then --keep"); sys.exit(77)
if a[:1] == ["--ask"]:
    with ThreadPoolExecutor(int(os.environ.get("JOBS", 5))) as e:
        for l in e.map(ask, a[1:] or [n for n in names() if not os.path.exists(f"{S}/{n}.raw2")]): print(l, flush=True)
    sys.exit()
from concurrent.futures import ThreadPoolExecutor
def one(n):
    try: return n, listen(n)
    except Exception as e: return n, repr(e)
with ThreadPoolExecutor(8) as e: r = list(e.map(one, a or names()))
r = [q if isinstance(q[1], tuple) else (q[0], (0, q[1])) for q in r]
marks = json.load(open(MARKS)) if os.path.exists(MARKS) else {}
if again: # the sound of a game is the same on every run, so a small margin is enough
    known = [(n, x, marks[n]) for n, x in r if n in marks]; worse = [q for q in known if q[1][0] > q[2][0] + .1 or len(q[1]) == 2 or q[1][3] < q[2][1] - .1]
    for n, x, m in worse: print(f"{n}: WORSE, {m[0]:.2f} dB and {m[1] * 100:.0f}% the same before, now " + (f"{x[0]:.2f} dB and {x[3] * 100:.0f}%" if len(x) > 2 else x[1]))
    good = [x for _, x, _ in known if len(x) > 2]
    print(f"{len(known)} games: {len(worse)} sound worse than before; {sum(x[0] for x in good) / max(len(good), 1):.2f} dB from PICO-8, by chance {sum(x[1] for x in good) / max(len(good), 1):.2f}")
    sys.exit(bool(worse))
if keep: json.dump({**marks, **{n: (round(x[0], 3), round(x[3], 3)) for n, x in r if len(x) > 2}}, open(MARKS, "w"), indent=0); print("kept"); sys.exit()
for n, x in sorted(r, key=lambda q: (-sum(b[1] - b[0] for b in q[1][4] if b[1] < q[1][6]) if len(q[1]) > 2 else 1, q[1][1] - q[1][0] if len(q[1]) > 2 else 0)):
    if len(x) == 2: print(f"{n}: {x[1]}"); continue
    print(f"{n}: {x[0]:.1f} dB, by chance {x[1]:.1f}; loudness {x[2]:.2f}, {x[3] * 100:.0f}% the same" + (f"; the pictures differ from {x[6]:.0f} s on" if x[6] < 1e9 else "") + "".join(f"; {a:.1f}-{b:.1f} s: {d:.0f} dB" for a, b, d in x[4][:4]) + (f" (PICO-8 itself has {x[5]} such places)" if x[4] and x[5] else ""))
