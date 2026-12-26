pico-8 cartridge // http://www.pico-8.com
version 42
__lua__
function p(n,...) local t=pack(...) local s=n for i=1,t.n do s..=" "..tostr(t[i]) end printh(s) end
p("lit",tostr(1.0001,1),tostr(2.0001,1),tostr(1.0002,1),tostr(1.00015,1),tostr(0.0001,1),tostr(tonum"1.0001",1),tostr(3.14159,1),tostr(-1.0001,1))
for i=0,24 do p("f"..i,0+(i>>16),1+(i>>16),100+(i>>16),-(i>>16),0.5+(i>>16)) end
poke(0x4300,7,8,9,10) p("poke",poke(0x4300,5)) p("poke2",poke(0x4301,1,2,3)) p("poke3",poke2(0x4300,77)) p("poke4",poke4(0x4300,1.5)) p("poke5",poke4(0x4300,2)) p("poke6",poke(0x4300)) p("poke7",@0x4300,@0x4301)
p("mem",memset(0x4300,1,2)) p("mc",memcpy(0x4300,0,1)) p("sset",sset(1,1,1)) p("mset",mset(1,1,1)) p("fset",fset(1,1)) p("dset",cartdata("yap8c_q"),dset(0,1)) p("pset",pset(1,1,1)) p("sfx",music(-1),srand(1),spr(1,1,1),map(),cls(),rectfill(0,0,1,1),line(1,1,2,2),reload(0,0,0))
for v in all{"abc\0","\0","a\nb\0","","\n","a\n","\-ca","\|fa","a\|f","\^ha\n\^gb","\^j33","\^w","\^wa\^-wb","\^ta\nb","\+ff","ab\r","a\tb\0","\^x9a","\^y9a","\^ta"} do cls() p("pr",print(v,10,20)) cursor(5,5) p("  c",print(v),@0x5f26,@0x5f27) end
for i=0x8000,0x8003 do poke(i,i&255+1) end poke4(-4,1.5) p("hi",@0x8001,%0x8001,$0x8000,$-4,@-1,peek(0x8002),@0xffff.8)
