#!/usr/bin/env python3
"""sweep_carts.py DIR: carts that try everything there is of one kind, to find what nobody wrote down: each bit of each register
from 0x5f00 to 0x5f7f with something of everything drawn after it, all codes of print(), and all numbers of stat()."""
import sys, os
HEAD = "pico-8 cartridge // http://www.pico-8.com\nversion 42\n__lua__\n"
SCENE = r'''
function h(a,n) local v=a for i=a,a+n-1,4 do v=(v<<>5)^^$i v+=v<<3 end return tostr(v,3) end
function fresh() reset() for i=0,0x1fff,4 do poke4(i,i*0x.9e37^^(i<<7)*0x3.6ef3) end
for i=0x2000,0x2fff do poke(i,i*7\3) end for i=0x3000,0x30ff do poke(i,i*5) end for i=0x5600,0x5dff do poke(i,i*11\2) end
poke(0x5600,7,9,8,1,1) for i=0x8000,0x80ff do poke(i,i) end cls() srand"3" end
function shapes() rectfill(3.6,4.4,40.5,20.5,9) rect(50,4,70.7,19.5,10) circfill(30,40,9.6,12) circ(60,40,9.5,8) circfill(90,40,7.2,0x1b.5a5a) oval(5,60,30,77,11) ovalfill(35,60,61.5,77,0x1819)
line(100,3,120,29.6,14) line(90,90) pset(100.5,100.5,7) rrect(70,60,20,17,4,13) rrectfill(95,60,20,17,4,6) fillp(0x5a5a.8) rectfill(3,90,30,110,0x2c) fillp(0x33cc) circfill(50,100,9,0x3d) fillp()
circfill(120,120,9.7,0x1802) end
function sprites() spr(1,3,3) spr(2,20.5,3,2,2) spr(3,40,3,1,1,true) spr(0,55,3) spr(20,70,3,1.5,1.5,true,true) sspr(8,8,16,16,3,30,29,21) sspr(0,0,9,9,40,30,-20,20,true) sspr(120,120,16,16,80,30,24,24) fillp(0x5a5a) spr(5,3,70,3,3) fillp() pal(7,8) palt(3,true) spr(7,40,70,3,3) pal() end
function maps() map(0,0,4,4,8,8) map(3,3,75,3,5,5,2) map(-2,-2,3,80,4,4) for y=0,20 do tline(50,80+y,90,81+y,y/8,y/9) end tline(100,80,100,120,0,0,0,.2) tline(0,127,60,122,-1,-1,1/8,0,1) map() end
function texts() print("ab\ncd WW",3,3,7) print("\^wbig\^-w \^ttall",3,20,8) print("\#cback\f8x",3,40) print("\^o8ffout",40,40,7) print("\014cust\015abc",3,60,11) print("\^i inv",60,60) print("\^pdot\^=str",3,80) print("a\ttab",50,80) print"plain"
print"next"
cursor(70,100,9) print"long long long long line"
print("low",3,124) print("lower") end
function odd() return tostr(pget(-1,-1)).." "..tostr(pget(128,5)).." "..tostr(sget(-1,3)).." "..tostr(sget(3,200)).." "..tostr(mget(-1,0)).." "..tostr(mget(130,70)).." "..tostr(fget(300)).." "..tostr(pget(20,10)).." "..tostr(sget(9,9)).." "..tostr(mget(9,40)).." "..tostr(print("wide",0,-20)).." "..tostr(rnd(5)\1) end
'''


def write(d):
    os.makedirs(d, exist_ok=True)
    out = []

    def put(n, s):
        open(f"{d}/{n}.p8", "w").write(HEAD + s + '\nprinth"done" extcmd("set_title","stop watching")\n')
        out.append(n)

    for k in range(8):  # not the random numbers and the buttons
        put(f"regs{k}", SCENE + f'''
for a=0x5f{k * 16:02x},0x5f{k * 16 + 15:02x} do if a<0x5f44 or a>=0x5f54 then
for b=0,8 do local v=b==8 and 255 or 1<<b local s="r "..tostr(a,1).." "..v
for f in all{{shapes,sprites,maps,texts}} do fresh() poke(a,v) f() local e=h(0x5f00,68) poke(0x5f54,0,0x60) s..=" "..h(0x6000,0x2000)..(a==0x5f55 and h(0,0x2000) or "").."/"..e end
fresh() poke(a,v) s..=" "..odd() printh(s) end end end''')
    # Each code with what may follow it. Digits after \^ wait.
    put("codes", SCENE + r'''
local after={"","1x","0412ab","8ffz","0011223344556677q","-wz","(!Az"}
for k=0,1 do for c=0,255 do if k==0 or c<48 or c>57 then for j,t in ipairs(after) do if k==1 or j==1 or c>0 and c<16 then
fresh() local x=print("ab"..(k==1 and "\^" or "")..chr(c)..t.."cd\nef",20,40,9) printh("c "..k.." "..c.." "..j.." "..tostr(x).." "..h(0x6000,0x2000).." "..h(0x5f00,68)) end end end end end
for k=0,1 do for c=0,255 do for j,t in ipairs{"","1","12","123","1234567"} do if (k==1 or c<16) and (k==0 or c<48 or c>57) then
fresh() local x=print("ab"..(k==1 and "\^" or "")..chr(c)..t,20,40,9) printh("c end"..k.." "..c.." "..j.." "..tostr(x).." "..h(0x6000,0x2000).." "..h(0x5f00,68)) end end end end
fresh() local x=print("ab\^",20,40,9) printh("c end "..tostr(x).." "..h(0x6000,0x2000).." "..h(0x5f00,68))''')
    put("stats", r'''for k=0,1 do for n=-2,300 do if n<0 or n>2 and n!=99 then local s="s "..n for v in all(pack(stat(n))) do s..=" "..type(v)..":"..tostr(v) end printh(s) end end flip() end''')
    return out


if __name__ == "__main__":
    print(*write(sys.argv[1]))
