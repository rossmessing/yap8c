pico-8 cartridge // http://www.pico-8.com
version 43
__lua__
-- Slides inside instruments. Checked by tools/exact_sound.py
function make(n,v,ns)
 local at=0x3200+n*68
 memset(at,0,68)
 for e in all(ns) do poke2(at+e[1]*2,e[2]|(e[3]&7)<<6|e[4]<<9|e[5]<<12|(e[3]>7 and 0x8000 or 0)) end
 poke(at+64,0,v,0,0)
end

sl={{0,24,2,7,0},{1,36,2,7,1},{2,36,2,7,0},{3,24,2,7,1},{4,31,2,7,1},{5,30,2,7,1},{6,12,2,7,1},{7,48,2,7,1}}
make(1,8,sl) make(2,7,sl) make(3,16,sl)
function host(n,k,w) make(n,128,{{0,k,8+w,7,0}}) end
host(10,24,1) host(11,24,2) host(12,24,3) host(13,31,1)
f=-1
function _update60() f+=1
for i=0,3 do if (f==30+i*90) sfx(10+i,0) end
if (f==390) extcmd("set_title","stop watching")
end
