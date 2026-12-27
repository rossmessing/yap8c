pico-8 cartridge // http://www.pico-8.com
version 42
__lua__
function dump(n)
 for y=0,127 do
  local r=0x6000+y*64
  local s=""
  for i=0,60,4 do s..=sub(tostr($(r+i),true),3,6)..sub(tostr($(r+i),true),8,11) end
  printh(n.." "..y.." "..s)
 end
end
function sc(n,t)
 reset() cls()
 local y=16
 for i=1,#t do
  local ex=print(t[i],24,y,7)
  printh("end "..n.." "..i.." "..tostr(ex).." "..peek(0x5f26).." "..peek(0x5f27))
  y+=16
 end
 dump(n)
end
sc("w",{"\^r7ab\v0cd","\^r7ab\v0\v5cd","\^r7a\^:ff818181818181ffb\v0cd","\^r8abcd\v0ef\v0gh"})
sc("s",{"\^waa\v0bcd","\^taa\v0bcd","\^t\^wa\v5\^-t\^-wb\v0cd","a\v0\^wbc\b\bd"})
for k=1,4 do
 reset() cls() cursor(0,118+k)
 print("abc\v8^d",7) print("a\v0\v5bcd\ne\v0fg") print("\^tabc\v8^d") print("x\n\v0y z")
 for i=1,4 do printh("end p"..k.." "..peek(0x5f26).." "..peek(0x5f27)) print("q\v5r",8+i) end
 dump("p"..k)
end
printh("done")
__gfx__
