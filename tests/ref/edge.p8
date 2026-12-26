pico-8 cartridge // http://www.pico-8.com
version 42
__lua__
-- stretched sprites whose source lies partly outside the sheet
-- a column or row number is coded in the pixels, so output shows which source pixel was used
function show(n,...)
 cls() memset(0,0,0x2000)
 local a={...}
 local s=n
 for pass=0,1 do
  for y=0,127 do for x=0,127 do sset(x,y,pass==0 and x%16 or x\16) end end
  cls() palt(0,false) rectfill(0,0,127,127,0) sspr(unpack(a))
  s..=" " for i=0,45 do s..=sub(tostr(pget(i,20),1),6,6) end
 end
 for pass=0,1 do
  for y=0,127 do for x=0,127 do sset(x,y,pass==0 and y%16 or y\16) end end
  cls() sspr(unpack(a))
  s..=" " for i=0,45 do s..=sub(tostr(pget(20,i),1),6,6) end
 end
 printh(s)
end
k=0
for f=0,3 do local fx,fy=f%2==1,f>1
 for c in all{{100,14,29,5,4,4,27,38},{100,100,40,40,4,4,38,38},{120,120,16,16,4,4,40,33},{-5,-7,20,20,4,4,31,37},{-5,-7,20,20,4,4,20,20},{110,110,20,20,4,4,20,20},{110,110,30,30,4,4,17,21},{-9,-9,150,150,0,0,40,40},{126,126,4,4,1,1,41,41},{-3,-2,5,5,2,2,43,44},{100,14,29,5,40,40,-27,-38},{-5,-7,20,20,44,44,-31,-37},{120,120,16,16,-9,-11,60,50},{-6,-8,17,19,-9,-11,60,50}} do
  k+=1 show(k,c[1],c[2],c[3],c[4],c[5],c[6],c[7],c[8],fx,fy)
  if (k%4==0) flip()
 end
end
