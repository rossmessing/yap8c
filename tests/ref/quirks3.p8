pico-8 cartridge // http://www.pico-8.com
version 42
__lua__
function p(n,...) local t=pack(...) local s=n for i=1,t.n do s..=" "..tostr(t[i],type(t[i])=="number") end printh(s) end
function e(n,f) local c=cocreate(function() p(n,f()) end) local ok,m=coresume(c) if (not ok) printh(n.." error "..tostr(m)) end
i=0 for y in all{0x8000,-32767,-1,0,1,32767,0x7fff.ffff,0x8000.0001} do for x in all{0x8000,-32767,-1,0,1,32767,0x7fff.ffff} do printh("at "..tostr(x,1).." "..tostr(y,1).." "..tostr(atan2(x,y),1)) end end
s="hello" p("ord",ord("a",nil)) p("ord1",ord()) p("ord2",ord(nil)) p("ord3",ord(5)) p("ord4",ord("abc","2")) p("ord5",ord("abc",2,"2")) p("ord6",ord("abc",true)) p("ord7",ord({}))  p("ord8",ord("")) p("ord9",ord("abc",9)) p("ord10",ord("abc",0,2)) p("ord11",ord("abc",2.9))
for f=0,7 do p("tn"..f,tonum("0.5",f),tonum("5",f),tonum("ff",f),tonum("zz",f),tonum("-1",f),tonum("0x10",f),tonum("100000",f),tonum("",f),tonum("1.5x",f)) end
p("tnx",tonum(),tonum(nil),tonum({}),tonum("0x"),tonum("0b"),tonum("0b2"),tonum("0x1g"),tonum("1 2"),tonum("--1"),tonum("- 1"),tonum(" 5"),tonum("1e"),tonum("1e2"),tonum("inf"),tonum("nan"),tonum("0x1p4"),tonum("32768"),tonum("-32768.5"),tonum("1.99999999"),tonum("0x12345.6789a"),tonum("0b11111111111111111"),tonum("\n5"),tonum(3,1),tonum("5",nil),tonum(".")) 
p("idx",s[1.5],s[1.99],s[-1.5],s["1"],s["x"],s[true],s[0.5],s["-1"],s.foo)
p("sub",sub(s,2,"3"),sub(s,"2"),sub(s,2,false),sub(s,true),sub(s),sub(s,nil,2),sub(s,2,{}),sub(s,2,"x"),sub(123,2),sub(s,2,0),sub(s,-9,2),sub(s,-9,-9)) e("sub0",function() return sub() end) e("subn",function() return sub(nil,1) end) e("subt",function() return sub({},1) end)
q={1,2,3} for i in all{0,1,3,4,5,-1,1.5,"2"} do e("add"..tostr(i),function() local q={1,2,3} local r=add(q,9,i) return r,unpack(q) end) end
e("addx",function() return add(5,1) end) e("adds",function() return add("x",1) end) e("addn",function() return add({}) end) e("addnil",function() local q={1} return add(q,nil),#q end)
for i in all{0,1,3,4,-1,1.5,"2",true} do e("deli"..tostr(i),function() local q={1,2,3} return deli(q,i),unpack(q) end) end e("delix",function() return deli(nil),deli(5) end)
e("spl",function() return split() end) e("spl2",function() return split({}) end) e("spl3",function() return split(true) end) e("spl4",function() return #split("abc",0) end) e("spl5",function() return unpack(split("a||b","||")) end) e("spl6",function() return unpack(split("abc",-1)) end) e("spl7",function() return unpack(split("1a2","a",true)) end) e("spl8",function() return unpack(split("a,b",nil)) end) e("spl9",function() return unpack(split("a1b","1")) end)
srand(1) p("rndc",rnd({})) p("rndc2",rnd(-1)) srand(1) p("rndc3",rnd(-1),rnd("x"),rnd(nil),rnd(true))
q={1,nil,3} srand(3) p("rndh",rnd(q),rnd(q),rnd(q)) p("rndd",rnd({a=1}))
p("cnt",count({}),count({1,nil,3})) e("cntn",function() return count(nil) end) e("cnt5",function() return count(5) end)
p("chr",chr(-1)==chr(255),chr(256)==chr(0),chr("65"),chr(65.9),#chr(nil),chr(true)==chr(0)) e("chr0",function() return chr() end)
p("tos",tostr("x",true),tostr(nil,1),tostr(true,1),tostr(function() end)=="[function]",tostr(cocreate(p)),tostr(-32768),tostr(-1,2),tostr(0.00002),tostr(0.99999),tostr(-0.00001),tostr(1.0001),tostr(5,true),tostr(5,"x"),tostr(5,false))
p("fl",flr(),ceil(),abs(),sqrt(),sin(),cos(),sgn(),max(),mid(),flr(nil),abs"x",flr"x")
for v in all{"\*3\-f","\*3\|fa","a\*3\bb","\*2\fcab","\*3\^wab","\*2\*3ab","\*3\tb","\*4\+iia","\*2\0a","\*a.","\*z.","\*g."} do cls() local x,y=print(v,10,10) printh("rep "..x.." "..tostr(y)) end
p("mt",memset(0,0,0),memcpy(0,0,0),poke(0,1),poke2(0,1),peek(0,-1),peek(0,0)) p("poken",poke(0x4300),@0x4300)
