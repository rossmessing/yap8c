pico-8 cartridge // http://www.pico-8.com
version 42
__lua__
-- lines and shapes reaching far outside the screen: a checksum of the picture for every one
function sum()
 local h=0
 for i=0x6000,0x7ffc,4 do h=(h<<>3)^^$i end
 return tostr(h,1)
end
srand(7)
function r(n) return rnd(2*n)-n+64 end
for k,n in pairs({70,200,1000,8000,30000}) do
 for i=1,40 do
  cls() local a,b,c,d=r(n),r(n),r(i%2==0 and n or 60),r(i%2==0 and n or 60)
  line(a,b,c,d,7)
  printh("l"..n.."."..i.." "..sum().." "..tostr(a,1).." "..tostr(b,1).." "..tostr(c,1).." "..tostr(d,1))
 end
 flip()
 for i=1,12 do
  cls() clip(10,20,90,70) local a,b,c,d=r(n),r(n),r(60),r(60)
  line(a,b,c,d,7) clip()
  printh("c"..n.."."..i.." "..sum().." "..tostr(a,1).." "..tostr(b,1).." "..tostr(c,1).." "..tostr(d,1))
 end
 flip()
 for i=1,12 do
  local a,b,c=r(n),r(n),rnd(n)
  cls() circ(a,b,c,7) local s=sum()
  cls() circfill(a,b,c,7) s..=" "..sum()
  cls() oval(a,b,a+c,b+c/2,7) s..=" "..sum()
  cls() ovalfill(a,b,a+c,b+c/2,7) s..=" "..sum()
  cls() rrectfill(a,b,c,c/2,i,7) s..=" "..sum()
  cls() rrect(a,b,c,c/2,i,7) s..=" "..sum()
  printh("o"..n.."."..i.." "..s.." "..tostr(a,1).." "..tostr(b,1).." "..tostr(c,1))
  flip()
 end
end
