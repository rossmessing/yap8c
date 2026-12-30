pico-8 cartridge // http://www.pico-8.com
version 42
__lua__
function c(n,f) local a=stat(1) for i=1,16 do f() end printh(n.." "..tostr((stat(1)-a)*256,true)) end
function _init() flip()
for n in all{13,14,15,31,255} do for w in all{1,1.25,1.5,2,2.5,3,4,8} do for h in all{1,2} do for f in all{false,true} do
c("s "..n.." "..w.." "..h.." "..tostr(f),function() spr(n,20,40,w,h,f) end) end end flip() end end
for n in all{224,240,248} do for h in all{1,1.5,2,3,4} do for w in all{1,2} do for f in all{false,true} do
c("b "..n.." "..w.." "..h.." "..tostr(f),function() spr(n,20,40,w,h,false,f) end) end end flip() end end
for sx in all{-20,-9,-8,-4,-1,100,111,112,113,116,120,121,124,127,128,130} do for w in all{4,8,12,16,24} do for h in all{8,16} do
c("ss "..sx.." "..w.." "..h,function() sspr(sx,8,w,h,20,40) end) 
c("st "..sx.." "..w.." "..h,function() sspr(sx,8,w,h,20,40,30,20) end) end end flip() end
for sy in all{-12,-4,116,120,124,127,128} do for h in all{4,8,16} do
c("sy "..sy.." "..h,function() sspr(8,sy,16,h,20,40) end) c("sz "..sy.." "..h,function() sspr(8,sy,16,h,20,40,30,20) end) end flip() end
printh"done" extcmd("set_title","stop watching")
end
