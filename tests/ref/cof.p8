pico-8 cartridge // http://www.pico-8.com
version 42
__lua__
-- flip() inside coroutines
local log={}
local function say(s) printh("z "..s) end
local c=cocreate(function() for i=1,5 do say("a"..i.." t="..t()) flip() end say("done") end)
local n=0
while costatus(c)!="dead" do n+=1 say("r "..n.." "..tostr(coresume(c)).." "..costatus(c)) if n>20 then break end end
say("after "..n.." t="..t())
local d=cocreate(function() local e=cocreate(function() flip() say("inner") yield(1) flip() end) coresume(e) say("mid "..costatus(e)) coresume(e) say("end "..costatus(e)) end)
coresume(d) say("both "..costatus(d).." t="..t())
local u,k=0,cocreate(function() while true do flip() yield() end end)
function _update() u+=1 coresume(k) if u<=6 or u==30 then say("u "..u.." t="..t()) end if u==30 then printh("finished") extcmd("shutdown") end end
function _draw() end
