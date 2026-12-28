#!/usr/bin/env python3
"""Plays the live carts (live_carts.py) in yap8c and compares them with PICO-8, which ask_sound.sh or cube_sound.sh recorded.

  live_compare.py NAME...    what stat() said about the sound at each frame, and how loud each half second was (needs numpy)
  live_compare.py --check    only stat(), for all; fails when it differs more than we know of. PICO-8's own thread for sound
                             isn't in step with its frames, so an answer also counts as right a frame sooner or later."""
import os, subprocess, sys
HERE = os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0, HERE)
os.chdir(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "build", "snd"))
def frames(text): return [l.split() for l in text.splitlines() if l[:1] == "f" and l[1:2].isdigit()]
only = os.environ.get("ONLY")
names = ["46", "47", "48", "49", "50", "51", "52", "53", "pattern54", "played55", "ticks56", "music57"] + [str(i) for i in range(16, 27)] + ["108", "109", "result"]
LOOSE = {"ticks56": 3, "26": 3, "50": 1, "51": 1, "52": 1, "53": 1}
KNOWN = {"flow": 19, "fade": 8, "pcm": 43} # single frames, and how full the buffer of serial() is
def check(n):
    cart = open(n + ".p8").read(); fresh = {}
    import live_carts, tempfile
    with tempfile.TemporaryDirectory() as d: live_carts.write(d); fresh = open(f"{d}/{n}.p8").read()
    if cart != fresh or not os.path.exists(f"ref/{n}.log"): print(f"{n}: no recording of this version of the cart. Run tools/ask_sound.sh {n}"); return False
    log = subprocess.run(["../yap8c_run", n + ".p8", "2000"], capture_output=True, text=True).stdout
    ours, theirs = frames(log), frames(open(f"ref/{n}.log", errors="replace").read())
    k = min(len(ours), len(theirs)); off = {}
    for i, name in enumerate(names):
        if 12 <= i < 22: continue
        near = lambda a, b: a == b or name in LOOSE and "-1" not in (a, b) and abs(float(a) - float(b)) <= LOOSE[name]
        bad = [f for f in range(1, k - 1) if not any(near(ours[f][i + 1], theirs[f + x][i + 1]) for x in (0, -1, 1))]
        if bad: off[name] = bad
    total = sum(map(len, off.values())); worse = total > KNOWN.get(n, 0) or k < len(theirs) - 5
    print(f"{n}: {k} frames, {total} answers differ" + (f", known {KNOWN.get(n, 0)}: " + ", ".join(f"stat {a} {len(b)} from frame {b[0]}" for a, b in off.items()) if worse else ""))
    return not worse
if sys.argv[1:] == ["--check"]:
    if not os.path.exists("ref/pick.log"): print("no recordings: run tools/ask_sound.sh"); sys.exit(77)
    sys.exit(not all([check(n) for n in ("flow", "fade", "pick", "loop", "hw", "pcm", "twin", "cross", "busy", "taken", "ties")]))
import numpy as np
for n in sys.argv[1:]:
    log = subprocess.run(["../yap8c_run", n + ".p8", "2000"], capture_output=True, text=True, env=dict(os.environ, SOUND=n + ".out")).stdout
    ours, theirs = frames(log), frames(open(f"ref/{n}.log", errors="replace").read())
    print(f"== {n}: {len(ours)} frames, theirs {len(theirs)}")
    for i, name in enumerate(names):
        if 12 <= i < 22 and not os.environ.get("OLD"): continue # 16..25 say what 46..55 do
        bad = [(int(a[0][1:]), a[i + 1], b[i + 1]) for a, b in zip(ours, theirs) if a[i + 1] != b[i + 1]]
        if bad: print(f"  stat {name}: {len(bad)} differ (frame, ours, theirs):", *bad[:int(os.environ.get("SHOW", 6))])
    a = np.fromfile(n + ".out", "<i2").astype(float); b = np.fromfile(f"ref/{n}.raw", "<i2").astype(float)
    if b.size > a.size * 1.6: b = b[::2]
    size = 1 << 21; m = len(theirs) * 368 + 4000
    c = np.fft.irfft(np.fft.rfft(np.abs(b), size) * np.conj(np.fft.rfft(np.abs(a[:m]), size)), size); lag = int(np.argmax(c)); lag = lag - size if lag > size // 2 else lag
    b = b[lag:] if lag > 0 else np.concatenate([np.zeros(-lag), b]); k = min(len(a), len(b), m); a, b = a[:k], b[:k]
    print(f"  sound: theirs {lag} samples later; loudness by half second, ours/theirs:")
    print("  ", " ".join("%d/%d" % (np.sqrt((x ** 2).mean()), np.sqrt((y ** 2).mean())) for x, y in ((a[i:i + 11025], b[i:i + 11025]) for i in range(0, k, 11025))))
