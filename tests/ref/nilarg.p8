pico-8 cartridge // http://www.pico-8.com
version 42
__lua__
for i=0,0x1fff do poke(i,i*37%256) end for i=0x2000,0x2fff do poke(i,i%64) end for i=0,255 do fset(i,i%16) end
function h() local a=0 for i=0x6000,0x7fff,2 do a=(a<<>3)^^%i end return tostr(a,1) end
function s() local a=0 for i=0x5f00,0x5f3f do a=(a<<>3)^^@i end return tostr(a,1) end
function m(n,f) cls() reset() color(9) local c=cocreate(f) local ok,e=coresume(c) printh(n.." "..h().." "..s()..(ok and "" or " error")) reset() clip() camera() end
N=nil
m("circ r",function() circ(60,60,N,8) end) m("circ r0",function() circ(60,60) end)
m("circfill r",function() circfill(60,60,N,8) end) m("circ x",function() circ(N,60,5,8) end)
m("rect 2",function() rect(10,10,N,N,8) end) m("rectfill 2",function() rectfill(10,10,N,50,8) end) m("rectfill few",function() rectfill(10,10) end)
m("line 4",function() line(10,10,N,N,8) end) m("line x",function() line(10,10) line(N,30) end) m("line n",function() line(5,5,50,50) line(N) line(60,20) end) m("line nn",function() line(5,5,50,50) line(N,N) line(60,20) end)
m("line n3",function() line(5,5,50,50) line(N,N,N) line(60,20) end) m("line 3",function() line(5,5,50,50) line(60,20,8) end) m("line 3n",function() line(5,5,50,50) line(60,20,N) end)
m("oval",function() oval(10,10,N,50,8) end)
m("spr w",function() spr(1,10,10,N,N) end) m("spr w1",function() spr(1,10,10,2,N) end) m("spr w2",function() spr(1,10,10,N,2) end) m("spr x",function() spr(1,N,10) end) m("spr n",function() spr(N,10,10) end) m("spr xy",function() spr(1) end) m("spr f",function() spr(1,10,10,1,1,N,true) end)
m("spr 2",function() spr(1,10,10,2) end)
m("sspr dw",function() sspr(8,8,16,16,10,10,N,N) end) m("sspr dw1",function() sspr(8,8,16,16,10,10,32,N) end) m("sspr dw2",function() sspr(8,8,16,16,10,10,32) end) m("sspr dx",function() sspr(8,8,16,16,N,10) end) m("sspr dx0",function() sspr(8,8,16,16) end) m("sspr dh",function() sspr(8,8,16,16,10,10,N,40) end)
m("map",function() map(N,N,N,N,N,N) end) m("map0",function() map() end) m("map2",function() map(1,1) end) m("map4",function() map(1,1,8,8) end) m("map5",function() map(1,1,8,8,3) end) m("map6",function() map(1,1,8,8,3,N) end) m("map w",function() map(1,1,8,8,N,3) end) m("map l",function() map(1,1,8,8,5,5,N) end) m("map l2",function() map(1,1,8,8,5,5,2) end)
m("camera",function() camera(5,6) camera(N) end) m("camera2",function() camera(5,6) camera(N,3) end) m("camera3",function() camera(5,6) camera(3) end)
m("clip",function() clip(5,6,20,20) clip(N) end) m("clip4",function() clip(5,6,20,N) end) m("clip3",function() clip(5,6,20) end) m("clipn",function() clip(5,6,20,20) clip(N,N,N,N) end)
m("pal",function() pal(1,2) pal(N) end) m("pal2",function() pal(3,N) end) m("pal3",function() pal(3,4,N) end) m("pal4",function() pal(N,3) end) m("pal1",function() pal(3) end)
m("palt",function() palt(3,true) palt(N) end) m("palt2",function() palt(3,true) palt(3,N) end) m("palt1",function() palt(0) end) m("palt n",function() palt(N,true) end)
m("fillp",function() fillp(0x5a5a) fillp(N) end) m("fillp0",function() fillp(0x5a5a) fillp() end)
m("cursor",function() cursor(5,6) cursor(N) end) m("cursor2",function() cursor(5,6) cursor(N,3) end) m("cursor1",function() cursor(5,6) cursor(7) end)
m("print1",function() print(N) end) m("print2",function() print("a",N) end) m("print3",function() print("a",5,N) end) m("print4",function() print("a",20) end) m("print5",function() cursor(20,20) print("a",30) print("b") end) m("print6",function() cursor(20,20) print("a",N,N,8) print("b") end) m("print0",function() print() end) m("print7",function() cursor(20,20) print("a",30,40) print("b") end)
m("tline",function() tline(0,0,50,50,N,N) end) m("tline7",function() tline(0,0,50,50,1,1,N,N) end) m("tline8",function() tline(0,0,50,50,1,1,.2) end) m("tline9",function() tline(0,0,50,50,1,1,.2,N) end) m("tline10",function() tline(0,0,50,50,1,1,.2,.1,N) end)
m("sset",function() sset(8,8,N) spr(17,0,0) end) m("sset0",function() sset(9,9) spr(17,0,0) end) m("mset",function() mset(1,1) map(0,0,0,0,4,4) end) m("cls",function() cls("3") end) m("cls c",function() cursor(9,9) cls(2) print("a") end)
m("rrect",function() rrect(10,10,20,20,N,8) end) m("rrect n",function() rrect(10,10,N,20,3,8) end) m("rrect f",function() rrect(10,10,20,20) end)
m("pset",function() pset(5) pset() end) m("ovalfill",function() ovalfill(5,5) end)
printh("mget "..tostr(mget(N,1)).." "..tostr(mget()).." "..tostr(sget(N,1)).." "..tostr(sget(8)).." "..tostr(pget(N)).." "..tostr(fget(3)).." "..tostr(fget(N)).." "..tostr(fget(3,N)).." "..tostr(fget()))
fset(3,N,true) printh(fget(3)) fset(3,1) printh(fget(3)) fset(3,N) printh(fget(3)) fset(4,1,N) printh(fget(4))
printh(tostr(peek(N)).." "..tostr(peek(0x2003,N)).." "..#pack(peek(0x2003,0)).." "..tostr(%N).." "..tostr(mid(1,N,3)).." "..tostr(min(N,3)).." "..tostr(max(2)).." "..tostr(max(N)).." "..tostr(min(-3)))
printh(tostr(flr(nil)).." "..tostr(ceil(N)).." "..tostr(abs(N)).." "..tostr(sgn(N)).." "..tostr(sqrt(N)).." "..tostr(sin(N)).." "..tostr(cos(N)).." "..tostr(atan2(N,1)).." "..tostr(atan2(1)).." "..tostr(rnd(N)<1).." "..tostr(shl(N,1)).." "..tostr(band(1)).." "..tostr(bnot(N)).." "..tostr(rotl(1,N)))
printh("finished") extcmd("shutdown")
