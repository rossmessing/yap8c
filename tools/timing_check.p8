pico-8 cartridge // http://www.pico-8.com
version 42
__lua__
-- does this pico-8 keep time like
-- the one yap8c was measured on?
-- runs by itself for some seconds.

-- each test needs a cart that has
-- just started, so this one starts
-- itself again and again, and
-- hands the answers on: test/how
-- to begin/answers so far
want="11111/12211/12111/12211/12211/0.2333/0.2667/0.0333/4050/27076/0x0000.16fa/0x0000.03af/0x0000.8842/0x0000.4394/0x0000.2692"
names=split"first start,run + run again,run in update,nearly slow + run,start after work,big steps,small steps,copy onto itself,drift: fills,drift: pixels,cost: lua,cost: strings,cost: tables,cost: drawing,cost: memory"
n,how,got="1","new",""
if stat(6)!="" then
 n,how,got=unpack(split(stat(6),"/",false))
end
n=tonum(n)

function start(n,how,got)
 run(n.."/"..how.."/"..got)
end

function answer(s)
 printh("answer "..n.." "..s)
 start(n+1,"new",got..(n>1 and "," or "")..s)
end

-- before the first frame there
-- is no trace of the cart before
if (how=="new") start(n,"go",got)

function brief(s)
 return sub(s,1,2)=="0x" and sub(s,7) or s
end

function burn(c)
 c+=stat(1)
 while stat(1)<c do end
end

function pictures(slow)
 -- how many updates does each of
 -- the first pictures have?
 local u,d,s=0,0,""
 function _update()
  u+=1
  if (how=="hop") start(n,"go2",got)
 end
 function _draw()
  d+=1
  if (slow and d==1) burn(.99)
  s..=u
  u=0
  if (d==5) answer(s)
 end
end

function clock()
 local s=tostr(t())
 function _update() answer(s) end
end

function drift(f)
 local k,n,l=0,0,t()
 while n<30 do
  k+=1
  f(k)
  local a=t()
  if (a!=l) l=a n+=1
 end
 local s=tostr(k)
 function _update() answer(s) end
end

function cost(f)
 local a=stat(1)
 f()
 local s=tostr(stat(1)-a,1)
 function _update() answer(s) end
end

if n==1 then pictures(true)
elseif n==2 then pictures(true)
elseif n==3 or n==4 then
 if (how=="go") how="hop"
 pictures(n==4 and how=="go2")
elseif n==5 then burn(1.9) pictures(true)
elseif n==6 then while stat(1)<7.0881 do reload(0x8000,0,0x2000) end clock()
elseif n==7 then while stat(1)<7.0881 do end clock()
elseif n==8 then for i=1,400 do memcpy(0x8000,0x8000,0x7000) end clock()
elseif n==9 then drift(function(k) rectfill(0,0,127,127,1+k%2) end)
elseif n==10 then drift(function(k) pset(k%128,k\128%128,k\37%16) end)
elseif n==11 then cost(function() local x=1 for i=1,2000 do x=(x*3+i)%77 if (x>40) x-=sin(x/77) end end)
elseif n==12 then cost(function() local s="" for i=1,200 do s=sub(s..i,-9) end end)
elseif n==13 then cost(function() local q={} for i=1,500 do add(q,{i}) end for v in all(q) do if (v[1]%3==0) del(q,v) end end)
elseif n==14 then cost(function() for i=1,40 do circfill(64,64,i,1) line(0,i,127,9,2) spr(1,i,i) print("abc",i,i,3) sspr(0,0,16,16,0,0,i,i) end end)
elseif n==15 then cost(function() for i=1,40 do memset(0x8000,i,i*50) memcpy(0x9000,0x8000,i*50) poke4(0x8000,i,i,i) end end)
else
 got=split(got,",",false)
 want=split(want,"/",false)
 cls(1)
 print("timing check   pico-8 "..stat(5),2,2,7)
 print("test",2,12,6)
 print("here",74,12,6)
 print("expected",94,12,6)
 local same=0
 for i=1,#names do
  -- costs may round differently
  local ok=got[i]==want[i] or i>10 and abs(tonum(got[i])-tonum(want[i]))<=0x.0001
  if (ok) same+=1
  local y=14+i*6
  print(names[i],2,y,ok and 7 or 8)
  -- without the zeros in front
  print(brief(got[i]),74,y,ok and 11 or 8)
  print(brief(want[i]),102,y,6)
 end
 print(same.." of "..#names.." as expected",2,118,same==#names and 11 or 10)
 printh("result "..same.." of "..#names)
 function _update() end
end
__gfx__
