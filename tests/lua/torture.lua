-- exercises everything a save state has to carry; prints a digest every frame
local seen=0
objs={} byobj={} fns={}
function thing(i)
 local hp=i
 return {id=i,hit=function(n) hp-=n return hp end,co=cocreate(function(a)
  local t=a
  while true do
   for k=1,3 do t+=k*i yield(t) end
  end
 end)}
end
setmetatable(byobj,{__index=function(t,k) return k and k.id or 0 end})
function nested(d)
 return cocreate(function()
  if d>0 then
   local c=nested(d-1)
   while costatus(c)!="dead" do local ok,v=coresume(c) yield(v) end
  else
   for i=1,40 do local s=0 for j=1,3000 do s+=j&7 end yield(s) end
  end
 end)
end
function _init()
 for i=1,40 do local o=thing(i) add(objs,o) byobj[o]=i*2 fns[o.hit]=i end
 deep=nested(5)
 str=""
end
function _update60()
 seen+=1
 local h=0
 for o in all(objs) do
  local ok,v=coresume(o.co,seen)
  h=h*3+v+o.hit(1)
 end
 -- order of tables keyed by objects must not depend on addresses
 local n=0
 for k,v in pairs(byobj) do n+=1 h=(h<<1)^^(v*n) end
 for k,v in pairs(fns) do n+=1 h=(h<<1)^^(v*n) end
 if costatus(deep)=="dead" then deep=nested(5) end
 local ok,v=coresume(deep)
 assert(ok,v)
 h+=v or 0
 if seen%7==0 then
  local o=del(objs,objs[1+flr(rnd(#objs))])
  byobj[o]=nil fns[o.hit]=nil
  o=thing(seen) add(objs,o) byobj[o]=seen fns[o.hit]=seen
 end
 str=sub(str..seen..",",-60)
 poke(0x4300+seen%100,seen)
 h+=peek(0x4300+(seen*7)%100)
 if seen%20==0 then for i=1,90000 do h^^=i end end -- over budget
 printh(seen.." "..tostr(h,true).." "..tostr(stat(1),true).." "..#str)
end
