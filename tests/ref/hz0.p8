pico-8 cartridge // http://www.pico-8.com
version 43
__lua__
n=0 k=0 log="" lv=0.98 tot=0
function _update60()
 log..="u" local b=stat(1) if n>2 and n<14 and 0>0 then while stat(1)-b<0 do end end
end
function _draw()
 log..="d" local g=n<3 and 0 or n<6 and 1.1 or n<14 and lv or 0 if g>0 then while stat(1)<g do end end if n==10 then tot=stat(1) end n+=1
 if n==18 then printh("z hz0 "..k.." "..lv.." "..log) k+=1 lv=0.98+k*0.0005 n=0 log="" if k>=24 then printh("finished") k=-999 lv=0 end end
end
