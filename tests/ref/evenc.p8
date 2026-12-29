pico-8 cartridge // http://www.pico-8.com
version 42
__lua__
-- poke(0x5f36,2): circles of even width
function show(n) local s=n for y=0,127 do local a,b,c=-1,-1,0 for x=0,127 do if pget(x,y)==1 then if(a<0) a=x
b=x c+=1 end end if(c>0) s..=" "..y..":"..a.."-"..b..(c!=b-a+1 and "/"..c or "") end printh(s) end
poke(0x5f36,2)
for f in all{circfill,circ} do
 for r in all{-1.5,-1,-.5,-.4,0,.25,.4999,.5,.75,1,1.5,2.5,3.5,4.5,4.4999,5.99,7.5,9.5,12.5,17.5,23.5,31.5,40.5,60.5,80.5,90.5,200.5} do cls() f(64,64,r,1) show(r) end
 for x in all{60,60.25,60.5,60.75,60.99} do for r in all{2,2.5,2.25,3.5} do cls() f(x,x+3.5,r,1) show("x"..x.." "..r) end end
 for x in all{-.5,-1.5,-1.25,-3} do cls() camera(-20,-20) f(x,x-1,2.5,1) camera() show("n"..x) end
 for x in all{-3.5,-3,-2,130,131,132} do for r in all{2.5,3.5} do cls() f(x,20,r,1) show("e"..x.." "..r) cls() f(20,x,r,1) show("v"..x.." "..r) end end
 cls() f(20,20,nil,1) show"nil" cls() f(20,20,"6.5",1) show"str"
end
srand"3"
cls() ovalfill(20,20,31,31,1) show"oval"
for i=1,6 do cls() circfill(64,64,i*5+rnd(),0x1801) show("i"..i) end
poke(0x5f34,2) for i=1,6 do cls() circfill(64,64,i*5+.5,0x1801) show("i"..i) end cls() circfill(64,64,-.5,0x1801) show"i-" cls() circfill(64,64,.5,0x1801) show"i0"
fillp(0x5a5a) cls() circfill(20,20,5.5,1) show"p" fillp()
function cost(f,...) flip() local s=stat(1) for i=1,100 do f(...) end return ((stat(1)-s)*8192\1) end
for f in all{circfill,circ} do poke(0x5f36,2) for x in all{64,2,-3} do local s="cost "..x for r in all{0,.5,1,1.5,2,2.5,3,3.5,4.5,7,7.5,15,15.5,30,30.5,63.5,90,90.5,100.5} do s..=" "..cost(f,x,64,r,1) end printh(s) end end
for m in all{0,2} do poke(0x5f36,m) local s="cost i"..m for r in all{-2,0,.5,1,5,5.5,9,9.5,20,20.5,60,90} do s..=" "..cost(circfill,64,64,r,0x1801) end printh(s) end
poke(0x5f36,0) for f in all{circfill,circ} do for r in all{2.5,3.99,-.5} do cls() f(64.5,64.99,r,1) show("off"..r) end end
for x in all{64,20,-3,200} do local s="cost j"..x for r in all{0,1,2,3,4,6,7,12,16,30,45,63,64,70,80,120} do s..=" "..cost(circfill,x,64,r,0x1801) end printh(s) end
clip(32,16,64,48) for x in all{64,20} do local s="cost k"..x for r in all{-1,0,1,2,5,9,20,30,60,90} do s..=" "..cost(circfill,x,40,r,0x1801) end printh(s) end
printh("cost l "..cost(rectfill,40,40,50,50,0x1801).." "..cost(rectfill,140,40,150,50,0x1801)) clip()
printh("cost m "..cost(rectfill,40,40,50,50,0x1801).." "..cost(rectfill,0,0,127,127,0x1801).." "..cost(rectfill,0,40,127,50,0x1801).." "..cost(rectfill,40,0,50,127,0x1801).." "..cost(ovalfill,40,40,60,60,0x1801).." "..cost(ovalfill,40,40,50,80,0x1801).." "..cost(ovalfill,-50,-50,180,180,0x1801))
extcmd"shutdown"
