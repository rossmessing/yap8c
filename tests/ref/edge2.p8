pico-8 cartridge // http://www.pico-8.com
version 42
__lua__
-- how much of a source outside the sheet is drawn, and what in
for i=0,0x1fff do poke(i,0x65+i%7*16) end
function show(n,f)
 cls(1) palt(0,false) f() local s,o="" for y=0,127 do for x=0,127 do local p=pget(x,y) p=p==1 and "." or p==0 and "0" or "#" if (p!=o) s..=" "..p..x..","..y o=p end if (#s>300) break
 end
 printh(n..s)
end
for c in all{{0,0,128,128},{0,0,129,128},{0,0,128,129},{0,0,130,130},{0,0,200,20},{-1,0,129,128},{-1,0,128,128},{-1,0,130,128},{-1,0,20,20},{-3,-3,20,20},{120,5,20,20},{5,120,20,20},{-20,0,10,10},{-9,3,150,10},{3,-9,10,150},{128,0,9,9},{0,0,256,10},{-300,0,310,10},{0,0,1000,10},{0,0,136,136},{4,0,128,10},{120,0,128,10},{120,0,129,10},{0,120,10,129}} do
 show("w"..c[1]..","..c[2]..","..c[3]..","..c[4],function() sspr(c[1],c[2],c[3],c[4],10,10,30,20) end)
 show("f"..c[1]..","..c[2]..","..c[3]..","..c[4],function() sspr(c[1],c[2],c[3],c[4],10,10,30,20,true,true) end)
end
for f=0,3 do for a in all{{15,2,1},{14,3,1.5},{240,1,2},{255,2,2},{15,1.3,1.6},{0,17,1},{0,16,17}} do show("spr"..f..a[1],function() spr(a[1],10,10,a[2],a[3],f%2==1,f>1) end) end end
