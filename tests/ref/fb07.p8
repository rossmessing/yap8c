pico-8 cartridge // http://www.pico-8.com
version 42
__lua__
k=0 l="" z=0 function w(n) for j=1,n do rectfill(0,0,127,127) end z+=stat(1) end
function _update() k+=1 if k==3 then w(180) flip() w(180) flip() w(0) end if (k==9) printh(l.." cost "..z) printh("finished") extcmd("shutdown")
l..=" u"..k end
function _draw() l..=" d"..k end
