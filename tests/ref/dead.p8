pico-8 cartridge // http://www.pico-8.com
version 42
__lua__
-- resuming what can't be resumed
function p(...) local s="" for v in all{...} do s..=tostr(v).."|" end printh(s) end
c=cocreate(function() end) coresume(c) p(coresume(c))
c=cocreate(function() p(coresume(c)) end) p(coresume(c))
c=cocreate(function() local d=cocreate(function() p(coresume(c)) end) p(coresume(d)) end) p(coresume(c))
c=cocreate(function() assert(false,"m") end) p(coresume(c)) p(coresume(c)) p(costatus(c))
printh"done" function _init() extcmd("set_title","stop watching") end
