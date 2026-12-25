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
-- numbers wrap past 32767: things drawn across that edge, seen through the camera
for i=0,0xfff do poke(0x2000+i,(i*7+1)&255) end
function add16(a,b) return a+b end
shapes={
 line=function(x,y) line(x+20,y+10,x+20,y+90,7) line(x+30,y+20,x+100,y+110,8) line(x+100,y+20,x+90,y+100,9) line(x+5,y+60,x+120,y+60,10) end,
 line2=function(x,y) line(x+10,y+10,x+10,y+10,7) line(x+50,y+90,8) line(x+110,y+100,9) end,
 rect=function(x,y) rect(x+10,y+10,x+100,y+110,7) rect(x+30,y+20,x+60,y+40,8) end,
 rectf=function(x,y) rectfill(x+10,y+10,x+100,y+110,7) rectfill(x+30,y+20,x+60,y+40,8) end,
 oval=function(x,y) oval(x+10,y+10,x+100,y+110,7) ovalfill(x+30,y+20,x+80,y+90,8) end,
 circ=function(x,y) circ(x+50,y+50,30,7) circfill(x+60,y+60,20,8) circfill(x+30,y+90,10,9) end,
 rrect=function(x,y) rrect(x+10,y+10,90,100,9,7) rrectfill(x+30,y+20,60,70,8,8) end,
 spr=function(x,y) spr(0,x+20,y+20,8,8) spr(3,x+90,y+90) spr(3,x+45,y+100) end,
 sspr=function(x,y) sspr(0,0,16,16,x+10,y+10,100,100) end,
 map=function(x,y) map(0,0,x+8,y+9,12,12) end,
 tline=function(x,y) for i=0,20 do tline(x+20,y+20+i,x+100,y+40+i,0,i/8) tline(x+50+i,y+45,x+50+i,y+110,i/8,0) end end,
 print=function(x,y) print("abc",x+45,y+45,7) print("line\nnext",x+20,y+50,8) print("tall \^w\^twide",x+48,y+75,9) end,
 pset=function(x,y) for i=0,120 do pset(x+i,y+i,7) pset(x+i,y+120-i,8) end for i=0,9 do pset(i,i,pget(x+40+i,y+40+i)+1) end end,
}
order=split"line,line2,rect,rectf,oval,circ,rrect,spr,sspr,map,tline,print,pset"
cams={{0,32720},{0,-32768-48},{32720,0},{32720,32720},{-32768,-32768},{32767,32767},{-32700,5},{5,-32700}}
for s in all(order) do for i,c in ipairs(cams) do
 sc(s..i,function() camera(c[1],c[2]) shapes[s](c[1],c[2]) end)
end end
-- very wide shapes, near and far cameras
for i,c in ipairs(split("0:0,10:20,-10:-20,300:-300,20000:20000,-20000:-20000")) do
 local p=split(c,":") local x,y=p[1],p[2]
 sc("wide_rf"..i,function() camera(x,y) rectfill(-32768,30,32767,60,7) rectfill(20,-32768,40,32767,8) end)
 sc("wide_r"..i,function() camera(x,y) rect(-32768,30,32767,60,7) rect(20,-32768,40,32767,8) end)
 sc("wide_l"..i,function() camera(x,y) line(-32768,30,32767,60,7) line(20,-32768,40,32767,8) line(-30000,-30000,30000,30000,9) end)
 sc("wide_t"..i,function() camera(x,y) rectfill(-20000,30,20000,60,7) line(-20000,40,20000,90,8) line(60,-20000,70,20000,9) end)
 sc("wide_c"..i,function() camera(x,y) circfill(0,0,200,7) circ(64,20000,19950,8) ovalfill(-16000,80,16000,100,9) end)
end
-- the end of the instructions in one game: only the lower end has wrapped
for i=0,40,8 do sc("edge"..i,function() camera(0,32640.5) line(44,32710.5+i,44,32728.5+i,13) end) end
printh("finished") extcmd("shutdown")
