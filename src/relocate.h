// yap8c - Copyright (C) 2026 yap8c contributors. GPL-3.0-or-later.
#pragma once
#include "machine.h"

namespace yap8c {

// Rewrites every pointer in a copied block so it works at a new address and
// with a new build's code addresses. `copy` holds the bytes, `was` is where they
// lived, `will_be` is where they are going. False if any pointer is unknown.
bool relocate(Core *copy, const char *was, const char *will_be,
              const void *const *old_static, const void *const *new_static, size_t count);

const void *lua_dummynode();

} // namespace yap8c
