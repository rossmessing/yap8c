pico-8 cartridge // http://www.pico-8.com
version 43
__lua__
n=0 k=0 log="" lv=0.96
function work() local g=n<8 and 0 or n<14 and 1.1 or n<26 and lv or 0 if g>0 then while stat(1)<g do end end end
function _update60()
 log..="u" 
end
function _draw()
 log..="d" work() n+=1
 if n==32 then printh("z hyd "..k.." "..lv.." "..log) k+=1 lv=0.96+k*0.0015 n=0 log="" if k>24 then printh("finished") k=-999 lv=0 end end
end
