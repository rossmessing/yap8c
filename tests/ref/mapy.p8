pico-8 cartridge // http://www.pico-8.com
version 42
__lua__
-- map() with default and partly visible sizes
function rows(...)
 cls() map(...)
 local s=""
 for y=0,127 do local n=0 for x=0,127,8 do if pget(x,y)>0 then n+=1 end end s..=sub("0123456789abcdefg",n+1,n+1) end
 return s
end
for i=0,63 do sset(8+i%8,i\8,7) end
for i=0x2000,0x2fff do poke(i,1) end
local k=0
for y in all{0,-1,-7,-8,-127,-128,-129,-130,-135,-136,-255,-256,-257,-383,-384,-385,-400,127,120,119,1,0.5,-0.5,-128.5,-129.5} do
 printh("a "..y.." "..rows(112,0,0,y))
 printh("b "..y.." "..rows(112,0,0,y,16,32))
 printh("c "..y.." "..rows(0,0,0,y))
 printh("d "..y.." "..rows(112,20,0,y))
 printh("e "..y.." "..rows(112,0,0,y,16))
 flip()
end
for i=0x1000,0x1fff do poke(i,1) end
for y in all{0,-129,-200,-256,-300,-400} do
 printh("f "..y.." "..rows(112,0,0,y))
 printh("g "..y.." "..rows(112,20,0,y))
 printh("h "..y.." "..rows(112,33,0,y))
 printh("i "..y.." "..rows(120,0,0,y))
 flip()
end
printh("finished") extcmd("shutdown")
