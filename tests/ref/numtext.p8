pico-8 cartridge // http://www.pico-8.com
version 42
__lua__
local out=printh
function pr(v) out("P "..tostr(v,1).." "..tostr(v)) end
for b in all({0,1,-1,-2,9,99,999,-1000,12345,32767,-32768}) do
 for i=0,14 do
  pr(b+(i>>16))
  pr(b-(i>>16))
 end
 flip()
end
for i=0,1500 do
 pr((i*43.6901)>>16)
 if i%300==0 then flip() end
end
srand(3)
for i=1,1500 do
 pr(rnd(-1)>>(i%17))
 if i%300==0 then flip() end
end
