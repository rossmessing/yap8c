pico-8 cartridge // http://www.pico-8.com
version 42
__lua__
-- short statements and where they end. printed to the screen, then read back
n=0 function o(s) printh(n.." "..s) end
function k(i) n=i return false end
if (k(1)) o"no"
o"1 after"
if (k(2))?"no"
o"2 after"
if (k(3))?"no" --note
o"3 after"
o"3 more"
if (k(4)) if (true)?"no"
o"4 after"
if (k(5)) if (true) o"no"
o"5 after"
if (true) if (k(6)) o"no" else o"6 else"
o"6 after"
if (k(7)) o"no" else ?"x"
o"7 after"
i=0 n=8 while (i<3) i+=1 if (i==2) o("i"..i)
o"8 after"
i=0 while (i<2) i+=1 ?i
o"9 after"
function f() if (k(10)) return 1
return 2 end o("10 "..f())
for i=1,2 do if (i==1)?"x"
o("12 "..i) end
if (not k(13)) o"13 yes" if (k(13)) o"no"
o"13 after"
if (k(14)) then o"no" end o"14 after"
do if (k(15))?"no" 
o"15 after" end o"15 end"
x,y=print("lorem",8,8) o(x..","..tostr(y))
x,y=?"lorem",8,8
o(x..","..tostr(y))
function w(t) local w=?t,0,-1000
return w end o(w"abcd")
if false then elseif 1==1 do o"elseif do" end
