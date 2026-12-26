pico-8 cartridge // http://www.pico-8.com
version 42
__lua__
-- each scene is drawn, then its screen is printed as a checksum and as pixels
hex="0123456789abcdef"
function dump(n)
 local s=""
 for y=0,127 do
  local r=0x6000+y*64
  s=""
  for i=0,60,4 do s..=sub(tostr($(r+i),true),3,6)..sub(tostr($(r+i),true),8,11) end
  printh(n.." "..y.." "..s)
 end
 reset() pal() cls() camera() clip() color()
end
-- more reports, as pictures: compare with tools/compare_draw.py
for i=0,0x1fff do poke(i,(i*37+(i>>5))&255) end
function sc(n,f) cls() srand(1) f() dump(n) end
-- the line after a short if with a short print and a comment
sc("shortif",function()
if (false)?1 --hi
print(2)
print(3)
if (true)?4
print(5)
end)
sc("rr3",function() for r=0,4 do rrect(r*12,2,3,9,r,7) rrect(r*12,20,9,3,r,8) rrectfill(r*12,40,3,9,r,9) rrectfill(r*12,60,9,3,r,10) rrectfill(r*12,80,4,4,r,11) rrectfill(r*12,100,2,8,r,12) end end)
sc("under",function() ?"\^uunder\^-u \^w\^uwide\^-w \^t\^utall",4,4
?"\^o8ff\^uboth",4,40
?"\^w\^t\^ubig",40,40
end)
sc("oneoff",function() ?"a\^.\1\2\3\4\5\6\7\8b\nc",4,4
?"\^y4x\^.\1\2\3\4\5\6\7\8\nd",4,40
?"\^:447cb67c3e7f0106\^:447cb67c3e7f0106",40,4
?"\^o85a\^:447cb67c3e7f0106\^:447cb67c3e7f0106",40,40
end)
sc("bgs",function() ?"\#5\^yafoo\^x8bar",4,4
?"\#8\^-bno pad\n\#9\^x3\^y5narrow",4,40
?"\#3\^iinv\^-i \^=stripe\^-= \^t\^=ts\n\^w\^t\^=wts \^pdots",4,64
end)
sc("cliprel",function() clip(20,20,60,60) clip(60,10,40,40,true) rectfill(0,0,127,127,7) camera(5,5) clip(10,70,20,20) rectfill(0,0,127,127,8) clip(120,120,40,40) rectfill(0,0,200,200,9) clip(-5,100,10,10) rectfill(0,0,200,200,10) end)
sc("pals",function() pal(7,8) print("draw",4,4,7) pal(6,7) pal(7,9) print("white",4,14,6) ?"\fcc\f7seven",4,24
palt(7,true) rectfill(4,40,40,60,7) pal() for i=0,15 do pal(i,i*3+1) end spr(0,60,4,8,8) palt(5,true) spr(0,0,64,8,8) end)
sc("outline",function() cls(3) for i=0,15 do pal(i,0) end print("press ❎ to start",9,20,15) print("press ❎ to start",11,20,15) pal() print("press ❎ to start",10,20,15) end)
sc("rep",function() ?"a\*0bc a\*5xb \*3\*2ab",4,4
?"one\*3\ntwo",4,20
?"tab\tb\tc\n\^s8d\te",4,60
?"\^r8wrapped text goes here",4,80
end)
sc("colstr",function() rect("10","10","60","60","8") rectfill(20,20,30,30,"9") rectfill(40,40,50,50,"x") rectfill(1,1,5,5,true) circfill(80,80,"9","0xa") line(0,100,127,100,-1) line(0,110,127,110,24.9) pset(5,5,7.9) end)
sc("circs",function() circfill(10,10,1,7) circ(20,10,1,7) circfill(30,10,0,7) circ(40,10,0,7) circfill(50,10,-1,7) circfill(30,60,3.9,8) circ(60,60,-3,8) circfill(90.9,60.9,9.5,9) for i=0,7 do circ(i*14+6,100,i,i+8) end end)
sc("sprf",function() for i=0,3 do spr(i*3,i*20,4,1.5,1.5,i%2==1,i>1) spr(17,i*20+.9,30.9,.5,1) spr(300+i,i*20,60) spr(-1,i*20,80) end end)
sc("ss64",function() poke(0x5f2c,3) cls(1) rectfill(0,0,63,63,3) print("64",50,50,7) end)
sc("mapv",function() for i=0,0xfff do poke(0x2000+i,i%97) end for i=0,96 do fset(i,i%5) end map() map(120,0,64,64,16,8) map(0,0,0,64,8,8,1) map(-2,-1,96,0,4,4) map(1.5,2.5,100.5,100.5,2.9,2.9) end)
sc("remap",function() memcpy(0x8000,0,0x2000) memset(0,0xcd,0x800) poke(0x5f54,0x80) spr(0,0,0,4,4) sset(3,3,7) poke(0x5f54,0) spr(0,64,0,4,4) poke(0x5f55,0) rectfill(0,0,20,20,9) poke(0x5f55,0x60) spr(0,0,64,8,8) end)
sc("fill64",function() fillp(0b0001001101111111) rectfill(0,0,60,60,0x18) fillp(▒) circfill(90,30,20,0x2e) fillp(░|0b.1) rectfill(0,64,60,120,9) fillp("0x5a5a") rectfill(64,64,120,120,0x3c) end)
printh("finished") extcmd("shutdown")
