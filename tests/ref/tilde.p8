pico-8 cartridge // http://www.pico-8.com
version 42
__lua__
-- '~' between two values, as in lua 5.3 (snekburd has it)
function p(...) local s="" for v in all{...} do s..=tostr(v,1).." " end printh(s) end
local a,b,c=0x5.8,3,6
p(a~b, a ~b, a~ b, a~~b, a~-b, ~a~b, 1~2~4, "7"~b)
p(3&5~6, 5~6&3, 1|2~3, 2~3|1, 1~1<<2, 1<<2~1, 1~2+3, 1+2~3, 8~2*3, 2^2~1, 1^^2~3, 3~2^^1)
p(1~2==3, 3==1~2, 1~3!=2, 1~2<4, 1~2 .. 3, 1 .. 2~3)
p((a~b)~=b, a~b~=b, a~b==b and 1 or 2)
if a~b==c then p(1) else p(2) end
if (a~b==6.5) p(3)
local x=5 x^^=3 p(x)
local d={1,2} local _,v=1,{a~b,b~c} p(v[2])
function cost(f) local s=stat(1) for i=1,4000 do f(i) end return stat(1)-s end
local e=cost(function(i) end)
local x1,x2=cost(function(i) local q=i~3 end),cost(function(i) local q=i^^3 end)
printh(abs(x1-x2)<.01 and "same cost" or "other cost")
extcmd"shutdown"
