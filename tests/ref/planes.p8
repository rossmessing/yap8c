pico-8 cartridge // http://www.pico-8.com
version 42
__lua__

function rows(y0,y1,x1) local s="" for y=y0,y1 do for x=0,x1 do s..=sub(tostr(pget(x,y),1),6,6) end s..="|" end return s end
function memrow(a,n) local s="" for i=a,a+n-1 do s..=sub(tostr(@i,1),5,6) end return s end

for m in all{0xff,0x01,0x10,0x11,0x21,0x37,0xf1,0xfe,0x0f,0xf0} do
for i,t in ipairs{"i","\#ci","\014a","\^ii","\^ui","\^o8ffi","\^:ff00000000000000","\#c\014a","\^o!ffi"} do
reset() poke(0x5600,3,3,3) poke(0x5600+97*8,7,2,1) rectfill(0,0,20,9,5) poke(0x5f5e,m) print(t,1,1,7) poke(0x5f5e,0xff) printh("t pl "..tostr(m,1).." "..i.." "..rows(0,7,8)) end end
printh"done" extcmd("set_title","stop watching")
