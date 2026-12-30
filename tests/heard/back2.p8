pico-8 cartridge // http://www.pico-8.com
version 43
__lua__
-- An instrument after a plain note whose wave has its number. Checked by tools/exact_sound.py
function make(n,v,ns)
 local at=0x3200+n*68
 memset(at,0,68)
 for e in all(ns) do poke2(at+e[1]*2,e[2]|(e[3]&7)<<6|e[4]<<9|e[5]<<12|(e[3]>7 and 0x8000 or 0)) end
 poke(at+64,0,v,0,0)
end

make(1,8,{{0,24,2,7,0},{1,24,2,2,0},{2,24,2,7,0},{3,24,2,2,0},{4,24,2,7,0}})
local I,P=9,1
function h(n,...) local t={} for i,v in ipairs{...} do t[i]={i-1,v[1],v[2],v[3] or 7,v[4] or 0} end make(n,24,t) end
h(10,{48,I},{48,P,0},{48,I})          -- in time, silent plain
h(11,{48,I},{48,P,5},{48,I})          -- in time, plain
h(12,{48,I},{48,I},{48,P,5},{48,I})   -- run out
h(13,{48,I},{50,P,5},{50,I})          -- other key, same as plain
h(14,{48,I},{50,P,5},{48,I})          -- other key than plain
h(15,{48,I},{48,I},{50,P,5},{50,I})   -- run out, other
h(16,{48,I},{48,P,5},{48,I,7,3})
h(17,{48,I},{50,P,5},{48,I,7,3})
h(18,{48,I},{48,P,5},{48,I,7,1})
h(19,{50,P,5},{50,I})  -- the first, after a sound with the same
h(20,{48,I},{50,I},{50,P,5},{50,I})

f=-1
function _update60() f+=1
local k=(f-30)/75 if k==flr(k) and k>=0 and k<11 then sfx(10+k,0) end
if (f==870) extcmd("set_title","stop watching")
end
