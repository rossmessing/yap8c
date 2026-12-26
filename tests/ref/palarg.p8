pico-8 cartridge // http://www.pico-8.com
version 42
__lua__
-- which palettes does pal(x) reset?
function dump(a,b) local s="" for i=a,b do s..=sub(tostr(@i,1),5,6) end return s end
function dirty() for i=0,15 do poke(0x5f00+i,(i*7+3)&31) poke(0x5f10+i,(i*5+1)&143) poke(0x5f60+i,i*9+2) end poke(0x5f31,0x34,0x12,1) end
function p(n,...) dirty() local r=pal(...) local s=dump(0x5f00,0x5f0f).." "..dump(0x5f10,0x5f1f).." "..dump(0x5f60,0x5f6f).." "..dump(0x5f30,0x5f33) reset() printh("A "..n.." "..s.." "..tostr(r)) end
p("none") p("nil",nil) p("nilnil",nil,nil) p("nil1",nil,1)
for v in all({0,.5,1,1.5,2,2.9,3,4,5,15,16,-.5,-1,-2,-3,-100,100,32767,-32768}) do p(v,v) end
for v in all({"0","1","2","3","-1","1.5","0x1","0x2"," 1","","z"}) do p("s"..v,v) end
p("v,nil",3,nil) p("v,s",3,"") p("s,s","","") p("s,v","",5) p("1,2,s",1,2,"") p("1,2,1",1,2,"1") p("t,s",{4,5},"") p("t,1",{4,5},1) p("t,s1",{4,5},"1") p("t,3",{4,5},3) p("1,2,2",1,2,2) p("1,2,3",1,2,3) p("1,2,-1",1,2,-1) p("1,2,f",1,2,.9) p("true",true) p("1,true",1,true)
