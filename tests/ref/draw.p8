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
sc("circ",function() for i=1,30 do circ(r1(-10,137),r1(-10,137),r1(0,40),i) end end)
sc("circsmall",function() for i=0,15 do circ(8+i%8*16,8+i\8*20,i,7) circfill(8+i%8*16,70+i\8*20,i%8,i) end end)
sc("circfill",function() for i=1,30 do circfill(r1(-10,137),r1(-10,137),r1(0,30),i) end end)
sc("oval",function() for i=1,30 do oval(r1(-10,137),r1(-10,137),r1(-10,137),r1(-10,137),i) end end)
sc("ovalsmall",function() for i=0,63 do oval(i%8*16,i\8*16,i%8*16+i%8,i\8*16+i\8,7) ovalfill(i%8*16+8,i\8*16+8,i%8*16+8+i%8,i\8*16+8+i\8,9) end end)
sc("ovalfill",function() for i=1,20 do ovalfill(r1(-10,137),r1(-10,137),r1(-10,137),r1(-10,137),i) end end)
sc("line",function() for i=1,60 do line(r1(-60,187),r1(-60,187),r1(-60,187),r1(-60,187),i) end end)
sc("lineshort",function() for i=0,255 do local x,y=i%16*8,i\16*8 line(x,y,x+i%8,y+i\32,i%15+1) end end)
sc("polyline",function() line() for i=1,20 do line(r1(0,127),r1(0,127),i) end line(8) line(3,3) line(90,40) end)
sc("rect",function() for i=1,30 do rect(r1(-10,137),r1(-10,137),r1(-10,137),r1(-10,137),i) end end)
sc("rectfill",function() for i=1,30 do rectfill(r1(-10,137),r1(-10,137),r1(-10,137),r1(-10,137),i) end end)
sc("fillp",function() fillp(0x5a5a) circfill(40,40,30,0x1c) fillp(0x33cc.8) rectfill(30,30,90,90,0x2e) fillp(0xf0f0.4) spr(5,90,90,3,3) poke(0x5f34,1) line(0,0,127,99,0x1012.a5a5) fillp(0x8421.2) pal(1,0x8c,2) spr(9,20,100,2,2) circ(60,60,50,0x89) end)
sc("spr",function() for i=0,63 do spr(i,i%8*16,i\8*16,1,1,i%2==1,i%4>1) end end)
sc("spr2",function() for i=0,19 do spr(r1(0,255),r1(-20,130),r1(-20,130),r1(0,4),r1(0,4),i%2==1,i%4>1) end spr(3,50.7,50.2,1.5,.7) spr(-1,9,9) spr(300,20,9) end)
sc("sspr",function() for i=0,15 do sspr(r1(0,100),r1(0,100),r1(1,30),r1(1,30),r1(-20,120),r1(-20,120),r1(-40,60),r1(-40,60),i%2==1,i%4>1) end end)
sc("sspr2",function() for i=1,15 do sspr(0,0,8,8,i*8-8,0,i,i) sspr(0,0,i,i,i*8-8,30,8,8) sspr(8,8,16,16,i*8-8,60,7,i+3) sspr(8,8,3,3,i*8-8,90,-i,-i) end end)
sc("map",function() map(0,0,-5,-3,20,20) map(3,3,60,70,4,4,2) map(120,20,70,3,20,20) end)
sc("map2",function() map() end)
sc("map3",function() camera(-20,-20) map(-2,-2,0,0,8,8) map(5,60,30,30,6,8) poke(0x5f36,8) map(0,0,60,60,4,4) end)
sc("tline",function() for i=0,127 do tline(0,i,127,i+i\9,i/8,i/7,.13,.02) end end)
sc("tline2",function() for i=0,30 do tline(r1(-60,187),r1(-60,187),r1(-60,187),r1(-60,187),i,i/3,rnd(1)-.5,rnd(1)-.5) end poke(0x5f38,4,4,2,3) for i=0,20 do tline(i,40,i,100,i/8,0,0,1/8) end end)
sc("pal",function() pal(1,8) pal({[2]=9,[3]=12}) palt(4,true) palt(0,false) spr(0,0,0,8,8) circ(90,90,20,1) pal() palt(0b1010010100000000) spr(0,64,0,8,8) end)
sc("clipcam",function() camera(10,-5) clip(20,20,60,50) cls(1) clip(20,20,60,50) circfill(60,40,40,8) spr(0,40,30,4,4) clip(10,10,20,20,true) rectfill(0,0,127,127,9) clip(-5,-5,30,30) rectfill(0,0,127,127,11) clip(100,100,99,99) rectfill(0,0,200,200,12) print("clip",95,96,0) end)
sc("masks",function() cls(5) poke(0x5f5e,0b00110001) circfill(40,40,30,7) poke(0x5f5e,0xf2) rectfill(20,20,90,90,14) spr(0,60,60,4,4) poke(0x5f5e,0xff) print("mask",3,3,12) end)
sc("sset",function() for i=0,99 do sset(i%10,i\10,i) sset(100+i,i,3) end spr(0,0,0,16,16) pal(3,9) sset(1,1,3) spr(0,60,60) mset(1,1,200) mset(-1,3,4) map(0,0,100,100,3,3) end)
sc("remap",function() poke(0x5f54,0x60) circfill(8,8,8,12) spr(0,40,40,2,2) poke(0x5f54,0) poke(0x5f55,0) circfill(9,9,8,3) poke(0x5f55,0x60) spr(0,80,80,3,3) poke(0x5f56,0x80) poke(0x5f57,20) mset(1,1,6) map(0,0,0,60,5,5) end)
sc("font",function() for i=16,255 do print(chr(i),(i%16)*8,(i\16)*8-8,7) end end)
sc("print",function() print("hello world") print("two\nlines") print(12.5) print(true) print("col",9) print("at",50,3) print("next") cursor(20,40,12) print("cursor") print("again") print("",5,90) print("tab\tx\ty") print(-0.5,80,80,11) color(14) ?"q",3
print("cr\rab",60,60) print("b\bs",60,70) end)
sc("scroll",function() for i=1,25 do print("line "..i,i) end end)
sc("p8scii",function() print("\f8red \fcblue \#1bg\#0 x",0,0,7) print("\^wwide\^-w n",0,10) print("\^ttall",0,20) print("\^w\^tbig",30,20) print("\^pdots",64,20) print("\^iinv\^-i no",0,40) print("a\-bc\|dd\+eee",0,50) print("\^jcchome\^ghi",0,60) print("ab\n\^x8wide\^y9y\nz",60,60) print("\*8x!",0,90) print("\^:447cb67c3e7f0106 g",0,98) print("\vfa\vkb",50,98) print("\^#\#3solid",70,98) print("\^=\^w\^teq",90,110) end)
sc("p8scii2",function() print("x\0y",0,0,7) print("zz") print("\^c1cls",9) print("\^r8wrapping this text about",0,30) poke(0x5f36,0x80) print("wrapping this text about the edge of screen",0,60) print("\^s6a\tb\tc",0,90) print("\^b\#2pad",0,100) print("\^!5f006789",0,0) pset(2,120,1) pset(4,120,2) print("\^@6e000004abcd",0,0) end)
sc("customfont",function() poke(0x5600,6,10,7,1,2,0,0,0) for i=1,255 do for j=0,7 do poke(0x5600+i*8+j,(i*j*3)&255) end end print("\14custom\15 std",5,5,7) poke(0x5f58,0x81) print("abc\nde\130",5,30) print("nopos") poke(0x5f58,0x1|0x4|0x8) print("big",5,60) poke(0x5f58,1,0x76) print("char size",5,80) end)
sc("camtext",function() camera(5,5) print("cam",10,10,8) print("noc") clip(0,0,14,20) print("clipped",3,20,9) end)
sc("random",function() for i=0,60 do pset(rnd(128),rnd(128),rnd(16)) end srand(5.5) print(rnd()) print(rnd(100)) print(rnd(-3)) print(flr(rnd(32767))) srand(-2) print(rnd(9)) end)
printh("done")
