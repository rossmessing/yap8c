pico-8 cartridge // http://www.pico-8.com
version 42
__lua__
-- left edge of every row, for every size
al="0123456789abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ!?"
function edge(w,h,o)
 local s=""
 for y=0,h-1 do local x=0 while x<w and pget(x+o,y+o)==0 do x+=1 end s..=al[x+1] or "~" end
 return s
end
function out(n,w,h) printh(n.." "..w.." "..h.." "..edge(w,h,2)) rectfill(0,0,w+3,h+3,0) end
cls()
for w=1,34 do for h=1,34 do
 ovalfill(2,2,w+1,h+1,7) out("ovalfill",w,h)
 if(w%3==0)oval(2,2,w+1,h+1,7) out("oval",w,h)
end end
for i=1,30 do local w,h=i*4,flr(120/i)+1 ovalfill(2,2,w+1,h+1,7) out("ovalfill",w,h) oval(2,2,w+1,h+1,7) out("oval",w,h) end
for r=1,60 do rrectfill(2,2,120,120,r,7) out("rrectfill"..r,120,120) rrect(2,2,120,120,r,7) out("rrect"..r,120,120) end
for r=1,8 do rrectfill(2,2,9,20,r,7) out("rrectfill"..r,9,20) end
printh("done")
