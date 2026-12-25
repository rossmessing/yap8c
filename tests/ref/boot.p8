pico-8 cartridge // http://www.pico-8.com
version 42
__lua__
printh("time top "..time().." cpu "..stat(1))
for i=0x5e00,0x5fff,16 do local s="" for j=0,15 do s..=sub(tostr(@(i+j),true),5,6) end printh("mem "..tostr(i,true).." "..s) end
local s="" for i=0x5600,0x5dff do s=max(s,0)+@i end printh("font "..s)
local ks={} for k,v in pairs(_ENV) do add(ks,k) end
for i=1,#ks do for j=i,2,-1 do if ks[j]<ks[j-1] then ks[j],ks[j-1]=ks[j-1],ks[j] end end end
for k in all(ks) do printh("env "..k.." "..type(_ENV[k])..((type(_ENV[k])=="number") and " "..tostr(_ENV[k],true) or "")) end
n=0
function _init() printh("time init "..time().." cpu "..stat(1)) end
function _update() if n<3 then printh("time update "..time().." cpu "..stat(1)) end end
function _draw() if n<3 then printh("time draw "..time().." cpu "..stat(1)) end n+=1
 if n==4 then
  for i in all{0,1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,16,17,18,19,20,21,22,23,24,25,26,28,29,30,31,32,33,34,35,36,37,38,39,46,47,48,49,50,51,52,53,54,55,56,57,99,100,101,102,103,108,109,110,120,121,124} do printh("stat "..i.." "..tostr(stat(i)).." "..type(stat(i))) end
  printh("mem0 "..stat(0)) local t={} for i=1,1000 do t[i]=i end printh("mem1 "..stat(0)) local u={} for i=1,1000 do u[i]={} end printh("mem2 "..stat(0))
  local v={} for i=1,1000 do v[i]={x=i,y=i} end printh("mem3 "..stat(0)) local w={} for i=1,1000 do w[i]="str"..i end printh("mem4 "..stat(0))
  local z={} for i=1,1000 do z[i]=function() return i end end printh("mem5 "..stat(0))
  printh(tostr(pal(1,2))..tostr(pal(1,3)).." "..tostr(palt(1,true)).." "..tostr(palt()).." "..tostr(color(5)).." "..tostr(color()).." "..tostr(fillp(0x1234.8)).." "..tostr(fillp(),true).." "..tostr(print("ab",3,3)).." "..tostr(pget(-1,0)).." "..tostr(sget(-1,0)).." "..tostr(mget(-1,0)).." "..tostr(fget(-1)).." "..tostr(fget(1,1)))
  printh(tostr(select("#",pal())).." "..select("#",cls()).." "..select("#",spr(1,1,1)).." "..select("#",camera()).." "..select("#",cursor()).." "..select("#",btnp()).." "..select("#",sfx(-1)).." "..select("#",clip()).." "..select("#",print("a")).." "..select("#",time()))
  srand(1) printh(rnd().." "..rnd(10).." "..rnd({1,2,3,4,5}).." "..rnd(0x7fff)) srand(0) printh(rnd().." "..rnd(10)) srand(-7.3) printh(rnd().." "..rnd(10))
  printh("done") end end
