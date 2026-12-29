pico-8 cartridge // http://www.pico-8.com
version 42
__lua__
-- inext, which no manual has: the function that ipairs() gives
function p(...) local s="" for i=1,select("#",...) do s..=tostr((select(i,...))).." " end printh(s) end
if inext then
 local t={"a","b",nil,"d",x=1}
 p(inext(t)) p(inext(t,0)) p(inext(t,1)) p(inext(t,2)) p(inext(t,3)) p(inext(t,4)) p(inext(t,-1)) p(inext(t,1.5))
 p(inext({})) p(inext(t,nil)) p(inext({[0]="z"},-1)) p(inext({false,1}))
 for i,v in inext,t do p(i,v) end
 p(inext(setmetatable({},{__index=function(t,k) return k*2 end}),4))
 local f,s,z=ipairs(t) p(f==inext,s==t,z)
 f,s,z=pairs(t) p(f==next,s==t,z)
 p(inext(setmetatable({},{__index={5,6}}),1))
 function try(...) local e=cocreate(...) p((coresume(e))) end
 try(function() ipairs"abc" end) try(function() inext("abc",0) end) try(function() p(inext(t,"1")) end)
 local e=cocreate(function() inext() end) p((coresume(e)))
 e=cocreate(function() inext(nil,1) end) p((coresume(e)))
 e=cocreate(function() inext(t,"x") end) p((coresume(e)))
 e=cocreate(function() inext(5) end) p((coresume(e)))
 function cost(f) local s=stat(1) f() return (stat(1)-s)*1000 end
 local u={} for i=1,2000 do u[i]=i end
 p("cost",cost(function() for i,v in inext,u do end end)\1,cost(function() for i,v in ipairs(u) do end end)\1,cost(function() for i=1,2000 do inext(u,i) end end)\1)
end
extcmd"shutdown"
