pico-8 cartridge // http://www.pico-8.com
version 42
__lua__
-- everything here depends on the buttons, chance and the saved numbers
cartdata("play") x=dget(0) y=64 n=0
function _update()
 if (btn(0)) x-=1+rnd(2)
 if (btn(1)) x+=1+rnd(2)
 if (btnp(2)) y-=5
 if (btnp(3)) y+=5
 if (btnp(4) or btnp(5)) n+=1 dset(0,n)
end
function _draw() pset(x%128,y%128,rnd(16)) print(n,0,0,7) end
