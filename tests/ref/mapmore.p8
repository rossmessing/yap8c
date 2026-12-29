pico-8 cartridge // http://www.pico-8.com
version 42
__lua__

function h(a,n) local v=a for i=a,a+n-1,4 do v=(v<<>5)^^$i v+=v<<3 end return tostr(v,3) end
function fresh() reset() for i=0,0x1fff,4 do poke4(i,i*0x.9e37^^(i<<7)*0x3.6ef3) end
for i=0x2000,0x2fff do poke(i,i*7\3) end for i=0x3000,0x30ff do poke(i,i*5) end for i=0x5600,0x5dff do poke(i,i*11\2) end
poke(0x5600,7,9,8,1,1) for i=0x8000,0x80ff do poke(i,i) end cls() srand"3" end
function shapes() rectfill(3.6,4.4,40.5,20.5,9) rect(50,4,70.7,19.5,10) circfill(30,40,9.6,12) circ(60,40,9.5,8) circfill(90,40,7.2,0x1b.5a5a) oval(5,60,30,77,11) ovalfill(35,60,61.5,77,0x1819)
line(100,3,120,29.6,14) line(90,90) pset(100.5,100.5,7) rrect(70,60,20,17,4,13) rrectfill(95,60,20,17,4,6) fillp(0x5a5a.8) rectfill(3,90,30,110,0x2c) fillp(0x33cc) circfill(50,100,9,0x3d) fillp()
circfill(120,120,9.7,0x1802) end
function sprites() spr(1,3,3) spr(2,20.5,3,2,2) spr(3,40,3,1,1,true) spr(0,55,3) spr(20,70,3,1.5,1.5,true,true) sspr(8,8,16,16,3,30,29,21) sspr(0,0,9,9,40,30,-20,20,true) sspr(120,120,16,16,80,30,24,24) fillp(0x5a5a) spr(5,3,70,3,3) fillp() pal(7,8) palt(3,true) spr(7,40,70,3,3) pal() end
function maps() map(0,0,4,4,8,8) map(3,3,75,3,5,5,2) map(-2,-2,3,80,4,4) for y=0,20 do tline(50,80+y,90,81+y,y/8,y/9) end tline(100,80,100,120,0,0,0,.2) tline(0,127,60,122,-1,-1,1/8,0,1) map() end
function texts() print("ab\ncd WW",3,3,7) print("\^wbig\^-w \^ttall",3,20,8) print("\#cback\f8x",3,40) print("\^o8ffout",40,40,7) print("\014cust\015abc",3,60,11) print("\^i inv",60,60) print("\^pdot\^=str",3,80) print("a\ttab",50,80) print"plain"
print"next"
cursor(70,100,9) print"long long long long line"
print("low",3,124) print("lower") end

for f in all{0,8,16,24} do for v in all{0,3,9} do for x in all{-2,0,126} do for ly in all{0,1,2} do fresh() fset(3,1) poke(0x5f36,f) poke(0x5f5a,v) map(x,-1,20,20,4,4,ly) printh("t mo "..f.." "..v.." "..x.." "..ly.." "..h(0x6000,0x2000)) end end
fresh() poke(0x5f36,f) poke(0x5f5a,v) for y=0,30 do tline(0,y,127,y,-2,60+y/8) end printh("t to "..f.." "..v.." "..h(0x6000,0x2000)) end end
for y in all{32,40,63} do for v in all{0,0x20,0x40,0x60,0x80,0xa0,0xc0} do reset() memset(0,0,0x5e00) memset(0x6000,0,0xa000) poke(0x100b,11,12) poke(0x700b,21,22) poke(0x900b,31) poke(0xb00b,41) poke(0xd00b,51) for a in all{0x1000,0x7000,0x9000,0xb000,0xd000} do poke(a+(y-32)*128+11,a>>>8) end
poke(0x5f54,v) local a=mget(11,y) mset(11,y,99) local b=mget(11,y) poke(0x5f54,0,0x60) local s="t mg "..v.." "..y.." "..a.." "..b.." |" for q in all{0x7000,0x9000,0xb000,0xd000} do s..=" "..@(q+(y-32)*128+11) end printh(s) end end
function st() local s="" for i=11,15 do s..=" "..tostr(stat(i)) end return s end
printh("t menu 0"..st()) for i=1,5 do menuitem(i,"abc"..i) printh("t menu "..i..st()) end menuitem(2) printh("t menu -"..st())
for v in all{pset,poke,poke2,poke4,rect,rectfill} do printh("t ret "..tostr(v(0x4300,1,2,3))) end
for n in all(split"__flip,__trace,__type,_get_menu_item_selected,_map_display,_mark_cpu,_menuitem,_update_framerate,backup,cd,dir,exit,export,folder,help,import,info,install_demos,install_games,keyconfig,login,ls,mkdir,reboot,save,scoresub,set_draw_slice,shutdown,splore,inext") do printh("t name "..n.." "..type(_ENV[n])) end
printh"done" extcmd("set_title","stop watching")
