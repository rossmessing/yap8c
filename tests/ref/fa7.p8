pico-8 cartridge // http://www.pico-8.com
version 42
__lua__
function w(n) for j=1,n do rectfill(0,0,127,127) end end
k=0 l="" function _update60() k+=1 l..=" u"..k if (k==3) w(20) flip() w(20) 
if (k==6) w(20) flip() w(20) flip() w(20) 
if (k==16) printh(l) printh("finished") extcmd("shutdown")
end
function _draw() l..=" d"..k if (k==9) w(20) flip() w(20) 
if (k==12) flip() w(20) 
end
