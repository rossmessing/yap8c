pico-8 cartridge // http://www.pico-8.com
version 42
__lua__
function work(name,n) local l,c0=-1,stat(1) for i=1,n do for j=1,100 do end local a=t() if a!=l then printh(name.." "..tostr(a,1).." at "..flr((stat(1)-c0)*20)/20) l=a end end printh(name.." end "..tostr(t(),1).." cpu "..flr((stat(1)-c0)*20)/20) end
for k=1,12 do printh("f"..k.." "..tostr(t(),1)) if(k%4==0) work("w",9000)
if (k%4==2) work("s",2000)
flip() end printh("finished") extcmd("shutdown")
