// yap8c - Copyright (C) 2026 yap8c contributors. GPL-3.0-or-later.
// The side of the box that is outside. Everything that comes from inside is untrusted here: addresses, sizes, names and all else.
#include "box.h"
#include "runtime.h"
#include "box_core.h"
#include "luaconf.h"
#include <algorithm>
#include <csetjmp>
#include <cstdlib>
#include <cstring>
#include <ctime>

#ifdef LUA_USE_ULONGJMP // quicker, but Windows doesn't have it
#define SETJMP _setjmp
#define LONGJMP _longjmp
#else
#define SETJMP setjmp
#define LONGJMP longjmp
#endif

namespace yap8c {

static constexpr uint32_t BLOCK = YAP8C_ARENA_SIZE;
static constexpr w2c_core *CORE = nullptr; // there is only one, which they know
static const box_calls *s_calls = &box_checked; // or box_fast
static Box *s_box;
static std::jmp_buf s_out;       // for traps
static bool s_inside;
struct Try { std::jmp_buf back; Try *before; uint32_t name; };
static Try *s_try;               // for errors in Lua
static std::string s_read;

static uint8_t *place(uint32_t at, uint64_t size) // in the box, or a trap
{
    if (at + size > BOX_SIZE) wasm_rt_trap(WASM_RT_TRAP_OOB);
    return box_memory + at;
}

template<typename F> bool Box::enter(F f)
{
    s_try = nullptr;
    box_depth = 0;
    box_steps = BOX_STEPS;
    s_box = this;
    s_inside = true;
    if (SETJMP(s_out)) {
        s_inside = false;
        m_broke = true;
        return false;
    }
    f();
    s_inside = false;
    return true;
}

// ---- what can be asked from inside ----

struct Outside {
    static bool name(uint32_t at, uint32_t size, std::string &out)
    {
        const char *p = reinterpret_cast<const char *>(place(at, size));
        if (size > 4096) return false;
        out.assign(p, size);
        return true;
    }
    static uint32_t read(uint32_t at, uint32_t size)
    {
        std::string n;
        s_read.clear();
        // Saves can be next to the carts, and with them the secret for stamps.
        std::string low;
        if (name(at, size, n)) for (char c : n) low += char(c >= 'A' && c <= 'Z' ? c + 32 : c);
        if (low.find(".key") != std::string::npos) return ~0u;
        if (!name(at, size, n) || !s_box->read || !s_box->read(n, s_read)) return ~0u; // read_beside() says no to bad names
        return uint32_t(s_read.size());
    }
    static uint32_t find(uint32_t at, uint32_t size, uint32_t to)
    {
        std::string n;
        uint8_t *bytes = place(to, Box::SAVED);
        if (!name(at, size, n) || n.size() > 64 || Machine::save_name_error(n) || !s_box->find_saved) return uint32_t(Box::Found::FAILED);
        s_box->look();
        return uint32_t(s_box->find_saved(n, bytes));
    }
    static uint32_t keep(uint32_t at, uint32_t size, uint32_t from)
    {
        std::string n;
        const uint8_t *bytes = place(from, Box::SAVED);
        if (!name(at, size, n) || n.size() > 64 || Machine::save_name_error(n) || !s_box->keep_saved) return 0;
        return s_box->keep_saved(n, bytes);
    }
    static void seen(uint32_t at)
    {
        uint8_t *buttons = place(at, 8);
        if (!s_box->seen) return;
        s_box->look();
        s_box->seen(buttons);
    }
};

} // namespace yap8c
using namespace yap8c;

extern "C" {
u32 w2c_env_host_read(w2c_env *, u32 name, u32 size) { return Outside::read(name, size); }
void w2c_env_host_take(w2c_env *, u32 to) { std::memcpy(place(to, s_read.size()), s_read.data(), s_read.size()); std::string().swap(s_read); }
u32 w2c_env_host_find(w2c_env *, u32 name, u32 size, u32 to) { return Outside::find(name, size, to); }
u32 w2c_env_host_keep(w2c_env *, u32 name, u32 size, u32 from) { return Outside::keep(name, size, from); }
void w2c_env_host_seen(w2c_env *, u32 buttons) { Outside::seen(buttons); }
void w2c_env_host_clock(w2c_env *, u32 to_time, u32 to_zone) // the time, and seconds to add for the local time
{
    uint8_t *time_at = place(to_time, 8), *zone_at = place(to_zone, 4);
    const std::time_t now = std::time(nullptr);
    static int64_t at;
    static int32_t zone;
    if (at != int64_t(now)) {
        at = int64_t(now);
        std::tm utc = *std::gmtime(&now);
        utc.tm_isdst = -1; // unknown, so that both sides of the difference are in the same season
        zone = int32_t(now - std::mktime(&utc));
    }
    std::memcpy(time_at, &at, 8);
    std::memcpy(zone_at, &zone, 4);
}

// Lua leaves its functions this way when there is an error, and at the end of each frame.
void w2c_env_host_try(w2c_env *, u32 f, u32 L, u32 ud, u32 name)
{
    Try t;
    t.before = s_try;
    t.name = name;
    const uint32_t depth = box_depth, stack = box_core.w2c_0x5F_stack_pointer;
    s_try = &t;
    if (!SETJMP(t.back)) s_calls->box_call(CORE, f, L, ud);
    else {
        box_depth = depth;
        box_core.w2c_0x5F_stack_pointer = stack;
    }
    s_try = t.before;
}
void w2c_env_host_throw(w2c_env *, u32 name)
{
    box_steps -= 1000;
    while (s_try && s_try->name != name) s_try = s_try->before;
    if (!s_try) wasm_rt_trap(WASM_RT_TRAP_UNREACHABLE);
    LONGJMP(s_try->back, 1);
}

// What the C library would ask a system for. There is none: no files, and an exit is a trap.
#define NONE(name, ...) u32 w2c_wasi__snapshot__preview1_##name(w2c_wasi__snapshot__preview1 *, __VA_ARGS__) { return 8; } // a bad file
NONE(fd_close, u32)
NONE(fd_fdstat_get, u32, u32)
NONE(fd_fdstat_set_flags, u32, u32)
NONE(fd_prestat_dir_name, u32, u32, u32)
NONE(fd_prestat_get, u32, u32)
NONE(fd_read, u32, u32, u32, u32)
NONE(fd_renumber, u32, u32)
NONE(fd_seek, u32, u64, u32, u32)
NONE(fd_write, u32, u32, u32, u32)
NONE(path_open, u32, u32, u32, u32, u32, u64, u64, u32, u32)
#undef NONE
void w2c_wasi__snapshot__preview1_proc_exit(w2c_wasi__snapshot__preview1 *, u32) { wasm_rt_trap(WASM_RT_TRAP_UNREACHABLE); }

#ifdef YAP8C_TRACE_TRAPS // for finding out where: only for development
}
#include <execinfo.h>
extern "C" {
#endif
void wasm_rt_trap(wasm_rt_trap_t why)
{
#ifdef YAP8C_TRACE_TRAPS
    void *at[60];
    dprintf(2, "trap %d, depth %u, steps %d\n", int(why), box_depth, box_steps);
    backtrace_symbols_fd(at, backtrace(at, 60), 2);
#endif
    (void)why;
    if (!s_inside) std::abort();
    LONGJMP(s_out, 1);
}
} // extern "C"

namespace yap8c {

// ---- calls from outside ----

// Copies what may be seen. Nothing from inside is used without a copy or a check.
void Box::look()
{
    Front f;
    std::memcpy(&f, place(s_calls->box_front(CORE), sizeof f), sizeof f);
    auto in = [](uint32_t at, uint64_t size) { return at + size <= BOX_SIZE; };
    if (!in(f.ram_at, RAM_SIZE) || !in(f.heard_at, sizeof m_seen.heard) || !in(f.picture, sizeof m_picture) || !in(f.block, BLOCK) || f.used > BLOCK ||
        !in(f.error, f.error_size) || !in(f.output, f.output_size)) wasm_rt_trap(WASM_RT_TRAP_OOB);
    f.name[sizeof f.name - 1] = 0;
    f.heard_count = std::min<uint32_t>(f.heard_count, sizeof m_seen.heard / sizeof *m_seen.heard);
    std::memcpy(f.input, m_seen.input, sizeof f.input);
    std::memcpy(f.keys, m_seen.keys, sizeof f.keys);
    static_cast<Front &>(m_seen) = f;
    m_seen.ram = box_memory + f.ram_at;
    std::memcpy(m_seen.heard, box_memory + f.heard_at, sizeof m_seen.heard); // after loading a state, too: the next frame's sound goes on from it
    seed = f.seed;
}

void Box::give()
{
    m_seen.own_clock = own_clock;
    std::memcpy(place(s_calls->box_front(CORE), sizeof(Front)), static_cast<Front *>(&m_seen), sizeof(Front));
}

bool Box::start()
{
    box_empty();
    m_broke = m_loaded = m_foreign = false;
    m_checked = careful;
    s_calls = m_checked ? &box_checked : &box_fast;
    const uint32_t boost = m_seen.boost, spread = m_seen.spread, swapped = m_seen.swapped;
    uint32_t how = 0;
    const bool done = enter([&] {
        s_calls->instantiate(CORE, nullptr, nullptr);
        s_calls->initialize(CORE);
        const uint32_t size = uint32_t(m_name.size() + m_data.size());
        uint8_t *to = place(s_calls->box_buffer(CORE, size), size);
        std::memcpy(to, m_name.data(), m_name.size());
        std::memcpy(to + m_name.size(), m_data.data(), m_data.size());
        how = s_calls->box_load(CORE, uint32_t(m_name.size()), seed);
        Front f;
        std::memcpy(&f, place(s_calls->box_front(CORE), sizeof f), sizeof f);
        error.assign(reinterpret_cast<const char *>(place(f.error, f.error_size)), std::min(f.error_size, 4096u));
        if (how) { look(); s_calls->box_said(CORE); }
    });
    if (!done) error = m_name + " needs more than there is";
    m_seen.boost = boost ? boost : 1;
    m_seen.spread = spread;
    m_seen.swapped = swapped;
    m_broke = false; // no use trying again
    m_open = done && how;
    return m_open;
}

bool Box::open(const std::string &name, const std::string &data)
{
    m_name = name;
    m_data = data;
    m_seen = Seen();
    m_since = 0;
    return start();
}

void Box::close() { m_open = false; }
uint32_t Box::build() { return box_build; }

void Box::reset()
{
    // After a state from elsewhere nobody knows what is in there, so all of it goes. Not online, where both have to go on alike.
    if (m_foreign && own_clock && !m_broke) store_now();
    if (m_broke || (m_foreign && own_clock)) start();
    else if (m_open) enter([&] { give(); s_calls->box_reset(CORE); look(); });
}

void Box::tick()
{
    m_seen.heard_count = 0;
    if (m_broke) {
        // Something that breaks right after the start would do so forever.
        if (m_since < 60 && !m_loaded) m_open = m_broke = false;
        else restarted = start();
        m_since = 0;
        return;
    }
    if (!m_open) return;
    ++m_since;
    enter([&] {
        give();
        s_calls->box_tick(CORE);
        look();
        std::memcpy(m_picture, place(m_seen.picture, sizeof m_picture), sizeof m_picture);
        if (!m_seen.output_size && !m_seen.error_size) return;
        const uint32_t much = 2 << 20; // a frame has 1 MB at most
        output.append(reinterpret_cast<const char *>(box_memory + m_seen.output), std::min(m_seen.output_size, much));
        error.append(reinterpret_cast<const char *>(box_memory + m_seen.error), std::min(m_seen.error_size, much));
        s_calls->box_said(CORE);
    });
    if (m_broke) m_seen.heard_count = 0;
}

void Box::type(int character) { if (m_open && !m_broke) enter([&] { s_calls->box_type(CORE, uint32_t(character)); }); }
void Box::store_now() { if (m_open && !m_broke) enter([&] { s_calls->box_store(CORE); }); }
void Box::forget_saves() { if (m_open && !m_broke) enter([&] { s_calls->box_forget(CORE); }); }

// ---- states: the block as it is. In the box everything has the same address on every device. ----

namespace {
struct Header { char magic[4]; uint32_t build, used, block; uint64_t stamp; };
// For run-ahead: instead of a stamp of the contents, which would take time in every frame. Only counts when the host says again that the
// state never left it. No other device can write it, in case the host is wrong.
uint64_t host_says(const Stamp &s) { return s.make(uint64_t(box_build) << 32 | 0xffffffff, nullptr, 0); }
}

const Stamp *Box::stamp() const
{
    uint8_t bytes[Stamp::SECRET];
    if (!m_asked && secret && secret(bytes)) m_stamp = std::make_unique<Stamp>(bytes);
    m_asked = true;
    return m_stamp.get();
}
static uint64_t head(uint32_t used) { return uint64_t(box_build) << 32 | used; }

size_t Box::state_size() const { return sizeof(Header) + m_seen.used; }
size_t Box::state_size_max() { return sizeof(Header) + BLOCK; }

size_t Box::save(void *out, size_t capacity, Proof proof) const
{
    if (!m_open || m_broke || capacity < state_size()) return 0;
    Header h = {{'Y', '8', 'B', 'X'}, box_build, m_seen.used, m_seen.block, 0};
    char *to = static_cast<char *>(out) + sizeof h;
    std::memcpy(to, box_memory + m_seen.block, m_seen.used); // look() has checked both
    // What came out of a state from elsewhere is never ours.
    if (!m_foreign && proof == Proof::HOST && stamp()) h.stamp = host_says(*stamp());
    if (!m_foreign && proof == Proof::STAMP && stamp()) h.stamp = stamp()->make(head(h.used), to, h.used);
    std::memcpy(out, &h, sizeof h);
    return state_size();
}

bool Box::other_version(const void *state, size_t size)
{
    Header h;
    if (size < sizeof h) return false;
    std::memcpy(&h, state, sizeof h);
    return !std::memcmp(h.magic, "YAP8", 4) || (!std::memcmp(h.magic, "Y8BX", 4) && h.build != box_build);
}

bool Box::restore(const void *in, size_t size, Proof proof)
{
    Header h;
    if (!m_open || m_broke || size < sizeof h) return false;
    std::memcpy(&h, in, sizeof h);
    if (std::memcmp(h.magic, "Y8BX", 4) || h.build != box_build || h.block != m_seen.block || h.used > BLOCK || size - sizeof h < h.used) return false;
    const char *from = static_cast<const char *>(in) + sizeof h;
    const bool ours = h.stamp && proof != Proof::NONE && stamp() &&
        h.stamp == (proof == Proof::HOST ? host_says(*stamp()) : stamp()->make(head(h.used), from, h.used));
    if (!ours) {
        m_foreign = true;
        if (!m_checked) { m_checked = true; s_calls = &box_checked; s_calls->use(CORE); } // before anything of it is looked at
    }
    m_loaded = true;
    bool ok = false;
    const bool done = enter([&] {
        const uint32_t core = s_calls->box_core_size(CORE), before = m_seen.used;
        if (core > h.used) return;
        std::memcpy(place(s_calls->box_buffer(CORE, core), core), from, core);
        if (!s_calls->box_accepts(CORE, h.used)) return;
        std::memcpy(place(m_seen.block, h.used), from, h.used);
        ok = true;
        s_calls->box_accepted(CORE, h.used, before);
        look();
    });
    return done && ok;
}

} // namespace yap8c
