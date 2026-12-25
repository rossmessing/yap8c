#!/usr/bin/env python3
"""Applies yap8c's changes to a pristine copy of z8lua. Run once after vendoring."""
import sys, pathlib
d = pathlib.Path(sys.argv[1])
def sub(name, pairs):
    p = d / name; s = p.read_text()
    for a, b in pairs:
        assert s.count(a) == 1, (name, s.count(a), a)
        s = s.replace(a, b)
    p.write_text(s)

sub('lstate.h', [("  lu_byte const *pico8memory;",
"""  unsigned int cpu;       /* yap8c: virtual cycles used since last reset */
  unsigned int cpulimit;  /* yap8c: preempt the cart at this many cycles */
  int preempting;         /* yap8c: current yield is a preemption, not the cart's */
  lu_byte const *pico8memory;""")])

sub('lstate.c', [
("#define luai_makeseed()\t\tcast(unsigned int, time(NULL))", "#define luai_makeseed()\t\t0x9e3779b9u"),
("  g->seed = makeseed(L);", "  g->seed = luai_makeseed();  /* yap8c: fixed, so table order is repeatable */"),
("  g->version = NULL;\n", "  g->version = NULL;\n  g->cpu = 0;\n  g->cpulimit = ~0u;\n  g->preempting = 0;\n  g->pico8memory = NULL;\n"),
])
s = (d/'lstate.c').read_text()
a = s.index("/*\n** Compute an initial seed as random"); b = s.index("/*\n** set GCdebt to a new value")
(d/'lstate.c').write_text(s[:a] + s[b:])

sub('ltable.c', [
("#define hashpointer(t,p)\thashmod(t, IntPoint(p))",
"""/* yap8c: hash the offset inside the aligned state block, not the address, so
** that traversal order is the same on every run and after a relocated load */
#define hashpointer(t,p)\thashmod(t, IntPoint(p) & (YAP8C_ARENA_SIZE - 1))"""),
("      return hashpointer(t, fvalue(key));",
 "      return hashmod(t, 0);  /* yap8c: code addresses vary between runs */"),
("/*\n** hash for lua_Numbers\n*/", "const void *luaH_dummynode (void) { return dummynode; }\n\n\n/*\n** hash for lua_Numbers\n*/"),
])
sub('ltable.h', [("LUAI_FUNC Table *luaH_new", "LUAI_FUNC const void *luaH_dummynode (void);\nLUAI_FUNC Table *luaH_new")])

s = (d/'lvm.c').read_text()
a = s.index("static void traceexec"); b = s.index("static void callTM")
s = s[:a] + """/*
** yap8c: the frame's cycle budget has run out. Yield so the host can finish the
** frame; the interrupted instruction runs when the cart is resumed. Inside a C
** call that cannot yield, carry on and try again shortly.
*/
static void preempt (lua_State *L, unsigned int cost) {
  global_State *g = G(L);
  CallInfo *ci = L->ci;
  if (L->nny > 0) {
    g->cpulimit = g->cpu + 256;
    return;
  }
  g->cpu -= cost;
  g->preempting = 1;
  ci->u.l.savedpc--;
  L->status = LUA_YIELD;
  ci->extra = savestack(L, ci->func);
  ci->func = L->top - 1;
  luaD_throw(L, LUA_YIELD);
}


""" + s[b:]
old = """    if ((L->hookmask & (LUA_MASKLINE | LUA_MASKCOUNT)) &&
        (--L->hookcount == 0 || L->hookmask & LUA_MASKLINE)) {
      Protect(traceexec(L));
    }
"""
assert s.count(old) == 1
s = s.replace(old, """    unsigned int cost = yap8c_opcost[GET_OPCODE(i)];
    if (l_unlikely((g->cpu += cost) >= g->cpulimit))
      preempt(L, cost);
""")
s = s.replace("  CallInfo *ci = L->ci;\n  LClosure *cl;", "  global_State *const g = G(L);\n  CallInfo *ci = L->ci;\n  LClosure *cl;")
s = s.replace('#include "lvm.h"\n', '#include "lvm.h"\n#include "yap8c_cost.h"\n\n#if defined(__GNUC__)\n#define l_unlikely(x)\t__builtin_expect(!!(x), 0)\n#else\n#define l_unlikely(x)\t(x)\n#endif\n',1)
(d/'lvm.c').write_text(s)

sub('lbaselib.c', [("static const luaL_Reg base_funcs[]", "/* yap8c: functions reachable only from call frames or iterators */\nextern const lua_CFunction yap8c_basecont[];\nconst lua_CFunction yap8c_basecont[] = {pcallcont, ipairsaux, _empty, NULL};\n\n\nstatic const luaL_Reg base_funcs[]")])
sub('luaconf.h', [("#ifndef lconfig_h\n#define lconfig_h\n", "#ifndef lconfig_h\n#define lconfig_h\n\n/* yap8c: size and alignment of the block holding a whole machine */\n#define YAP8C_ARENA_SIZE\t(8u << 20)\n")])

# ---- cycle costs, all measured with tools/calibrate.py on PICO-8 0.2.7 ----
CHARGE = "#define charge(L,n)\t(G(L)->cpu += (n))\n"

s = (d/'lvm.c').read_text()
old = """      vmcase(OP_POW,
        arith_op(luai_numpow, TM_POW);"""
assert s.count(old) == 1
s = s.replace(old, """      vmcase(OP_POW,
        if (ttisnumber(RKB(i)) && ttisnumber(RKC(i))) {  /* yap8c: cost depends on exponent */
          int e = nvalue(RKC(i)).bits();
          g->cpu += (e & 0xffff) ? 32 : e ? 16 : 0;
        }
        arith_op(luai_numpow, TM_POW);""")
old = "        Protect(luaV_concat(L, c - b + 1));\n        ra = RA(i);"
assert s.count(old) == 1
s = s.replace(old, """        Protect(luaV_concat(L, c - b + 1));
        if (ttisstring(base + b))
          g->cpu += (unsigned int)(rawtsvalue(base + b)->tsv.len >> 6) * 2;
        ra = RA(i);""")
(d/'lvm.c').write_text(s)

sub('lparser.c', [("""  luaK_exp2nextreg(fs, &e1);
  luaK_setoneret(ls->fs, &e1);
  luaK_storevar(ls->fs, v, &e1);""", """  /* yap8c: store directly, so that a+=1 compiles exactly like a=a+1 */
  luaK_storevar(ls->fs, v, &e1);""")])

sub('lparser.c', [('  short_if &= ls->t.token != TK_THEN && ls->t.token != TK_EOS\n', "  if (short_if && ls->t.token == TK_DO) ls->t.token = TK_THEN;  /* yap8c: PICO-8 accepts 'if (x) do' */\n  short_if &= ls->t.token != TK_THEN && ls->t.token != TK_EOS\n")])

s = (d/'lpico8lib.c').read_text()
s = s.replace('#include "lobject.h"\n', '#include "lobject.h"\n#include "lstate.h"\n\n' + CHARGE, 1)
for name, cost in {"ceil": "-1", "flr": "-1", "bnot": "-1", "band": "-2", "bor": "-2", "bxor": "-2", "shl": "-2",
                   "shr": "-2", "lshr": "-2", "rotl": "-2", "rotr": "-2", "sqrt": "28", "tostr": "40",
                   "tonum": "lua_type(l, 1) == LUA_TSTRING ? 4 : 0", "chr": "2 * lua_gettop(l)",
                   "ord": "lua_isnoneornil(l, 3) ? 2 : 2 * lua_tointeger(l, 3)",
                   "split": "lua_type(l, 1) == LUA_TSTRING ? 2 * (int)lua_rawlen(l, 1) : 0"}.items():
    sig = f"static int pico8_{name}(lua_State *l) {{\n"
    assert s.count(sig) == 1, name
    s = s.replace(sig, sig + f"    charge(l, {cost});\n")
(d/'lpico8lib.c').write_text(s)

s = (d/'lbaselib.c').read_text()
s = s.replace('#include "lualib.h"\n', '#include "lualib.h"\n#include "lstate.h"\n\n' + CHARGE, 1)
for f in ("pairs", "ipairs"):
    sig = f"static int luaB_{f} (lua_State *L) {{\n"
    assert s.count(sig) == 1
    s = s.replace(sig, sig + "  charge(L, 9);\n")
(d/'lbaselib.c').write_text(s)

s = (d/'luaconf.h').read_text()
a = s.index("#define lua_number2str(s,n) [&]() {"); b = s.index("}()", a) + 3
s = s[:a] + '#include "yap8c_num.h"\n#define lua_number2str(s,n) yap8c_num2str(s, (n).bits())' + s[b:]
(d/'luaconf.h').write_text(s)
