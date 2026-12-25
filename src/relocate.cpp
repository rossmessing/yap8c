// yap8c - Copyright (C) 2026 yap8c contributors. GPL-3.0-or-later.
// Walks the Lua heap by type. Knows the private layout of the vendored Lua.
#include "relocate.h"
#include "lua.h"
#include "lobject.h"
#include "lstate.h"
#include "ltable.h"
#include "lgc.h"
#include "lfunc.h"

namespace yap8c {

const void *lua_dummynode() { return luaH_dummynode(); }

namespace {

struct Walk {
    char *copy;
    uintptr_t was, will_be;
    size_t size;
    const void *const *olds, *const *news;
    size_t count;
    bool ok = true;

    bool inside(uintptr_t p) const { return p - was < size; }

    // Moves a pointer; returns where its target sits in the copy.
    template<typename T> T *heap(T *&p)
    {
        const uintptr_t v = reinterpret_cast<uintptr_t>(p);
        if (!v) return nullptr;
        if (!inside(v)) { ok = false; return nullptr; }
        p = reinterpret_cast<T *>(v - was + will_be);
        return reinterpret_cast<T *>(copy + (v - was));
    }
    // For fields that can hold leftovers nobody reads.
    template<typename T> void loose(T *&p)
    {
        const uintptr_t v = reinterpret_cast<uintptr_t>(p);
        p = inside(v) ? reinterpret_cast<T *>(v - was + will_be) : nullptr;
    }
    template<typename T> void fixed(T &p)
    {
        if (!p) return;
        for (size_t i = 0; i < count; ++i)
            if (olds[i] == reinterpret_cast<const void *>(p)) {
                p = reinterpret_cast<T>(const_cast<void *>(news[i]));
                return;
            }
        ok = false;
    }

    void value(TValue *v)
    {
        if (ttislcf(v)) fixed(val_(v).f);
        else if (iscollectable(v) || ttisdeadkey(v)) heap(val_(v).gc);
    }

    void ci(lua_State *L, CallInfo *c, CallInfo *current)
    {
        // Entries past the current one are spare; only their links matter.
        for (bool live = true; c && ok; ) {
            if (live) {
                heap(c->func);
                heap(c->top);
                if (isLua(c)) { heap(c->u.l.base); heap(c->u.l.savedpc); }
                else if (c == &L->base_ci || L->status > LUA_YIELD)
                    c->u.c.k = nullptr; // never set, or a coroutine that died
                else fixed(c->u.c.k);
                if (c == current) live = false;
            }
            heap(c->previous);
            c = heap(c->next);
        }
    }

    void thread(lua_State *L)
    {
        heap(L->l_G);
        heap(L->top);
        heap(L->stack_last);
        TValue *stack = heap(L->stack);
        if (stack)
            for (int i = 0; i < L->stacksize; ++i) value(stack + i);
        CallInfo *current = heap(L->ci);
        ci(L, &L->base_ci, current);
        L->oldpc = nullptr;
        L->errorJmp = nullptr;
        L->hook = nullptr;
        loose(L->gclist);
        list(L->openupval, true);
    }

    void table(Table *t)
    {
        TValue *a = heap(t->array);
        for (int i = 0; i < t->sizearray; ++i) value(a + i);
        loose(t->gclist);
        heap(t->metatable);
        const uintptr_t n = reinterpret_cast<uintptr_t>(t->node);
        if (!inside(n)) {
            fixed(t->node);
            t->lastfree = t->node; // no free slots in the shared empty node
            return;
        }
        heap(t->lastfree);
        Node *node = heap(t->node);
        for (int i = 0; i < sizenode(t); ++i) {
            value(gval(node + i));
            value(gkey(node + i));
            heap(node[i].i_key.nk.next);
        }
    }

    void proto(Proto *p)
    {
        TValue *k = heap(p->k);
        for (int i = 0; i < p->sizek; ++i) value(k + i);
        heap(p->code);
        heap(p->lineinfo);
        Proto **sub = heap(p->p);
        for (int i = 0; i < p->sizep; ++i) heap(sub[i]);
        LocVar *lv = heap(p->locvars);
        for (int i = 0; i < p->sizelocvars; ++i) heap(lv[i].varname);
        Upvaldesc *uv = heap(p->upvalues);
        for (int i = 0; i < p->sizeupvalues; ++i) heap(uv[i].name);
        heap(p->cache);
        heap(p->source);
        loose(p->gclist);
    }

    void object(GCObject *o, bool open)
    {
        switch (gch(o)->tt) {
        case LUA_TSHRSTR: case LUA_TLNGSTR: break;
        case LUA_TTABLE: table(&o->h); break;
        case LUA_TPROTO: proto(&o->p); break;
        case LUA_TTHREAD: thread(&o->th); break;
        case LUA_TUSERDATA:
            heap(o->u.uv.metatable);
            heap(o->u.uv.env);
            break;
        case LUA_TUPVAL:
            heap(o->uv.v);
            if (open) { heap(o->uv.u.l.prev); heap(o->uv.u.l.next); }
            else value(&o->uv.u.value);
            break;
        case LUA_TCCL:
            fixed(o->cl.c.f);
            loose(o->cl.c.gclist);
            for (int i = 0; i < o->cl.c.nupvalues; ++i) value(&o->cl.c.upvalue[i]);
            break;
        case LUA_TLCL:
            heap(o->cl.l.p);
            loose(o->cl.l.gclist);
            for (int i = 0; i < o->cl.l.nupvalues; ++i) heap(o->cl.l.upvals[i]);
            break;
        default: ok = false;
        }
    }

    void list(GCObject *&head, bool open = false)
    {
        for (GCObject *o = heap(head); o && ok; ) {
            object(o, open);
            o = heap(gch(o)->next);
        }
    }

    void global(global_State *g)
    {
        g->ud = reinterpret_cast<void *>(will_be);
        fixed(g->frealloc);
        fixed(g->panic);
        fixed(g->version);
        heap(g->pico8memory);
        value(&g->l_registry);
        GCObject **hash = heap(g->strt.hash);
        for (int i = 0; i < g->strt.size && ok; ++i) list(hash[i]);
        list(g->allgc);
        list(g->finobj);
        list(g->tobefnz);
        loose(g->sweepgc);
        loose(g->sweepfin);
        loose(g->gray);
        loose(g->grayagain);
        loose(g->weak);
        loose(g->ephemeron);
        loose(g->allweak);
        heap(g->uvhead.u.l.prev);
        heap(g->uvhead.u.l.next);
        heap(g->buff.buffer);
        heap(g->memerrmsg);
        for (TString *&s : g->tmname) heap(s);
        for (Table *&t : g->mt) heap(t);
        if (lua_State *main = heap(g->mainthread)) thread(main);
    }
};

} // namespace

bool relocate(Core *copy, const char *was, const char *will_be,
              const void *const *old_static, const void *const *new_static, size_t count)
{
    Walk w{reinterpret_cast<char *>(copy), reinterpret_cast<uintptr_t>(was),
           reinterpret_cast<uintptr_t>(will_be), copy->arena.high,
           old_static, new_static, count};
    lua_State *L = w.heap(copy->L);
    w.heap(copy->cart);
    if (!L || !w.inside(reinterpret_cast<uintptr_t>(L->l_G))) return false;
    w.global(reinterpret_cast<global_State *>(w.copy + (reinterpret_cast<uintptr_t>(L->l_G) - w.was)));
    return w.ok;
}

} // namespace yap8c
