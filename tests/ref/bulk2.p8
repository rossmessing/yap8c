pico-8 cartridge // http://www.pico-8.com
version 43
__lua__
function cost(n,f)
 flip()
 local a=stat(1) f() local b=stat(1)
 printh("k "..n.." "..flr((b-a)*1000+.5))
 flip() flip() flip()
end
for s in all{16,1024,4096,8192,0x4300} do cost("cstore "..s,function() cstore(0,0,s) end) end
cost("cstore()",function() cstore() end)
function see(n) printh("m "..n.." "..tostr(@0x8000,1).." "..tostr(@0x8001,1).." "..tostr(@0x9000,1).." "..tostr(@0xffff,1).." "..tostr(@0x4300,1)) end
for l in all{0xffff,0x8000,0x8001,-2,0x7fff,0,.5,1.5} do
 for a=0x8000,0x8fff do poke(a,1) end poke(0x9000,1) poke(0xffff,1) poke(0x4300,1)
 memset(0x8000,5,l) see("memset "..l)
 poke(0,9) poke(1,9)
 for a=0x8000,0x8001 do poke(a,1) end poke(0x9000,1) poke(0xffff,1) poke(0x4300,1)
 memcpy(0x8000,0,l) see("memcpy "..l)
 for a=0x8000,0x8001 do poke(a,1) end poke(0x9000,1) poke(0xffff,1) poke(0x4300,1)
 printh("m r "..tostr(reload(0x8000,0,l))) see("reload "..l)
end
printh("m "..tostr(reload()).." "..tostr(cstore()).." "..tostr(reload(0,0,16)).." "..tostr(memset(0x8000,0,1)).." "..tostr(memcpy(0x8000,0,1)))
for i=1,8 do local s=peek(0x8000,3) end
cost("peek -1",function() peek(0x8000,-1) end)
printh("m "..tostr(peek(0x8000,-1)).." "..#{peek(0x8000,0)}.." "..#{peek(0x8000,-3)})
printh("finished")
__gfx__
12345678
