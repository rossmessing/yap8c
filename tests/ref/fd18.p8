pico-8 cartridge // http://www.pico-8.com
version 42
__lua__
k=0 l="" function w(n) for j=1,n do rectfill(0,0,127,127) end end
U={[3]=75,[6]=75} D={}
function _update60() k+=1 l..=" u"..k w(U[k] or 0) if (k==18) printh(l) printh(t()) printh("finished") extcmd("shutdown")
end
function _draw() l..=" d"..k w(D[k] or 0) end
