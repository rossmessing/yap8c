pico-8 cartridge // http://www.pico-8.com
version 43
__lua__
n=0 k=0 log="" lv=0.96 tot=0
function _update60()
 log..="u" local b=stat(1) if n>2 and n<14 and 0.05>0 then while stat(1)-b<0.05 do end end
end
function _draw()
 log..="d" local g=n<3 and 0 or n<6 and 1.1 or n<14 and lv or 0 if g>0 then while stat(1)<g do end end if n==10 then tot=stat(1) end n+=1
 if n==18 then printh("z hz5 "..k.." "..lv.." "..log) k+=1 lv=0.96+k*0.004 n=0 log="" if k>=30 then printh("finished") k=-999 lv=0 end end
end
