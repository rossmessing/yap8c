pico-8 cartridge // http://www.pico-8.com
version 42
__lua__
-- which source pixel each scaled sprite pixel shows, and which pixels a line covers
al="0123456789abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ!?"
function r(a,b) return flr(rnd(b-a+1))+a end
srand(7)
palt(0,false)
-- low then high digit of the source column / row
function sheet(row,shift) for y=0,127 do for x=0,127 do sset(x,y,((row and y or x)>>shift)&15) end end end
q={}
for i=1,150 do
 local c={r(0,90),r(1,38),r(1,127)*(i%3==0 and -1 or 1),r(-40,100),i%4>1}
 if(i%5==0)c[3]=r(1,20)
 if(i%7==0)c[1]=128-c[2]
 q[i]=c
end
for row=0,1 do
 local res={}
 for sh=0,4,4 do
  sheet(row==1,sh)
  for i,c in ipairs(q) do
   cls()
   if row==1 then sspr(0,c[1],8,c[2],0,c[4],8,c[3],false,c[5])
   else sspr(c[1],0,c[2],8,c[4],0,c[3],8,c[5],false) end
   local t=res[i] or {} res[i]=t
   for k=0,127 do t[k]=(t[k] or 0)|(row==1 and pget(3,k) or pget(k,3))<<sh end
  end
 end
 for i,c in ipairs(q) do
  local s="" for k=0,127 do s..=(k>0 and "," or "")..res[i][k] end
  printh("spr"..row.." "..c[1].." "..c[2].." "..c[3].." "..c[4].." "..(c[5] and 1 or 0).." "..s)
 end
end
for i=1,300 do
 local a,b,c,d=r(-60,187),r(-60,187),r(-60,187),r(-60,187)
 cls() line(a,b,c,d,7)
 local s="" for y=0,127 do for x=0,127 do if(pget(x,y)>0)s..=x..","..y.." " end end
 printh("line "..a.." "..b.." "..c.." "..d.." "..s)
end
-- map edges for tline
for i=0,0x1fff do poke(i,0x77) end
for i=0x1000,0x2fff do poke(i,1) end
poke(0x5f36,0)
for v in all{-1,0,31,32,63,64,65} do for u in all{-129,-128,-1,0,127,128,129} do
 cls() tline(5,5,5,5,u,v) printh("tl "..u.." "..v.." "..pget(5,5))
end end
printh("done")
