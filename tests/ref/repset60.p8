pico-8 cartridge // http://www.pico-8.com
version 42
__lua__
-- settings that change while a button is held: {update, delay, rate, ...}
local sets={{},{0,255,0,20,0,0},{0,0,0,5,255,0},{0,0,0,20,5,2},{0,0,0,32,0,10},{0,0,0,32,255,0},{0,5,2,8,0,9},{0,5,20,12,0,2},{0,5,20,12,255,2},{1,5,2},{0,255,0,1,5,2},{0,40,3,10,5,3},{0,5,3,10,40,3},{0,5,3,17,1,1},{0,255,7,30,3,0},{0,0,0,5,255,0,10,0,0},{0,0,0,13,255,0,17,0,0},{0,0,0,20,255,0,34,0,0},{0,5,9,7,5,2},{0,255,0,20,0,0}}
local n,was,s,f=1,false,"",0
function step()
 local d=btn(5)
 if d and not was then f=0 s="" end
 local e,early=sets[n] or {},""
 -- once before btnp() is asked, so that a change in the same update shows, and once at the end
 if(d) for i=1,#e,3 do if(e[i]==f and f>0) poke(0x5f5c,e[i+1],e[i+2]) end
 if btnp(5) and f<(n==20 and 300 or 100) then s..=" "..f end
 if was and not d then
  printh("r "..n.." "..s) n+=1 poke(0x5f5c,0,0)
  if(sets[n] and sets[n][1]==0) poke(0x5f5c,sets[n][2],sets[n][3])
  if not sets[n] then printh("done") extcmd("set_title","stop watching") end
 end
 was=d f+=1
end
function _update60() step() end function _draw() cls() end
