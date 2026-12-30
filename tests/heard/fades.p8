pico-8 cartridge // http://www.pico-8.com
version 43
__lua__
-- What music() fades, and from where. Checked by tools/exact_sound.py
for n=0,2 do
 local at=0x3200+n*68
 for i=0,31 do poke2(at+i*2,(20+n*7)|0<<6|5<<9) end
 poke(at+64,0,16,0,32)
 poke(0x3100+n*4,n,66,66,66)
end
poke(0x3100+12,66,66,66,66)
f=-1
at={
[0]=function() music(0,1000) end, -- from silence
[120]=function() music(1,1000) end, -- while one plays in full
[240]=function() music(2) end,
[300]=function() music(-1,1000) end,
[330]=function() music(0,1000) end, -- half faded out
[450]=function() music(-1,500) end,
[510]=function() music(1,1000) end, -- after a fade to silence
[540]=function() music(2,1000) end, -- half faded in
[660]=function() music(-1) end,
[690]=function() music(0,1000) end, -- after a sudden stop
[810]=function() music(0,1000) end, -- the same again
[930]=function() music(3,1000) end, -- an empty one
[960]=function() music(1,1000) end,
[1080]=function() extcmd("set_title","stop watching") end}
function _update60() f+=1 if (at[f]) at[f]() end
