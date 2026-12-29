pico-8 cartridge // http://www.pico-8.com
version 42
__lua__

for n=0,15 do for m in all{0,0x81} do for x in all{0,1,50} do reset() poke(0x5600,3,3,3) cls() poke(0x5f5a,n<<4) poke(0x5f58,m) local s="t tb "..n.." "..m.." "..x.." " for t in all{"\t","a\t","a\ta\t","\^s3a\t","\014a\t"} do s..=" "..print(t,x,0) end printh(s) end end end
for fo in all{0,1,3,200} do for o in all{0,0x10,0x30} do for y in all{118,122,123,125} do for t in all{"a","\014a","\014a\n","\014a\015b"} do reset() cls() poke(0x5600,3,3,3,0,fo) poke(0x5f5b,o) pset(0,60,8) cursor(0,y) print(t) local at for q=0,127 do if(pget(0,q)==8)at=q
end printh("t sc "..fo.." "..o.." "..y.." "..#t.." "..tostr(at).." "..@0x5f27) end end end end
for hw in all{0x11,0x35,0x88,0xff} do for t in all{"ab\nc","\014ab\nc","\014a\015b","\^wa\^-wb\nc","\^x5ab","\^y9ab\nc"} do reset() cls() poke(0x5600,3,3,3) poke(0x5600+97*8,7,2,1) poke(0x5f59,hw) local x=print(t,9,9,7) local a,b=9999,0 for q=0,40 do for z=0,60 do if(pget(z,q)>0)a=(a<<1)+z*q b+=1
end end printh("t wh "..hw.." "..x.." "..@0x5f27 .." "..a.." "..b) end end

printh"done" extcmd("set_title","stop watching")
