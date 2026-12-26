pico-8 cartridge // http://www.pico-8.com
version 43
__lua__
local a,b=1,1
local function r(n) a=(a*29+7)%1024 b=(b*31+5)%1021 return (a*3+b*7)%n end
local function edge(f)
 local s=""
 local st
 for i=0,128 do
  local on=i<128 and f(i)!=0
  if on and not st then st=i end
  if st and not on then s..=" "..st.."-"..(i-1) st=nil end
 end
 return s
end
for i=0,63 do sset(8+i%8,i\8,7) end for x=0,127 do for y=0,31 do mset(x,y,1) end end fset(1,1)
for i=1,900 do
 cls()
 local x0,y0,x1,y1=0,0,127,127
 clip()
 if i%3==2 then x0,y0,x1,y1=20,30,90,100 clip(20,30,71,71) end
 local k=({2,4,8,6,3,1})[1+r(6)]
 local d=(r(29)+1)*(i%2*2-1)
 local ax,ay=r(170)-20,r(170)-20
 local bx,by=ax+d,ay+d*k*(r(2)*2-1)
 if r(2)==0 then ax,ay,bx,by=ay,ax,by,bx end
 if r(2)==0 then ax,ay,bx,by=bx,by,ax,ay end
 tline(ax,ay,bx,by,0,0,.125,0)
 printh(i.." "..ax.." "..ay.." "..bx.." "..by
 .." t"..edge(function(i) return pget(i,y0) end)
 .." b"..edge(function(i) return pget(i,y1) end)
 .." l"..edge(function(i) return pget(x0,i) end)
 .." r"..edge(function(i) return pget(x1,i) end))
end
printh("finished")
