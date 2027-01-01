#!/usr/bin/env python3
"""Plays the carts of tests/heard in yap8c and compares every tick (183 samples) with what PICO-8 played.

  exact_sound.py [NAME...]          fails when more ticks differ than we know of (KNOWN)
  exact_sound.py --ask [NAME...]    records PICO-8 first, in the Linux machine of vm_setup.sh, to build/snd/heard

Sounds that 20 silent ticks separate are compared one by one: when a sound starts can differ by a tick or two, as sfx() is
called by a thread of its own there. No noise in these carts, as that is random."""
import array, os, shutil, subprocess, sys
from concurrent.futures import ThreadPoolExecutor
R = os.path.dirname(os.path.dirname(os.path.abspath(__file__))); B = R + "/build"; O = B + "/snd/heard"; T = 183
START = 96208 # where a cart begins in PICO-8's recording
KNOWN = {"cut1": 19, "cut2": 8, "fades": 4, "back1": 2, "back2": 2, "first1": 2, "first2": 6, "slides": 6, "faint_in": 4, "parts": 100} # nearly all one sample, where a sawtooth jumps. In parts a few cuts come a tick later in PICO-8
LOUD = {"fades"} # sound without a break, where one early tick shifts all that follows: only how loud it is, 8 ticks at a time

def ask(n):
    shutil.copy(f"{R}/tests/heard/{n}.p8", O)
    subprocess.run(["colima", "ssh", "-p", "yap8c", "--", "sh", "-c", f"""w=$(mktemp -d); cd $w; mkdir h; cp {O}/{n}.p8 .
WATCH_SECONDS=30 WATCH_OUT=/dev/null WATCH_SOUND=$w/sound LD_PRELOAD={B}/vm/sdl_watch.so SDL_VIDEODRIVER=dummy timeout 100 {B}/ref/pico-8/pico8_64 -home h -root_path $w -windowed 0 -run {n}.p8 > log 2>&1; cp sound {O}/{n}.raw; cd /; rm -r $w"""], stdin=subprocess.DEVNULL, capture_output=True)
    print(f"{n}: " + ("recorded" if os.path.exists(f"{O}/{n}.raw") else "no answer"), flush=True)

def rms(a): return (sum(q * q for q in a) / max(len(a), 1)) ** .5
def check(n):
    cart = f"{R}/tests/heard/{n}.p8"
    if not os.path.exists(f"{O}/{n}.raw") or open(cart).read() != open(f"{O}/{n}.p8").read(): return None
    open(f"{O}/{n}.txt", "w").write(f"yap8c play 1\ncart {n}.p8\nseed 00000001\nend 1200\n")
    subprocess.run([B + "/yap8c_replay", "--free", cart, f"{O}/{n}.txt"], env=dict(os.environ, SOUND=f"{O}/{n}.ours", PICS=os.devnull, COUNT="0"), stdout=subprocess.DEVNULL)
    x, y = (array.array("h", open(f"{O}/{n}.{w}", "rb").read()) for w in ("ours", "raw")); y = y[START:]
    if n in LOUD:
        a, b = ([rms(v[i * T:i * T + 8 * T]) for i in range(0, min(len(x), len(y)) // T - 16, 1)] for v in (x, y))
        return len(a), [t for t in range(4, len(a) - 4) if min(abs(a[t] - b[t + d]) for d in range(-4, 5)) > 30 + .02 * b[t]]
    size = min(len(x), len(y)) // T - 3; loud = [max(map(abs, x[t * T:t * T + T])) > 50 for t in range(size)]
    begins = [t for t in range(1, size) if loud[t] and not any(loud[max(0, t - 20):t])]; bad = []; ticks = 0
    for k, b in enumerate(begins):
        e = begins[k + 1] - 20 if k + 1 < len(begins) else size; best = None
        def off(t, shift): u, v = x[t * T:t * T + T], y[(t + shift) * T:(t + shift) * T + T]; return rms([p - q for p, q in zip(u, v)]) > 25 + .015 * rms(v)
        for shift in (0, -1, 1, -2, 2):
            l = [t for t in range(b, e) if off(t, shift)]
            if best is None or len(l) < len(best): best, at = l, shift
        if len(best) > 2: # a second sound that cuts the first short can be a tick early or late too
            for shift in (at - 1, at + 1):
                l = best[:1] + [t for t in range(best[0] + 1, e) if off(t, shift)]
                if len(l) < len(best): best = l
        ticks += e - b; bad += best
    return ticks, bad

if __name__ == "__main__":
    os.makedirs(O, exist_ok=True); a = sys.argv[1:]; asking = a[:1] == ["--ask"]
    names = a[asking:] or sorted(f[:-3] for f in os.listdir(R + "/tests/heard") if f.endswith(".p8"))
    if asking:
        with ThreadPoolExecutor(5) as e: list(e.map(ask, names))
    with ThreadPoolExecutor(6) as e: r = list(e.map(check, names))
    worse = missing = 0
    for n, x in zip(names, r):
        if not x: print(f"{n}: no recording of this version of the cart. Run tools/exact_sound.py --ask {n}"); missing += 1; continue
        over = len(x[1]) > KNOWN.get(n, 0) or x[0] < 100; worse += over
        print(f"{n}: {len(x[1])} of {x[0]} ticks differ" + (f", WORSE than the {KNOWN.get(n, 0)} we know of: tick " + " ".join(map(str, x[1][:12])) if over else ""))
    print(f"{len(names) - missing - worse} of {len(names)} carts play as in PICO-8")
    sys.exit(1 if worse else 77 if missing else 0)
