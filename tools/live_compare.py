#!/usr/bin/env python3
# Plays live carts in yap8c and lines them up with PICO-8's own recordings: live_compare.py NAME...
import os, subprocess, sys
import numpy as np
os.chdir(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "build", "snd"))
def frames(text): return [l.split() for l in text.splitlines() if l[:1] == "f" and l[1:2].isdigit()]
only = os.environ.get("ONLY")
names = ["46", "47", "48", "49", "50", "51", "52", "53", "pattern54", "played55", "ticks56", "music57"] + [str(i) for i in range(16, 27)] + ["108", "109", "result"]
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
