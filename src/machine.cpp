// yap8c - Copyright (C) 2026 yap8c contributors. GPL-3.0-or-later.
#include "machine.h"
#include "api.h"
#include "draw.h"
#include "yap8c_num.h"
#include "relocate.h"
#include "lua.h"
#include "lauxlib.h"
#include "lopcodes.h"
#include "lstate.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <algorithm>
#include <map>
#include <memory>
#include <new>
#include <utility>
#include <vector>
#ifdef _WIN32
#define NOMINMAX
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <malloc.h>
#elif !defined __wasm__
#include <sys/mman.h>
#endif

namespace yap8c {

static constexpr size_t BLOCK = YAP8C_ARENA_SIZE;

// Added after the cart's own code, as PICO-8 does, so that it sees the cart's locals. A function of its own,
// because names after a function's 256th are slower, which PICO-8's loop doesn't notice.
static const char LOOP[] =
    "\nreturn(function(_y8step,_y8due,_y8flip) if _init then _init() end "
    "while _update60 or _update or _draw do "
    "repeat _y8step(_update60) if _update60 then _update60() elseif _update then _update() else _y8due(1) end until _y8due() "
    "if _draw then _draw() end _y8flip() end end)(...)";

// PICO-8 makes these local to every cart, so they still work where _ENV is replaced.
// Same line as the cart's first, which keeps line numbers right.
#define NAMES \
    "add,atan2,band,bnot,bor,bxor,ceil,chr,circ,circfill,clip,color,cos,del,deli," \
    "fget,fillp,flr,fset,line,lshr,max,memcpy,memset,mget,mid,min,mset,ord,oval," \
    "ovalfill,pal,palt,peek,peek2,peek4,pget,poke,poke2,poke4,pset,rect,rectfill," \
    "rotl,rotr,sget,shl,shr,sin,spr,srand,sset,sspr,sub,time,tline,tonum,tostr"
// A function's constants after its 256th cost an extra instruction each time, and PICO-8 has used up about twice as many as
// there are names here before a cart begins. The numbers are only there to count as constants. They are never reached.
static const char HEAD[] = "local " NAMES "=" NAMES " do goto _y8 local _y8x={"
    ".1,.1,.1,.1,.1,.1,.1,.1,.1,.1,.1,.1,.1,.1,.1,.1,.1,.1,.1,.1,.1,.1,.1,.1,.1,.1,.1,.1,.1,.1,.1,"
    ".1,.1,.1,.1,.1,.1,.1,.1,.1,.1,.1,.1,.1,.1,.1,.1,.1,.1,.1,.1,.1,.1,.1,.1,.1,.1,.1,.1,.1,.1,.1} ::_y8:: end ";

// Plain Lua costs exactly what PICO-8 charges for foreach.
static const char PRELUDE[] = "function foreach(t,f) for v in all(t) do f(v) end end";

struct Header {
    char magic[4];
    uint32_t layout;      // rejects builds that lay the heap out differently
    uint32_t used;
    uint32_t statics;
    uint64_t address;
};

static uint32_t layout()
{
    // The first number is a revision: raise it when saved tables or fields change their meaning.
    const uint32_t sizes[] = {19, sizeof(void *), sizeof(Core), sizeof(global_State), sizeof(lua_State),
                              sizeof(TValue), sizeof(Node), sizeof(Proto), sizeof(CallInfo), OP_EXTRAARG,
                              // sizes alone can stay the same when a field is added
                              offsetof(Core, ticks), offsetof(Core, looped), offsetof(Core, saving), offsetof(Core, held), offsetof(Core, clock), offsetof(Core, mouse_x), offsetof(Core, name),
                              offsetof(Core, sound), offsetof(Core, heard), offsetof(Core, rom), offsetof(Core, shown), offsetof(Core, ram)};
    uint32_t h = 2166136261u;
    for (uint32_t v : sizes) h = (h ^ v) * 16777619u;
    return h;
}

// Where the block goes if that place is free: then what points into it is the same number in every process, and two
// players' states are too. 24 GB is far from what systems use by themselves. Any other place works as well.
static void *const HOME = reinterpret_cast<void *>(sizeof(void *) == 8 ? uintptr_t(0x600000000ull) : 0);

[[noreturn]] static void no_memory()
{
#ifdef __wasm__
    std::abort();
#else
    throw std::bad_alloc();
#endif
}

static Core *new_block()
{
    void *p = nullptr;
#ifdef __wasm__ // in the box (src/box) there is only one, always in the same place
    alignas(65536) static char only[BLOCK]; // aligned to its size, it would leave holes as large
    p = only;
#elif defined _WIN32
    if (HOME) p = VirtualAlloc(HOME, BLOCK, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE);
    if (!p && (p = _aligned_malloc(BLOCK, BLOCK))) std::memset(p, 0, BLOCK);
#else
    if (HOME) {
        p = mmap(HOME, BLOCK, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANON, -1, 0);
        if (p != HOME) { if (p != MAP_FAILED) munmap(p, BLOCK); p = nullptr; }
    }
    if (!p) { if (posix_memalign(&p, BLOCK, BLOCK)) p = nullptr; else std::memset(p, 0, BLOCK); }
#endif
    if (!p) no_memory();
    return static_cast<Core *>(p);
}

static void free_block(void *p)
{
#ifdef __wasm__
    (void)p;
#elif defined _WIN32
    if (p == HOME) VirtualFree(p, 0, MEM_RELEASE); else _aligned_free(p);
#else
    if (p == HOME) munmap(p, BLOCK); else std::free(p);
#endif
}

Machine::Machine() : m_core(new_block())
{
    const auto all = std::make_shared<std::map<std::string, std::vector<uint8_t>>>();
    find_saved = [all](const std::string &name, uint8_t *bytes) {
        const auto at = all->find(name);
        if (at != all->end()) std::copy(at->second.begin(), at->second.end(), bytes);
        return at != all->end() ? Found::YES : Found::NO;
    };
    keep_saved = [all](const std::string &name, const uint8_t *bytes) { (*all)[name].assign(bytes, bytes + SAVED); return true; };
    boot();
}
Machine::~Machine() { free_block(m_core); }

void Machine::boot()
{
    std::memset(static_cast<void *>(m_core), 0, std::max<size_t>(sizeof(Core), m_core->arena.high)); // all above is zero
    m_core->arena.init(sizeof(Core), BLOCK);
    m_core->fps = 30;
    m_core->boost = m_core->steps = 1;
    m_core->time60 = 2;
    m_core->sound.reset();
    reset_draw_state(m_core->ram);
    std::memcpy(m_core->shown_regs, m_core->ram + 0x5f00, 0x80);
    seed_random(*m_core, 0);
    m_core->finished = 1;
    lua_State *L = m_core->L = lua_newstate(Arena::lua, m_core);
    if (!L) no_memory();
    lua_gc(L, LUA_GCSETPAUSE, 125); // PICO-8 also cleans up when memory use has grown by a quarter
    lua_gc(L, LUA_GCSETSTEPMUL, 400);
    Running scope(this);
    open_api(L);
    if (luaL_loadbuffer(L, PRELUDE, sizeof(PRELUDE) - 1, "=yap8c") || lua_pcall(L, 0, 0, 0)) no_memory();
    lua_setpico8memory(L, m_core->ram);

    m_static.assign(api_hidden, api_hidden + api_hidden_count);
    m_static.push_back(reinterpret_cast<const void *>(Arena::lua));
    m_static.push_back(lua_version(nullptr));
    m_static.push_back(lua_dummynode());
    if (G(L)->panic) m_static.push_back(reinterpret_cast<const void *>(G(L)->panic));
    m_static.push_back(reinterpret_cast<const void *>(api_flip));
    lua_pushglobaltable(L);
    for (lua_pushnil(L); lua_next(L, -2); lua_pop(L, 1))
        if (lua_CFunction f = lua_tocfunction(L, -1)) m_static.push_back(reinterpret_cast<const void *>(f));
    lua_pop(L, 1);
    m_numbers.clear();
    for (size_t i = 0; i < m_static.size(); ++i) m_numbers.push_back({uint64_t(uintptr_t(m_static[i])), i});
    std::sort(m_numbers.begin(), m_numbers.end());
}

// For two players online: code and constants are somewhere else in each process, so pointers to them become numbers. The rest is
// the same by itself, as long as nothing leaves half of an old address behind: see clean() in arena.cpp, and TValuefields in Lua.
static constexpr uint64_t NUMBERED = 0x5afec0de00000000ull;

void Machine::number(char *block, size_t used, bool back) const
{
    const uint64_t low = m_numbers.front().first, span = m_numbers.back().first - low;
    for (char *p = block + ((sizeof(Core) + 7) & ~size_t(7)), *end = block + used - 7; p < end; p += 8) {
        uint64_t v;
        std::memcpy(&v, p, 8);
        if (back) {
            if (v - NUMBERED >= m_static.size()) continue;
            v = uintptr_t(m_static[size_t(v - NUMBERED)]);
        }
        else {
            if (v - low > span) continue;
            const auto at = std::lower_bound(m_numbers.begin(), m_numbers.end(), std::pair<uint64_t, size_t>(v, 0));
            if (at->first != v) continue;
            v = NUMBERED + at->second;
        }
        std::memcpy(p, &v, 8);
    }
}

bool Machine::load(const std::string &source)
{
    Cart c;
    c.code = source;
    return load(c);
}

// A comment such as "--[[ a [[ b ]] c ]]" ends at the first "]]" in PICO-8 0.2.7, but some carts from before
// (Birds With Guns) count on it going to the last. Empties those; false if there are none.
static bool drop_nested_comments(std::string &code)
{
    bool found = false;
    int open = 0; // ones without an end. Each means a look at all the rest, so a few are enough
    for (size_t at = 0; open < 20 && (at = code.find("--[[", at)) != std::string::npos; ) {
        size_t p = at + 4;
        bool nested = false;
        int depth = 1;
        while (depth && p + 1 < code.size()) {
            if (code.compare(p, 2, "[[") == 0) { ++depth; nested = true; p += 2; }
            else if (code.compare(p, 2, "]]") == 0) { --depth; p += 2; }
            else ++p;
            if (!depth && nested) {
                for (size_t i = at; i < p; ++i) if (code[i] != '\n') code[i] = ' '; // line numbers stay right
                found = true;
            }
        }
        open += depth > 0;
        at += 4;
    }
    return found;
}

bool Machine::load(const Cart &cart, const std::string &param, const std::string &crumb)
{
    Core &c = *m_core;
    const uint32_t boost = c.boost, spread = c.spread, swapped = c.swapped, next = c.seed;
    const int64_t clock = c.clock;
    const int32_t zone = c.zone;
    uint8_t input[8];
    std::memcpy(input, c.input, 8);
    if (&cart != &m_cart) m_cart = cart;
    leave_save();
    store_now();
    m_next = 0;
    const uint32_t waiting = c.waiting; // only what could not be written
    const std::vector<uint8_t> left(reinterpret_cast<uint8_t *>(c.left), reinterpret_cast<uint8_t *>(c.left + 4));
    error.clear();
    boot();
    c.waiting = waiting;
    std::copy(left.begin(), left.end(), reinterpret_cast<uint8_t *>(c.left));
    c.boost = boost;
    c.spread = spread;
    c.swapped = swapped;
    c.clock = clock;
    c.zone = zone;
    std::memcpy(c.input, input, 8);
    c.menu_was = input[0]; // still down is not a new press
    std::memset(c.stale, 0xff, 8);
    std::memcpy(c.rom, cart.rom, Cart::DATA);
    std::memcpy(c.ram, cart.rom, Cart::DATA);
    if (!own_clock && next) seed = next; // two players online go on from the same one
    if (seed) seed_random(c, seed = seed * 1664525u + 1013904223u);
    c.seed = seed;
    c.tline_bits = 13;
    c.quit = 0;
    std::snprintf(c.name, sizeof(c.name), "%s", cart.name.c_str());
    std::snprintf(c.param, sizeof(c.param), "%s", param.c_str());
    std::snprintf(c.crumb, sizeof(c.crumb), "%s", crumb.c_str());

    lua_State *L = c.L;
    Running scope(this);
    lua_State *co = c.cart = lua_newthread(L);
    lua_setfield(L, LUA_REGISTRYINDEX, "yap8c.cart");
    std::string code = HEAD + cart.code + LOOP;
    if (luaL_loadbuffer(co, code.data(), code.size(), "=cart") != LUA_OK) {
        if (drop_nested_comments(code)) {
            if (luaL_loadbuffer(co, code.data(), code.size(), "=cart") == LUA_OK) lua_remove(co, -2);
            else lua_pop(co, 1); // the first message is the one that fits the cart
        }
    }
    if (!lua_isfunction(co, -1)) {
        const char *why = lua_tostring(co, -1);
        fail(why ? why : "syntax error");
        return false;
    }
    // The same goes for what PICO-8 runs once after the cart's own code.
    c.loop_start = uint32_t(timing::loop_start(clLvalue(co->top - 1)->p->sizek));
    lua_pushcfunction(co, api_step);
    lua_pushcfunction(co, api_due);
    lua_pushcfunction(co, api_flip);
    G(L)->cpu = 0;
    c.finished = 0;
    return true;
}

bool Machine::fetch(const std::string &name, Cart &out)
{
    // "#name" means a cart from the PICO-8 website, which saves it as name-3.p8.png.
    std::string data, why;
    const bool site = !name.empty() && name[0] == '#';
    const std::string plain = name.substr(site);
    auto look = [&](const std::string &file) { return read && read(file, data) && parse_cart(data, file, read, out, why); };
    for (const char *ending : {"", ".p8", ".p8.png", ".png"}) // load("a.p8") finds a.p8.png too
        if (look(plain + ending)) return true;
    for (int version = 99; site && version >= 0; --version)
        if (look(plain + "-" + std::to_string(version) + ".p8.png")) return true;
    return false;
}

Machine::Kept &Machine::kept(const std::string &name)
{
    const auto at = m_kept.find(name);
    if (at != m_kept.end()) return at->second;
    if (m_kept.size() >= 200) { // no game has that many. One that makes up names in a loop would fill the disk with files
        m_spare = Kept();
        m_spare.found = Found::FAILED;
        return m_spare;
    }
    Kept &k = m_kept[name];
    k.found = find_saved(name, k.bytes);
    return k;
}

// PICO-8 makes the file when a name is first used, so a missing one counts as changed.
bool Machine::changed(const std::string &name, const uint8_t *bytes)
{
    const Kept &k = kept(name);
    return k.found == Found::NO || std::memcmp(k.bytes, bytes, SAVED);
}

bool Machine::store(const std::string &name, const uint8_t *bytes)
{
    if (!changed(name, bytes)) return true;
    Kept &k = kept(name);
    if (k.found == Found::FAILED || !keep_saved(name, bytes)) return false;
    k.found = Found::YES;
    std::memcpy(k.bytes, bytes, SAVED);
    return true;
}

// The cart goes on to another name, or ends. What is not on the disk yet waits in the block.
void Machine::leave_save()
{
    Core &c = *m_core;
    if (c.saving && changed(c.save_name, c.ram + 0x5e00)) {
        const uint32_t room = sizeof c.left / sizeof *c.left;
        if (c.waiting == room) { // rare: write the oldest right away
            store(c.left[0].name, c.left[0].bytes);
            std::memmove(&c.left[0], &c.left[1], sizeof *c.left * (room - 1));
            --c.waiting;
        }
        auto &to = c.left[c.waiting++];
        std::memcpy(to.name, c.save_name, sizeof to.name);
        std::memcpy(to.bytes, c.ram + 0x5e00, SAVED);
    }
    c.saving = 0;
}

bool Machine::open_save(const std::string &name)
{
    Core &c = *m_core;
    if (c.saving && name == c.save_name) return true;
    leave_save();
    bool known = true;
    uint32_t i = 0;
    while (i < c.waiting && name != c.left[i].name) ++i;
    if (i < c.waiting) {
        std::memcpy(c.ram + 0x5e00, c.left[i].bytes, SAVED);
        std::memmove(&c.left[i], &c.left[i + 1], sizeof *c.left * (c.waiting - i - 1));
        --c.waiting;
    }
    else {
        m_kept.erase(name); // look again
        const Kept &k = kept(name);
        known = k.found != Found::NO;
        std::memcpy(c.ram + 0x5e00, k.bytes, SAVED);
    }
    std::memset(c.save_name, 0, sizeof c.save_name);
    std::memcpy(c.save_name, name.data(), std::min(name.size(), sizeof c.save_name - 1));
    c.saving = 1;
    return known;
}

void Machine::store_now()
{
    Core &c = *m_core;
    for (uint32_t i = 0; i < c.waiting; ) {
        if (!store(c.left[i].name, c.left[i].bytes)) { ++i; continue; }
        std::memmove(&c.left[i], &c.left[i + 1], sizeof *c.left * (c.waiting - i - 1));
        --c.waiting;
    }
    if (c.saving) store(c.save_name, c.ram + 0x5e00);
    m_unwritten = false;
}

void Machine::forget_saves()
{
    m_core->saving = m_core->waiting = 0;
    m_unwritten = false;
}

// A second after a change, and then every five at most: some carts change their numbers all the
// time, and writing takes a good part of a frame on some devices. Counted in the cart's own ticks,
// which run-ahead and rewind turn back.
void Machine::store_soon()
{
    const Core &c = *m_core;
    if (!c.waiting && !(c.saving && changed(c.save_name, c.ram + 0x5e00))) { m_unwritten = false; return; }
    if (!m_unwritten || c.ticks < m_since) { m_unwritten = true; m_since = c.ticks; }
    m_next = std::min(m_next, c.ticks + 300);
    if (c.ticks - m_since < 60 || c.ticks < m_next) return;
    store_now();
    m_next = c.ticks + 300;
}

// A state is about to replace the block. The game's progress so far may be under other names than
// the state's, so it is written first. A small step back, by run-ahead or rewind, takes it back.
void Machine::store_before(const char *block)
{
    uint32_t ticks;
    std::memcpy(&ticks, block + offsetof(Core, ticks), sizeof ticks);
    if (m_core->ticks - ticks < 30) return;
    store_now();
    m_next = 0;
}

void Machine::type(int c)
{
    if (c >= 'A' && c <= 'Z') c += 128 - 'A'; // shifted letters are PICO-8's symbols
    if (c <= 0 || c > 255) return;
    Core &k = *m_core;
    if (k.typed_count == sizeof k.typed) std::memmove(k.typed, k.typed + 1, --k.typed_count); // the newest matter
    k.typed[k.typed_count++] = char(c);
}

void Machine::sample(bool clock)
{
    Core &c = *m_core;
    if (clock) c.time60 += c.fps == 60 ? 1 : 2;
    if (c.pending[0] & 64) c.menu_due = 1;
    std::memcpy(c.buttons, c.pending, 8);
    if (seen) seen(c.buttons);
    // How long the first repeat takes is settled when the button goes down, and each repeat settles the next. 255 holds the count,
    // and a button that goes down meanwhile gets 256.
    const bool still = c.ram[0x5f5c] == 255;
    const uint32_t delay = (still ? 256 : c.ram[0x5f5c] ? c.ram[0x5f5c] : 15) * (c.fps == 60 ? 2u : 1u), rate = (c.ram[0x5f5d] ? c.ram[0x5f5d] : 4) * (c.fps == 60 ? 2u : 1u);
    for (int p = 0; p < 8; ++p) {
        c.pending[p] = c.input[p] & ~c.stale[p] & 0xbf;
        c.ram[0x5f4c + p] = c.buttons[p];
        // Where the clock stands still, btnp keeps its answer until the next update.
        if (clock) for (int b = 0; b < 8; ++b) {
            uint32_t &h = c.held[p][b];
            if (!(c.buttons[p] >> b & 1)) h = 0;
            else if (!h) h = delay << 1 | 1;
            else if (still) h &= ~1u;
            else if (h < 4) h = rate << 1 | 1;
            else h = ((h >> 1) - 1) << 1;
        }
    }
}

void Machine::set_boost(uint32_t times) { m_core->boost = times < 1 ? 1 : times; }

void Machine::present()
{
    Core &c = *m_core;
    std::memcpy(c.shown, Draw(c.ram).screen, sizeof(c.shown));
    std::memcpy(c.shown_regs, c.ram + 0x5f00, 0x80);
}

// Shows why the cart stopped, in place of its picture.
void Machine::fail(const std::string &message)
{
    Core &c = *m_core;
    error = message;
    reset_draw_state(c.ram);
    Draw(c.ram).cls(0);
    c.ram[0x5f36] = 0x80; // wrap
    int x, y;
    auto say = [&](const std::string &s, int colour, int top) {
        c.ram[0x5f25] = uint8_t(colour);
        Draw(c.ram).print(s.data(), s.size(), true, 2, top, x, y);
    };
    say("this cart stopped", 8, 4);
    say(message.substr(0, 400), 6, 14);
    present();
    c.finished = 1;
    c.wait = 0;
}

void Machine::change_cart()
{
    Core &c = *m_core;
    const uint32_t what = c.request;
    const std::string name = c.name, next = what == BACK ? c.crumb : c.next, param = c.param, crumb = c.crumb;
    c.request = NOTHING;
    // Measured: a cart started from another's _update or _draw always has a slow second frame. One started before that doesn't,
    // unless the cart that starts it was due one itself.
    const bool slow = c.looped || c.stepped || c.again;
    store_now(); // what it saved in its last moments
    if (what == STOP) { present(); c.finished = 1; return; }
    // The next cart finds all other memory as this one left it. Some games pass things on that way.
    // The picture stays as well, colours and all, until the next cart has one.
    const std::vector<uint8_t> was(c.ram, c.ram + 0x10000), shown(c.shown, c.shown + sizeof c.shown), regs(c.shown_regs, c.shown_regs + sizeof c.shown_regs);
    auto go = [&](const Cart &to, const std::string &from) {
        if (!load(to, param, from)) return;
        std::copy(shown.begin(), shown.end(), c.shown);
        std::copy(regs.begin(), regs.end(), c.shown_regs);
        c.holding = 1;
        c.again = slow;
        std::copy(was.begin() + Cart::DATA, was.begin() + 0x5f00, c.ram + Cart::DATA);
        std::copy(was.begin() + 0x5f80, was.end(), c.ram + 0x5f80);
    };
    if (what == RESTART) {
        if (m_cart.name.substr(0, sizeof(c.name) - 1) == name) { go(m_cart, crumb); return; } // name may be cut short
        Cart same;
        if (fetch(name, same)) go(same, crumb);
        else fail("can't find " + name);
        return;
    }
    Cart other;
    if (fetch(next, other)) go(other, what == BACK ? "" : crumb.empty() ? "" : name);
    else if (!next.empty() && next[0] == '#') fail("this game wants to download " + next + ", which yap8c doesn't do. put " + next.substr(1) + ".p8.png in the same folder.");
    else fail("this game needs another cart: " + next + ". put it in the same folder.");
}

#ifdef __wasm__
extern "C" __attribute__((import_module("env"), import_name("host_clock"))) void host_clock(int64_t *now, int32_t *zone);
static void read_clock(Core &c) { host_clock(&c.clock, &c.zone); }
#else
static void read_clock(Core &c)
{
    const std::time_t now = std::time(nullptr);
    if (c.clock == int64_t(now)) return;
    c.clock = int64_t(now);
    std::tm utc = *std::gmtime(&now);
    utc.tm_isdst = -1; // unknown, so that both sides of the difference are in the same season
    c.zone = int32_t(now - std::mktime(&utc));
}
#endif

void Machine::tick()
{
    ++m_core->ticks;
    if (own_clock) read_clock(*m_core);
    else if (m_core->ticks % 60 == 0) ++m_core->clock;
    run();
    listen();
    store_soon();
}

// 22050 samples a second is 367.5 a frame, so frames take turns.
void Machine::listen()
{
    Core &c = *m_core;
    c.heard_count = Sound::RATE / 60 + (c.ticks & 1);
    if (c.paused && c.ram[0x5f2f] != 2) std::memset(c.heard, 0, sizeof c.heard);
    else c.sound.render(c.ram, c.heard, int(c.heard_count), c.ram[0x5f2f] == 1);
}

// A frame may spend its whole budget at once; anything over costs whole host frames.
void Machine::run()
{
    Core &c = *m_core;
    // The cart sees start for one update, however long it is down. The menu opens when that frame
    // is done, unless the cart wants the press for itself. Half a second always opens it.
    for (int p = 0; p < 8; ++p) {
        c.stale[p] &= c.input[p];
        c.pending[p] |= c.input[p] & ~c.stale[p] & 0xbf;
    }
    const uint8_t menu = c.input[0];
    const bool start = menu & 64 && !(c.menu_was & 64);
    if (c.paused) { run_menu(); c.menu_was = menu; c.menu_held = 0; return; }
    c.menu_was = menu;
    if (start) { c.pending[0] |= 64; c.menu_held = 0; }
    if (start || (menu & 64 && c.menu_held)) ++c.menu_held;
    else c.menu_held = 0;
    if ((start && c.finished) || c.menu_held > 30) { open_menu(); return; }
    if (c.finished) return;
    if (c.wait) {
        if (!--c.wait && c.unshown) { present(); c.unshown = 0; }
        return;
    }

    global_State *g = G(c.L);
    const bool resumed = g->preempting, over = resumed && c.used == c.paid; // over: past its budget
    const uint32_t slice = CYCLES_PER_SECOND / 60 * c.boost;
    if (g->cpu > 0xc0000000u) { g->cpu -= 0x80000000u; g->cpulimit = g->cpulimit > 0x80000000u ? g->cpulimit - 0x80000000u : 0; c.mark -= 0x80000000u; c.since -= 0x80000000u; }
    if (resumed && !over) {
        ++c.used;
        g->cpulimit = slice * c.used;
    }
    else if (over) {
        ++c.dropped;
        ++c.spent;
        g->cpulimit += slice;
        // Outside _update and _draw the clock and the buttons move on with every full frame of work. The next
        // one begins where this one really ended: a reload() can go well past its end. That is after the instruction
        // that ran over, while the cart has stopped before it here.
        if (!c.stepped && c.spent & 1) {
            c.since = g->cpu + timing::NEXT_THIRTIETH;
            g->cpulimit = c.since + slice;
            sample();
        }
    }
    else {
        // The cart's own flip() waits first and reads the buttons then. Inside _update and _draw the clock stands still.
        if (c.request == FLIPPED) sample(!c.stepped);
        c.request = NOTHING;
        c.share = c.spent = (c.fps == 60 ? 1 : 2) * c.steps;
        // Normally at once. Spread out, the picture and the clock keep the same pace, but a heavy
        // frame's picture comes a little later, and no host frame has more than its share to do.
        c.used = 1;
        const bool spread = c.spread && c.frames; // the first frame finds out how long frames are
        c.paid = spread ? c.spent : 1;
        g->cpulimit = spread ? slice : budget() * c.steps;
        // After a frame that took more than half a host frame, this one is cut in even parts, not in a big and a small one: handhelds
        // slow their processor down until it is just fast enough for the average, and then the big part comes late.
        if (spread && c.spent > 1 && c.load > slice / 2) g->cpulimit = std::min(slice, c.load / c.spent + slice / 16);
        // Measured: starting a cart costs a little, and so does coming back from the cart's own flip().
        g->cpu = !c.frames ? timing::CART_START : c.stepped || !c.looped ? timing::AFTER_FLIP : 0;
        c.since = 0;
    }
    g->preempting = 0;
    g->stuck = 0;

    Running scope(this);
    const int status = lua_resume(c.cart, nullptr, !resumed && lua_status(c.cart) == LUA_OK ? 3 : 0);
    if (g->preempting == 2) g->preempting = 0; // flip(), stop() and such end the frame
    if (status == LUA_YIELD && g->preempting) {
        if (c.used < c.paid) return;
        // ... and the picture so far is shown, such as a title and a progress bar while a map is made.
        if (!c.stepped && !(c.spent & 1) && !c.holding) present();
        if (!over) c.wait = c.spent - c.used; // the budget just spent covered these host frames
        return;
    }
    c.load = g->cpu;
    if (!over && c.fps == 60 && !c.frames) c.spent = c.share = 1; // the first frame finds out how long it is
    if (status == LUA_YIELD) {
        if (c.request > FLIPPED) { change_cart(); return; }
        if (c.menu_due) {
            c.menu_due = 0;
            if (c.ram[0x5f30] & 1) c.ram[0x5f30] = 0;
            else open_menu();
        }
        c.holding = 0;
        c.wait = over ? (c.share - c.spent % c.share) % c.share : c.spent > c.used ? c.spent - c.used : 0;
        // PICO-8 shows a picture when its time is over. At full speed there is no need to wait for that, but
        // near slow frames, which are always shown late, the pictures would come unevenly.
        if ((over || (c.spread && c.share > 1 && c.load > slice / 2)) && c.frames) c.late = 60; // or cut in parts
        else if (c.late && c.share <= (c.fps == 60 ? 1 : 2)) --c.late;
        ++c.frames;
        c.unshown = c.late && c.wait && !c.paused;
        if (!c.unshown) present();
    }
    else if (status == LUA_OK) { present(); c.finished = 1; }
    else fail(lua_isstring(c.cart, -1) ? lua_tostring(c.cart, -1) : "error");
}

// ---- pause menu: continue, the cart's own items, restart ----

static int menu_rows(const Core &c, int *rows)
{
    int n = 0;
    rows[n++] = 0;
    for (int i = 1; i <= 5; ++i) if (c.menu[i][0]) rows[n++] = i;
    rows[n++] = 6;
    return n;
}

void Machine::open_menu()
{
    Core &c = *m_core;
    c.paused = 1;
    c.cursor = c.menu_due = c.menu_held = 0;
}

void Machine::run_menu()
{
    Core &c = *m_core;
    int rows[7];
    const int n = menu_rows(c, rows);
    const uint32_t hit = c.input[0] & ~c.menu_was;
    if (hit & 4) c.cursor = (c.cursor + uint32_t(n) - 1) % uint32_t(n);
    if (hit & 8) c.cursor = (c.cursor + 1) % uint32_t(n);
    const int row = rows[c.cursor % uint32_t(n)];
    auto close = [&] { c.paused = 0; std::memset(c.pending, 0, 8); };
    if (hit & 64 && row == 0) { close(); return; }
    if (!(hit & (row >= 1 && row <= 5 ? 0x73 : 0x70))) return;
    if (row == 0) { close(); return; }
    if (row == 6) { close(); c.request = RESTART; change_cart(); return; }
    lua_State *L = c.L;
    Running scope(this);
    bool stay = false;
    lua_getfield(L, LUA_REGISTRYINDEX, "yap8c.menu");
    lua_rawgeti(L, -1, row);
    if (lua_isfunction(L, -1)) {
        global_State *g = G(L);
        const uint32_t cpu = g->cpu, limit = g->cpulimit, was = g->preempting, asked = c.request;
        g->cpu = 0;
        g->cpulimit = CYCLES_PER_SECOND; // plenty. luaG_overtime stops one that never ends.
        g->preempting = 0;
        g->stuck = 0;
        c.request = NOTHING;
        lua_pushinteger(L, int(hit & 0x73));
        if (lua_pcall(L, 1, 1, 0) == LUA_OK) stay = lua_toboolean(L, -1);
        g->cpu = cpu;
        g->cpulimit = limit;
        g->preempting = was;
        g->stuck = 0;
        if (c.request <= FLIPPED) c.request = asked; // the cart may still wait in its own flip()
        if (c.request > FLIPPED) { lua_settop(L, 0); close(); change_cart(); return; }
    }
    lua_settop(L, 0);
    if (!stay && hit & 0x70) close();
}

// ---- picture ----

static const uint32_t PALETTE[32] = {
    0x000000, 0x1d2b53, 0x7e2553, 0x008751, 0xab5236, 0x5f574f, 0xc2c3c7, 0xfff1e8,
    0xff004d, 0xffa300, 0xffec27, 0x00e436, 0x29adff, 0x83769c, 0xff77a8, 0xffccaa,
    0x291814, 0x111d35, 0x422136, 0x125359, 0x742f29, 0x49333b, 0xa28879, 0xf3ef7d,
    0xbe1250, 0xff6c24, 0xa8e72e, 0x00b543, 0x065ab5, 0x754665, 0xff6e59, 0xff9d81};

static uint16_t rgb565(int c)
{
    const uint32_t v = PALETTE[(c & 15) | (c & 0x80) >> 3];
    return uint16_t((v >> 19 & 31) << 11 | (v >> 10 & 63) << 5 | (v >> 3 & 31));
}

void Machine::video(uint16_t *out, size_t pitch) const
{
    const Core &c = *m_core;
    const uint8_t *r = c.shown_regs;
    const int mode = r[0x2c], raster = r[0x5f];
    uint16_t plain[16], other[16];
    for (int i = 0; i < 16; ++i) { plain[i] = rgb565(r[0x10 + i]); other[i] = rgb565(r[0x60 + i]); }
    for (int y = 0; y < 128; ++y) {
        uint16_t *to = out + size_t(y) * pitch;
        for (int x = 0; x < 128; ++x) {
            int u = x, v = y;
            if (mode) {
                if ((mode & 0xbc) == 0x84) {            // turned
                    if (mode & 1) { u = y; v = x; }
                    if (mode & 2) u = 127 - u;
                    if ((mode + 1) & 2) v = 127 - v;
                }
                else {
                    if ((mode & 0xbd) == 5) u = x < 64 ? x : 127 - x;
                    else if ((mode & 0xbd) == 1) u = x / 2;
                    else if ((mode & 0xbd) == 0x81) u = 127 - x;
                    if ((mode & 0xbe) == 6) v = y < 64 ? y : 127 - y;
                    else if ((mode & 0xbe) == 2) v = y / 2;
                    else if ((mode & 0xbe) == 0x82) v = 127 - y;
                }
            }
            const int p = c.shown[v * 64 + u / 2] >> (u & 1) * 4 & 15;
            const bool line = r[0x70 + v / 8] >> (v & 7) & 1;
            if (raster == 0x10 && line) to[x] = other[p];
            else if ((raster & 0x30) == 0x30 && (raster & 15) == p) to[x] = other[(v / 8 + line) & 15];
            else to[x] = plain[p];
        }
    }
    if (!c.paused) return;
    static thread_local uint8_t box[RAM_SIZE];
    std::memset(box, 0, sizeof(box));
    reset_draw_state(box);
    int rows[7], x, y;
    const int n = menu_rows(c, rows), top = 60 - n * 4, left = 24, right = 103, bottom = top + n * 8 + 8;
    Draw d(box);
    box[0x5f25] = 7;
    d.rect(left, top, right, bottom, d.ink());
    for (int i = 0; i < n; ++i) {
        const char *label = rows[i] == 0 ? "continue" : rows[i] == 6 ? "restart cart" : c.menu[rows[i]];
        const bool here = uint32_t(i) == c.cursor % uint32_t(n);
        box[0x5f25] = here ? 7 : 6;
        d.print(label, std::strlen(label), true, left + (here ? 9 : 8), top + 5 + i * 8, x, y);
        if (here) d.print("\x17", 1, true, left + 3, top + 5 + i * 8, x, y);
    }
    for (int py = top; py <= bottom; ++py)
        for (int px = left; px <= right; ++px)
            out[size_t(py) * pitch + size_t(px)] = rgb565(box[0x6000 + py * 64 + px / 2] >> (px & 1) * 4 & 15);
}

uint32_t Machine::cycles() const { return G(m_core->L)->cpu; }

size_t Machine::state_size() const
{
    return sizeof(Header) + m_static.size() * sizeof(void *) + m_core->arena.high;
}

size_t Machine::state_size_max() { return BLOCK + 65536; }

size_t Machine::save(void *out, size_t capacity, bool numbered) const
{
    const size_t total = state_size(), statics = m_static.size() * sizeof(void *);
    if (capacity < total) return 0;
    Header h = {{'Y', 'A', 'P', '8'}, layout(), m_core->arena.high, uint32_t(m_static.size()),
                uint64_t(reinterpret_cast<uintptr_t>(m_core))};
    char *p = static_cast<char *>(out);
    std::memcpy(p, &h, sizeof(h));
    std::memcpy(p + sizeof(h), m_static.data(), statics);
    std::memcpy(p + sizeof(h) + statics, m_core, h.used);
    if (numbered && m_numbers.front().first >> 32) { // or else addresses can't be told from numbers in the cart
        number(p + sizeof(h) + statics, h.used, false);
        for (uint64_t i = 0; i < h.statics; ++i) { const uint64_t v = NUMBERED + i; std::memcpy(p + sizeof(h) + 8 * i, &v, 8); }
    }
    return total;
}

bool Machine::other_version(const void *in, size_t size)
{
    Header h;
    if (size < sizeof(h)) return false;
    std::memcpy(&h, in, sizeof(h));
    return !std::memcmp(h.magic, "YAP8", 4) && h.layout != layout();
}

// Looks at the block's first part, a Core.
bool Machine::good_block(const char *block, uint32_t used) const
{
    // The block's own idea of its size has to agree.
    Arena arena;
    std::memcpy(static_cast<void *>(&arena), block, sizeof arena);
    if (arena.high != used) return false;

    // These become the names of files.
    uint32_t saving, waiting;
    char name[sizeof m_core->save_name];
    auto good = [&](size_t at) {
        std::memcpy(name, block + at, sizeof name);
        return !name[sizeof name - 1] && !save_name_error(name);
    };
    std::memcpy(&saving, block + offsetof(Core, saving), sizeof saving);
    std::memcpy(&waiting, block + offsetof(Core, waiting), sizeof waiting);
    if (saving > 1 || waiting > 4 || (saving && !good(offsetof(Core, save_name)))) return false;
    for (size_t i = 0; i < waiting; ++i) if (!good(offsetof(Core, left) + i * sizeof *m_core->left)) return false;
    return true;
}

bool Machine::accept(const char *block, uint32_t used)
{
    if (used < sizeof(Core) || used > BLOCK || !good_block(block, used)) return false;
    store_before(block);
    return true;
}

bool Machine::restore(const void *in, size_t size)
{
    Header h;
    if (size < sizeof(h)) return false;
    std::memcpy(&h, in, sizeof(h));
    const size_t statics = m_static.size() * sizeof(void *);
    if (std::memcmp(h.magic, "YAP8", 4) || h.layout != layout() || h.statics != m_static.size() ||
        h.used < sizeof(Core) || h.used > BLOCK || size < sizeof(h) + statics + h.used)
        return false;
    const char *p = static_cast<const char *>(in) + sizeof(h);
    const char *block = p + statics;

    if (!good_block(block, h.used)) return false;

    // Same block, same code: rewind, run-ahead and netplay all land here.
    const uint32_t high = m_core->arena.high;
    auto take = [&](const void *from) {
        store_before(block);
        std::memcpy(static_cast<void *>(m_core), from, h.used);
        if (high > h.used) std::memset(reinterpret_cast<char *>(m_core) + h.used, 0, high - h.used);
    };
    uint64_t first = 0;
    std::memcpy(&first, p, std::min(statics, sizeof first));
    const bool numbered = sizeof(void *) == 8 && first == NUMBERED;
    if (h.address == reinterpret_cast<uintptr_t>(m_core) && (numbered || !std::memcmp(p, m_static.data(), statics))) {
        take(block);
        if (numbered) number(reinterpret_cast<char *>(m_core), h.used, true);
        return true;
    }

    std::vector<const void *> old(m_static.size());
    std::memcpy(old.data(), p, statics);
    Core *copy = new_block();
    std::memcpy(static_cast<void *>(copy), block, h.used);
    const bool ok = copy->arena.high == h.used &&
        relocate(copy, reinterpret_cast<const char *>(uintptr_t(h.address)),
                 reinterpret_cast<const char *>(m_core), old.data(), m_static.data(), old.size());
    if (ok) take(copy);
    free_block(copy);
    return ok;
}

} // namespace yap8c
