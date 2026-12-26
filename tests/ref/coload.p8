pico-8 cartridge // http://www.pico-8.com
version 42
__lua__
local a={} for i=1,33000 do a[i]=i&7 end
printh("z len "..tostr(#a,true)) local n=0 for x in all(a) do n+=0x.0001 if n>1 then break end end printh("z all "..tostr(n,true))
printh("z cmp "..tostr("a"<"B").." "..tostr("\x99"<"z").." "..tostr("ab"<"abc").." "..tostr("a\0b"<"a\0c").." "..tostr("B"<"a"))
printh("z num "..tostr(tonum("4294967295",2),1).." "..tostr(tonum("-5",2),1).." "..tostr(tonum("99999999999",2),1))
printh("z rot "..tostr(rotl(0x1234.5678,0),1).." "..tostr(rotl(0x1234.5678,32),1).." "..tostr(rotr(0x1234.5678,0),1).." "..tostr(rotr(0x1234.5678,33),1))
printh("z cd "..tostr(cartdata("yap8c_probe_a"))) dset(0,5) printh("z d "..dget(0))
printh("z ord "..tostr(ord("a",1,0)).." "..tostr(ord("a",1,-3)))
printh("z sel "..tostr(pcall))
printh("finished") extcmd("shutdown")
