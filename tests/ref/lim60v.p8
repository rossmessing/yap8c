pico-8 cartridge // http://www.pico-8.com
version 43
__lua__
n=0 k=0 log="" lv=0 out={}
function _update60()
 log..="u"
 if n==40 then while stat(1)<lv do end end
end
function _draw()
 log..="d" n+=1
 if n==41 then  lst=tostr(stat(1),1) return end
 if n==50 then printh("z 60u "..k.." "..lv.." "..log) k+=1 lv=.994+k*.0003 n=30 log="" if k>26 then printh("finished") extcmd("shutdown") end end
 if n==30 then log="" end
end
