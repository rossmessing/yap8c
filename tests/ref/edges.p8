pico-8 cartridge // http://www.pico-8.com
version 42
__lua__
local g="\^.\xff\0\xff\0\xff\0\xff\0"
local e="\^.\0\0\0\0\0\0\0\0"
local h="\^:ff00ff00ff00ff00"
local function m(n,f) flip() local a=stat(1) for i=1,100 do f() end printh("cost "..n.." "..(stat(1)-a)*100) end
local nl={} local one={1} local s4=g..g..g..g
m("empty",function() end)
local o="\^.\xff\0\xff\0\xff\0\xff\0" local S={n="a",nb="\^-ba",o=o,c="\^,\xff\0\xff\0\xff\0\xff\0",w="\^wa",wn="\^w\^-ba",ol="\^o7ffa",oln="\^o7ff"..o,wo="\^w"..o}
for k in all(split"n,nb,o,c,w,wn,ol,oln,wo") do local q=S[k]
for x in all{-18,-17,-16,-15,-10,-9,-8,-7,-6,-5,-4,-3,-2,126,127,128,129,130,131} do m(k.."x "..x,function() print(q,x,50,7) end) end
for y in all{-10,-9,-8,-7,-6,-5,-4,-3,-2,126,127,128,129,130,131} do m(k.."y "..y,function() print(q,50,y,7) end) end end
extcmd("set_title","stop watching") flip()
