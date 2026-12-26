pico-8 cartridge // http://www.pico-8.com
version 42
__lua__
-- how held buttons repeat
local sets={{0,0},{5,2},{255,0},{1,1},{0,10},{30,0},{254,3},{20,255}}
local n,was,s,f=1,false,"",0
function step()
 local d,p=btn(5),btnp(5)
 if d and not was then f=0 s="" end
 if p and f<120 then s..=" "..f end
 if btnp()&32>0!=p and f<120 then s..="!" end
 if was and not d then
  printh("r "..n.." "..s) n+=1
  if not sets[n] then printh("finished") extcmd("shutdown") n=1 sets={} step=function() end return end
  poke(0x5f5c,sets[n][1],sets[n][2])
 end
 was=d f+=1
end
function _update60() step() end function _draw() cls() end
