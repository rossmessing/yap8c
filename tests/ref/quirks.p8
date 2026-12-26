pico-8 cartridge // http://www.pico-8.com
version 42
__lua__
-- behaviours that bug reports for other players, and pico-8's changelog, say are easy to get wrong
function p(n,...) local s=n for v in all(pack(...)) do s..=" "..tostr(v,type(v)=="number") end printh(s) end
function t(n,f) local c=cocreate(function() p(n,f()) end) local ok,e=coresume(c) if (not ok) printh(n.." error") end
function n0(...) return select("#",...) end
srand(0) l={0,1,2,3,4,5,6,7,8,9} p("rndt",rnd(l),rnd(l),rnd(l),rnd(l),rnd(l))
srand(5) p("rnd",rnd(),rnd(10),rnd(-3),rnd(0),rnd(0x7fff)) srand() p("srand",rnd()) srand(-1) p("srandneg",rnd())
t("rnd5",function() srand(1) return rnd"5" end)
t("rndempty",function() return rnd({}),n0(rnd({})) end)
-- sin and cos either side of the quarter turns
for a in all{0x.3ffc,0x.3ffd,0x.3ffe,0x.3fff,0x.4,0x.4001,0x.7fff,0x.8,0x.bffe,0x.bfff,0x.c,0x.c001,0x.ffff,-0x.0001} do p("sin"..tostr(a,true),sin(a),cos(a)) end
for a in all{-1,-0x8000,32761,32762,0x7fff.ffff,2,0x.0001} do p("sqrt",a,sqrt(a)) end
p("atan",atan2(1,0x8000),atan2(0,0),atan2(0x8000,0x8000),atan2(0,1),atan2(-1,0))
p("mod",5%0,-5%0,5%-3,-5%3,7\0,-7\0,1/0,-1/0,0/0,0x8000/-1,abs(0x8000),-0x8000)
p("shift",1<<32,1<<-1,-1>>40,-1>>>40,1<<>33,shl(1,17),1>>-2)
p("tonum",tonum"123abc",tonum"0x1.8",tonum"0b101.1",tonum"-0x9000",tonum"1e3",tonum" 12 ",tonum"",tonum(true),tonum(false),tonum"ff",tonum("ff",1),tonum("0.5",2),tonum("zz",4),tonum"99999",tonum".5",tonum"5.",tonum"-",tonum"+5")
p("tostr",tostr(),tostr(nil),tostr(true),tostr(-0.5),tostr(1/3),tostr(32767.9999),tostr(1,1),tostr(1,2),tostr(1,3),tostr({}),tostr("x",1),tostr(0x.0001),tostr(100000>>8))
p("cat",1 ..2,0.1 .."",-1 .."x",1.50 .."")
s="hello" p("index",s[1],s[-1],s[9],s[0],s[1.5],s["1"])
p("sub",sub(s,2),sub(s,-3),sub(s,-3,-2),sub(s,2,nil),sub(s,3,1),sub(s,6,6),sub(s,0,2),sub(s,2,true),sub(s,2.7,3.9))
p("ord",ord(s),ord(s,-1),ord(s,9),n0(ord(s,1,0)),n0(ord(s,1,3)),n0(ord(s,4,5)),ord"",ord("a",nil))
t("ordnil",function() return ord(),ord(nil) end) t("chr",function() return chr(),#chr(1,2,3),chr"65",chr(321),chr(-191) end)
function j(x) local r="" for i,v in ipairs(x) do r..=type(v)..":"..tostr(v).."," end return r..#x end
p("split",j(split"1,2,a,,0x10, 3 ,4b"),j(split("ab12",2)),j(split("ab12",2,false)),j(split("abc","")),j(split""),j(split("a b"," ")),j(split("1,2",",",false)),j(split"\0,a\0b,1"))
t("splitnil",function() return split() end) t("splitnum",function() return j(split(123)) end)
q={1,2,3,nil,5} p("tbl",#q,count(q),count({1,2,1,1},1)) q={1,2,3}
p("add",add(q,4),add(q,9,1),add(q,7,nil),j(q),add(nil,1),n0(add(q)),#q,add(q,nil),#q)
p("addfar",t("addfar2",function() return add(q,1,99) end),j(q),t("add0",function() return add(q,5,0) end),j(q))
q={1,2,3,2} p("del",del(q,2),j(q),del(q,9),del(nil,1),deli(q),j(q),deli(q,nil),j(q),deli(q,9),deli(q,0),deli(q,1.5),j(q),deli({}))
q={1,2,3,4,5,6} r="" for v in all(q) do r..=v if (v%2==0) del(q,v) end p("alldel",r,j(q))
q={1,2,3,4} r="" foreach(q,function(v) r..=v del(q,v) end) p("foreachdel",r,j(q))
q={1,2,3} r="" for v in all(q) do r..=v if (v<3) add(q,v+3) end p("alladd",r) r="" for v in all(nil) do r="x" end for v in all({}) do r="y" end p("allnil",r)
q={} for i=1,3 do q[i]=i end r="" foreach(q,function(v) r..=v foreach(q,function(w) if (w==v) del(q,w) end) end) p("nested",r,j(q))
p("pack",pack().n,pack(nil,nil).n,select(-1,1,2,3),select("#"),n0(unpack({1,2,3},2)),n0(unpack({1,2,3},2,9)))
a=2 a/=7-4/2 p("prec",a) a=1 a+=a<0 and -1 or 1 p("prec2",a) a="x" a..="y".."z" p("prec3",a) a=7 a\=2 a^^=1 a>><=1 a|=8 p("prec4",a) a=3 a^=2 p("pow",a,2^-1,2^0.5,0^0,(-2)^3,(-2)^0.5,2^20)
if (a==9) ?"shown"
if a==9 do p("ifdo") end
i=0 while (i<3) i+=1
p("short",i,1!=2,~1,@0x5f2c,not 1==2,"a"<"b",#"\0abc")
p("cmp",1=="1",0==false,"10"+5,"0x10"*1,"1"..1)
c=0 function g() c+=1 return 1 end q={5} q[g()]+=1 p("once",c,q[1])
p("glyph",⬅️,➡️,⬆️,⬇️,🅾️,❎,░,█,▥)
p("minmax",min(),min(5),min(3,"2"),max(-1),mid(3,1,2),mid(1,5),flr"3.7",ceil(-0.5),flr(-0.5),sgn(0),sgn(-0.1),min(nil,3))
t("concatnil",function() return "a"..nil end) t("arith",function() return nil+1 end) t("concattbl",function() return "a"..{} end)
poke(0x4300,1,2,3,256,-1) p("peek",peek(0x4300,5)) p("peek2",%0x4300,$0x4300,peek2(0x4300,2)) poke4(0x4300,1.5) p("poke4",@0x4300,peek4(0x4300)) p("peekstr",@"17152",n0(peek(0x4300,0)))
p("fget",fget(300),fget(-1),fget(1,9),fget(1)) fset(1,3,true) fset(2,5) p("fset",fget(1),fget(2),fget(2,2)) p("mget",mget(-1,0),mget(0,-1),mget(200,0),mget(0,64),sget(-1,0),sget(128,0))
p("pget",pget(-1,0),pget(200,5)) pset(3,3,"7") p("strcol",pget(3,3)) color"8" pset(4,4) p("color",pget(4,4),color(3),color())
p("ret",camera(5,6),camera(),n0(cursor(1,2)),n0(clip(1,2,3,4)),n0(clip()),n0(fillp(1)),fillp(),n0(pal(1,2)),pal(1,3),pal(),n0(palt(1,true)),palt())
p("printret",print("abc",0,0),print("",0,0),print("a\nbcd",10,20),print("\^waa",0,0),print("a\*0bc",0,0),print("a\*5\nb",0,0),print("a\tb",0,0),print("ab",-20,0),print("⬅️",0,0))
cls() pal(1,-15,1) p("neg",@0x5f11) pal(1,140,1) p("sec",@0x5f11) pal(nil) p("palnil",@0x5f11) pal(2,30) p("pal30",@0x5f02) palt(3,true) p("palt",@0x5f03) pal({[0]=5,6,7},1) p("paltbl",@0x5f10,@0x5f11,@0x5f12,@0x5f13) pal() palt(0b1010000000000000) p("paltbits",@0x5f00,@0x5f01,@0x5f02) palt()
co=cocreate(function(x) local y,z=yield(x+1,7) return y+z,9 end) p("co",coresume(co,1)) p("co2",coresume(co,3,4)) p("co3",costatus(co),coresume(co))
co=cocreate(function() local k=cocreate(function() yield(1) yield(2) end) for i=1,3 do local ok,v=coresume(k) yield(v) end end) for i=1,4 do p("nest",coresume(co)) end
m=setmetatable({},{__index=function(_,k) return k.."!" end,__tostring=function() return "meta" end,__len=function() return 42 end,__call=function(_,x) return x*2 end,__concat=function() return "cc" end}) p("meta",m.foo,tostr(m),#m,m(4),m.."x",rawlen(m),rawget(m,"foo"))
function env() local _ENV={q=5} return q end p("env",env()) do local _ENV=setmetatable({zz=1},{__index=_ENV}) p("env2",zz,abs(-2)) end
goto skip
p("notskipped")
::skip::
x=1 y=2 x,y=y,x p("swap",x,y) p("long",[==[a]]b]==],#[[
x]]) --[[ comment ]] p("after")
p("type",type(),type(nil),type(p),n0(type())) p("inext",next({}),ipairs{} and 1) p("chrs","\65\x42","\z
  z")
p("time",time()==t and 1 or 0,stat(5)>0,stat(6),stat(100),stat(101)) p("cart",cartdata and 1)
memset(0x4300,0xab,4) p("memset",$0x4300) memcpy(0x4301,0x4300,3) p("reload",@0x8000,@0xffff) poke(0x10000,1) p("wrap",@0) poke(-1,9) p("wrap2",@0xffff)
