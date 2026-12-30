pico-8 cartridge // http://www.pico-8.com
version 43
__lua__
-- The same through instruments. Checked by tools/exact_sound.py
function make(n,v,ns)
 local at=0x3200+n*68
 memset(at,0,68)
 for e in all(ns) do poke2(at+e[1]*2,e[2]|(e[3]&7)<<6|e[4]<<9|e[5]<<12|(e[3]>7 and 0x8000 or 0)) end
 poke(at+64,0,v,0,0)
end

make(1,71,{{0,12,5,1,4},{1,12,5,2,1}},0,0) make(2,71,{{0,12,5,1,0},{1,12,5,2,1}}) make(3,71,{{0,12,2,1,4},{1,12,2,2,1}}) make(4,71,{{0,12,5,3,4},{1,12,5,7,1}})
for h=1,4 do make(9+h,150,{{0,31,8+h,4,0}}) end for h=1,2 do make(13+h,150,{{0,31,8+h,4,4}}) end
f=-1
function _update60() f+=1
for i=0,5 do if (f==30+i*100) sfx(10+i,0) end
if (f==630) extcmd("set_title","stop watching")
end
