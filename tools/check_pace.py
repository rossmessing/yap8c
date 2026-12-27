#!/usr/bin/env python3
"""How long is every picture on screen, in 60ths of a second? Compares yap8c with PICO-8 for frames of all sizes:
steady loads up to three times too much, heavy and light ones mixed, and all kinds of main loops.

  check_pace.py          compare with the answers kept in build/pace
  check_pace.py --ask    first ask PICO-8 (needs the machine of vm_setup.sh)"""
import os, re, subprocess, sys
R = os.path.dirname(os.path.dirname(os.path.abspath(__file__))); D = R + "/build/pace"
os.makedirs(D, exist_ok=True)
HEAD = "pico-8 cartridge // http://www.pico-8.com\nversion 42\n__lua__\nn=0 b=0\n"
BUSY = "function busy(x) local e=stat(1)+x while stat(1)<e do for i=1,50 do b=i end end end\n"
PICTURE = "n+=1 cls() for i=0,15 do if (n>>i&1!=0) rectfill(i*8,0,i*8+6,20,7)\nend "  # every one different
def end(n): return 'if (n>%d) extcmd("set_title","stop watching")\n' % n
MIXED = {"light": ".5", "every2": "n%2==0 and 3.4 or .1", "every2b": "n%2==0 and 1.6 or .1", "every6": "n%6==0 and 3.4 or .1",
         "every2c": "n%2==0 and 2.4 or .6", "every8": "n%8==0 and 1.3 or .3", "heavy": "2.4", "every5": "n%5==0 and 5.2 or .4"}
# The same in _update, by its own count m, so that heavy ones come first or second in a slow frame.
UPDATES = {"up2": "m%2==0 and 1.6 or .1", "up3": "m%3==0 and 2.4 or .1", "up4": "m%4==0 and 3.2 or .05", "up4b": "m%4==1 and 3.2 or .05",
           "up4c": "m%4==0 and 1.4 or .3", "up5": "m%5==0 and 3.2 or .1", "upd8": "m%8==0 and 5.3 or .2", "up16": "m%16<4 and 1.7 or .3"}
LOAD = "function x() return (n\\12)*.1+.35 end\n"  # .1 more every 12 pictures
carts = {}
for u in ("", "60"):
    for name, x in MIXED.items():
        carts[name + u] = f"function _update{u}() end\nfunction _draw() {PICTURE}busy({x}) {end(60)}end\n"
    for name, x in UPDATES.items():
        carts[name + u] = f"m=0 function _update{u}() m+=1 busy({x}) end\nfunction _draw() {PICTURE}{end(80)}end\n"
    for name, light, draw in (("sweep", .05, 0), ("swept", .05, .4), ("swell", .4, .2)): # every fourth update heavy, by .1 more each time
        carts[name + u] = f"m=0 function _update{u}() m+=1 busy(m%4==0 and .6+m\\8*.1 or {light}) end\nfunction _draw() {PICTURE}busy({draw}) {end(200)}end\n"
    carts["draw" + u] = f"{LOAD}function _update{u}() end\nfunction _draw() {PICTURE}busy(x()) {end(340)}end\n"
    carts["update" + u] = f"{LOAD}function _update{u}() busy(x()) end\nfunction _draw() {PICTURE}{end(340)}end\n"
    carts["flip" + u] = f"{LOAD}_set_fps({u or 30}) ::a:: {PICTURE}busy(x()) {end(340)}flip() goto a\n"
for name, code in carts.items(): open(f"{D}/{name}.p8", "w").write(HEAD + BUSY + code)

if "--ask" in sys.argv:
    script = f"""W=$(mktemp -d); mkdir $W/h; cp {D}/$1.p8 $W; cd $W
WATCH_HASH=1 WATCH_SECONDS=60 WATCH_COUNT=0 WATCH_OUT=/dev/null LD_PRELOAD={R}/build/vm/sdl_watch.so SDL_VIDEODRIVER=dummy \\
timeout 50 {R}/build/ref/pico-8/pico8_64 -home h -windowed 0 -run $1.p8 > {D}/$1.ref 2>&1; rm -r $W
"""
    open(D + "/ask.sh", "w").write(script)
    # a few at a time, so that PICO-8 always keeps its speed
    subprocess.run(["colima", "ssh", "-p", "yap8c", "--", "sh", "-c", f"ls {D}/*.p8 | sed 's/.*\\///; s/.p8//' | xargs -P 4 -n 1 sh {D}/ask.sh"], stdin=subprocess.DEVNULL)

def gaps(text, unit):
    t = [int(l.split()[2]) for l in text.splitlines() if l.startswith("pic ")]
    return [round((b - a) / unit) for a, b in zip(t, t[1:])]
players = {n: subprocess.Popen([R + "/build/yap8c_replay", "--free", f"{D}/{n}.p8", R + "/tests/idle.txt"], stdout=subprocess.PIPE, text=True) for n in carts}
bad = 0
for n in sorted(carts):
    ours = gaps(players[n].communicate()[0], 1)
    try: theirs = gaps(open(f"{D}/{n}.ref", errors="replace").read(), 1000 / 60)
    except OSError: sys.exit("no answers yet: use --ask")
    # The start differs: PICO-8 shows its own pictures first. A single one that is off by 1 is the clock's doing.
    best = min((sum(a != b for a, b in zip(ours[s:], theirs[k:-1])), s, k) for k in range(10, 14) for s in range(18))
    print(f"{n:9} {len(theirs) - 1 - best[2]:4} pictures, {best[0]} differ"); bad += best[0] > max(1, len(theirs) // 100)
print("all the same" if not bad else f"{bad} of {len(carts)} different"); sys.exit(bad > 0)
