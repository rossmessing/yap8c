pico-8 cartridge // http://www.pico-8.com
version 43
__lua__
-- First notes after sounds that ended on the same instrument, or on another. Checked by tools/exact_sound.py
function make(n,v,ns)
 local at=0x3200+n*68
 memset(at,0,68)
 for e in all(ns) do poke2(at+e[1]*2,e[2]|(e[3]&7)<<6|e[4]<<9|e[5]<<12|(e[3]>7 and 0x8000 or 0)) end
 poke(at+64,0,v,0,0)
end

make(1,8,{{0,24,2,7,0},{1,24,2,2,0},{2,24,2,7,0},{3,24,2,2,0},{4,24,2,7,0}}) make(2,8,{{0,24,2,7,0},{1,24,2,2,0},{2,24,2,7,0},{3,24,2,2,0},{4,24,2,7,0}})
for e=0,7 do make(10+e,24,{{0,48,9,7,e}}) make(20+e,24,{{0,48,10,7,e}}) end
make(30,8,{{0,24,2,7,0}})
function mus(p,a) poke(0x3100+p*4,a,64,64,64) end
for e=0,7 do mus(e,10+e) end
make(31,24,{{0,53,9,7,0}})
f=-1
function _update60() f+=1
local k=(f-30)/60 if k==flr(k) and k>=0 then local l={31,11,31,13,31,10,30,11,30,13,30,10} if (l[k+1]) sfx(l[k+1],0) end
if (f==750) extcmd("set_title","stop watching")
end
