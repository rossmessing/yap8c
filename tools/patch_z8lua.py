#!/usr/bin/env python3
"""patch_z8lua.py FOLDER makes yap8c's changes in a fresh copy of z8lua.
With --check it fetches the version that we started from, changes it, and compares it with third_party/z8lua."""
import filecmp, os, pathlib, subprocess, sys, tempfile
UPSTREAM, BASE = 'https://github.com/samhocevar/z8lua', '4a7089ea55556aef95a82a618d7bf19c1be1b568'  # 14 November 2024
if sys.argv[1:] == ['--check']:
    ours = pathlib.Path(__file__).resolve().parent.parent / 'third_party/z8lua'
    with tempfile.TemporaryDirectory() as t:
        git = lambda *a: subprocess.run(['git', '-C', t, '-c', 'core.autocrlf=false', *a], check=True, stdout=subprocess.DEVNULL)
        git('init', '-q'); git('fetch', '-q', '--depth', '1', UPSTREAM, BASE); git('checkout', '-q', 'FETCH_HEAD')
        subprocess.run([sys.executable, __file__, t], check=True)
        bad = [p.name for p in sorted(ours.iterdir()) if not p.name.startswith('yap8c_') and
               not ((pathlib.Path(t) / p.name).exists() and filecmp.cmp(p, pathlib.Path(t) / p.name, False))]
    print('z8lua: ' + (f'not what this script makes: {", ".join(bad)}' if bad else 'what this script makes'))
    sys.exit(bool(bad))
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

# Short statements can hold others: 'if (a) if (b) ?"x"'. One line end closes them all.
sub('llex.h', [("  int braces;  /* braces context */", "  int braces;  /* braces context */\n  int shorts;  /* yap8c: short statements that this line is inside */")])
sub('llex.c', [("  ls->braces = -1;\n", "  ls->braces = -1;\n  ls->shorts = 0;\n")])
EAT = "(ls->t.token == TK_EOL || ls->t.token == TK_EOS)\n    luaX_next(ls);  /* eat EOL or EOS */"
s = (d/'lparser.c').read_text()
assert s.count("else if " + EAT) == 2
s = s.replace("else if " + EAT, "else if (ls->t.token == TK_EOL || ls->t.token == TK_EOS)\n    closeshort(ls);  /* eat EOL or EOS */")
(d/'lparser.c').write_text(s)
sub('lparser.c', [
("static void whilestat (LexState *ls, int line) {", """/* yap8c: eats the end of the line, unless another short statement needs it */
static void closeshort (LexState *ls) {
  if (ls->shorts == 0) luaX_next(ls);
}


static void whilestat (LexState *ls, int line) {"""),
("  if (short_while)\n    ls->emiteol = 1;\n  else\n    checknext(ls, TK_DO);\n  block(ls);\n", "  if (short_while) {\n    ls->emiteol = 1;\n    ls->shorts++;\n  }\n  else\n    checknext(ls, TK_DO);\n  block(ls);\n  ls->shorts -= short_while;\n"),
("  if (short_if)\n    ls->emiteol = 1;\n", "  if (short_if) {\n    ls->emiteol = 1;\n    ls->shorts++;\n  }\n"),
("    block(ls);  /* `else' part */\n", "    block(ls);  /* `else' part */\n  ls->shorts -= short_if;\n"),
])
sub('lparser.c', [
("  if (!testnext(ls, TK_EOS)) /* check that we are at EOL or EOS */\n    check_match(ls, TK_EOL, '?', line);\n", "  if (ls->t.token == TK_EOL || ls->t.token == TK_EOS)\n    closeshort(ls);\n  else\n    check_match(ls, TK_EOL, '?', line);  /* we expected EOL */\n"),
("  checknext(ls, ')');\n  statlist(ls);\n  new_fs.f->lastlinedefined", "  checknext(ls, ')');\n  int shorts = ls->shorts;\n  ls->shorts = 0;  /* yap8c: a function has lines of its own */\n  statlist(ls);\n  ls->shorts = shorts;\n  new_fs.f->lastlinedefined"),
])

# sin just below a quarter turn read one entry past the end of its table.
sub('lpico8lib.c', [("frombits((a >> 2 << 4) + sintable[a >> 2]);", "frombits((a >> 2 << 4) + (a >> 2 < 0x1000 ? sintable[a >> 2] : 0));")])

# ---- odd arguments, as PICO-8 0.2.7 treats them (tests/ref/quirks.p8) ----
sub('lpico8lib.c', [("    if (lua_isnumber(l, 2)) {\n        size", "    if (lua_type(l, 2) == LUA_TNUMBER) {  /* \"1\" is a separator */\n        size")])
sub('lvm.c', [("int address = int(a) & 0x7fff;", "int address = int(a);")])
sub('lvm.c', [
("#define PEEK(ram, address) (ram && (address < 0x8000) ? ram[address] : 0)", "#include \"yap8c_memory.h\"\n#define PEEK(ram, address) (ram ? ram[yap8c_where(ram, address)] : 0)  /* yap8c: all 64k can be read */"),
("    int k = cast_int(nvalue(key));\n", "    TValue n;  /* yap8c: s[\"2\"] works, and s.x is nil */\n    const TValue *num = luaV_tonumber(key, &n);\n    if (num == NULL) { setnilvalue(val); return; }\n    int k = cast_int(nvalue(num));\n"),
])
sub('lpico8lib.c', [
("auto q = (std::abs(int64_t(y.bits())) << 16)", "const int64_t high = y.bits() == INT32_MIN ? INT32_MAX : std::abs(int64_t(y.bits()));\n        auto q = (high << 16)"),
("    // Emulate a bug in PICO-8 with e.g. atan2(1, 0x8000)\n    if (x && y.bits() == int32_t(0x80000000)) bits = -bits & 0xffff;\n", ""),
("""                char buffer[9];
                for (size_t i = 0; s[i] != '\\0'; ++i) {
                    buffer[i] = isxdigit(s[i]) ? s[i] : '0';
                }
                uint32_t bits = strtol(buffer, NULL, 16);
                if (flags & 0x2) bits >>= 16;
                lua_pushnumber(l, (lua_Number)bits);
                return 1;""", """                uint32_t bits = 0;
                for (; *s; ++s)
                    bits = bits << 4 | (isdigit((unsigned char)*s) ? *s - '0' : isxdigit((unsigned char)*s) ? (*s | 32) - 'a' + 10 : 0);
                lua_pushnumber(l, lua_Number::frombits(flags & 0x2 ? bits : bits << 16));
                return 1;"""),
("""                bits >>= 16;
                lua_pushnumber(l, (lua_Number)bits);
                return 1;""", """                lua_pushnumber(l, lua_Number::frombits(bits));
                return 1;"""),
("            // If parsing failed, PICO-8 returns nothing\n            if (!luaO_str2d(s, strlen(s), &ret)) return 0;\n", "            // If parsing failed, PICO-8 returns nothing, or 0 with flag 4\n            if (!luaO_str2d(s, strlen(s), &ret)) {\n                if (!(flags & 0x4)) return 0;\n                ret = 0;\n            }\n"),
("    char const *s = luaL_checklstring(l, 1, &len);\n    if (!lua_isnone(l, 3)) {", "    char const *s = lua_tolstring(l, 1, &len);\n    if (!s) { lua_pushnil(l); return 1; }\n    if (!lua_isnone(l, 3)) {"),
("        if (!lua_isnumber(l, 2)) return 0;\n", "        if (!lua_isnumber(l, 2)) { lua_pushnil(l); return 1; }\n"),
("""    if (n < 0 || size_t(n) >= len || count < 1)
        return 0;
    if (size_t(n + count) > len)
        count = len - n;
""", """    if (count < 1)
        return 0;
"""),
("        lua_pushnumber(l, uint8_t(s[n + i]));\n", "        if (n + i >= 0 && size_t(n + i) < len) lua_pushnumber(l, uint8_t(s[n + i]));\n        else lua_pushnil(l);\n"),
("    if (lua_isnil(l, 1)) {\n        return 0;\n    }\n    size_t count = 0, hlen;\n    char const *haystack = luaL_checklstring(l, 1, &hlen);", "    size_t count = 0, hlen;\n    char const *haystack = lua_tolstring(l, 1, &hlen);"),
])

sub('llex.h', [('  int shorts;  /* yap8c: short statements that this line is inside */', '  int shorts;  /* yap8c: short statements that this line is inside */\n  int ragged;  /* yap8c: did a space or comment come before the end of the line? */')])
sub('llex.c', [('  ls->shorts = 0;\n', '  ls->shorts = 0;\n  ls->ragged = 0;\n')])
sub('llex.c', [("  luaZ_resetbuffer(ls->buff);\n  for (;;) {\n    switch (ls->current) {\n      case '\\n': case '\\r': {  /* line breaks */\n", "  luaZ_resetbuffer(ls->buff);\n  int last = ls->current;\n  for (;;) {\n    switch (ls->current) {\n      case '\\n': case '\\r': {  /* line breaks */\n        ls->ragged = last != '\\n' && last != '\\r';\n")])
sub('lparser.c', [("  if (ls->t.token == TK_EOL || ls->t.token == TK_EOS)\n    closeshort(ls);\n  else\n    check_match(ls, TK_EOL, '?', line);", '  if (ls->t.token == TK_EOL && ls->shorts && ls->ragged) {\n    /* PICO-8 0.2.7: after \'if (x) ?"y" --z\' the next line belongs to the \'if\' too */\n    ls->emiteol = 1;\n    luaX_next(ls);\n  }\n  else if (ls->t.token == TK_EOL || ls->t.token == TK_EOS)\n    closeshort(ls);\n  else\n    check_match(ls, TK_EOL, \'?\', line);')])
sub('lparser.c', [('static void shortprint (LexState *ls) {\n  int line = ls->linenumber;\n  FuncState *fs = ls->fs;\n\n  /* same as suffixedexp() except we push "print" first */\n  expdesc f;\n', 'static void shortcall (LexState *ls, expdesc *v) {\n  int line = ls->linenumber;\n  FuncState *fs = ls->fs;\n\n  /* same as suffixedexp() except we push "print" first */\n  expdesc f;\n')])
sub('lparser.c', [('  init_exp(&f, VCALL, luaK_codeABC(fs, OP_CALL, base, nparams+1, 2));\n  luaK_fixline(fs, line);\n  fs->freereg = fs->nactvar;\n}\n', '  init_exp(v, VCALL, luaK_codeABC(fs, OP_CALL, base, nparams+1, 2));\n  luaK_fixline(fs, line);\n  fs->freereg = base + 1;\n}\n\n\nstatic void shortprint (LexState *ls) {\n  expdesc v;\n  shortcall(ls, &v);\n  ls->fs->freereg = ls->fs->nactvar;\n}\n')])
sub('lparser.c', [('static void simpleexp (LexState *ls, expdesc *v) {\n', 'static void shortcall (LexState *ls, expdesc *v);\n\n\nstatic void simpleexp (LexState *ls, expdesc *v) {\n')])
sub('lparser.c', [('    default: {\n      suffixedexp(ls, v);\n      return;', '    case TK_PRINT: {  /* yap8c: \'x = ?"text"\' gives one value */\n      shortcall(ls, v);\n      luaK_setoneret(ls->fs, v);\n      return;\n    }\n    default: {\n      suffixedexp(ls, v);\n      return;')])
sub('lparser.c', [("  if (short_if && ls->t.token == TK_DO) ls->t.token = TK_THEN;  /* yap8c: PICO-8 accepts 'if (x) do' */", "  if (ls->t.token == TK_DO) ls->t.token = TK_THEN;  /* yap8c: PICO-8 accepts 'if x do' and 'elseif x do' */")])
sub('lvm.c', [('        setnvalue(ra, luai_numsub(L, nvalue(ra), nvalue(pstep)));\n        ci->u.l.savedpc += GETARG_sBx(i);\n', '        /* yap8c: test the first pass here. Stepping back first would wrap round when\n        ** the loop starts near -32768. A step of 0 never runs. */\n        lua_Number first = nvalue(ra);\n        lua_Number step = nvalue(pstep);\n        g->cpu += yap8c_opcost[OP_FORLOOP];\n        if (luai_numlt(L, 0, step) ? luai_numle(L, first, nvalue(plimit))\n                                   : luai_numlt(L, step, 0) && luai_numle(L, nvalue(plimit), first)) {\n          setnvalue(ra+3, first);\n        }\n        else\n          ci->u.l.savedpc += GETARG_sBx(i) + 1;  /* over the body and FORLOOP */\n')])
sub('lpico8lib.c', [('    // PICO-8 seems to top out at allowing 248 arguments\n    char s[248];\n    size_t numargs = lua_gettop(l);\n    if (numargs > sizeof(s)) numargs = sizeof(s);\n    for (size_t i = 0; i < numargs; i++) {\n        s[i] = (char)(uint8_t)lua_tonumber(l, i + 1);\n    }\n    lua_pushlstring(l, s, numargs);\n    return 1;\n', '    // yap8c: any number of arguments, as in chr(peek(0x8000, 5000))\n    int numargs = lua_gettop(l);\n    luaL_Buffer buffer;\n    char *s = luaL_buffinitsize(l, &buffer, numargs + 1);\n    for (int i = 0; i < numargs; i++) {\n        s[i] = (char)(uint8_t)lua_tonumber(l, i + 1);\n    }\n    luaL_pushresultsize(&buffer, numargs);\n    return 1;\n')])
sub('fix32.h', [('    static fix32 pow(fix32 x, fix32 y) { return fix32(std::pow(double(x), double(y))); }\n', '    // yap8c: as PICO-8 does it, step by step in fixed point: whole powers by squaring,\n    // then one square root for every bit of the fraction.\n    static fix32 pow(fix32 x, fix32 y)\n    {\n        if (y.bits() < 0) { x = fix32(1) / x; y = -y; }\n        const uint32_t e = uint32_t(y.bits());\n        fix32 r(1), q = x;\n        for (uint32_t n = e >> 16; n; n >>= 1) { if (n & 1) r = r * q; q = q * q; }\n        for (uint32_t f = e & 0xffff; f; f = f << 1 & 0xffff) {\n            x = frombits(x.bits() > 0 ? int32_t(std::sqrt(double(int64_t(x.bits()) << 16))) : 0);\n            if (f & 0x8000) r = r * x;\n        }\n        return r;\n    }\n')])
sub('luaconf.h', [('#define luai_hashnum(i,n) (i = (n * z8::fix32::frombits(2654435769u)).bits())',
 '#define luai_hashnum(i,n) (i = (n).bits()) /* yap8c: as PICO-8, so pairs() visits numbers in the same order */')])

# ---- robustness: carts come from strangers ----
sub('lstate.h', [("  int preempting;         /* yap8c: current yield is a preemption, not the cart's */",
"""  int preempting;         /* yap8c: 1 when the current yield is a preemption, 2 when it is a request
                             to the machine (flip, stop, load), 0 when it is the cart's own */
  unsigned int stuck;     /* yap8c: cycle count when a frame ran out where it can't yield, or 0 */""")])
sub('lstate.c', [("  g->preempting = 0;\n", "  g->preempting = 0;\n  g->stuck = 0;\n")])
sub('ldebug.h', [("LUAI_FUNC l_noret luaG_errormsg (lua_State *L);", "LUAI_FUNC l_noret luaG_errormsg (lua_State *L);\nLUAI_FUNC void luaG_overtime (lua_State *L);")])
sub('ldebug.c', [("l_noret luaG_runerror (lua_State *L, const char *fmt, ...) {", """/*
** yap8c: called when a frame's budget ran out inside a call that cannot yield, such as
** a comparison made by del() or a menu item. It may go on for two seconds of PICO-8 time.
*/
void luaG_overtime (lua_State *L) {
  global_State *g = G(L);
  if (g->stuck == 0) g->stuck = g->cpu | 1;
  if (g->cpu - g->stuck > (16u << 20) && g->cpu > g->stuck)
    luaG_runerror(L, "this function never ends");
  g->cpulimit = g->cpu + 256;
}


l_noret luaG_runerror (lua_State *L, const char *fmt, ...) {""")])
sub('lvm.c', [("""  if (L->nny > 0) {
    g->cpulimit = g->cpu + 256;
    return;
  }
""", """  if (L->nny > 0) {
    luaG_overtime(L);
    return;
  }
"""),
# byte by byte, as PICO-8, whatever language the frontend has set
("    int temp = strcoll(l, r);\n", "    int temp = strcmp(l, r);  /* yap8c: not strcoll, which depends on the locale */\n")])
sub('lpico8lib.c', [
("    charge(l, lua_isnoneornil(l, 3) ? 2 : 2 * lua_tointeger(l, 3));\n", "    charge(l, lua_isnoneornil(l, 3) ? 2 : lua_tointeger(l, 3) > 0 ? 2 * lua_tointeger(l, 3) : 0);\n"),
("    lua_checkstack(l, count);\n", "    luaL_checkstack(l, count, \"too many results\");\n"),
("uint32_t bits = strtol(s, NULL, 10);", "uint32_t bits = uint32_t(strtoll(s, NULL, 10));  // long is 32 bits on some systems"),
])
sub('fix32.h', [
('      : m_bits(int32_t(int64_t(d * 65536.0)))\n    {}\n',
 "    {\n        // yap8c: what doesn't fit becomes the nearest number that does, as in PICO-8. By itself that depends on the processor.\n        d *= 65536.0;\n        m_bits = int32_t(d >= 9223372036854775807.0 ? INT64_MAX : d <= -9223372036854775808.0 ? INT64_MIN : d == d ? int64_t(d) : 0);\n    }\n"),
("(uint32_t(x.bits()) >> (32 - y)));", "(uint32_t(x.bits()) >> (-y & 0x1f)));"),
("(x.bits() << (32 - y)));", "(x.bits() << (-y & 0x1f)));"),
])
# An address in the machine's own block, so it's the same on every run and says nothing about the device.
sub('lauxlib.c', [("""        lua_pushfstring(L, "%s: %p", luaL_typename(L, idx),
                                            lua_topointer(L, idx));
""", """        {
          char at[12];
          snprintf(at, sizeof at, "0x%08x", lua_iscfunction(L, idx) ? 0u :
                   (unsigned int)((size_t)lua_topointer(L, idx) & (YAP8C_ARENA_SIZE - 1)));
          lua_pushfstring(L, "%s: %s", luaL_typename(L, idx), at);
        }
""")])
# GCC sets this for 32-bit PCs. It packs values into doubles, which our numbers are not.
sub('luaconf.h', [("#undef LUA_MSASMTRICK\n", "#undef LUA_MSASMTRICK\n#undef LUA_NANTRICK // yap8c: only works for doubles\n")])
# 65537 is 1 to our numbers. Looked up as 65537 it's never found, so the table was rebuilt on every add().
sub('ltable.c', [('void luaH_setint (lua_State *L, Table *t, int key, TValue *value) {\n', 'void luaH_setint (lua_State *L, Table *t, int key, TValue *value) {\n  if (key > 0xffff) key -= 0x10000;  /* yap8c: the same number, or a full table is rebuilt every time */\n')])

# ---- flags, as PICO-8 0.2.7 reads them ----
sub('lpico8lib.c', [('            if (flags) {\n                uint32_t b = (uint32_t)x.bits();', '            if (flags & 0x3) {  /* yap8c: other bits mean nothing */\n                uint32_t b = (uint32_t)x.bits();')])
sub('lpico8lib.c', [('case LUA_TBOOLEAN: ret = lua_toboolean(l, 1) ? 1 : 0; break;\n        default: return 0;', 'case LUA_TBOOLEAN: ret = !lua_toboolean(l, 1) ? lua_Number(0) : lua_tointeger(l, 2) & 0x2 ? lua_Number::frombits(1) : lua_Number(1); break;\n        default: return 0;')])

# ---- constants, as PICO-8 0.2.7 stores them ----
sub('lcode.c', [('    lua_Number n = nvalue(idx);\n    lua_number2int(k, n);\n    if (luaV_rawequalobj(&f->k[k], v))\n      return k;\n', '    k = 0;  /* yap8c: PICO-8 only ever finds the first one again, and what comes after 256 is slower */\n    if (luaV_rawequalobj(&f->k[k], v))\n      return k;\n'), ('(op != OP_UNM && op != OP_BNOT && op != OP_LEN) ?', '(op != OP_UNM && op != OP_LEN) ?'), ('      if (isnumeral(e))  /* bnot constant? */\n        e->u.nval = luai_numbnot(NULL, e->u.nval);  /* fold it */\n      else {\n        luaK_exp2anyreg(fs, e);\n        codearith(fs, OP_BNOT, e, &e2, line);\n      }\n', '      luaK_exp2anyreg(fs, e);  /* yap8c: not folded, and stores a zero, as PICO-8 */\n      codearith(fs, OP_BNOT, e, &e2, line);\n')])

# ---- values made on the C stack: a number fills half of one, and the rest, whatever was there, would end up in save states ----
import re
for name in ('lapi.c', 'lcode.c', 'ldebug.c', 'lgc.c', 'lstate.c', 'ltable.c', 'lvm.c'):
    p = d / name
    p.write_text(re.sub(r'^( +)TValue (\w+)(?:, (\w+))?;', lambda m: m[1] + 'TValue ' + ', '.join(f'{v} = *luaO_nilobject' for v in m.groups()[1:] if v) + ';', p.read_text(), flags=re.M))

# Numbers and booleans fill all of a value, too. What was left of an address there could look like a different address, to number()
# in machine.cpp, and it differs between two players.
sub('lobject.h', [
("  { TValue *io=(obj); num_(io)=(x); settt_(io, LUA_TNUMBER); }", "  { TValue *io=(obj); val_(io).w=(unsigned int)lua_Number(x).bits(); settt_(io, LUA_TNUMBER); }  /* yap8c */"),
("  { TValue *io=(obj); val_(io).b=(x); settt_(io, LUA_TBOOLEAN); }", "  { TValue *io=(obj); val_(io).w=(unsigned int)(x); settt_(io, LUA_TBOOLEAN); }  /* yap8c */"),
("  int b;           /* booleans */\n", "  int b;           /* booleans */\n  size_t w;        /* yap8c: all of it */\n"),
])
sub('lobject.h', [("#define TValuefields	Value value_; int tt_\n", '#define TValuefields\tValue value_; ptrdiff_t tt_\t/* yap8c: an int would leave half of what was there */\n')])

# ---- the box (src/box) ----
sub('ldo.c', [('#include <setjmp.h>\n', '#ifndef __wasm__\n#include <setjmp.h>\n#endif\n'), ('#if defined(__cplusplus) && !defined(LUA_USE_LONGJMP)\n', '#if defined(__wasm__)\n/* yap8c: there are no jumps in the box, so src/box/box.cpp makes them outside. C is what it finds the way back by */\nextern "C" __attribute__((import_module("env"), import_name("host_try"))) void host_try (void (*f)(lua_State *, void *), lua_State *L, void *ud, void *c);\nextern "C" __attribute__((import_module("env"), import_name("host_throw"), noreturn)) void host_throw (void *c);\n#define LUAI_THROW(L,c)\t\thost_throw(c)\n#define LUAI_TRY(L,c,a)\t\thost_try(f, L, ud, c);\n#define luai_jmpbuf\t\tint  /* dummy variable */\n\n#elif defined(__cplusplus) && !defined(LUA_USE_LONGJMP)\n')])
sub('lparser.c', [('    case TK_BXOR: return OPR_BXOR;\n', "    case TK_BXOR: case '~': return OPR_BXOR;  /* yap8c: '~' as well, as in Lua 5.3 */\n")])
sub('lbaselib.c', [('  int i = luaL_checkint(L, 2);\n  luaL_checktype(L, 1, LUA_TTABLE);\n  i++;  /* next value */', "  int i = lua_type(L, 2) == LUA_TNUMBER ? lua_tointeger(L, 2) : 0;  /* yap8c: carts can call it as 'inext' */\n  luaL_checktype(L, 1, LUA_TTABLE);\n  i++;  /* next value */"), ('  {"ipairs", luaB_ipairs},\n', '  {"inext", ipairsaux},\n  {"ipairs", luaB_ipairs},\n')])
sub('ltm.c', [('"_idiv"', '"__idiv"'), ('"rotr"', '"__rotr"')])  # as in PICO-8
# In 'if (a) for ... do if (b) x() end', the outer 'if' still ends with the line.
sub('lparser.c', [("    ls->emiteol = 0;  /* close the short WHILE */", "    ls->emiteol = ls->shorts > 0;  /* close the short WHILE. yap8c: one around it still waits for the end of the line */"),
                  ("    ls->emiteol = 0;  /* close the short IF */", "    ls->emiteol = ls->shorts > 0;  /* close the short IF. yap8c: one around it still waits for the end of the line */")])
