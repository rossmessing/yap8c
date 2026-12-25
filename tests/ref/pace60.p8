pico-8 cartridge // http://www.pico-8.com
version 42
__lua__
-- how update, draw and time() relate when a game is too slow
n=0 log="" test=0 tn=0
function busy(f) local b=stat(1) while stat(1)-b<f do end end
loads={{0.2,0.2},{.6,.6},{.1,1.3},{1.3,.1},{.1,2.6},{2.2,2.2},{.1,.85},{.1,.95}}
function _update60()
 log..="u" tn+=1
 if test>0 then busy(loads[test][1]) end
end
function _draw()
 log..="d"
 if test>0 then busy(loads[test][2]) end
 n+=1
 if n==10 then printh(P..test.." "..log.." t"..(time()-t0).." fps"..stat(7).." tgt"..stat(8)) end
 if n==14 then n=0 log="" test+=1 t0=time() if test>#loads then printh("done") test=0 n=-999 end end
end
P="u60 " t0=0
