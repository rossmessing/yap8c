pico-8 cartridge // http://www.pico-8.com
version 42
__lua__
-- what print() costs when it moves the screen up
function m(n,f) flip() cls() local a=stat(1) f() local b=stat(1) printh(n.." "..tostr((b-a)*8192)) end
for y in all{122,123,124,125,126,127,128,129,130,134,140,150,160,200,250,255,300,1000} do
m("y"..y,function() cursor(0,y) print("") end)
end
for i,s in pairs{"\n","\n\n","\n\n\n","\^t","\^ta","\n\^ta","a\na\na\na"} do
m("s"..i,function() cursor(0,116) print(s) end)
m("t"..i,function() cursor(0,122) print(s) end)
end
for y in all{100,122,140,200} do
camera(0,20) m("cam"..y,function() cursor(0,y) print("a") end)
camera(0,-20) m("can"..y,function() cursor(0,y) print("a") end) camera()
end
poke(0x5f36,0x40) m("off",function() cursor(0,122) print("a") end) poke(0x5f36,0)
poke(0x5f55,0x80) m("up",function() cursor(0,122) print("a") end) poke(0x5f55,0x60)
clip(0,0,10,10) m("clip",function() cursor(0,122) print("a") end) clip()
m("col",function() cursor(0,122) color(8) print("abcdefghijkl\nabc",9) end)
printh"done"

