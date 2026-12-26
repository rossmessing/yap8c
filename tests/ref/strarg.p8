pico-8 cartridge // http://www.pico-8.com
version 42
__lua__
-- reset functions called with one odd argument, as in pal"" and camera""
function dump() local s="" for a=0x5f00,0x5f3f do if (a<0x5f28 or a>0x5f2f) s..=sub(tostr(@a,1),5,6) end return s end
args={"","x","3"," ","0x11","1,2",true,false,{},function() end,3,0,-1,.5}
names=split"es,x,3,sp,h11,12,true,false,tab,fun,n3,n0,n-1,n.5"
function dirty()
 for i=0,15 do poke(0x5f00+i,(i*7+3)&31) poke(0x5f10+i,(i*5+1)&143) end
 poke(0x5f20,9,8,99,88,6,12,34,0) poke2(0x5f31,0x1234) poke(0x5f33,1) poke(0x5f34,3) poke2(0x5f28,17) poke2(0x5f2a,23) poke(0x5f3c,5)
end
fs={pal=pal,palt=palt,camera=camera,clip=clip,color=color,cursor=cursor,fillp=fillp,cls=cls}
for n in all(split"pal,palt,camera,clip,color,cursor,fillp,cls") do
 for i=1,#args do
  dirty()
  local r=fs[n](args[i])
  local d=dump().."/"..peek2(0x5f28)..","..peek2(0x5f2a)
  reset()
  printh("A "..n.." "..names[i].." "..d.." "..tostr(r))
 end
 flip()
end
for i=1,#args do
 cls() dirty() pal() local s=""
 pcall=pcall
 rectfill(1,1,5,5,args[i]) s..=pget(3,3) pset(9,9,args[i]) s..=" "..pget(9,9) circfill(20,20,2,args[i]) s..=" "..pget(20,20)
 spr(args[i],0,0) print("a",args[i],40,7) s..=" "..@0x5f26 s..=" "..tostr(btn(args[i])).." "..tostr(sget(args[i],1))
 s..=" "..tostr(fget(args[i])).." "..tostr(mget(args[i],1)).." "..tostr(peek(args[i])) if (i<9) s..=" "..tostr(flr(tonum(args[i]) or 0))
 reset() printh("A sh "..names[i].." "..s)
end
