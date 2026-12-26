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
for i=1,600 do
 cls()
 local m=i%3
 local n,o=250,60
 if m==1 then n,o=700,290 end
 if m==2 then n,o=150,11 end
 local ax,ay,bx,by=r(n)-o,r(n)-o,r(n)-o,r(n)-o
 line(ax,ay,bx,by,7)
 printh(i.." "..ax.." "..ay.." "..bx.." "..by
 .." t"..edge(function(i) return pget(i,0) end)
 .." b"..edge(function(i) return pget(i,127) end)
 .." l"..edge(function(i) return pget(0,i) end)
 .." r"..edge(function(i) return pget(127,i) end))
end
printh("finished")
