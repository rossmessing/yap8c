pico-8 cartridge // http://www.pico-8.com
version 43
__lua__
-- Slides at three speeds: the frequency slides, not the key. Checked by tools/exact_sound.py
function make(n,v,ns)
 local at=0x3200+n*68
 memset(at,0,68)
 for e in all(ns) do poke2(at+e[1]*2,e[2]|(e[3]&7)<<6|e[4]<<9|e[5]<<12) end
 poke(at+64,0,v,0,0)
end
make(0,32,{{0,24,2,7,0},{1,36,2,7,1},{2,36,2,7,0},{3,24,2,7,1},{4,31,2,7,1},{5,30,2,7,1},{6,12,2,7,1},{7,48,2,7,1}})
make(1,16,{{0,24,2,7,0},{1,36,2,7,1},{2,37,2,7,1},{3,24,2,7,1},{4,31,2,7,1},{5,30,2,7,1},{6,12,2,7,1},{7,48,2,7,1}})
make(2,5,{{0,24,2,7,0},{1,36,2,7,1},{2,37,2,7,1},{3,24,2,7,1},{4,31,2,7,1},{5,30,2,7,1},{6,12,2,7,1},{7,48,2,7,1}})
f=-1
function _update60() f+=1
if (f==30) sfx(0,0)
if (f==180) sfx(1,0)
if (f==270) sfx(2,0)
if (f==330) extcmd("set_title","stop watching")
end
