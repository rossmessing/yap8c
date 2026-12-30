#!/usr/bin/env python3
# yap8c - Copyright (C) 2026 yap8c contributors. GPL-3.0-or-later.
"""Makes src/box/box_core.c, the machine as code that can't leave its box: C++ -> WebAssembly (zig) -> C (wasm2c, from wabt).
Run it after changing the machine, Lua or src/box/guest.cpp. With --check it only says whether that is needed."""
import concurrent.futures, hashlib, os, pathlib, re, subprocess, sys
os.chdir(pathlib.Path(__file__).resolve().parent.parent)
OUT = pathlib.Path('src/box/box_core.c')
TMP = pathlib.Path('build/box')
ZIG, WABT = '0.17.1', '1.0.42'  # other versions write other code. GitHub has the same ones: .github/workflows/build.yml
MEMORY, STRIP = 0x4000000, 0x2000000  # BOX_SIZE and BOX_STRIP in runtime.h
LUA = sorted(pathlib.Path('third_party/z8lua').glob('*.c'))
SOURCES = LUA + sorted(p for p in pathlib.Path('src').glob('*.cpp') if p.name != 'files.cpp') + \
    [pathlib.Path('third_party/lodepng/lodepng.cpp'), pathlib.Path('src/box/guest.cpp')]
HEADERS = sorted([*pathlib.Path('third_party/z8lua').glob('*.h'), *pathlib.Path('src').glob('*.h'), pathlib.Path('src/box/front.h'),
                  pathlib.Path('third_party/lodepng/lodepng.h')])
FLAGS = ('-target wasm32-wasi -std=c++17 -O3 -w -DNDEBUG -DLUA_USE_LONGJMP -fno-exceptions -fno-strict-aliasing -fwrapv '
         '-Isrc -Ithird_party/z8lua -Ithird_party/lodepng').split()

def made_from():
    h = hashlib.sha256()
    for p in [*SOURCES, *HEADERS, pathlib.Path(__file__).relative_to(pathlib.Path.cwd()) if pathlib.Path(__file__).is_absolute() else pathlib.Path('tools/make_box.py')]:
        h.update(str(p).encode() + b'\0' + p.read_bytes() + b'\0')
    return h.hexdigest()

mark = f'// Made by tools/make_box.py from sources {made_from()}\n'
fresh = OUT.exists() and mark in OUT.open().read(2000)
if '--check' in sys.argv:
    print('box: made from these sources' if fresh else 'box: src/box/box_core.c is out of date. Run tools/make_box.py')
    sys.exit(not fresh)
if fresh and '--force' not in sys.argv:
    print('box: nothing has changed')
    sys.exit()

for program, want in (('zig version', ZIG), ('wasm2c --version', WABT)):
    try: got = subprocess.run(program.split(), capture_output=True, text=True).stdout.strip()
    except FileNotFoundError: got = 'missing'
    if got != want: sys.exit(f'box: needs {program.split()[0]} {want}, and this one is {got}')
TMP.mkdir(parents=True, exist_ok=True)
newest = max(p.stat().st_mtime for p in [*HEADERS, pathlib.Path('tools/make_box.py')])
def compile(p):
    o = TMP / (p.name.replace('.', '_') + '.o')
    if not o.exists() or o.stat().st_mtime < max(newest, p.stat().st_mtime):
        subprocess.run(['zig', 'c++', *FLAGS, '-x', 'c++', '-c', str(p), '-o', str(o)], check=True)
    return str(o)
with concurrent.futures.ThreadPoolExecutor(6) as pool:
    objects = list(pool.map(compile, SOURCES))
wasm = TMP / 'core.wasm'
subprocess.run(['zig', 'c++', '-target', 'wasm32-wasi', '-mexec-model=reactor', '-s', *objects, '-o', str(wasm),
                '-Wl,-z,stack-size=1048576', f'-Wl,--max-memory={MEMORY}', '-Wl,--export=__stack_pointer'], check=True)
subprocess.run(['wasm2c', str(wasm), '-n', 'core', '--no-debug-names', '-o', str(TMP / 'box_core.c')], check=True)

c = (TMP / 'box_core.c').read_text()
def once(a, b):
    global c
    if c.count(a) != 1: sys.exit(f'box: wasm2c writes something else now, where this was expected {c.count(a)} times:\n{a}')
    c = c.replace(a, b)
# The box has a fixed place and size, so no need to look them up at every access.
once('#define MEM_ADDR(mem, addr, n) &((mem)->data[addr])', '#define MEM_ADDR(mem, addr, n) (&box_memory[addr])')
once('''#define MEMCHECK_DEFAULT32(mem, local_memory_size, a, t) \\
  WASM_RT_CHECK_BASE(mem);                               \\
  if (UNLIKELY(a + (uint64_t)sizeof(t) > mem->size))     \\
    TRAP(OOB);''', '#define MEMCHECK_DEFAULT32(mem, local_memory_size, a, t) ')  # done by BOX_AT
# An address is a number the machine worked out and a fixed part, mostly the place of a field. Only the first needs a check, because
# behind the box there is a strip as large as any fixed part. So the check of one field does for all others of the same object.
c, n = re.subn(r'\(u64\)\((var_\w+)\)(?: \+ (\d+)u)?\)', lambda m: f'BOX_AT({m[1]}, {m[2] or 0}u))', c)
c, n2 = re.subn(r'\(u64\)\((var_\w+)\)(?: \+ (\d+)u)?, ', lambda m: f'BOX_AT({m[1]}, {m[2] or 0}u), ', c)
accesses = len(re.findall(r'_default32\(wasm_rt_local_memory_base', c))
if n + n2 != accesses or accesses != c.count('BOX_AT('): sys.exit(f'box: {accesses} memory accesses, but {n + n2} with checks')
if max(map(int, re.findall(r'BOX_AT\(var_\w+, (\d+)u\)', c))) + 8 > STRIP: sys.exit('box: a fixed part of an address is larger than BOX_STRIP')
# There is one box, so nothing has to be reached through a pointer to it.
once('  (LIKELY((x) < table.size && ft == table.data[x].func_type) || \\\n', '  (LIKELY((x) < BOX_TABLE && ft == box_table[x].func_type) || \\\n')
once('((t)table.data[x].func)(__VA_ARGS__)', '((t)box_table[x].func)(__VA_ARGS__)')
c, n = re.subn(r'instance->w2c_T0\.data\[var_i\d+\]\.module_instance', '0', c)
if not n: sys.exit('box: calls through the table look different now')
c = c.replace('instance->', 'box_core.')

# ---- what could go on forever: loops, and functions that call themselves in some way ----
start = c.index('\nvoid w2c_core_0x5Finitialize(w2c_core* instance) {')  # first come the exports, which only call others
FUNCTION = re.compile(r'^(?:static )?\w+ (w2c_core_\w+)\(w2c_core\* instance[^;{]*\) \{\n.*?^\}$', re.M | re.S)
table = re.findall(r'wrap_(w2c_core_\w+), \{NULL\}', c)
calls = {}
for m in FUNCTION.finditer(c, start):
    to = set(re.findall(r'\b(w2c_core_\w+)\(instance', m[0]))
    if 'CALL_INDIRECT(' in m[0]: to.add('table')
    if 'w2c_env_host_try(' in m[0]: to.add('w2c_core_box_call')
    calls[m[1]] = to
calls['table'] = set(table)
missing = set().union(*calls.values()) - calls.keys()
if not table or missing: sys.exit(f'box: these functions were not found: {missing}')
order, low, stack, around = {}, {}, [], set()  # Tarjan's way to find circles
sys.setrecursionlimit(10000)
def visit(f):
    order[f] = low[f] = len(order)
    stack.append(f)
    for g in calls[f]:
        if g not in order: visit(g)
        if g in stack: low[f] = min(low[f], low[g])
    if low[f] == order[f]:
        circle = stack[stack.index(f):]
        del stack[-len(circle):]
        if len(circle) > 1 or f in calls[f]: around.update(circle)
for f in calls:
    if f not in order: visit(f)
loops = 0
def limit(m):
    global loops
    text, n = re.subn(r'goto (var_L\d+);', r'BOX_LOOP(\1);', m[0])  # loops are the only jumps back
    loops += n
    if 'FUNC_PROLOGUE' not in text and not n and len(calls[m[1]]) == 1 and m[1] not in table: return text  # an export
    if text.count('  FUNC_PROLOGUE;') != 1 or text.count('  FUNC_EPILOGUE;') != 1: sys.exit(f'box: {m[1]} looks different now')
    deep = m[1] in around
    return (text.replace('  FUNC_PROLOGUE;', '  BOX_DEEPER;' * deep + '  BOX_COUNT;' * (n > 0))
            .replace('  FUNC_EPILOGUE;', '  BOX_COUNTED;' * (n > 0) + '  BOX_BACK;' * deep))
c = c[:start] + FUNCTION.sub(limit, c[start:])
if re.search(r'goto var_L', c) or c.count('BOX_LOOP(') != loops: sys.exit('box: a loop has no limit')
# Copying a lot at once takes time as well.
once('    uint64_t res = checked_add_u64(offset, len); \\\n', '    uint64_t res = checked_add_u64(offset, len); \\\n    BOX_MANY(len);                               \\\n')
build = int(hashlib.sha256(wasm.read_bytes()).hexdigest()[:8], 16)
head = '''// The machine in its box. Don't change this file: it is made from the readable sources in src and third_party.
''' + mark + '''#include "runtime.h"
'''
h = (TMP / 'box_core.h').read_text().replace('#include "wasm-rt.h"', '#include "runtime.h"')
exports = re.findall(r'^(\w+) w2c_core_(box_\w+)\((.*)\);$', h, re.M)
c += f'''
#ifndef BOX_FAST
const uint32_t box_build = 0x{build:08x}u;
#endif
const struct box_calls BOX_CALLS = {{init_tables, wasm2c_core_instantiate, w2c_core_0x5Finitialize, {', '.join('w2c_core_' + n for _, n, _ in exports)}}};
'''
h += '''
// The functions are there twice: with all checks, and without, for what is known to be harmless. Both work on the same memory.
struct box_calls {
  void (*use)(w2c_core*);  // puts these functions into the table
  void (*instantiate)(w2c_core*, struct w2c_env*, struct w2c_wasi__snapshot__preview1*);
  void (*initialize)(w2c_core*);
''' + ''.join(f'  {r} (*{n})({a});\n' for r, n, a in exports) + '''};
#ifdef __cplusplus
extern "C" {
#endif
BOX_OURS const struct box_calls box_checked, box_fast;
BOX_OURS w2c_core box_core;
#ifdef __cplusplus
}
#endif
'''
OUT.write_text(head + c)
OUT.with_suffix('.h').write_text('// Made by tools/make_box.py, as box_core.c\n' + h)
public = re.findall(r'^[\w*]+ (w2c_core_\w+|wasm2c_core_\w+)\(', h, re.M)
OUT.with_name('box_fast.c').write_text('// Made by tools/make_box.py: box_core.c without its checks, under other names\n#define BOX_FAST\n' +
    ''.join(f'#define {n} fast_{n}\n' for n in public) + '#include "box_core.c"\n')
print(f'box: {accesses} memory accesses, {loops} loops, {len(around) - 1} of {len(calls) - 1} functions in circles, {wasm.stat().st_size >> 10} KB of WebAssembly, {OUT.stat().st_size >> 10} KB of C, build {build:08x}')
