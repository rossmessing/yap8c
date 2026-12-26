pico-8 cartridge // http://www.pico-8.com
version 42
__lua__
for a=0,0x42ff do if @a!=0 then printh("s "..tostr(a,1).." "..@a) end end
printh("finished") extcmd("shutdown")
__sfx__
010a00000c0500
0a
