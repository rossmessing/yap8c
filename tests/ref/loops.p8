pico-8 cartridge // http://www.pico-8.com
version 42
__lua__
function l(n,a,b,c) local k,f,z=0 for i=a,b,c do k+=1 f=f or i z=i if (k>=300) break
end printh(n.." "..k.." "..tostr(f,1).." "..tostr(z,1)) end
l("up",0x8000,0xff80,0x80) l("neg1",-32768,-32760,1) l("negs",-32768,-32768,1) l("top",32760,32767,1) l("topfrac",32767,32767.9,.25) l("down",-32760,-32768,-1) l("downfrac",-32767,-32768,-.25) l("cross",0x7f00,0x8100,0x80)
l("zero",1,3,0) l("zero2",3,1,0) l("big",0,32767,32767) l("big2",-32768,32767,32767) l("str","1","3",1) l("frac",0,1,.1) l("bigneg",32767,-32768,-32768) l("full",32700,32767,100) l("mx",32767.99,32767.99,1) l("mx2",0,0x7fff.ffff,0x4000)
for i=0x8000,0x8003 do printh("lit "..i) end
