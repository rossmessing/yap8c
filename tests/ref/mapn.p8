pico-8 cartridge // http://www.pico-8.com
version 42
__lua__
-- map() with sizes left out, nil, zero or negative
for i=0,63 do sset(8+i%8,i\8,7) end
for i=0x1000,0x2fff do poke(i,1) end
local function see(n,...)
 cls() local c=stat(1) map(...) c=stat(1)-c
 local a,b=0,0
 for i=0,127 do if pget(i,0)>0 or pget(i,127)>0 then a+=1 end if pget(0,i)>0 or pget(127,i)>0 then b+=1 end end
 printh("m "..n.." "..a.." "..b.." "..pget(0,0)..pget(127,127).." "..c)
end
for m in all{0x20,0x80,0xc0} do
 poke(0x5f56,m) if m>=0x80 then memset(0x8000,1,0x7fff) end
 local y=m==0x20 and -400 or -200
 see("none "..m) see("two "..m,0,0) see("four "..m,0,0,0,y)
 see("w "..m,0,0,0,y,3) see("wnil "..m,0,0,0,y,3,nil) see("nilh "..m,0,0,0,0,nil,3) see("nilnil "..m,0,0,0,y,nil,nil)
 see("w0 "..m,0,0,0,0,0) see("h0 "..m,0,0,0,0,3,0) see("neg "..m,0,0,0,0,-1,3) see("negh "..m,0,0,0,0,3,-1)
 see("lay "..m,0,0,0,y,nil,nil,1) see("str "..m,0,0,0,0,"4","5") see("w1 "..m,0,0,0,y,1) see("off "..m,20,40,0,-150) see("offw "..m,20,40,0,-150,5)
 flip()
end
poke(0x5f56,0x20) memset(0x2000,0,0x1000) memset(0x1000,0,0x1000)
see("empty") see("empty32",0,0,0,0,128,32) see("empty64",0,0,0,0,128,64) see("small",0,0,0,0,16,16)
printh("finished") extcmd("shutdown")
