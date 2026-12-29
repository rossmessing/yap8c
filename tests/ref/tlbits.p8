pico-8 cartridge // http://www.pico-8.com
version 42
__lua__

function prep() for j=0,31 do for i=0,127 do mset(i,j,(i+j*16)%255+1) end end for i=0,8191 do poke(i,i*7\3) end cls() end
for n in all{0,1,3,7,8,12,13,14,15,16,17,18,20,24,28,29,32,33,40,-1,-13,13.5,"16"} do reset() prep() local r0=tline() local r=tline(n) local r1=tline(13) tline(n)
local k=1<<(n&31) local s="t b "..tostr(n).." "..tostr(r0).." "..tostr(r).." "..tostr(r1)
for u in all{0x.0001,0x.0010,0x.0100,0x.1,1,5,100,1000,-1,-0x.1} do s..=" " for x=0,12 do tline(x,0,x,0,u*x,u*3,0,0) s..=sub(tostr(pget(x,0),1),6,6) end end printh(s)
s="t d "..tostr(n) cls() tline(0,3,20,3,0,0) for x=0,20 do s..=sub(tostr(pget(x,3),1),6,6) end cls() tline(0,3,20,3,1,2,.125,.0625) for x=0,20 do s..=sub(tostr(pget(x,3),1),6,6) end
cls() poke(0x5f38,4,2,3,1) tline(0,3,20,3,1,2,.5,.25) for x=0,20 do s..=sub(tostr(pget(x,3),1),6,6) end printh(s) end
tline(9) reset() printh("t reset "..tline()) tline(9) flip() printh("t flip "..tline()) tline(9) poke(0x5f38,0,0,0,0) printh("t after "..tline())

printh"done" extcmd("set_title","stop watching")
