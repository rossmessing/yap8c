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
for i=0,0x1fff do poke(i,(i*37+(i>>5))&255) end
for i=0,0xfff do poke(0x2000+i,(i*7)&255) end
for i=0,255 do fset(i,i) end
function sc(n,f) cls() srand(1) f() dump(n) end
function r1(a,b) return flr(rnd(b-a+1))+a end
sc("rrect",function() for i=0,31 do rrect(i%8*16,i\8*20,12,16,i\2,7) end for i=1,7 do rrect(i*16,90,i,i+2,3,8) rrect(i*16,110,-5,9,i,9) end rrect(3,105,10,10) end)
sc("rrectfill",function() for i=0,31 do rrectfill(i%8*16,i\8*20,12,16,i\2,7) end for i=1,7 do rrectfill(i*16,90,i,i+2,3,8) rrectfill(i*16,110,-5,9,i,9) end rrectfill(3,105,10,10) end)
sc("rrectbig",function() rrect(-10,-10,60,60,20,7) rrectfill(60,-10,90,50,30,8) rrectfill(20,60,90,60,100,9) rrect(22,62,80,50,18,3) end)
sc("invert",function() poke(0x5f34,2) circfill(64,64,30,0x1808.0000) end)
sc("invert2",function() poke(0x5f34,3) rectfill(20,20,90,80,0x1808.a5a5) end)
sc("invert3",function() poke(0x5f34,2) clip(10,10,100,100) ovalfill(20,30,90,80,0x180b.0000) rrectfill(50,40,20,20,5,0x180c.0000) circ(60,60,9,0x1807.0000) end)
sc("patspr",function() fillp(0xa5a5.4) for i=0,15 do pal(i,i*17+3,2) end spr(0,0,0,8,8) fillp(0xa5a5.6) spr(0,64,0,8,8) circfill(30,90,20,0x3b) fillp(0xa5a5.2) circfill(80,90,20,0x3b) fillp(0x33cc.c) spr(0,0,100,8,2) map(0,0,64,100,4,4) end)
sc("patcam",function() camera(1,2) fillp(0b0011001111001100) rectfill(0,0,60,60,0x1c) camera(3,1) rectfill(70,0,120,60,0x1c) pset(5,90,0x1c) for i=0,30 do pset(i,100,0x1c) end end)
sc("strings",function() print("a","x","y") print(1/3,"20",20) print(nil) print({1}) print(0x7fff.ffff) print(-32768) print("") print("z") circ("20","30","5",7) spr("3",60,60) rect(1,70,20) rectfill(5,80,9,90) line(50,80) pset(3,3) end)
sc("oval2",function() for i=0,24 do oval(i%5*25,i\5*25,i%5*25+10+i,i\5*25+6+i\2,i+1) end end)
sc("ovalfill2",function() for i=0,24 do ovalfill(i%5*25,i\5*25,i%5*25+10+i%7,i\5*25+6+i\2,i+1) end end)
sc("bigshapes",function() circ(64,200,150,7) circfill(-100,64,120,8) circ(64,64,70,9) circfill(300,300,250,3) oval(-100,-50,100,60,12) ovalfill(30,100,300,300,13) end)
sc("sspr3",function() sspr(-4,-4,16,16,10,10) sspr(120,120,16,16,40,10) sspr(0,0,0,5,60,10,9,9) sspr(5.5,3.5,6.7,9.9,10.5,40.5,20.5,31.5) sspr(0,0,-8,8,60,40,16,16) sspr(0,0,40,40,-30,70,90,90) end)
printh("done")
