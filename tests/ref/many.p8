pico-8 cartridge // http://www.pico-8.com
version 42
__lua__
-- how many values fit in one call
for i=0,0x7ff do poke(0x8000+i,65+i%26) end
function e(n,f) local c=cocreate(function() printh(n.." "..tostr(f())) end) local ok,m=coresume(c) if (not ok) printh(n.." error") end
for k in all{10,247,248,249,255,256,257,1000,2047,4000,7990,8000,8191,8192,16000,32767} do
e("chr"..k,function() local s=chr(peek(0x8000,k)) return #s..sub(s,-1) end)
e("pack"..k,function() return #pack(peek(0x8000,k)) end)
e("tbl"..k,function() return #{peek(0x8000,k)} end)
e("ord"..k,function() local s="" for i=1,k\64+1 do s..="0123456789012345678901234567890123456789012345678901234567890123" end return #{ord(s,1,k)} end)
e("poke"..k,function() poke(0x4300,0) poke(0x8000,peek(0x8000,k)) return 1 end)
end
