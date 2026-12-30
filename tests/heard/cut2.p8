pico-8 cartridge // http://www.pico-8.com
version 43
__lua__
-- sfx() over another sound, or over itself. Checked by tools/exact_sound.py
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


-- music that goes on: every note uses the instrument
for p,e in ipairs{0,3,1,3,0} do local t={} for i=0,31 do t[i+1]={i,48,9,7,i==0 and e or 0} end make(39+p,4,t) poke(0x3100+p*4+40,39+p,64,64,64) end
for i=0,1 do poke2(0x3200+44*68+i*2,peek2(0x3200+30*68)) end
f=-1
function _update60() f+=1
local k=f%150 local m=f\150
if (k==30) sfx(({41,42,40,40,41,42})[m+1],0)
if (k==35) sfx(({41,42,40,41,42,44})[m+1],0,m==3 and 3 or 0)
if (k==95) sfx(-1,0)
if (f==900) extcmd("set_title","stop watching")
end
