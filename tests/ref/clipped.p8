pico-8 cartridge // http://www.pico-8.com
version 42
__lua__

function pat(x,q) return 1+(q%11+x\32)%15 end
for c in all{"0,0,128,128","0,16,128,112","0,0,128,100","20,0,108,128","20,30,60,70"} do for m in all{"cursor(0,123) print'a'","cursor(0,122) print'a'","cursor(0,124) print'\n'","cursor(0,140) print'a\0'"} do reset()
for q=0,127 do for x=0,127 do pset(x,q,pat(x,q)) end end clip(unpack(split(c))) if(m[8]=="0" and m[11]=="3") cursor(0,123) print"a"
if(m[11]=="2") cursor(0,122) print"a"
if(m[11]=="4") cursor(0,124) print"\n"
if(m[11]=="0") cursor(0,140) print"a\0"
local g=pget(0,0).." "..pget(127,127).." "..pget(30,40) clip() local s="t s "..c.." "..m[11].." "..g.." "..@0x5f27 .." |"
for x in all{8,40,72,110} do local l="" for q=0,127 do local v=pget(x,q) local from="?" for k=0,30 do if v==pat(x,q+k) then from=k break end end if v==0 then from="z" end if from!=l then s..=" "..q..":"..from l=from end end s..=" |" end printh(s) end end
for c in all{"0,0,128,128","0,16,128,112","20,30,60,70","0,0,128,100"} do reset() cls(5) clip(unpack(split(c))) printh("t pg "..c.." "..pget(0,0).." "..pget(127,127).." "..pget(30,40).." "..pget(30,99).." "..pget(30,100)) end

for f in all{0,16} do for c in all{"0,16,128,112","20,30,60,70"} do reset() cls(5) poke(0x5f36,f) poke(0x5f59,1,2,3) camera(3,5) clip(unpack(split(c))) local s="t pc "..f.." "..c for p in all{"3,5","3,20","3,21","22,40","23,40","82,40","83,40","30,104","30,105","-1,-1","200,3"} do s..=" "..tostr(pget(unpack(split(p)))) end printh(s) end end
printh"done" extcmd("set_title","stop watching")
