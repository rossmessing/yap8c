#!/usr/bin/env python3
"""replay.py PLAY...: plays recordings (src/play.h) again in yap8c, and in the user's own PICO-8 inside the Linux
machine of vm_setup.sh, and compares every picture. A recording is made by the core itself: see README.md.
replay.py --made-up CART [SECONDS [SEED]]: writes a recording of random but game-like presses instead, and plays that.

The cart gets a few lines in front, for both players alike, that replace btn() and btnp() by the recorded buttons.
They go by the cart's own clock, so a slow frame doesn't shift anything. Everything stays under build/replay.
replay.py --again [NAME...]: plays all that were compared before in yap8c only, and compares with the pictures PICO-8 showed
then. Takes seconds, and fails when one agrees less than the last time. --accept instead takes today's results as the new mark.
Carts that a cart asks for come along, from the folder it is in. Give the recordings of one session, "A+B+C", to play
them as one. Not replayed: the mouse, the keyboard, and carts that read buttons from memory."""
import bisect, os, random, re, shutil, subprocess, sys, time
R = os.path.dirname(os.path.dirname(os.path.abspath(__file__))); B = R + "/build"; O = B + "/replay"
CARTS = os.environ.get("CARTS", B + "/carts")
SHIM = '''do local t,e,f,n,p,m,d=t,split"%s",flr,0,1,0,{} local function g() while t()>=e[p] do local o=m m=e[p+1] for i=0,13 do if m&~o&1<<i!=0 then d[i]=e[p] end end p+=2 end if t()>=%s then extcmd("set_title","stop watching") end end
function btn(i,l) g() if (not i) return m
i+=(l or 0)*8 return m&1<<i!=0 end local function h(i) if (m&1<<i==0) return false
local k=f((t()-d[i])*%d) return k==0 or k>14 and (k-15)%%4==0 end
function btnp(i,l) g() if (i) return h(i+(l or 0)*8)
local r=0 for i=0,13 do if (h(i)) r|=1<<i
end return r end end srand(0x%04x.%04x) '''

def find(name):
    for d, _, fs in sorted(os.walk(CARTS)):
        if name in fs: return os.path.join(d, name)
    sys.exit("no cart called " + name + " under " + CARTS)

def join(plays):
    """One recording out of those that a game of several carts leaves, one for each cart."""
    at, lines, seeds = 0, [], []
    for i, f in enumerate(plays):
        p = read(f); seeds.append(p["cart"] + " " + p["seed"])
        if i == 0: lines += [f"yap8c play 1\ncart {p['cart']}\nseed {p['seed']}\n"] + [f"save {k} {v}\n" for k, v in p["save"].items()]
        lines += [f"press {at + t} {a} {b}\n" for t, a, b in p["press"]]; at += int(p["end"])
    f = f"{O}/{os.path.basename(plays[0]).rsplit('.', 1)[0]}-and-{len(plays) - 1}.txt"
    open(f, "w").write("".join(lines) + "".join(f"seed-of {s}\n" for s in seeds[1:]) + f"end {at}\n")
    return f

def beside(cart, play):
    """The other files that this cart reads or starts, by name."""
    f = f"{O}/{os.path.basename(cart)}.{os.getpid()}.read"
    subprocess.run([B + "/yap8c_replay", "--show", cart, play], capture_output=True, env=dict(os.environ, READ=f))
    names = {l.strip() for l in open(f)}; os.remove(f)
    return {n for n in names if n != os.path.basename(cart)}

def gather(cart, play, p, name):
    """For a game of several carts: a folder with all that it uses, ready to be played. Other games: None."""
    d = f"{O}/{name}.d"; shutil.rmtree(d, ignore_errors=True); os.makedirs(d)
    old, new, at = {os.path.basename(cart)}, beside(cart, play), cart
    while new - old: # with its random numbers fixed it may ask for others
        for n in ({os.path.basename(cart)} | new) if at == cart else new - old:
            f = os.path.join(os.path.dirname(cart), n)
            if not os.path.exists(f): continue
            if n.endswith(".p8"): wrap(f, dict(p, seed=p["seed-of"].get(n, p["seed"])), f"{d}/{n}", True)
            else: shutil.copy(f, d)
        old |= new; at = f"{d}/{os.path.basename(cart)}"; new = beside(at, play)
    if at == cart: os.rmdir(d); return None
    return at

def read(play):
    out = {"press": [], "save": {}, "seed-of": {}}
    for l in open(play):
        w, _, rest = l.rstrip("\n").partition(" ")
        if w == "press": out[w].append([int(x) for x in rest.split()])
        elif w in ("save", "seed-of"): k, v = rest.split(); out[w][k] = v
        else: out[w] = rest
    return out

def wrap(cart, play, to, large=False, count=False):
    """The cart with its random numbers and, if there is room, its buttons fixed. PICO-8 allows 8192 tokens in all.
    In large ones sdl_watch.c presses keys instead, when PICO-8 shows the picture that yap8c showed at that moment,
    or, with count, at the same update: the cart prints a line at each."""
    text = subprocess.run([B + "/yap8c_run", "--text", cart], capture_output=True).stdout
    code = text.partition(b"__lua__\n")[2].partition(b"\n__gfx__")[0]
    # Times lie just before the moment they mean, so that rounding can't move them by an update.
    at = lambda n: "%.4f" % ((n - .25) / 60)
    ev = ",".join(f"{at(t)},{(a & 63) | (b & 63) << 8}" for t, a, b in play["press"])
    seed = int(play["seed"], 16); step = 1 if b"_update60" in code else 2
    shim = SHIM % (ev + ("," if ev else "") + "32767,0", at(int(play["end"])), 60 // step, seed >> 16, seed & 0xffff)
    if large:
        shim = 'srand"0x%04x.%04x" printh"start playing" ' % (seed >> 16, seed & 0xffff)
        # f("text") and f"text" are the same program, and the second is a token less. That makes room in full carts.
        head, mark, rest = text.partition(b"__lua__\n"); lua, gfx, data = rest.partition(b"\n__gfx__")
        if large >= 2: lua = b"".join(re.sub(rb"""(?<![\w.:])(?!(?:if|and|or|not|return|while|until|in|elseif)\b)(\w+)\(("[^"\\\n]*")\)""", rb"\1\2", part) if n % 2 == 0 else part for n, part in enumerate(re.split(rb"(\[\[.*?\]\])", lua, flags=re.S))) # not in [[texts]], which a game may read itself
        if large == 3: lua = re.sub(rb"""(?m)^[ \t]*(?:sfx|music)(?:\([^()\n]*\)|"[^"\n]*")[ \t]*$""", b"", lua, count=6) # still full: do without a sound or two, in both
        if count: lua = re.sub(rb"function\s+_update(?:60)?\(\)|\b_update(?:60)?\s*=\s*function\(\)", rb'\g<0> printh"u " ', lua)
        text = head + mark + lua + gfx + data
    open(to, "wb").write(text.replace(b"__lua__\n", b"__lua__\n" + shim.encode(), 1))

def theirs(name, play, large, env={}, cart=None):
    if large: env = dict({"WATCH_PLAY": f"{O}/{name}.p8.keys"} if "WATCH_STEPS" not in env else {}, **env)
    if cart: env = dict(env, WATCH_MASK=1)
    seconds = int(play["end"]) / 60
    for k, v in play["save"].items(): # as PICO-8 writes them
        os.makedirs(f"{O}/{name}.cdata", exist_ok=True)
        n = ["".join(v[i + j:i + j + 2] for j in (6, 4, 2, 0)) for i in range(0, 512, 8)]
        open(f"{O}/{name}.cdata/{k}.p8d.txt", "w").write("".join("".join(n[i:i + 8]) + "\n" for i in range(0, 64, 8)))
    e = " ".join(f"{k}={v}" for k, v in dict(WATCH_HASH=1, WATCH_SECONDS=int(seconds * (1 if large else 4) + (25 if cart else 5)), WATCH_OUT=f"{O}/{name}.their.raw", **env).items())
    subprocess.run(["colima", "ssh", "-p", "yap8c", "--", "sh", "-c", f"""w=$(mktemp -d); cd $w; mkdir -p h; [ -d {O}/{name}.cdata ] && cp -r {O}/{name}.cdata h/cdata
cp {os.path.dirname(cart) + "/*" if cart else f"{O}/{name}.p8"} .; {e} LD_PRELOAD={B}/vm/sdl_watch.so SDL_VIDEODRIVER=dummy timeout {os.environ.get('LIMIT', 100)} {B}/ref/pico-8/pico8_64 -home h -root_path $w -windowed 0 -run {os.path.basename(cart) if cart else name + ".p8"} > {O}/{name}.their 2>&1; cd /; rm -r $w"""], stdin=subprocess.DEVNULL, capture_output=True)

def ours(name, play, large, env={}, cart=None):
    open(f"{O}/{name}.our", "wb").write(subprocess.run([B + "/yap8c_replay", "--show" if large else "--free", cart or f"{O}/{name}.p8", play], capture_output=True, env=dict(os.environ, PICS=f"{O}/{name}.our.raw", **{k: str(v) for k, v in dict({"COUNT": 0}, **env).items()})).stdout)

def pics(f): return [l.split()[1:] for l in open(f, errors="replace") if l.startswith("pic ")]

def compare(a, b):
    """Places where the lists part: (index in a, index in b, how many of each). A picture that only one of them showed is passed over."""
    # When a cart first uses the extra colours, PICO-8 puts faint dots over the next few pictures, once.
    dots = 0; same = lambda x, y: x[0] == y[0] or (dots < 6 and x[2] == y[2])
    skip = len(a) > 1 and a[0][2] == '5f74cdc5' and (not b or a[1][0] != b[0][0]); a = a[skip:] # black, before the cart draws
    # PICO-8's own logo comes first, perhaps after a black screen that looks like the cart's.
    k = max(range(min(60, len(b))), key=lambda k: sum(same(x, y) for x, y in zip(a[:8], b[k:])), default=0)
    i, j = 0, k; out = []
    while i < len(a) and j < len(b):
        if same(a[i], b[j]): dots += a[i][0] != b[j][0]; i += 1; j += 1; continue
        if dots < 6 and j and b[j][2] == b[j - 1][2]: dots += 1; j += 1; continue # the same once more, with or without them
        for n in range(1, 120): # the nearest place where three in a row agree again
            hit = [(x, n - x) for x in range(n + 1) if i + x + 3 <= len(a) and j + n - x + 3 <= len(b) and all(same(a[i + x + c], b[j + n - x + c]) for c in range(3))]
            if hit: break
        else: out.append((i + skip, j, len(a) - i, len(b) - j)); break
        out.append((i + skip, j, *hit[0])); i += hit[0][0]; j += hit[0][1]
    return out

def go(play):
    p = read(play); name = re.sub(r"[^A-Za-z0-9_-]", "_", os.path.basename(play).rsplit(".", 1)[0]); cart = find(p["cart"])
    print(f"== {p['cart']}: {int(p['end']) / 60:.0f} seconds, {len(p['press'])} presses", flush=True)
    if any(l.startswith("check") for l in open(play)):
        print("again in yap8c:", subprocess.run([B + "/yap8c_replay", cart, play], capture_output=True, text=True, errors="replace").stdout.strip().split("\n")[-1])
    several = gather(cart, play, p, name)
    if several: os.environ["MASK"] = "1"; print("with", ", ".join(sorted(set(os.listdir(os.path.dirname(several))) - {p["cart"]})))
    for large in (1,) if several or os.environ.get("ONLY_KEYS") else (False, 1, 2, 3):
        if not several: wrap(cart, p, f"{O}/{name}.p8", large, bool(large))
        t0 = time.time(); large and ours(name, play, large, {"KEYS": f"{O}/{name}.p8.keys", "STEPS": f"{O}/{name}.p8.steps"}, several); theirs(name, p, large, {}, several); t1 = time.time(); large or ours(name, play, large)
        a, b = pics(f"{O}/{name}.our"), pics(f"{O}/{name}.their")
        if len(b) > 60 and {x[0] for x in b[60:]} & {x[0] for x in a}: break # else it was too large, and PICO-8 stayed on its prompt
    late = 0
    if large:
        # The moment that PICO-8 reads the buttons varies a little between carts. If they agree with any, they agree.
        best = None
        # After it loaded another cart, PICO-8 also drops a picture now and then, at other places in each run.
        steps = {"WATCH_STEPS": f"{O}/{name}.p8.steps"}; press = lambda ms: steps if ms == "steps" else {"WATCH_LATE": ms}
        for ms in (0, 1, 2, 3, 4, 5, 6) if several else (0, "steps", 8, 16, 24, -8, 33):
            if ms: theirs(name, p, large, press(ms), several)
            b = pics(f"{O}/{name}.their"); d = compare(a, b); d = [x for x in d if x[0] >= 20 or x[2] > 5]
            score = (d[0][0] if d else 1 << 30, -len(d))
            if not best or score > best[0]: best = (score, ms)
            if not d: break
            if len(b) < 60 or not {x[0] for x in b[60:]} & {x[0] for x in a}: break
        late = best[1]
        if ms != late: theirs(name, p, large, press(late), several); b = pics(f"{O}/{name}.their")
        print("(with keys, by update)" if late == "steps" else f"(with keys, {late} ms late)")
    bad = []
    for who, f in (("PICO-8", ".their"), ("yap8c", ".our")):
        bad = [l.strip() for l in open(f"{O}/{name}{f}", errors="replace") if re.search("error|too large|too many", l)]
        if bad: print(f"{who} says:", bad[0][:160])
    d = compare(a, b)
    if bad and d and d[-1][0] >= len(a) - 2 and len({x[0] for x in b[d[-1][1] + 1:]}) < 5: # then only its cursor blinks
        print("PICO-8 stopped at the same place"); d.pop()
    print(f"{len(a)} pictures in yap8c, {len(b)} in PICO-8 ({t1 - t0:.0f} s): " + ("nothing to compare" if not a or not b else "all the same" if not d else f"{len(d)} places differ, first at picture {d[0][0]} of ours, {d[0][1]} of theirs"))
    for x in d[:6]: print("   ours %d-%d, theirs %d-%d" % (x[0], x[0] + x[2] - 1, x[1], x[1] + x[3] - 1))
    if d: # the first place, whole
        w = [int(x) for x in os.environ["AT"].split(",")] if "AT" in os.environ else d[0]
        theirs(name, p, large, {**(press(late) if large else {}), "WATCH_FROM": max(w[1] - 1, 0), "WATCH_COUNT": 6}, several); ours(name, play, large, {"FROM": max(w[0] - 1, 0), "COUNT": 6}, several)
        x, y = (open(f"{O}/{name}{f}.raw", "rb").read() for f in (".their", ".our"))
        ps = []
        for i in range(min(len(x), len(y)) // 16384):
            f = f"{O}/{name}.{i}.pair"; open(f, "wb").write(x[i * 16384:i * 16384 + 16384] + y[i * 16384:i * 16384 + 16384]); ps.append(f)
        subprocess.run([sys.executable, R + "/tools/pairs.py", f"{O}/{name}.ppm"] + ps)
        print(f"   PICO-8 left, yap8c right: build/replay/{name}.ppm")
    if len(d) == 1 and d[0][0] < 20 and d[0][2] < 6 and d[0][3] < 7: print("only at the start: most likely the dots that PICO-8 adds at a cart's first fade")
    return bool(a and b and not d)

def made_up(cart, seconds=60, seed=1):
    r = random.Random(int(seed)); t, down, out = 90, 0, []
    while t < int(seconds) * 60: # mostly to the right, with jumps: enough to get through title screens and first rooms
        out.append((t, down)); t += r.choice([4, 6, 10, 16, 30, 50])
        down = r.choice([0, 2, 2, 2, 1]) | r.choice([0, 0, 0, 4, 8]) | r.choice([0, 0, 16, 16, 32, 48])
    f = f"{O}/{re.sub('[^A-Za-z0-9]', '_', cart.split('.')[0])}-made-up-{seed}.txt"
    open(f, "w").write(f"yap8c play 1\ncart {cart}\nseed {int(seed) * 0x1234567 & 0x7fffffff:08x}\n" + "".join(f"press {t} {d} 0\n" for t, d in out) + f"end {int(seconds) * 60}\n")
    return f

def again(name):
    """Places where yap8c now parts from what PICO-8 showed, and the pictures it showed; None if it can't be told."""
    play, cart, folder = (f"{O}/{name}{e}" for e in (".txt", ".p8", ".d")); free = False
    if os.path.isdir(folder): cart = folder + "/" + read(play)["cart"]
    elif os.path.exists(cart): free = b"stop watching" in open(cart, "rb").read()
    if not os.path.exists(cart): return None
    f = f"{O}/{name}.again"
    try: open(f, "wb").write(subprocess.run([B + "/yap8c_replay", "--free" if free else "--show", cart, play], capture_output=True, timeout=100, env=dict(os.environ, PICS=os.devnull, COUNT="0", DATE=str(int(os.path.getmtime(f"{O}/{name}.their"))))).stdout)
    except subprocess.TimeoutExpired: return [999, 0]
    a, b = pics(f), pics(f"{O}/{name}.their"); os.remove(f)
    if len(b) < 60: return None # PICO-8 couldn't play it
    d = compare(a, b)
    return [len(d) if a else 999, len(a), d[0][0] if d else -1]

def all_again(names, accept):
    import json
    from concurrent.futures import ThreadPoolExecutor
    mark = O + "/again.json"; before = json.load(open(mark)) if os.path.exists(mark) else {}
    names = names or sorted(f[:-6] for f in os.listdir(O) if f.endswith(".their") and os.path.exists(f"{O}/{f[:-6]}.txt"))
    if not names: print("nothing to compare: play something in PICO-8 first, see above"); return 77
    with ThreadPoolExecutor(int(os.environ.get("JOBS", 6))) as e: now = {n: r for n, r in zip(names, e.map(again, names)) if r}
    worse = [n for n in now if n in before and (now[n][0] > before[n][0] or now[n][1] < before[n][1] * .9)]
    better = [n for n in now if n in before and now[n][0] < before[n][0]]
    for word, l in (("worse", worse), ("better", better)):
        for n in l: print(f"{word}: {n}: {now[n][0]} places differ, first at picture {now[n][2]} of {now[n][1]}. Before: {before[n][0]}")
    print(f"{len(now)} recordings, {sum(r[1] for r in now.values())} pictures: {sum(r[0] == 0 for r in now.values())} the same as in PICO-8, {sum(0 < r[0] < 3 for r in now.values())} differ in one or two places, " + (f"{len(worse)} WORSE THAN BEFORE" if worse else "none worse than before"))
    new = {**before, **(now if accept else {n: r for n, r in now.items() if n not in before})}
    if new != before: json.dump(new, open(mark, "w"), indent=0, sort_keys=True)
    return worse != [] and not accept

os.makedirs(O, exist_ok=True)
a = sys.argv[1:]
if not a: sys.exit(__doc__)
if a[0] in ("--again", "--accept"): sys.exit(all_again(a[1:], a[0] == "--accept"))
if a[0] == "--made-up": a = [made_up(*a[1:])]
a = [join(x.split("+")) if "+" in x else x for x in a]
if len(a) > 1: # several at a time, each with its own output
    from concurrent.futures import ThreadPoolExecutor
    def one(f): return subprocess.run([sys.executable, __file__, f], capture_output=True, text=True, errors="replace")
    with ThreadPoolExecutor(int(os.environ.get("JOBS", 5))) as e: r = [(x.returncode, print(x.stdout + x.stderr[-300:], end="", flush=True)) for x in e.map(one, a)]
    print(sum(c == 0 for c, _ in r), "of", len(r), "the same"); sys.exit(any(c for c, _ in r))
sys.exit(not go(a[0]))
