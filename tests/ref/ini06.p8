pico-8 cartridge // http://www.pico-8.com
version 43
__lua__
n=0 log="" t0=t()
function busy(f) local b=stat(1) while stat(1)-b<f do end end
busy(0)
function _init() busy(0.8) log..="i"..tostr(t()-t0).." " end
function _update60() log..="u"..flr((t()-t0)*60+.5).." " if n==0 then busy(0.7) end end
function _draw() log..="d" n+=1 if n==7 then printh("z "..log) printh("finished") end end
