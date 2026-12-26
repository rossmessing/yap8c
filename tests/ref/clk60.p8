pico-8 cartridge // http://www.pico-8.com
version 42
__lua__
function work(name,n) local l,c0=-1,stat(1) for i=1,n do for j=1,100 do end local a=t() if a!=l then printh(name.." "..tostr(a,1).." at "..flr((stat(1)-c0)*20)/20) l=a end end printh(name.." end "..tostr(t(),1).." cpu "..flr((stat(1)-c0)*20)/20) end
work("top",9000)
k=0
function _init() work("init",9000) printh("i "..t()) end
function _update60() k+=1 printh("u"..k.." "..tostr(t(),1)) if k==4 or k==9 then work("upd",9000) end if (k==14) printh("finished") extcmd("shutdown") 
end
function _draw() printh("d"..k.." "..tostr(t(),1)) if k==6 then work("drw",9000) end end
