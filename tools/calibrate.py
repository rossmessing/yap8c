#!/usr/bin/env python3
"""Measures virtual CPU costs by running one cart in PICO-8 and in yap8c.

  calibrate.py write SET out.p8            SET is core, lib, lib2, co, hw, gfx or mix
  calibrate.py compare SET ref.txt our.txt compare two captured outputs

PICO-8 is only ever run and observed: the cart reads the documented stat(1)."""
import os, sys

# name -> statement, repeated 10 times inside a 1000-pass loop
PROBES = {
    "move": "a=b", "loadk": "a=1234", "loadbool": "a=true", "loadnil": "a=nil",
    "add": "a=b+c", "sub": "a=b-c", "mul": "a=b*c", "div": "a=b/c", "mod": "a=b%c", "idiv": "a=b\\c", "pow": "a=b^c",
    "band": "a=b&c", "bor": "a=b|c", "bxor": "a=b^^c", "shl": "a=b<<c", "shr": "a=b>>c", "lshr": "a=b>>>c",
    "rotl": "a=b<<>c", "unm": "a=-b", "bnot": "a=~b", "not": "a=not b", "peekop": "a=@b", "peek2op": "a=%b", "peek4op": "a=$b",
    "len": "a=#t", "len_str": "a=#s", "concat": "a=s..s", "getglobal": "a=gg", "setglobal": "gg=b",
    "getupval": "a=up", "setupval": "up=b", "getfield": "a=t.x", "setfield": "t.x=b", "getindex": "a=t[1]", "setindex": "t[1]=b",
    "newtable": "a={}", "newtable3": "a={1,2,3}", "newrec": "a={x=1}", "closure": "a=function() return b end",
    "if_eq": "if b==c then a=b end", "if_lt": "if b<c then a=b end", "test": "if b then end", "and": "a=b and c",
    "call0": "f0()", "call1": "f1(b)", "callret": "a=f2(b)", "self": "t:m()", "vararg": "fv(b,c)",
    "loop10": "for j=1,10 do end", "while10": "k=0 while k<10 do k+=1 end",
    "pairs3": "for k,v in pairs(p3) do end", "all3": "for v in all(p3) do end",
    "fn_flr": "a=flr(b)", "fn_max": "a=max(b,c)", "fn_sin": "a=sin(b)", "fn_rnd": "a=rnd(b)", "fn_peek": "a=peek(b)",
    "fn_poke": "poke(0x4300,b)", "fn_sub": "a=sub(s,1,2)", "fn_adddel": "add(p3,1) deli(p3)", "fn_band": "a=band(b,c)",
}

LIB = {
    **{f"fn_{f}": f"a={f}(b)" for f in "ceil abs sgn cos sqrt bnot tostr tonum chr type unpack pack count rawlen costatus peek2 peek4 stat btn btnp fget mget sget pget".split() if f not in ("unpack","count","rawlen","costatus")},
    **{f"fn_{f}": f"a={f}(b,c)" for f in "min atan2 bor bxor shl shr lshr rotl rotr select pack".split()},
    "fn_mid": "a=mid(b,c,1)", "ord": "a=ord(s)", "ord4": "a=ord(s,1,4)", "split": "a=split('1,2,3')", "unpack3": "a=unpack(p3)",
    "count3": "a=count(p3)", "count10": "a=count(p10)", "rnd1": "a=rnd()", "rndt": "a=rnd(p3)", "srand": "srand(b)",
    "pairs0": "for k,v in pairs(p0) do end", "pairs1": "for k,v in pairs(p1) do end", "pairs10": "for k,v in pairs(p10) do end",
    "ipairs3": "for k,v in ipairs(p3) do end", "ipairs10": "for k,v in ipairs(p10) do end",
    "all0": "for v in all(p0) do end", "all1": "for v in all(p1) do end", "all10": "for v in all(p10) do end",
    "foreach0": "foreach(p0,f1)", "foreach10": "foreach(p10,f1)",
    "add3": "add(p3,1) p3[4]=nil", "add10": "add(p10,1) p10[11]=nil", "deli10": "deli(p10) p10[10]=1", "deli10_1": "deli(p10,1) p10[10]=1",
    "del10": "del(p10,9) p10[10]=1", "addat": "add(p10,1,1) p10[11]=nil",
    "sub1": "a=sub(l,1,1)", "sub16": "a=sub(l,1,16)", "sub64": "a=sub(l,1,64)", "index": "a=l[3]",
    "cat8": "a=s8..s8", "cat16": "a=s16..s16", "cat64": "a=l..l", "cat3": "a=s..s..s", "catnum": "a=s..b",
    "pow2": "a=b^2", "powhalf": "a=b^0.5", "loadnum": "a=0", "setmt": "a=setmetatable(p0,nil)",
    "resume": "coresume(co)", "poke4": "poke4(0x4300,b)", "pokemany": "poke(0x4300,1,2,3,4)", "peekmany": "a=peek(0x4300,4)",
    "memcpy1": "memcpy(0x4300,0,1)", "memcpy64": "memcpy(0x4300,0,64)", "memcpy1k": "memcpy(0x4300,0,1024)",
    "memset1": "memset(0x4300,0,1)", "memset64": "memset(0x4300,0,64)", "memset1k": "memset(0x4300,0,1024)",
}
GFX = {
    "cls": "cls()", "pset": "pset(9,9,7)", "color": "color(7)", "camera": "camera()", "clip": "clip()", "pal0": "pal()", "pal": "pal(1,2)", "palt": "palt(1,true)", "fillp": "fillp(0)",
    **{f"rectfill{w}x{h}": f"rectfill(0,0,{w-1},{h-1},7)" for w, h in ((1,1),(8,1),(8,8),(16,16),(9,16),(128,1),(1,128),(128,128))},
    "rectfill_off": "rectfill(200,0,220,20,7)", "rect8": "rect(0,0,7,7,7)", "rect64": "rect(0,0,63,63,7)",
    "line8": "line(0,0,7,0,7)", "line64": "line(0,0,63,0,7)", "lined64": "line(0,0,63,63,7)", "linev64": "line(0,0,0,63,7)",
    **{f"circ{r}": f"circ(64,64,{r},7)" for r in (1, 8, 32)}, **{f"circfill{r}": f"circfill(64,64,{r},7)" for r in (1, 8, 32)},
    "circ_off": "circ(300,300,8,7)", "oval": "oval(0,0,20,10,7)", "ovalfill": "ovalfill(0,0,20,10,7)",
    "spr": "spr(1,0,0)", "spr_off": "spr(1,200,0)", "spr_flip": "spr(1,0,0,1,1,true)", "spr2": "spr(1,0,0,2,2)", "spr4": "spr(1,0,0,4,4)", "spr_odd": "spr(1,3,3)",
    "sspr8": "sspr(0,0,8,8,0,0)", "sspr16": "sspr(0,0,8,8,0,0,16,16)", "sspr64": "sspr(0,0,8,8,0,0,64,64)",
    "map1": "map(0,0,0,0,1,1)", "map16": "map(0,0,0,0,16,16)", "mset": "mset(100,1,0)", "sset": "sset(1,1,0)", "fset": "fset(1,0)",
    "tline8": "tline(0,0,7,0,0,0)", "tline64": "tline(0,0,63,0,0,0)",
    "print1": "print('a',0,0,7)", "print4": "print('abcd',0,0,7)", "print8": "print('abcdefgh',0,0,7)", "printsp": "print('    ',0,0,7)",
}
LIB2 = {
    "all2": "for v in all({1,2}) do end", "all20": "for v in all(p20) do end", "all60": "for v in all(p60) do end", "all20body": "for v in all(p20) do a=v end",
    "foreach1": "foreach(p1,f1)", "foreach20": "foreach(p20,f1)", "foreach0b": "foreach({},f1)",
    **{f"sub{n}": f"a=sub(l,1,{n})" for n in (3, 4, 5, 7, 33)}, "sub0": "a=sub(l,5,4)", "subend": "a=sub(l,5)",
    **{f"cats{n}": f"a=q{n}..q{n}" for n in (20, 24, 32, 48, 80, 128)},
    "del20_1": "del(p20,1) p20[20]=20", "del20_15": "del(p20,15) p20[20]=20", "del20_none": "del(p20,99)", "deli20_19": "deli(p20,19) p20[20]=20", "deli20_18": "deli(p20,18) p20[20]=20",
    "addat19": "add(p20,1,19) p20[21]=nil", "unpack0": "a=unpack(p0)", "unpack1": "a=unpack(p1)", "unpack20": "a=unpack(p20)",
    "pack0": "a=pack()", "pack1": "a=pack(b)", "pack4": "a=pack(1,2,3,4)",
    "split1": "a=split('1')", "split2": "a=split('1,2')", "split_long": "a=split('abcdefgh,abcdefgh')", "split10": "a=split('1,2,3,4,5,6,7,8,9,10')", "split_nc": "a=split('1,2,3',',',false)",
    "tostr_s": "a=tostr(s)", "tostr_b": "a=tostr(true)", "tostr_big": "a=tostr(12345.678)", "tostr_hex": "a=tostr(b,true)", "tonum_s": "a=tonum('123')", "tonum_long": "a=tonum('12345.678')",
    "sqrt2": "a=sqrt(2)", "sqrt0": "a=sqrt(0)", "sqrt100": "a=sqrt(9999)", "pow3": "a=b^3", "pow10": "a=b^10", "powneg": "a=b^-1", "pow0": "a=b^0", "pow15": "a=b^1.5", "pow2x": "a=2^b", "pow100": "a=c^100",
    "ord2": "a=ord(s,2)", "ord8": "a=ord(l,1,8)", "chr2": "a=chr(65,66)", "chr4": "a=chr(65,66,67,68)",
    "peek2n": "a=peek(0x4300,2)", "peek16": "a=peek(0x4300,16)", "poke2n": "poke(0x4300,1,2)", "peek4n": "a=peek4(0x4300,4)",
    "memcpy2": "memcpy(0x4300,0,2)", "memcpy4": "memcpy(0x4300,0,4)", "memcpy6": "memcpy(0x4300,0,6)", "memcpy0": "memcpy(0x4300,0,0)", "memset7": "memset(0x4300,0,7)",
    "co_new": "a=cocreate(f0)", "co_run": "a=cocreate(f0) coresume(a)", "co_status": "a=costatus(co)", "resume_v": "a=coresume(co,1)", "co_dead": "a=coresume(cd)",
    "loadnil1": "a=nil b=5", "eq_true": "if b==b then a=1 end", "cmp_val": "a=b==c", "tern": "a=b>c and b or c", "sett": "t.x+=1", "compound": "a+=1", "compound_g": "gg+=1", "compound_i": "t[1]+=b", "compound2": "a-=b*c",
    "upcall": "a=(function() return up end)()", "loopstep": "for j=10,1,-1 do a=j end", "repeat5": "k=0 repeat k+=1 until k==5", "multi": "a,k=b,c", "swap": "a,k=k,a",
    "rawget": "a=rawget(t,'x')", "rawset": "rawset(t,'x',1)", "rawlen": "a=rawlen(p3)", "next": "a=next(t)", "getmt": "a=getmetatable(t)", "max3": "a=max(b)", "assert": "assert(b)", "mapcall": "a=mget(1,1)", "time": "a=time()", "t": "a=t2()", "dget": "a=dget(0)", "inext": "a=inext(p3)",
}
HW_NAMES = "fn_btn fn_btnp fn_fget fn_mget fn_sget fn_pget mapcall time t dget inext".split()  # need functions yap8c lacks
HW = {k: v for d in (LIB, LIB2) for k, v in d.items() if k in HW_NAMES and k != "t"}
for d in (LIB, LIB2):
    for k in HW_NAMES: d.pop(k, None)
CO = {
    "yield0": "coresume(y0)", "yield1": "coresume(y1)", "yield1u": "a=coresume(y1)", "yield1uu": "a,k=coresume(y1)", "yield3": "coresume(y3)", "resume3": "coresume(y0,1,2,3)",
    "yarg": "coresume(yg)", "costat": "if costatus(y0)!='dead' then end", "del1": "del(p1,1) p1[1]=1", "delobj": "del(p10,t)",
    "chrs": "a=s..chr(65)", "subeq": "if sub(s,1,1)=='B' then end", "lens": "a=#s", "mix4": "a=sub(s,2,2) k=ord(s,2)", "cat5": "a='abcde'..'f'",
    "allbreak": "for v in all(p10) do break end", "alldel": "for v in all({1,2,3}) do end", "allobj": "for o in all(p3) do o=nil end",
}
GFX2 = {
    **{f"circ{r}": f"circ(64,64,{r},7)" for r in (0, 2, 3, 4, 6, 12, 16, 24, 48, 63, 90)}, **{f"circfill{r}": f"circfill(64,64,{r},7)" for r in (0, 2, 3, 4, 6, 12, 16, 24, 48, 63, 90)},
    "circ_part": "circ(0,64,16,7)", "circfill_part": "circfill(0,64,16,7)",
    **{f"oval{w}x{h}": f"oval(10,10,{9+w},{9+h},7)" for w, h in ((1,1),(8,8),(16,16),(64,64),(64,16),(16,64),(101,51))},
    **{f"ovalfill{w}x{h}": f"ovalfill(10,10,{9+w},{9+h},7)" for w, h in ((1,1),(8,8),(16,16),(64,64),(64,16),(16,64),(101,51))},
    "line_part": "line(-64,-64,63,63,7)", "line_steep": "line(0,0,20,63,7)", "line_flat": "line(0,0,63,20,7)", "lineh_part": "line(-64,5,63,5,7)", "line_off": "line(200,0,220,9,7)", "line1": "line(5,5,5,5,7)",
    "rectfill_part": "rectfill(-64,-64,63,63,7)", "rect_part": "rect(-64,-64,63,63,7)", "rect_off": "rect(200,0,220,9,7)", "rectfill7x7": "rectfill(0,0,6,6,7)", "rectfill31": "rectfill(0,0,30,0,7)", "rectfill33": "rectfill(0,0,32,0,7)",
    "spr_part": "spr(1,-4,0)", "spr_half": "spr(1,0,0,.5,.5)", "spr_noargs": "spr(1)", "spr21": "spr(1,0,0,2,1)", "spr_part2": "spr(1,-4,-4,2,2)",
    "sspr_part": "sspr(0,0,8,8,-8,0,16,16)", "sspr_off": "sspr(0,0,8,8,200,0)", "sspr_down": "sspr(0,0,64,64,0,0,8,8)",
    "map_1": "map(16,0,0,0,1,1)", "map_2": "map(16,0,0,0,2,1)", "map_16": "map(16,0,0,0,16,1)", "map_256": "map(16,0,0,0,16,16)", "map_part": "map(16,0,-4,-4,16,16)", "map_layer": "map(16,0,0,0,16,16,1)", "map_all": "map()", "map_empty": "map(40,0,0,0,16,16)", "map_off": "map(16,0,200,0,16,16)",
    "tline_full": "tline(0,0,63,0,16,0)", "tline_diag": "tline(0,0,63,63,16,0)", "tline_v": "tline(0,0,0,63,16,0)", "tline_part": "tline(-64,0,63,0,16,0)", "tline_off": "tline(-64,200,63,200,16,0)", "tline1": "tline(5,5,5,5,16,0)", "tline_16": "tline(0,0,15,0,16,0)",
    "print0": "print('',0,0,7)", "print2": "print('ab',0,0,7)", "print16": "print('abcdabcdabcdabcd',0,0,7)", "print_off": "print('abcd',200,0,7)", "print_nl": "print('ab\\ncd',0,0,7)", "print_cur": "print('abcd')", "print_num": "print(b,0,0,7)", "print_wide": "print('\\142\\142',0,0,7)", "print_ctl": "print('\\f8ab',0,0)", "print_big": "print('\\^w\\^tab',0,0)",
    "sfx": "sfx(0)", "sfx_stop": "sfx(-1)", "music_stop": "music(-1)", "cursor": "cursor(0,0)", "cls1": "cls(1)", "pal_t": "pal({1,2,3})", "pal1": "pal(1,2,1)", "clip4": "clip(0,0,128,128)", "camera2": "camera(0,0)", "reload": "reload(0x4300,0,16)", "reload1k": "reload(0x4300,0,1024)", "sget": "a=sget(1,1)", "pget": "a=pget(1,1)", "mget": "a=mget(1,1)", "fget": "a=fget(1)", "fget2": "a=fget(1,1)", "btn": "a=btn(1)", "btnp": "a=btnp(1)", "btn0": "a=btn()", "time": "a=time()", "t": "a=_ENV.t()", "stat0": "a=stat(0)", "stat1": "a=stat(1)", "stat7": "a=stat(7)", "stat16": "a=stat(16)", "stat32": "a=stat(32)", "stat95": "a=stat(95)", "menuitem": "menuitem(1)",
    "sset": "sset(1,1,0)", "spr0": "spr(0,0,0)", "fillp_rect": "fillp(0x5a5a) rectfill(0,0,63,63,7) fillp()", "pal_spr": "spr(2,0,0)",
}
# Whole programs. Never tuned against: they say whether the model predicts real code.
MIX = {
    "fib": "local function f(n) if n<2 then return n end return f(n-1)+f(n-2) end f(17)",
    "particles": "local p={} for i=1,60 do add(p,{x=i,y=i,dx=.5,dy=-.25,l=i}) end for f=1,20 do for o in all(p) do o.x+=o.dx o.y+=o.dy o.dy+=.1 o.l-=1 if o.l<0 then del(p,o) end end end",
    "sort": "local t={} for i=1,60 do t[i]=(i*37)%61 end for i=1,#t do local j=i while j>1 and t[j-1]>t[j] do t[j],t[j-1]=t[j-1],t[j] j-=1 end end",
    "strings": "local s='' for i=1,60 do s..=chr(65+i%26) end local n=0 for i=1,#s do if sub(s,i,i)=='B' then n+=ord(s,i) end end",
    "closures": "local t={} for i=1,50 do local v=i t[i]=function(x) v+=x return v end end for k=1,8 do for f in all(t) do f(k) end end",
    "coroutine": "local c=cocreate(function() for i=1,200 do yield(i) end end) while costatus(c)!='dead' do coresume(c) end",
    "methods": "local C={} C.__index=C function C.new(x) return setmetatable({x=x},C) end function C:step(d) self.x+=d return self.x>50 end local o=C.new(1) for i=1,300 do if o:step(1) then o.x=0 end end",
    "bits": "local h=5381 for i=1,500 do h=((h<<5)+h^^i)&0x7fff.ffff h=h>>>1 end",
    "grid": "local g={} for y=1,16 do g[y]={} for x=1,16 do g[y][x]=(x*y)%3==0 end end local n=0 for y=2,15 do for x=2,15 do for dy=-1,1 do for dx=-1,1 do if g[y+dy][x+dx] then n+=1 end end end end end",
    "trig": "local s=0 for i=1,200 do local a=i/200 s+=cos(a)*sin(a)+atan2(cos(a),sin(a))+sqrt(i)+flr(s) end",
    "foreach": "local t={} for i=1,80 do add(t,i) end local s=0 foreach(t,function(v) s+=v end) for k,v in pairs(t) do s+=k*v end for v in all(t) do s-=v end",
    "fizz": "local o={} for i=1,120 do if i%15==0 then add(o,'fb') elseif i%5==0 then add(o,'b') elseif i%3==0 then add(o,'f') else add(o,tostr(i)) end end",
}
# set: probes, copies per pass, passes
SETS = {"core": (PROBES, 10, 1000), "lib": (LIB, 2, 1000), "lib2": (LIB2, 2, 1000), "hw": (HW, 2, 1000), "co": (CO, 2, 1000), "gfx": (GFX, 1, 100), "gfx2": (GFX2, 1, 100), "mix": (MIX, 1, 1)}
# Differences we know of: ovals are fitted, and "strings" is one whole program.
KNOWN = "strings oval oval8x8 oval16x16 oval64x64 oval101x51 ovalfill64x64 ovalfill101x51".split()
which_co = len(sys.argv) > 2 and sys.argv[2] == 'co'
SETUP = ["  local a,b,c,k,s=0,3,5,0,'abcd'", "  local t={x=1,m=function() end,7}", "  local p0,p1,p3,p10={},{1},{1,2,3},{1,2,3,4,5,6,7,8,9,10}",
         "  local s8,s16='abcdefgh','abcdefghijklmnop' local l=s16..s16..s16..s16", "  local co,cd=cocreate(function() while true do yield() end end),cocreate(f0) coresume(cd) coresume(cd)",
         "  local y0,y1,y3,yg=cocreate(function() while true do yield() end end),cocreate(function() local i=1 while true do yield(i) end end),cocreate(function() while true do yield(1,2,3) end end),cocreate(function() while true do local q=yield() end end)" if which_co else "",
         "  local p20,p60={},{} for i=1,60 do if i<21 then p20[i]=i end p60[i]=i end",
         "" if which_co else "  local q20,q24,q32,q48,q80,q128='','','','','','' for i=1,128 do if i<21 then q20..='x' end if i<25 then q24..='x' end if i<33 then q32..='x' end if i<49 then q48..='x' end if i<81 then q80..='x' end q128..='x' end"]

def cart(which, half=None):
    probes, copies, passes = SETS[which]
    if half is not None: probes = dict(list(probes.items())[half::4])
    out = ["pico-8 cartridge // http://www.pico-8.com", "version 42", "__lua__",
           "gg=1", "function f0() end", "function f1(x) end", "function f2(x) return x end", "function fv(...) end",
           *(["for x=16,31 do for y=0,15 do mset(x,y,2) end end for i=8,71 do sset(i%16+8,i\\8,7) end"] if which == "gfx2" else []), "base=0", "function run(name,f)", " flip()",
           " local t0=stat(1) f() local d=stat(1)-t0", " if name=='base' then base=d end",
           f" printh(name..' '..tostr((d-base)*{279.62 / 10 * (10 / copies)}*{1000 // passes}))", "end"]
    if which == "mix":  # raw cycles
        out[-2] = " printh(name..' '..tostr((d-base)*8738.133)..' x32')"
    def probe(name, body):
        out.extend([f"run('{name}',(function()", " local up=1", " return function()"])
        if which == "mix": out.extend(body)
        else: out.extend((SETUP if which != "core" else SETUP[:3]) + [f"  for i=1,{passes} do"] + body + ["  end"])
        out.extend([" end", "end)())"])
    probe("base", [])
    for name, stmt in probes.items():
        probe(name, ["   " + stmt] * copies)
    out.append("printh('done')")
    return "\n".join(out) + "\n"

def read(path):
    d = {}
    for line in open(path, errors="replace"):
        p = line.replace("INFO: ", "").split()
        if len(p) >= 2:
            try: d[p[0]] = float(p[1])
            except ValueError: pass
    return d

if sys.argv[1] == "write":
    out = sys.argv[3]
    if sys.argv[2] in ("lib", "lib2", "gfx", "gfx2"):  # too many tokens for one cart
        for h in range(4): open(out.replace(".p8", f"-{'abcd'[h]}.p8"), "w").write(cart(sys.argv[2], h))
    else: open(out, "w").write(cart(sys.argv[2]))
else:
    which = sys.argv[2]
    ref, our = read(sys.argv[3]), read(sys.argv[4])
    probes = SETS[which][0]
    good = bad = 0
    for k in probes:
        if k not in ref or k not in our: print(f"{k:14} missing  PICO-8 {ref.get(k)}  yap8c {our.get(k)}"); bad += 1; continue
        off = our[k] - ref[k]
        ok = abs(off) <= (0.1 if which != "mix" else max(0.2, 0.01 * abs(ref[k])))
        good += ok
        bad += not ok and (k not in KNOWN or abs(off) > max(0.2, 0.13 * abs(ref[k])))
        if not ok or os.environ.get("ALL"): print(f"{k:14}{ref[k]:10.2f}{our[k]:10.2f}  {off * 100 / ref[k] if ref[k] else 0:+.1f}%")
    print(f"{which}: {good} of {len(probes)} match" + (f", {bad} WORSE THAN KNOWN" if bad else ""))
    sys.exit(bad > 0)
