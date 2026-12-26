#!/usr/bin/env python3
"""seeded.py yap8c_run OUT_FOLDER CART...: copies of carts that play the same everywhere, for comparing
players. NAME.1.p8 has its own random numbers and scripted buttons, NAME.2.p8 only the random numbers,
NAME.3.p8 only srand(1), NAME.4.p8 nothing: a cart close to PICO-8's size limit has no room for more."""
import concurrent.futures, os, subprocess, sys
RND = '''do local a,b,f,y=1,1,flr,type function srand(x) x=f(x) a=x%1024 b=x%1021 end function rnd(n) if y(n)=="table" then return n[f(rnd(#n))+1] end a=(a*29+7)%1024 b=(b*31+5)%1021 return (a+b)%1024/1024*(n or 1) end end '''
BTN = '''do local t,f=t,flr local function g(i,p,h) if p and p!=0 then return false end local q=f(t()*60+.5) local k=q\\2%45==20 and (q\\90%3==2 and 32 or 16) or q\\60%6<4 and (not h or q%16<2) and q>240 and 1<<(1+q\\60)%4 or 0 if i==nil then return k end return i<6 and k&1<<i!=0 end function btn(i,p) return g(i,p) end function btnp(i,p) return g(i,p,1) end end '''
run, out, carts = sys.argv[1], sys.argv[2], sys.argv[3:]
def go(a):
    k, f = a
    s = subprocess.run([run, "--text", f], capture_output=True).stdout
    if b"__lua__\n" not in s: return f"c{k:03}\tunreadable\t{os.path.basename(f)}"
    for n, code in enumerate((RND + BTN, RND, "srand(1) "), 1):
        open(f"{out}/c{k:03}.{n}.p8", "wb").write(s.replace(b"__lua__\n", b"__lua__\n" + ('printh"cart started" ' + code).encode(), 1))
    open(f"{out}/c{k:03}.4.p8", "wb").write(s)
    return f"c{k:03}\tok\t{os.path.basename(f)}"
with concurrent.futures.ThreadPoolExecutor(8) as e: print("\n".join(e.map(go, enumerate(carts))))
