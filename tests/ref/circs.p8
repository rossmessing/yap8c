pico-8 cartridge // http://www.pico-8.com
version 42
__lua__
-- circles with fractions, inverted ones, and the persistent colour (snekburd's clouds)
function show(n) local s=n for y=0,127 do local a,b,c=-1,-1,0 for x=0,127 do if pget(x,y)==1 then if(a<0) a=x
b=x c+=1 end end if(c>0) s..=" "..y..":"..a.."-"..b..(c!=b-a+1 and "/"..c or "") end printh(s) end
srand"7"
for i=1,14 do cls() camera(-64,-64) local r=rnd"20"+rnd"3" circfill(0,0,r,1) camera() show("c"..i.." "..r) end
for i=1,14 do cls() local x,y,r=60+rnd"4",60+rnd"4",rnd"12" circfill(x,y,r,1) show("f"..x..","..y..","..r) end
for i=1,8 do cls() local x,y,r=-rnd"4",-rnd"4",rnd"12" camera(-64,-64) circfill(x,y,r,1) camera() show("n"..x..","..y..","..r) end
for i=1,8 do cls() local x,y,r=60+rnd"4",60+rnd"4",rnd"12" circ(x,y,r,1) show("o"..x..","..y..","..r) end
poke(0x5f34,2)
for i=1,12 do cls"2" camera(-64,-64) local r=rnd"24" circfill(0,0,r,0x1801) camera() for a=0,0x1fff do poke(0x6000+a,@(0x6000+a)==0x22 and 0x11 or @(0x6000+a)==0x11 and 0 or @(0x6000+a)==0x12 and 0x10*0+1 or 0x10) end show("i"..r) end
cls"2" circfill(20,20,5.5,0x1801) circfill(30,30,3.7) printh(pget(30,30).." "..pget(20,20).." "..pget(127,127).." "..@0x5f25 .." "..@0x5f34)
cls"2" circfill(20,20,5,0x1801) color(3) circfill(20,20,2) printh(pget(20,20).." "..pget(0,0))
poke(0x5f33,3,3) poke(0x5f36,2)
for j=1,6 do -- as in the game
 cls"2" camera(-64,-64) local r=10*j+rnd() circfill(0,0,r,0x1801)
 if(j>3) for i=1,12 do local a=rnd() circfill(cos(a)*r,sin(a)*r,rnd"7"+3) end
 camera() show("g"..j.." "..r)
end
for j=1,6 do cls() camera(-64,-64) circfill(0,0,20+j*7.3,1) camera() show("h"..j) end
cls"2" circfill(64,64,20,0x1801) circfill(64,64,5,3) circfill(64,44,8) printh(pget(64,64).." "..pget(64,44).." "..pget(64,50).." "..pget(0,0))
extcmd"shutdown"
