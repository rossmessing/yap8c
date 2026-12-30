pico-8 cartridge // http://www.pico-8.com
version 43
__lua__
-- Fades from and to nothing: a wave stands still until it can be heard. Checked by tools/exact_sound.py
function make(n,v,ns)
 local at=0x3200+n*68
 memset(at,0,68)
 for e in all(ns) do poke2(at+e[1]*2,e[2]|(e[3]&7)<<6|e[4]<<9|e[5]<<12|(e[3]>7 and 0x8000 or 0)) end
 poke(at+64,0,v,0,0)
end

make(10,200,{{0,24,2,1,4}}) make(11,250,{{0,20,5,2,4}}) make(12,200,{{0,24,2,1,5}}) make(1,8,{{0,24,2,1,4},{1,24,2,7,0}}) make(13,200,{{0,24,9,1,0}}) make(14,100,{{0,24,2,2,4},{1,24,2,2,5}})
f=-1
function _update60() f+=1
for i=0,4 do if (f==30+i*130) sfx(10+i,0) end
if (f==680) extcmd("set_title","stop watching")
end
