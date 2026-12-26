#!/usr/bin/env python3
"""cpu_carts.py OUTDIR CART.p8...: copies of carts that print their CPU use after every eighth _draw."""
import sys, os
add = '''
do local p,s,n,l,w=printh,stat,0 w=function() if _draw and _draw!=l then local d=_draw l=function(...) d(...) n+=1 if n%8==0 then p("D"..n.." "..s(1).." "..s(7)) end end _draw=l end end
local u,i=_update60 and "_update60" or "_update",_init w() if i then _init=function(...) i(...) w() end end end'''
for f in sys.argv[2:]:
    s = open(f, encoding="utf8", errors="surrogateescape").read(); i = s.index("\n__gfx__")
    open(os.path.join(sys.argv[1], os.path.basename(f).split(".")[0] + "u.p8"), "w", encoding="utf8", errors="surrogateescape").write(s[:i] + add + s[i:])
