pico-8 cartridge // http://www.pico-8.com
version 42
__lua__
base={}
function z() cls() reset() for i=0,0x7f do base[i]=@(0x5f00+i) end end
function m(n,f) z() color(9) base[0x25]=9 local ok,e=coresume(cocreate(f)) local s="" for i=0,0x3f do if @(0x5f00+i)!=base[i] then s..=" "..sub(tostr(i,1),5,6).."="..@(0x5f00+i) end end
s..=" |" local k=0 clip() for y=0,127 do for x=0,127 do local p=pget(x-peek2(0x5f28)*0,y) if (p!=0) k+=1 if (k<7) s..=" "..x..","..y..":"..p
end end printh(n..s.." n"..k..(ok and "" or " error")) end
N=nil
m("circ r",function() circ(60,60,N,8) end) m("circfill r",function() circfill(60,60,N,8) end) m("circ -",function() circ(60,60) end) m("circfill nil nil",function() circfill(60,60,N,N) end)
m("line 4",function() line(10,10,N,N,8) end) m("line x1",function() line(10,10) end) m("line x",function() line(10,10) line(N,30) end) m("line n",function() line(5,5,50,50) line(N) end) m("line nn",function() line(5,5,50,50) line(N,N) end)
m("line n3",function() line(5,5,50,50) line(N,N,N) end) m("line n4",function() line(5,5,50,50) line(N,N,N,N) end) m("line 3n",function() line(5,5,50,50) line(60,20,N) end) m("line 0",function() line(5,5,50,50) line() end) m("line 1",function() line(5,5,50,50) line(8) end) m("line 4x",function() line(5,5,9,N) end) m("line 4y",function() line(5,5,N,9) end) m("line 3k",function() line(5,5,50,50) line(60,20,7) end)
m("line nx",function() line(N,5,9,9,8) end)
m("clip3",function() clip(5,6,20) end) m("clip2",function() clip(5,6) end) m("clip1",function() clip(5) end) m("clipn",function() clip(5,6,20,20) clip(N,N,N,N) end) m("clip4",function() clip(5,6,20,N) end) m("clip40",function() clip(N,6,20,30) end) m("clip rst",function() clip(5,6,20,20) clip() end) m("clip rst1",function() clip(5,6,20,20) clip(N) end) m("clip 33",function() clip(5,6,20,20) clip(9,9,9) end)
m("pal4",function() pal(N,3) end) m("pal1",function() pal(5,6) pal(3) end) m("pal2",function() pal(5,6) pal(3,N) end) m("pal n",function() pal(5,6) pal(N) end) m("pal nn",function() pal(5,6) pal(N,N) end) m("pal 3n",function() pal(5,6) pal(3,4,N) end) m("pal n1",function() pal(5,6,1) pal(N,N,1) end) m("pal s",function() pal(5,6) pal("3",4) end)
m("palt1",function() palt(3,true) palt(N) end) m("palt0",function() palt(3,true) palt() end) m("palt nn",function() palt(3,true) palt(N,N) end) m("palt5",function() palt(3,true) palt(5) end) m("palt5n",function() palt(5,true) palt(5,N) end) m("palt nt",function() palt(0,false) palt(N,true) end)
m("print2",function() cursor(20,20) print("a",N) end) m("print2k",function() cursor(20,20) print("a",7) end) m("print3",function() cursor(20,20) print("a",5,N) end) m("print3n",function() cursor(20,20) print("a",N,5) end) m("print6",function() cursor(20,20) print("a",N,N,8) end) m("print6n",function() cursor(20,20) print("a",N,N,N) end)
m("tline7",function() tline(0,0,50,50,1,1,N,N) end) m("sset",function() sset(8,8,N) sset(9,8) sset(10,8,5) spr(17,0,0) end)
m("pset1",function() pset(5) end) m("pset0",function() pset() end) m("psetn",function() pset(N,N,8) end) m("psetn2",function() pset(5,N,8) end)
m("camera1",function() camera(3) end) m("cursor1",function() cursor(4) end) m("cursor0",function() cursor(5,5) cursor() end) m("fillpn",function() fillp(9) fillp(N) end)
m("rect2",function() rect(10,10) end) m("rect3",function() rect(10,10,12) end) m("oval2",function() oval(10,10) end) m("rrectr",function() rrect(10,10,20,20,N) end) m("spr1",function() spr(1,N,N) end)
m("cls",function() cls(N) end) m("color",function() color(N) end) m("tline5",function() tline(0,0,50,50,N,N,.1,.1) end)
printh("finished") extcmd("shutdown")
