pico-8 cartridge // http://www.pico-8.com
version 42
__lua__
local g="\^.\xff\0\xff\0\xff\0\xff\0"
local e="\^.\0\0\0\0\0\0\0\0"
local h="\^:ff00ff00ff00ff00"
local function m(n,f) flip() local a=stat(1) for i=1,100 do f() end printh("cost "..n.." "..(stat(1)-a)*100) end
local nl={} local one={1} local s4=g..g..g..g
for r in all{0,1,2,3,4,5,6,9,10,14,17,23,31,40,50,63,64,65,80,100,127,150,200,255,300} do for x in all{64,0,-20,150} do m("cf "..r.." "..x,function() circfill(x,64,r,1) end) m("c "..r.." "..x,function() circ(x,64,r,1) end) end end
for l in all{{0,0,60,20},{0,0,60,21},{-20,20,10,60},{-50,60,60,-50},{-90,60,60,-90},{-40,200,200,300},{-60,64,64,190},{10,64,10,300},{-50,130,100,130},{-10,5,200,90},{5,-10,60,200},{120,120,135,131},{-500,260,300,-100},{5,5,6,6},{5,5,5,5},{-1,5,0,6},{-3,5,1,6},{127,5,130,9},{0,5,-3,9},{5,5,9,6}} do m("ln "..l[1]..","..l[2]..","..l[3]..","..l[4],function() line(l[1],l[2],l[3],l[4],7) end) end
m("no sprite",function() spr(-1,5,5) end) m("no sprite 2",function() spr(300,5,5) end) m("no height",function() spr(1,43,58,1) end) m("palt",function() palt(0) end) m("palt 2",function() palt() end)
for n in all{0,1,8,12,16,64,512,1001,4000,-1} do m("serial "..n,function() serial(0x808,0x4300,n) end) end m("serial x",function() serial(0x800,0x4300,5) end)
local w={} for i=1,60 do w[i]=i end
m("all",function() for x in all(w) do end end) m("all break",function() for x in all(w) do break end end) m("all nil",function() for x in all(nil) do end end) m("all str",function() for x in all("abcd") do end end) m("all none",function() for x in all({}) do end end)
m("del",function() local q={1,2,3,4} for x in all(q) do del(q,x) end end) m("hole",function() for x in all({1,nil,3,nil,5}) do end end) m("hole 2",function() for x in all({nil,nil,3}) do end end)
local r="" for c in all("abc") do r..=c.."," end printh("letters "..r) r="" foreach("xyz",function(c) r..=c.."-" end) printh(r)
extcmd("set_title","stop watching") flip()
