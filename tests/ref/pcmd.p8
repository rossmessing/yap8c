pico-8 cartridge // http://www.pico-8.com
version 42
__lua__
for n in all{0,1,3,4,5,8,64,512,1000,1001,2000,4000,-1,-100} do local c=0 for i=1,1 do c=stat(1) serial(0x808,0x4300,n) c=stat(1)-c end printh("s "..n.." "..tostr(c,3)) for i=1,30 do flip() end end
for n in all{0,64,1000} do local c=stat(1) serial(0x800,0x4300,n) c=stat(1)-c printh("s x"..n.." "..tostr(c,3)) flip() end
printh("finished") extcmd("shutdown")
