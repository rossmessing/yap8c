pico-8 cartridge // http://www.pico-8.com
version 42
__lua__
-- checksums of arithmetic over many numbers of all sizes
function seq(s) local a=s return function() a=a*0x5.6789+0x1.2345 a^^=a>>>7 return a end end
function t(n,f)
 for sz=0,3 do
  local r,h,sh=seq(1.37+sz),0,({0,6,11,16})[sz+1]
  for i=1,3000 do
   local a,b=r()>>sh,r()>>(i%17)
   local v=f(a,b)
   if (type(v)!="number") v=v and 1 or 0
   h=(h<<>5)^^v
   if (i%500==0) flip()
  end
  printh(n..sz.." "..tostr(h,1))
 end
end
t("add",function(a,b) return a+b end) t("mul",function(a,b) return a*b end) t("div",function(a,b) return a/b end)
t("mod",function(a,b) return a%b end) t("idiv",function(a,b) return a\b end) t("pow2",function(a,b) return a^2 end)
t("pow3",function(a,b) return a^3 end) t("powhalf",function(a,b) return abs(a)^.5 end) t("pow",function(a,b) return abs(a)^(b%4) end) t("pown",function(a,b) return a^-1 end) t("pow2x",function(a,b) return 2^(b%15) end) t("powneg",function(a,b) return a^(b%3) end) t("powi",function(a,b) return a^(b\1%5) end)
t("sqrt",function(a,b) return sqrt(a) end) t("sqrta",function(a,b) return sqrt(abs(a)) end)
t("sin",function(a,b) return sin(a) end) t("cos",function(a,b) return cos(a) end) t("atan2",function(a,b) return atan2(a,b) end) t("atan2b",function(a,b) return atan2(b,a) end)
t("flr",function(a,b) return flr(a) end) t("ceil",function(a,b) return ceil(a) end) t("abs",function(a,b) return abs(a) end) t("sgn",function(a,b) return sgn(a) end) t("neg",function(a,b) return -a end)
t("shl",function(a,b) return a<<(b%20) end) t("shr",function(a,b) return a>>(b%20) end) t("lshr",function(a,b) return a>>>(b%20) end) t("rotl",function(a,b) return a<<>(b%20) end) t("rotr",function(a,b) return a>><(b%20) end)
t("shlb",function(a,b) return shl(a,b) end) t("shrb",function(a,b) return shr(a,b) end) t("lshrb",function(a,b) return lshr(a,b) end)
t("shrn",function(a,b) return a>>b end) t("shln",function(a,b) return a<<b end)
t("and",function(a,b) return a&b end) t("or",function(a,b) return a|b end) t("not",function(a,b) return ~a end)
t("lt",function(a,b) return a<b end) t("le",function(a,b) return a<=b end) t("mid",function(a,b) return mid(a,b,3) end)
t("tostr",function(a,b) return ord(tostr(a),-1) end) t("tonum",function(a,b) return tonum(tostr(a)) end) t("tonumb",function(a,b) return tonum("0x"..sub(tostr(a,1),3)) end)
t("divs",function(a,b) return 1/a end) t("div3",function(a,b) return a/3 end) t("mulk",function(a,b) return a*.1 end) t("modn",function(a,b) return a%-b end) t("idivn",function(a,b) return a\-b end) t("mod1",function(a,b) return a%1 end)
t("max",function(a,b) return max(a,b) end) t("rnd",function(a,b) srand(a) return rnd(b) end)
