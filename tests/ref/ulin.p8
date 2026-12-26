pico-8 cartridge // http://www.pico-8.com
version 43
__lua__
for i=0x5600,0x5dff do poke(i,0) end
for g in all{{5,8,6,0,0},{5,8,6,0,1},{5,8,6,0,-2},{5,8,7,2,0},{4,8,9,-1,2},{6,8,3,1,3},{8,8,8,0,-1}} do
 for i=1,5 do poke(0x55ff+i,g[i]) end
 poke(0x5600+97*8,7,5,7,5,1,2,4,8) poke(0x5600+98*8,3,3,3,3,3,3,3,3)
 for s in all{"\^u\14ab","\^u\14\^wab","\^u\14\^tab","\^u\^i\14ab","\14\^uab\15cd","\^uabc","\^#\^u\14ab"} do
  cls() print(s,20,20,7)
  local o=""
  for y=12,44 do local r="" local any for x=14,56 do local p=pget(x,y) any=any or p!=0 r..=p==0 and "." or "#" end if any then o..=" "..y..":"..r end end
  printh("m "..g[1]..","..g[3]..","..g[4]..","..g[5].." "..#s..o)
 end
end
printh("finished")
