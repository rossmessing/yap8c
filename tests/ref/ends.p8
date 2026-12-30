pico-8 cartridge // http://www.pico-8.com
version 43
__lua__
-- how long a sound counts as playing: filters, speeds, silent notes at the end
-- f: filter byte, v: speed, ns: notes as {place,key,wave,volume,effect}
function make(n,f,v,ns,a,b)
 local at=0x3200+n*68
 memset(at,0,68)
 for e in all(ns) do
  poke2(at+e[1]*2,e[2]|(e[3]&7)<<6|e[4]<<9|e[5]<<12|(e[3]>7 and 0x8000 or 0))
 end
 poke(at+64,f,v,a or 0,b or 0)
end
q={}
function case(name,f,v,ns,a,b,len,hw) add(q,{name,f,v,ns,a,b,len,hw}) end
two={{0,40,0,5,0},{1,44,0,5,0}}
for f in all{0,1,2,4,6,8,16,24,48,72,144,96,192,25,54} do case("filter "..f,f,4,two) end
for v in all{1,2,3,8,16} do for f in all{0,24,48,72} do case("speed "..v.." filter "..f,f,v,two) end end
gap={{0,40,0,5,0},{9,44,0,5,0}}
for f in all{0,24,48} do case("gap "..f,f,4,gap) end
for f in all{0,24,48} do case("one note "..f,f,4,{{0,40,0,5,0}}) end
for f in all{0,24,48} do case("silent "..f,f,4,{}) end
for f in all{0,24} do case("all 32 "..f,f,2,{{31,40,0,5,0}}) end
for f in all{0,24} do case("fade out "..f,f,4,{{0,40,0,5,5}}) end
for f in all{0,24} do case("slide "..f,f,4,{{0,40,0,5,0},{1,20,0,0,1}}) end
for f in all{0,24} do case("length 6 "..f,f,4,two,6,0) end
for f in all{0,24} do case("asked for 5 "..f,f,4,two,0,0,5) end
for f in all{0,24} do case("asked for 1 "..f,f,4,two,0,0,1) end
for f in all{0,24} do case("noise "..f,f,4,{{0,40,6,5,0}}) end
-- instruments: 1 is short, 2 is short with reverb, 3 loops, 4 loops with reverb
for i=1,4 do for f in all{0,24} do case("instrument "..i.." "..f,f,8,{{0,30,8+i,5,0}}) end end
for h in all{1,16} do case("0x5f41 "..h,0,4,two,0,0,nil,h) end
at,frames=0,-1
function _update60()
 if frames>=0 then
  frames+=1
  if (stat(16)<0 or frames>120) printh(q[at][1]..": "..frames) frames=-1 wait=20
  return
 end
 if ((wait or 60)>0) wait=(wait or 60)-1 return
 at+=1
 local c=q[at]
 if not c then if (not over) over=true printh"done" extcmd("set_title","stop watching")
  return end
 make(1,0,2,{{0,24,2,5,0}}) make(2,24,2,{{0,24,2,5,0}})
 make(3,0,2,{{0,24,2,5,0}},0,4) make(4,24,2,{{0,24,2,5,0}},0,4)
 make(20,c[2],c[3],c[4],c[5],c[6])
 poke(0x5f41,c[8] or 0)
 if (c[7]) sfx(20,0,0,c[7]) else sfx(20,0)
 frames=0
end
