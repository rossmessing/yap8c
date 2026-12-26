#!/usr/bin/env python3
# yap8c - Copyright (C) 2026 yap8c contributors. GPL-3.0-or-later.
"""Random carts, run in the user's own PICO-8 and in yap8c, to find where the two differ.

fuzz.py [--seed N] [--carts N] [--kinds expr,api,...] [--shrink N]

Every cart holds SNIPS small functions that don't depend on each other. Each runs in a coroutine, so an
error ends only that one, and prints what it returned; the drawing kinds also print a hash of the memory.
Those that differ are cut down to the fewest and simplest statements that still differ.
Needs tools/vm_setup.sh. Works in build/fuzz; nothing that comes from PICO-8 goes into the repository."""
import argparse, os, random, re, shutil, subprocess, sys, time
from concurrent.futures import ThreadPoolExecutor

ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..")
WORK = os.path.join(ROOT, "build", "fuzz")
SNIPS, SECONDS = 40, 200

HEAD = r"""
function q(v,d)
 local t=type(v)
 if (t=="number") return tostr(v,1)
 if t=="string" then
  local s="'"
  for i=1,min(#v,60) do
   local c=ord(v,i)
   s..=(c>32 and c<127 and c!=39 and c!=92) and chr(c) or "\\"..c.."."
  end
  return s.."'"..(#v>60 and #v or "")
 end
 if t=="table" then
  if ((d or 0)>2) return "{..}"
  local s,n="{",0
  for k in pairs(v) do n+=1 end
  for i=1,min(#v,20) do s..=q(v[i],(d or 0)+1).."," end
  return s.."#"..#v.."/"..n.."}"
 end
 if (t=="function" or t=="thread") return t
 return tostr(v)
end
function h(a,n)
 local v=0x1234.5678
 for i=a,a+n-1,4 do v=(v<<>5)^^$i v+=v<<3 end
 return tostr(v,1)
end
cursor(0,0) -- PICO-8 leaves it below its own start-up text
ds={peek(0x5f00,0x40)}
dt={peek(0x5f54,4)}
d2={peek(0x5f4c,0xb4)}
function fresh(i)
 poke(0x5f54,unpack(dt)) poke(0x5f00,unpack(ds)) poke(0x5f4c,unpack(d2)) cursor(0,0) color(6)
 reload() memset(0x4300,0,0x1b00) memset(0x6000,0,0x2000) memset(0x8000,0,0x400) srand(i)
end
function t(i,f,m,seed)
 fresh(seed or i)
 local r=pack(coresume(cocreate(f)))
 local s=i.." "
 if r[1] then for j=2,r.n do s..=q(r[j]).." " end else s..="err" end
 if m then
  s..="|"..h(0x5f00,0x40)
  poke(0x5f54,unpack(dt))
  s..=" "..h(0,0x4300).." "..h(0x4300,0x1b00).." "..h(0x6000,0x2000).." "..h(0x8000,0x400)
 end
 printh(s)
 if (not r[1]) printh("m"..i.." "..tostr(r[2]))
end
"""

class Gen:
    def __init__(self, rng): self.r = rng
    def pick(self, *a): return self.r.choice(a)
    def many(self, f, lo, hi): return [f() for _ in range(self.r.randint(lo, hi))]
    # ---- values ----
    def num(self):
        r = self.r; k = r.random()
        if k < .4: return str(r.randint(-9, 20))
        if k < .6: return self.pick("0", "1", "-1", "0.5", "-0.5", "2", "15", "16", "31", "32", "-32768", "32767", "0x7fff.ffff", "0x0.0001", "-0x0.0001", "0x8000.0001", "255", "256", "0x0.ffff", "-1.5", "0b101.1", "0x.8", ".25", "32768", "65535", "0xffff.ffff", "100000")
        if k < .8: return "%d.%d" % (r.randint(-300, 300), r.randint(0, 999))
        return "0x%x.%04x" % (r.randint(0, 65535), r.randint(0, 65535))
    def small(self): return self.pick(*map(str, range(-3, 12)), "2.5", "0.9", "-0.1")
    def text(self):
        r = self.r; k = r.random()
        if k < .5: return self.pick('""', '"a"', '"abc"', '"12"', '"0x1f"', '"-1.5"', '"1e3"', '" 7"', '"7 "', '"0b101"', '"1,2,3"', '"1,,a, 4"', '"0x"', '"-"', '"."', '"5."', '"--1"', '"+3"', '"0x1.8"', '"99999"', '"nil"', '"true"', '"0x12345.6789"', '"-0x1"', '"1.2.3"', '"hello world"')
        if k < .8: return '"' + "".join(r.choice("abcxyz019 ,.-:#AZ") for _ in range(r.randint(1, 12))) + '"'
        return '"' + "".join("\\%03d" % r.randint(0, 255) for _ in range(r.randint(1, 8))) + '"'
    def tab(self): return "{" + ",".join(self.many(lambda: self.pick(self.num, self.text, self.num, lambda: "true", lambda: "{}")(), 0, 6)) + "}"
    def odd(self): return self.pick("nil", "true", "false", "{}", '""', '"3"', '"x"', self.num(), "print")
    def arg(self, kind):
        if self.r.random() < .04: return self.odd()
        return {"n": self.num, "i": self.small, "s": self.text, "t": self.tab, "v": lambda: self.pick(self.num, self.text, self.tab, self.odd)(),
                "f": lambda: "function(...) %s end" % self.pick("return ...", "return 1", "return select('#',...)"), "b": lambda: self.pick("true", "false"),
                "a": self.addr, "S": self.size, "c": self.coord, "o": self.colour, "p": self.p8scii}[kind]()
    def call(self, name, sig):
        """sig: kinds of arguments; those after / may be left out"""
        need, _, may = sig.partition("/")
        a = [self.arg(k) for k in need + may[:self.r.randint(0, len(may))]]
        if a and self.r.random() < .03: a.pop()
        return "%s(%s)" % (name, ",".join(a))
    # ---- expr ----
    BIN = ["+", "-", "*", "/", "\\", "%", "^", "&", "|", "^^", "<<", ">>", ">>>", "<<>", ">><", "..", "==", "!=", "<", "<=", ">", ">=", "~=", "and", "or"]
    def expr(self, deep=0):
        r = self.r; k = r.random()
        if deep > 3 or k < .3: return self.pick("a", "b", "c", self.num(), self.num())
        if k < .85: return "(%s%s%s)" % (self.expr(deep + 1), " " + r.choice(self.BIN[:15] if r.random() < .8 else self.BIN) + " ", self.expr(deep + 1))
        if k < .95: return self.pick("-", "~", "not ", "-", "~") + "(%s)" % self.expr(deep + 1)
        return self.pick("#%s", "tostr(%s)", "tonum(%s)") % ("(" + self.pick(self.text(), self.expr(deep + 1)) + ")")
    def k_expr(self):
        s = ["local a,b,c=%s,%s,%s" % (self.num(), self.num(), self.pick(self.num, self.num, self.text)())]
        for _ in range(self.r.randint(1, 4)):
            s.append(self.pick("%s=%s" % (self.pick("a", "b", "c"), self.expr()), "%s%s=%s" % (self.pick("a", "b"), self.pick(*self.BIN[:16]), self.expr(2))))
        return s + ["return a,b,c"]
    # ---- library ----
    API = dict(sub="sn/n", chr="n/nnn", ord="s/ii", split="s/sb", tostr="v/i", tonum="v/i", mid="nnn", min="n/n", max="n/n", abs="n", sgn="n", flr="n", ceil="n",
        sqrt="n", sin="n", cos="n", atan2="nn", rnd="/n", band="nn", bor="nn", bxor="nn", bnot="n", shl="nn", shr="nn", lshr="nn", rotl="nn", rotr="nn",
        type="v", count="t/v", select="i/vvv", rawlen="t", rawequal="vv", peek="a/i", peek2="a/i", peek4="a/i", mget="cc", sget="cc", fget="n/i", pget="cc", stat="i", unpack="t/ii", pack="/vvvv", srand="n", tostring="v", next="t", btn="/ii", btnp="/ii")
    ACT = dict(add="tv/i", deli="t/i", foreach="tf", poke="an/nn", poke2="an/n", poke4="an/n", memcpy="aan", memset="aon", mset="ccn", sset="cc/o", fset="nn/b", reload="aan", rawset="tvv")
    del ACT["reload"]
    DROP = {"stat", "next"}
    def k_api(self):
        s = ["local x=%s" % self.tab(), "local z=%s" % self.text()]; out = []
        for i in range(self.r.randint(1, 5)):
            k = self.r.random()
            if k < .65:
                n = self.r.choice([n for n in self.API if n not in self.DROP]); c = self.call(n, self.API[n]); v = "v%d" % i
                s.append("local %s=pack(%s)" % (v, c)); out.append(v)
            elif k < .75: s.append(self.pick("add(x,%s)" % self.arg("v"), "add(x,%s,%s)" % (self.arg("v"), self.small()), "del(x,%s)" % self.arg("v"), "deli(x,%s)" % self.small(), "x[%s]=%s" % (self.small(), self.arg("v"))))
            elif k < .85: v = "v%d" % i; s.append("local %s=pack(%s)" % (v, self.pick("z[%s]" % self.small(), "sub(z,%s,%s)" % (self.small(), self.small()), "split(z,%s)" % self.small(), "ord(z,%s,%s)" % (self.small(), self.small()), "#z", "z..x[1]", "x[%s]" % self.num()))); out.append(v)
            else: n = self.r.choice(list(self.ACT)); s.append(self.call(n, self.ACT[n]))
        return s + ["return x," + ",".join(out or ["z"])]
    # ---- drawing ----
    def coord(self):
        r = self.r; k = r.random()
        if k < .75: return str(r.randint(-12, 140))
        if k < .92: return "%d.%d" % (r.randint(-20, 140), r.randint(0, 99))
        return self.pick("-300", "300", "1000", "-1000", "0x0.8", "-0.5", "127.9", "128")
    def size(self): return self.pick(str(self.r.randint(-3, 40)), str(self.r.randint(0, 70)), "%d.%d" % (self.r.randint(0, 20), self.r.randint(0, 9)), "0", "1")
    def colour(self): return self.pick(str(self.r.randint(0, 15)), str(self.r.randint(0, 15)), str(self.r.randint(-20, 300)), "0x%x.%04x" % (0x1000 | self.r.randint(0, 255), self.r.randint(0, 65535)), "7.5")
    def addr(self):
        r = self.r
        return "0x%x" % r.choice([r.randint(0, 0x42ff), r.randint(0x4300, 0x5dff), r.randint(0x5f00, 0x5f3f), r.randint(0x6000, 0x7fff), r.randint(0x8000, 0x83ff), 0x5fff, 0x7ffe])
    def k_text(self): return self.k_draw(.85)
    def p8scii(self):
        r = self.r; P = "0123456789abcdefghijklmnopqrstuv"; p = lambda n=1: "".join(r.choice(P) for _ in range(n)); s = ""
        hexs = lambda n: "".join(r.choice("0123456789abcdef") for _ in range(n))
        for _ in range(r.randint(1, 7)):
            s += self.pick("ab", "Hi!", "x y", "12", "\\n", "\\r", "\\t", "\\b", "\\f" + p(), "\\#" + p(), "\\-" + p(), "\\|" + p(), "\\+" + p(2), "\\*" + p() + "z", "\\v" + p() + "q",
                "\\^w", "\\^t", "\\^p", "\\^i", "\\^b", "\\^=", "\\^-w", "\\^-t", "\\^-i", "\\^-b", "\\^-=", "\\^-p", "\\^x" + p(), "\\^y" + p(), "\\^j" + p(2), "\\^g", "\\^h", "\\^c" + p(), "\\^r" + p(), "\\^s" + p(),
                "\\^:" + hexs(16), "\\^." + "".join("\\%03d" % r.randint(1, 255) for _ in range(8)), "\\^o" + r.choice("0123456789abcdef$!") + hexs(2), "\\^#", "\\^-#", "\\^u", "\\^-u", "\\^$", "\\%03d" % r.randint(16, 255), "\\014", "\\015",
                "\\^@" + "5f" + "%02x" % r.randint(0, 0x3f) + "0002" + "ab", "\\^!" + "6000" + "zz", "\\^+" + p(2))
        return '"' + s + '"'
    DRAW = dict(pset="cc/o", line="/cccco", rect="cccc/o", rectfill="cccc/o", circ="ccS/o", circfill="ccS/o", oval="cccc/o", ovalfill="cccc/o", spr="ncc/iibb", sspr="cciicc/iibb",
        rrect="ccSSi/o", rrectfill="ccSSi/o", tline="cccccc/EEn", map="cccciin", cls="/o", camera="/cc", clip="/ccSSb", color="/o", cursor="/cco", fillp="/F", pal="/ooi", palt="/ob", memcpy="aaH", memset="aoH", sset="cc/o", mset="ccn", fset="nn/b")
    def k_draw(self, words=.18):
        s = []
        for _ in range(self.r.randint(2, 7)):
            k = self.r.random()
            if k < words: s.append("print(%s%s)" % (self.p8scii(), self.pick("", "", "," + self.coord() + "," + self.coord(), "," + self.colour(), "," + ",".join((self.coord(), self.coord(), self.colour())))))
            elif k < words + .1: s.append(self.pick("poke(0x5f%02x,%d)" % (self.r.randint(0, 0x3f), self.r.randint(0, 255)), "poke(0x5f5%d,%s)" % (self.pick(4, 5), self.pick("0", "0x60", "0x80")),
                "pal({[%d]=%d,[%d]=%d}%s)" % (self.r.randint(0, 15), self.r.randint(0, 31), self.r.randint(0, 15), self.r.randint(0, 255), self.pick("", ",1", ",2", ",0")), "poke(0x5f34,%d)" % self.r.randint(0, 3),
                "fillp(0x%04x.%x)" % (self.r.randint(0, 65535), self.r.randint(0, 15)), "poke(0x5f36,%d)" % self.pick(0, 4, 8, 16, 64, 128)))
            else:
                n = self.r.choice(list(self.DRAW)); s.append(self.call2(n, self.DRAW[n]))
        return s + ["return %s" % self.pick("pget(%s,%s)" % (self.coord(), self.coord()), "cursor()", "color()", "camera()", "clip()", "fillp()", "print(%s)" % self.p8scii())]
    def call2(self, name, sig):
        extra = {"S": self.size, "E": lambda: self.pick("0.125", "0", "1", "-0.125", "0.05"), "F": lambda: "0x%04x.%x" % (self.r.randint(0, 65535), self.r.randint(0, 15)), "H": lambda: str(self.r.randint(0, 600))}
        need, _, may = sig.partition("/")
        return "%s(%s)" % (name, ",".join(extra[k]() if k in extra else self.arg(k) for k in need + may[:self.r.randint(0, len(may))]))
    # ---- programs ----
    def cond(self): return "%s%s%s" % (self.pick("a", "b", "#x", "n"), self.pick("<", ">", "==", "!=", "<="), self.pick("a", "b", self.small()))
    def stmt(self, deep=0):
        r = self.r; one = lambda: self.pick("a+=%s" % self.expr(3), "b=%s" % self.expr(2), "add(x,%s)" % self.pick("a", "b", self.num()), "x[%s]=%s" % (self.small(), self.pick("a", "nil", "b")), "a,b=b,a", "n+=1", "a=g(a,b)", "b=o.m", "o.m=a", "o:f(b)", "a=o[b]", "b=#x", "a=a..b" if r.random() < .2 else "a\\=1")
        if deep > 2: return one()
        body = lambda: " ".join(self.many(lambda: self.stmt(deep + 1), 1, 3)); i = "ijk"[deep]
        return self.pick(one, one, one, lambda: "if %s then %s end" % (self.cond(), body()), lambda: "if %s then %s else %s end" % (self.cond(), body(), body()), lambda: "if (%s) %s\n" % (self.cond(), one()), lambda: "if (%s) %s else %s\n" % (self.cond(), one(), one()),
            lambda: "for %s=%s,%s,%s do %s n+=%s if (n>200) break\n end" % (i, self.small(), self.small(), self.pick("1", "2", "-1", "0.5", "-0.7"), body(), i), lambda: "for v in all(x) do %s n+=1 if (n>200) break\n end" % body(), lambda: "while n<%s do n+=1 %s n+=1 end" % (self.small(), one()), lambda: "repeat n+=1 %s until %s or n>50" % (one(), self.cond()),
            lambda: "do local a=%s %s b=a end" % (self.num(), body()), lambda: "foreach(x,function(v) n+=1 if (n>200) return\n %s end)" % one(), lambda: "local c%d=cocreate(function(p) while true do n+=1 p=yield(p,n) %s end end) for i=1,3 do local _,p=coresume(c%d,a) add(x,p) end" % (deep, one(), deep))()
    def k_prog(self):
        s = ["local a,b,n,x=%s,%s,0,%s" % (self.num(), self.num(), self.tab()),
             "local o=setmetatable({m=1},{__index=function(t,k) return %s end,__add=function(p,q) return %s end,__len=function() return 4 end,__call=function(t,k) return k end})" % (self.pick("k", "7", "nil"), self.num()),
             "function o:f(v) self.m=v return v end", "local function g(...) local p,q=... return %s end" % self.pick("p", "q", "select('#',...)", "p,q", "...")]
        return s + self.many(self.stmt, 2, 6) + ["return a,b,n,x,o.m"]

KINDS = {k[2:]: getattr(Gen, k) for k in dir(Gen) if k.startswith("k_")}
MEM = {"draw", "text", "api"}

def cart(snips, seed):
    """snips: list of (id, kind, statements[, id it had at first, for srand])"""
    r = random.Random(seed); s = "pico-8 cartridge // http://www.pico-8.com\nversion 42\n__lua__" + HEAD
    for i, kind, body, *was in snips: s += "t(%d,function()\n%s\nend,%s,%d)\n" % (i, "\n".join(body), "1" if kind in MEM else "nil", (was or [i])[0])
    s += "printh('finished') extcmd('set_title','stop watching') extcmd('shutdown')\n__gfx__\n"
    for y in range(128): s += "".join(r.choice("0000123456789abcdef") for _ in range(128)) + "\n"
    s += "__gff__\n" + "".join("%02x" % r.randint(0, 255) for _ in range(256)) + "\n__map__\n"
    for y in range(32): s += "".join("%02x" % r.randint(0, 255) for _ in range(128)) + "\n"
    return s

def answers(text):
    """id -> line, id -> error message, finished"""
    a, m, end = {}, {}, False
    for l in text.split("\n"):
        if l == "finished": end = True
        g = re.match(r"(m?)(\d+) (.*)", l)
        if g: (m if g[1] else a)[int(g[2])] = g[3]
    return a, m, end

def run(carts, folder, seconds=SECONDS):
    """carts: {name: source}. Runs all in both; returns {name: (theirs, ours)}"""
    d = os.path.join(WORK, folder); shutil.rmtree(d, ignore_errors=True); os.makedirs(d)
    for n, s in carts.items(): open(os.path.join(d, n + ".p8"), "w").write(s)
    def ours(n):
        try: return subprocess.run([os.path.join(ROOT, "build", "yap8c_run"), os.path.join(d, n + ".p8"), str(seconds * 60)], capture_output=True, timeout=2 + seconds / 30)
        except subprocess.TimeoutExpired as e: return e
    with ThreadPoolExecutor(5) as pool:
        vm = pool.submit(subprocess.run, [os.path.join(ROOT, "tools", "vm_steady.sh"), d, d] + list(carts), env=dict(os.environ, WATCH_SECONDS=str(seconds), JOBS="6"), capture_output=True)
        mine = dict(zip(carts, pool.map(ours, carts))); vm.result()
    res = {}
    for n in carts:
        p = os.path.join(d, n + ".ref")
        t = open(p, "rb").read().decode("latin-1") if os.path.exists(p) else ""
        o = (mine[n].stdout or b"").decode("latin-1")
        code = getattr(mine[n], "returncode", "slow")
        if code not in (0, 1): o += "\ncrash %s" % code
        res[n] = (t, o)
    return res

def simpler(body):
    """every way to make a snippet one step simpler, biggest cuts first"""
    out = []
    for i in range(len(body) - 1): out.append(body[:i] + body[i + 1:])
    for i, l in enumerate(body):
        for g in re.finditer(r'"(?:[^"\\]|\\.)*"', l): # shorter strings
            u = re.findall(r"\\\d\d\d|\\\^.|\\.|.", g[0][1:-1])
            for j in range(len(u)): out.append(body[:i] + [l[:g.start()] + '"' + "".join(u[:j] + u[j + 1:]) + '"' + l[g.end():]] + body[i + 1:])
        bare = re.sub(r'"(?:[^"\\]|\\.)*"', lambda g: "_" * len(g[0]), l)
        bare = re.sub(r"\bn ?(\+=|[<>]) ?[-\w.]+|for \w=\S* do", lambda g: "_" * len(g[0]), bare) # what ends the loops stays
        for g in re.finditer(r",[^,(){}]*(?=[)}])", bare): out.append(body[:i] + [l[:g.start()] + l[g.end():]] + body[i + 1:]) # fewer arguments
        for g in re.finditer(r"\(([^()]*?) ([-+*/\\%^&|<>.=~!]+|and|or) ([^()]*)\)", bare): # one side of a sum
            for k in (1, 3): out.append(body[:i] + [l[:g.start()] + l[g.start(k):g.end(k)] + l[g.end():]] + body[i + 1:])
        for g in re.finditer(r"(?<![\w.])-?(0x[\da-f]*(?:\.[\da-f]+)?|\d+(?:\.\d+)?)", bare): # rounder numbers
            for v in ("0", "1", str(int(float(g[0]))) if re.fullmatch(r"-?\d+\.\d+", g[0]) else "0"):
                if g[0] not in ("0", "1") and v != g[0]: out.append(body[:i] + [l[:g.start()] + v + l[g.end():]] + body[i + 1:])
    seen, uniq = set(), []
    for b in out:
        if tuple(b) not in seen: seen.add(tuple(b)); uniq.append(b)
    return sorted(uniq, key=lambda b: len("".join(b)))

def ask(groups, folder):
    """groups: {name: (seed, snippets)} of any size; returns {name: {id: (theirs, ours)}}. Many go in one cart;
    when one of them stops a cart, those of that cart run one at a time."""
    src, who, out = {}, {}, {n: {} for n in groups}
    for n, (seed, snips) in groups.items():
        for k in range(0, len(snips), SNIPS): m = "%sp%d" % (n, k); part = snips[k:k + SNIPS]; src[m] = cart(part, seed); who[m] = (n, seed, part)
    again = {}
    for m, (t, u) in run(src, folder, SECONDS if folder == "run" else 40).items():
        n, seed, part = who[m]; a, ma, ea = answers(t); b, mb, eb = answers(u)
        if ea and eb:
            for x in part: out[n][x[0]] = (a.get(x[0], "nothing"), b.get(x[0], "nothing"), ma.get(x[0]), mb.get(x[0]))
        else:
            for x in part: again["%si%d" % (n, x[0])] = (n, x[0], cart([x], seed))
    if again:
        for m, (t, u) in run({m: v[2] for m, v in again.items()}, folder + "1", 15).items():
            n, i, _ = again[m]; r = []
            for z in (t, u):
                a, e, end = answers(z); r.append((a.get(i, "") + ("" if end else "crash" if "\ncrash" in z else "stops"), e.get(i)))
            out[n][i] = (r[0][0], r[1][0], r[0][1], r[1][1])
    return out

def shrink(found, seconds=40):
    """found: {name: (id, kind, body, seed)}; all are cut down together"""
    live, done, start, turn = dict(found), {}, time.time(), -1
    while live and time.time() - start < seconds:
        turn += 1
        tries = {n: [body] + (simpler(body)[:119] if turn else []) for n, (i, kind, body, seed) in live.items()}
        res = ask({n: (live[n][3], [(j + 1, live[n][1], b, live[n][0]) for j, b in enumerate(t)]) for n, t in tries.items()}, "shrink")
        for n, t in tries.items():
            i, kind, body, seed = live[n]
            left = [(len("".join(b)), j, b, res[n][j + 1]) for j, b in enumerate(t) if res[n][j + 1][0] != res[n][j + 1][1]]
            if not left:
                if turn == 0: done[n] = (kind, body, None, None)
                del live[n]; continue
            _, _, b, r = min(left); done[n] = (kind, b, r[0], r[1]); live[n] = (i, kind, b, seed)
            if turn and b == body: del live[n]
    return done

def main():
    p = argparse.ArgumentParser(); p.add_argument("--seed", type=int, default=1); p.add_argument("--carts", type=int, default=30); p.add_argument("--kinds", default=",".join(KINDS)); p.add_argument("--shrink", type=int, default=12)
    p.add_argument("--wording", action="store_true", help="list error messages that differ")
    global WORK
    o = p.parse_args(); kinds = o.kinds.split(",")
    WORK = os.path.join(WORK, o.kinds.replace(",", "-")) # so that runs of different kinds can go side by side
    os.makedirs(WORK, exist_ok=True)
    all_ = {}
    for c in range(o.carts):
        g = Gen(random.Random("%d/%d" % (o.seed, c))); kind = kinds[c % len(kinds)]
        all_["s%dc%d" % (o.seed, c)] = (c, [(i, kind, KINDS[kind](g)) for i in range(1, SNIPS + 1)])
    res = ask(all_, "run"); same = bad = 0; found, per, wording = {}, {}, {}
    plain = lambda m: re.sub(r"^\S+:\d+: ", "", m or "")
    for n, (c, snips) in all_.items():
        for i, kind, body in snips:
            t, u, mt, mu = res[n][i]
            if t == u: same += 1
            else: bad += 1; per[kind] = per.get(kind, 0) + 1; found["%si%d" % (n, i)] = (i, kind, body, c)
            if mt and mu and plain(mt) != plain(mu): wording[(plain(mt), plain(mu))] = 1
    print("seed %d: %d snippets the same, %d differ %s, %d differ only in error wording" % (o.seed, same, bad, per or "", len(wording)))
    if o.wording: print("\n".join("  PICO-8: %-60s yap8c: %s" % w for w in wording))
    if o.shrink and found:
        pick = dict(list(found.items())[:: max(1, len(found) // o.shrink)][:o.shrink])
        for n, (kind, body, x, y) in shrink(pick).items():
            print("\n-- %s %s%s\n   %s" % (n, kind, "" if x else ": only together with others", "\n   ".join(body)))
            if x: print("   PICO-8: %s\n   yap8c:  %s" % (x[:170], y[:170]))
    return bad

if __name__ == "__main__": sys.exit(main() > 0)
