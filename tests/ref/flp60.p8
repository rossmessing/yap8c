pico-8 cartridge // http://www.pico-8.com
version 42
__lua__
function p(s) printh(s.." "..tostr(t(),1).." "..stat(1)\.01) end
function fl(s,n,heavy) for i=1,n do if (heavy) for j=1,heavy do rectfill(0,0,127,127) end p(s.." heavy") 
flip() p(s.." flip"..i) end end
fl("top",2) k=0
function _init() fl("init",2) end
function _update60() k+=1 p("u"..k) if (k==3) fl("u",4) 
if (k==6) fl("u",2,180) 
if (k==14) printh("finished") extcmd("shutdown")
end
function _draw() p("d"..k) if (k==9) fl("d",3) 
if (k==11) fl("d",2,180)
end
