#!/usr/bin/env python3
"""syntax_carts.py DIR: a cart for each odd way of writing something, as one mistake stops a whole cart. A line that PICO-8 does not
take leaves no answer. Each line prints what it comes to with p()."""
import sys, os
LINES = r'''
p(5~3) p(~5) p(1~~2)
local a=5 a~=3 p(a)
p(5^^3) local a=5 a^^=3 p(a)
local a=5 a|=8 a&=12 a<<=2 p(a) a>>=1 p(a) a>>>=1 p(a) a<<>=17 p(a) a>><=3 p(a)
local a=7 a\=2 p(a) a^=3 p(a) a%=5 p(a) a..="x" p(a)
local a=7 a//=2 p(a)
p(7//2)
p(7\2)
p(1!=2) p(1~=2)
p(0b101.1) p(0B11) p(0x.8) p(0xA.8p) 
p(0x1p4)
p(1e3)
p(1e-2)
p(.5) p(5.) p(5 ..5)
p(1..2)
p(0x1..2)
p(99999) p(32768) p(65535.5) p(-32768) p(0xffffffff)
p(1.2.3)
a=1b=2 p(a+b)
p"\65\x41\z   b\u{48}"
p"\065\x41\z   b"
p"\*3a\#1\^wb\-g\|h\+jk"
p"a\
b"
p"\q"
p'\'\"\a\b\f\v\r\t'
p([[a
b]]) p([==[x]]y]==])
p([[a[[b]]c]])
--[[ x ]] p(1) --[==[ ]] ]==] p(2)
//p(1)
p(2) // x
if (true) p(1) else p(2)
if (false) p(1) else p(2)
if (true) p(1) p(2) else p(3)
if (true) then p(1) end
if (true) do p(1) end
if true do p(1) end
if (true)p(1)
if(true)
p(1)
if (true) and (true) then p(1) end
if (true) if (false) p(1) else p(2)
if (false) if (false) p(1) else p(2)
local i=0 while (i<3) i+=1
p(i)
local i=0 while (i<3) do i+=1 end p(i)
local i=0 while i<3 do i+=1 p(i) end
while(btn()==1);p(1)
local i=0 repeat local j=i i+=1 until j>2 p(i)
for i=1,3 do if(i==2) goto c
p(i) ::c:: end
for i=1,3 do if (i==2) break
p(i) end
for i=1,2 do p(i) end for i=2,1,-.5 do p(i) end
local t={1,2,3} t[1]+=1 t[2]*=3 p(t[1]) p(t[2]) local n=0 local function f() n+=1 return n end t[f()]+=5 p(n) p(t[1])
local t={a={b=1}} t.a.b+=2 p(t.a.b) t["a"].b-=1 p(t.a.b)
local a,b=1,2 a,b=b,a p(a) p(b)
local a,b=1,2 a,b+=1,2 p(a) p(b)
local a=1 a+=1 a+=1 p(a)
local a=1 a+=2*3+1 p(a)
local a=2 a*=1+2 p(a)
local a=1 a+=1 p(a) a -= 1 p(a)
local s="abc" p(s[1]) p(s[-1]) p(s[4]) p(#s) p(("xyz")[2])
p(("abc"):len())
p(#"abc") p("a".."b") p("10"+5) p("0x10"+0) p("a"<"b")
p(@0) p(%0) p($0) p(@0x5f25+1) p(-@0x5f25)
p(1<<2|3&5) p(1+2<<3) p(5&3==1)
p((5&3)==1) p(5&3 ==1)
p(2^3^2) p(-2^2) p(not nil==true) p(1 .."")
p(1<<16) p(-1>>1) p(-1>>>1) p(1<<>31) p(1>><1)
p(5%-3) p(-5%3) p(5%0) p(1/0) p(-1/0) p(0/0) p(5\0) p(-5\2)
?1
?"a",1,2 p(3)
if (true) ?"x"
p(1) ?"x"
?(1),2,3
? "a"
local function f(...) local a,b=... p(a) p(b) p(select("#",...)) p(#{...}) p(({...})[2]) end f(1,2,3)
local function f(...) p(pack(...).n) p(select(-1,...)) end f(1,nil,3)
local t=setmetatable({},{__index=function(t,k) return k end,__call=function(s,a) return a end}) p(t.x) p(t(4))
local t=setmetatable({},{__pairs=function(t) return function(_,k) if(not k) return 1,2
end,t,nil end}) for k,v in pairs(t) do p(k) p(v) end
local t=setmetatable({},{__len=function() return 7 end,__unm=function() return 8 end,__concat=function() return 9 end,__idiv=function() return 10 end}) p(#t) p(-t) p(t.."") p(t\1)
local t=setmetatable({},{__shl=function() return 7 end,__band=function() return 8 end,__bnot=function() return 9 end,__bxor=function() return 10 end}) p(t<<1) p(t&1) p(~t) p(t^^1)
local t=setmetatable({},{__shr=function() return 7 end,__bor=function() return 8 end,__lshr=function() return 9 end,__rotl=function() return 10 end}) p(t>>1) p(t|1) p(t>>>1) p(t<<>1)
local t=setmetatable({},{__eq=function() return true end,__lt=function() return true end,__le=function() return false end}) p(t==setmetatable({},getmetatable(t))) p(t<t) p(t<=t)
local t=setmetatable({},{__tostring=function() return "hi" end}) p(tostr(t)) p(t.."") 
local t=setmetatable({},{__tostring=function() return "hi" end}) p(tostr(t)) p(tostring) 
local t=setmetatable({},{__metatable="no"}) p(getmetatable(t))
local _ENV={p=p,x=5} p(x) y=6 p(y) p(_ENV.y)
local function f(_ENV) return x end p(f{x=9})
do local _ENV=setmetatable({},{__index=_ENV}) q=3 p(q) end p(q)
function _f() end p(type(_f)) local t={} function t.a.b() end
local t={a={}} function t.a.b(x) return x end function t.a:c() return self==t.a end p(t.a.b(2)) p(t.a:c())
local t={1,2;3,[5]=5,x=6,["y"]=7} p(#t) p(t.x) p(t.y) p(t[5])
local ❎=3 p(❎) p(🅾️)
local ä=1 p(ä)
A=1 p(A)
local x<const> =5 p(x)
p(1//2)
p(1) goto done p(2) ::done:: p(3)
return p(1)
p(1) return
p(type(nil)) p(type()) 
p(tostr(1,true)) p(tostr(1.5,2)) p(tostr(-1,3)) p(tostr()) p(tostr(nil)) p(tostr(true)) p(tostr("a",1))
p(tonum("0x1f")) p(tonum("0b11")) p(tonum(" 5 ")) p(tonum("5x")) p(tonum("ff",1)) p(tonum("0001.8000",3)) p(tonum(true)) p(tonum("1e2")) p(tonum("")) p(tonum(nil))
p(#split"1,2,a,") p(split("abc","")[2]) p(split("abcd",2)[2]) p(split("1,2",",",false)[1]=="1") p(split("a|b","|")[2]) p(#split"")
p(ord"a") p(ord("abc",2)) p(select("#",ord("abc",1,3))) p(ord("a",5)) p(chr(97,98,99)) p(chr()) p(sub("abc",2)) p(sub("abc",2,2)) p(sub("abc",2,true)) p(sub("abc",-2)) p(sub("abc",0)) p(sub("abc",3,1))
local t={1,2,3} p(add(t,4)) p(add(t,9,1)) p(t[1]) p(deli(t)) p(deli(t,1)) p(#t) p(del(t,2)) p(#t) p(deli(t,9)) p(count(t)) p(count(t,3)) p(add(t)) p(#t)
local t={1,2,3,4} for v in all(t) do if(v==2)del(t,v)
p(v) end foreach(t,p)
local n=0 for i,v in inext,{4,5} do n+=v end p(n) for i,v in ipairs{4,nil,5} do p(v) end
p(pcall(error,"x")) p(select(2,pcall(error,"x"))) p(select(2,pcall(error,{1}))[1]) 
p(select(2,pcall(function() local a=nil a.b=1 end)))
p(assert(1)) p(select(2,pcall(assert,false))) p(select(2,pcall(assert,false,"m")))
p(rawlen{1,2}) p(rawget({5},1)) p(rawequal(1,1)) p(rawset({},1,2)[1]) p(next{7}) p(next{})
local c=cocreate(function(a) local b=yield(a) p(b) return 9 end) p(select(2,coresume(c,1))) p(costatus(c)) p(select(2,coresume(c,2))) p(costatus(c)) p(coresume(c))
local c c=cocreate(function() p(costatus(c)) p(corunning and 1) end) coresume(c)
p(string) p(table) p(math) p(os) p(io) p(debug) p(require) p(load) p(dofile) p(loadstring) p(rawtostring) p(tostring) p(tonumber) p(_G) p(coroutine) p(collectgarbage) p(xpcall) p(unpack) p(print) p(_VERSION)
p(max(3)) p(max()) p(min(1,-2)) p(mid(1,5,3)) p(mid(1,2)) p(abs(-32768)) p(sgn(0)) p(flr(-1.5)) p(ceil(1.2)) p(sqrt(2)) p(sqrt(-1)) p(sin(.25)) p(cos(.125)) p(atan2(1,1)) p(atan2(0,0)) p(atan2(1,0x8000))
p(band(5,3)) p(bor(5,3)) p(bxor(5,3)) p(bnot(5)) p(shl(1,3)) p(shr(-8,1)) p(lshr(-8,1)) p(rotl(1,31)) p(rotr(1,1)) p(shl(1,-1)) p(band())
p(fillp()) p(fillp(0x1234.8)) p(fillp()) p(color()) p(color(3)) p(cursor(1,2,3)) p(camera(1,2)) p(camera()) p(clip(1,2,3,4)) p(clip()) p(clip(1,1,20,20)) p(clip(10,10,50,50,true)) p(peek(0x5f22))
p(pal(1,2)) p(pal()) p(pal(1,2,1)) p(palt()) p(palt(1,true)) p(palt(0b1)) p(pal({1,2},1)) p(@0x5f10) p(pal(1)) p(pset(1,1)) p(pget(1,1)) p(sget(0,0)) p(fget(0)) p(fget(0,1)) p(fset(0,1)) p(fget(0)) 
p(poke(0x4300,1,2,3)) p(peek(0x4300,3)) p(select("#",peek(0x4300,3))) poke2(0x4300,0x1234,5) p(%0x4300) poke4(0x4300,1.5) p($0x4300) p(peek4(0x4300)) p(peek2(0x4300)) p(select("#",peek(0x4300,0)))
p(btn()) p(btnp()) p(btn(0)) p(btn(0,1)) p(btn(9)) p(btnp(4,7)) p(btn(❎)) p(dget(0)) 
p(sfx(-1)) p(sfx(0)) p(sfx(0,2)) p(music(-1)) p(music(0)) p(flip()) p(stat(57)) p(stat(110)) p(serial(0x808,0,0)) p(menuitem(1,"a")) p(time()==t()) p(srand(1)) p(rnd{7}) p(rnd({})) p(rnd(0)) p(rnd(-1)<0) p(rnd"5">=0)
p(cartdata("a_b")) p(dset(0,1)) p(dget(0)) p(dget(64)) p(dset(64,1))
p(print("a",0,0)) p(print()) p(print("a")) p(print(1,0,0)) p(printh("x")) p(print(nil)) p(print("")) p(print("ab",0,0,7,9))
p(memcpy(0,1,2)) p(memset(0,1)) p(@0) p(reload(0,0,1)) p(map()) p(line()) p(spr(0)) p(tline(1,1,1,1)) p(tline(13)) p(tline()) p(tline(8))
p(add) p(__type) p(type(__type)) p(set_draw_slice) p(type(set_draw_slice)) p(type(scoresub)) p(type(_map_display)) p(type(exit)) p(type(ls)) p(type(__flip)) p(type(reset)) p(type(_mark_cpu)) p(type(info))
function f() p(1) end f() function f() p(2) end f()
local function fact(n) return n<2 and 1 or n*fact(n-1) end p(fact(5))
local f=function(a,...) return ... end p((f(1,2,3)))
p({} == {}) p("1"==1) p(nil==false) p(1<2==true)
p("a"<1)
p({}<{})
p(#5)
p(-"2") p("a"+1)
p"é" p"あ" p"█▒🐱⬇️"
p(1)p(2)p(3);;p(4)
p(1);;;p(2)
for k,v in next,{3} do p(k) end
local t={} t[1.5]=1 t[1.5]+=1 p(t[1.5]) t[-1]=2 p(t[-1]) p(#t)
p(type(1)) p(1==1.0) p(0x7fff.ffff+0x.0001) p(3 .."") p(0.1+0.2) p(1/3) p(-0) p(100/7)
local a<close> =1 p(1)
p(5 & 3) p(5 | 3) p(5 ~ 3) p(5>>1) p(5 >>> 1)
p(a?.b)
local a=nil p(a or 5) p(a and 5) a=a or 6 p(a)
#include nothing.lua
p(1)
p(1) \
p(2)
import"x" p(1)
p(btn(0) and 1 or 2)
local t={p(1),p(2)} p(#t)
p(...)
goto a do ::a:: p(1) end
do goto a end ::a:: p(1)
::a:: ::b:: p(1)
::a:: ::a:: p(1)
break p(1)
for i=1,2 do local i=i*2 p(i) end
for i=1,0 do p(1) end p(2) for i=1,3,0 do p(i) break end
for i="1",2 do p(i) end
local function f() return 1,2 end p(f()) p((f())) local t={f(),f()} p(#t)
p(t) p(time) x=1 p(x) x=nil p(x)
if(true) for i=1,3 do if(i==2) p(i) end p(7)
if(false) for i=1,3 do if(i==2) p(i) end p(7)
if(true) for i=1,3 do if(i==2) p(i) else p(5) end
if(true) if true then p(3) if(false) p(4) end p(5)
if(true) local f=function() if(true) p(3) end f()
if(true) do if(true) p(1) end if(true) p(2)
if(false) do if(true) p(1) end ?"x"
if(true) repeat local i=1 if(i==1) p(1) until true p(2)
local i=0 while(i<2) i+=1 for j=1,2 do if(j==2) p(j) end
'''
JOIN = ('if(true)\n', 'local i=0 while (i<3) i+=1\n', 'goto c\n', 'if (i==2) break\n', 'if(not k) return 1,2\n', 'if(v==2)del(t,v)\n', 'p"a\\\n', 'p([[a\n', '#include', 'p(1) \\\n')
HEAD = "pico-8 cartridge // http://www.pico-8.com\nversion 42\n__lua__\n"
P = '''local function p(...) if(select("#",...)==0) printh"r nothing" return
local a=... printh("r "..type(a).." "..(type(a)=="table" and "" or type(a)=="function" and "" or tostr(a,type(a)=="number")))
end
'''


def write(d):
    os.makedirs(d, exist_ok=True)
    lines = LINES.strip('\n').split('\n')
    n = i = 0
    while i < len(lines):
        s = lines[i] + '\n'
        i += 1
        while any(s.endswith(j) or (j == '#include' and s.startswith(j) and s.count('\n') == 1) for j in JOIN):
            s += lines[i] + '\n'
            i += 1
        name = f"y{n:03d}"
        # The first answer says that it started. If a mistake is met on the way, there's no "end".
        open(f"{d}/{name}.p8", "w").write(HEAD + P + 'function _init() extcmd("set_title","stop watching") end\nprinth"r start"\n' + s + '\nprinth"r end"\n')
        print(name)
        n += 1


if __name__ == "__main__":
    write(sys.argv[1])
