pico-8 cartridge // http://www.pico-8.com
version 42
__lua__
function c(n) printh(n.." pen "..tostr(@0x5f25,1).." px "..pget(60,60)) end
function r() cls() color(9) end
r() print("\#7 ",60,60,nil) c("print nil")
r() print("\-f\^:ffffffffffffffff",60,56) c("print none")
r() print("\-f\^:ffffffffffffffff",56,56,nil) c("print nil col")
r() print("\-f\^:ffffffffffffffff",56,56,"x") c("print str")
r() pset(60,60,nil) c("pset nil") r() pset(60,60) c("pset none")
r() rectfill(50,50,70,70,nil) c("rectfill nil") r() rect(60,60,70,70,nil) c("rect nil")
r() line(60,60,70,70,nil) c("line nil") r() circfill(60,60,5,nil) c("circfill nil") r() circ(60,55,5,nil) c("circ nil") r() ovalfill(50,50,70,70,nil) c("ovalfill nil")
r() oval(60,50,70,70,nil) c("oval nil")
r() color(nil) c("color nil") r() color() c("color none")
r() cursor(56,56,nil) c("cursor nil") r() cursor(56,56) c("cursor none")
r() cls(nil) c("cls nil") r() print("a",60,60,13) print("a",60,60,nil) c("print 13 nil")
r() rrectfill(50,50,30,30,2,nil) c("rrectfill nil")
r() print("a",nil,60,nil) c("print x nil") r() print("a",60,60,false) c("print false") r() print("a",60,60,true) c("print true")
r() pset(60,60,false) c("pset false") r() pset(60,60,"3") c("pset str") r() pset(60,60,"zz") c("pset bad")
r() rectfill(50,50,70,70,false) c("rectfill false")
printh("finished") extcmd("shutdown")
