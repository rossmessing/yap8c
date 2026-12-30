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
one={{0,30,9,5,0}}
for v=4,16 do case("reverb instrument at "..v,0,v,{{0,30,10,5,0}}) end
for v=4,16 do case("reverb 2 instrument at "..v,0,v,{{0,30,13,5,0}}) end
for v=4,9 do case("plain instrument at "..v,0,v,{{0,30,9,5,0}}) end
for v=4,9 do case("then a plain note at "..v,0,v,{{0,30,10,5,0},{1,30,0,5,0}}) end
for v=4,9 do case("a plain note before at "..v,0,v,{{0,30,0,5,0},{1,30,10,5,0}}) end
for v=1,6 do case("silent at "..v,0,v,{}) end
case("silent asked 3",0,8,{},0,0,3) case("silent with length",0,8,{},3,0)
for f in all{0,72} do case("silent keys "..f,f,8,{{0,30,0,0,0},{1,33,0,0,0}}) end
for h in all{2,32,17} do case("0x5f41 "..h,0,4,{{0,40,0,5,0}},0,0,nil,h) end
a={40,0,5,0} o={40,0,0,0} l={30,0,0,1} u={50,0,0,4}
for c in all{{"sound slide slide",a,l,l},{"sound rest slide slide",a,o,l,l},{"sound other slide slide",a,u,l,l},{"slides",l,l,l},{"slide sound slide rest slide",l,a,l,o,l},{"rest slide sound",o,l,a}} do
 local ns={} for i=2,#c do add(ns,{i-2,unpack(c[i])}) end case("notes: "..c[1],0,4,ns)
end
case("silent 0x5f41",0,4,{},0,0,nil,1)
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
 make(5,48,2,{{0,24,2,5,0}}) make(3,0,2,{{0,24,2,5,0}},0,4) make(4,24,2,{{0,24,2,5,0}},0,4)
 make(20,c[2],c[3],c[4],c[5],c[6])
 poke(0x5f41,c[8] or 0)
 if (c[7]) sfx(20,0,0,c[7]) else sfx(20,0)
 frames=0
end
