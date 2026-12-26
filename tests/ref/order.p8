pico-8 cartridge // http://www.pico-8.com
version 42
__lua__
-- the order in which pairs() visits keys of every kind
function p(n,t) local s="" for k,v in pairs(t) do s..=" "..(type(k)=="table" and k.n or type(k)=="function" and "f" or tostr(k)) end printh(n..":"..s) end
t={} for i in all{0x302,0x203,0x405,0x102,0x304} do t[i]=1 end p("big",t)
t={} for i=1,20 do t[i*256+i]=1 end p("big20",t)
t={} for i=1,20 do t[i/4]=1 end p("quarter",t)
t={} for i=1,20 do t[i*.1]=1 end p("tenth",t)
t={} for i=-10,10 do t[i]=1 end p("neg",t)
t={} for i=20,1,-1 do t[i]=1 end p("down",t)
t={} for i=1,20 do t[i*7%31]=1 end p("mix",t)
t={x=1,y=2,z=3,w=4,name=5,hp=6,spr=7} p("names",t)
t={} for i=1,26 do t[chr(96+i)]=1 end p("letters",t)
t={} for i=1,26 do t[chr(96+i)..i]=1 end p("letters2",t)
t={1,2,3,nil,5,a=1,b=2,[10]=3} p("literal",t)
t={} t[true]=1 t[false]=1 t.a=1 t[1]=1 t[.5]=1 p("types",t)
t={} for i=1,12 do t[i]=1 end for i=1,12,3 do t[i]=nil end t[50]=1 t.q=1 p("holes",t)
t={} for i=1,12 do t[{n=i}]=1 end p("tables",t)
t={update=1,draw=2,init=3,x=1,y=1,dx=0,dy=0,frame=1,anim=2,state=3,life=4,speed=5} p("actor",t)
t={} for w in all(split"player,enemy,bullet,coin,door,key,spike,spring,flag,cloud,particle,score") do t[w]=1 end p("words",t)
