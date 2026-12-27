pico-8 cartridge // http://www.pico-8.com
version 42
__lua__
-- hold any direction. frames flipped inside _update and _draw don't count towards btnp's repeats,
-- and btnp keeps its answer during them. pico-8 0.2.7 prints the same.
n,s=0,""
function wait(k)
 for i=1,3 do
  if n==k then flip() if(btnp()>0) s..="+" end
 end
end
function _update()
 if btn()>0 and n<30 then
  n+=1
  if(btnp()>0) s..=" "..n
  wait(1) wait(5)
  if n==30 then printh("held"..s) extcmd("set_title","stop watching") end
 end
end
function _draw() cls(n%16) wait(9) wait(17) end
