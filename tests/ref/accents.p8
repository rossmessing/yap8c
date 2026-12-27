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
-- single marks at each kind of place, then chains
sc("a",{"a\v8^","a\v0x","a\vfx","a\v8\v8^","a\v0\v0x","a\vf\vfx","a\v5\v0x"})
sc("b",{"a\v8\v8^b","a\v0\v0xb","a\v0\v5xb","a\v5\v0xb","a\v0\v0\v0xb","a\v5\v5\v5xb","ab\v0\v5xcd"})
sc("c",{"a\v8\v8","a\v0\v","a\v0\v0","a\v0\nb","a\v0\*3xb","a\v0\*3\v5xb","a\v0\fcxb"})
sc("d",{"a\v0\#8xb","a\v0\^wxb","a\v0\|fxb","a\v0\-fxb","a\v0\txb","a\v0\rxb","a\v0\bxb"})
sc("e",{"a\v5x\v5y","a\v5x\v0yb","a\v5\v5x\v5yb","\v5xa","\v5\v5xab","a\v0 b","a\v0\ab"})
sc("f",{"a\v0\^:ff818181818181ffb","a\v0\^o8ffxb","a\v0\+ffxb","a\v0\0b","a\v0\14xb","a\v0\^-wxb","a\v0\^jaaxb"})
sc("r1",{"\^r!abcdefg","\n","\^r1ab cd","\n"})
sc("r2",{"\^r abcdefg","\n","\^r0abcdefg","\n"})
sc("r3",{"\^r2ab cdefg","\^r7abcdefghijkl","\^r6abcdefghijkl"})
sc("r4",{"\^r/abcdefg","\n","\^r~abcdefg","\n"})
sc("r5",{"\^r-abcdefg","\n","\^r%abcdefg","\n"})
sc("r6",{"ab\^r!cdef","\n","\^r1\^wabcd","\n"})
sc("r7",{"\^r!","x\^r!","\^r!a","\^r!a\nb"})
printh("done")
__gfx__
