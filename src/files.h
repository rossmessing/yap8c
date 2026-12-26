// yap8c - Copyright (C) 2026 yap8c contributors. GPL-3.0-or-later.
// The few things yap8c does with files. Paths are UTF-8 on every system.
#pragma once
#include <cstddef>
#include <string>

namespace yap8c {

enum class Read { NONE, OK, FAILED };     // no such file, read, or there but out of reach

Read read_file(const std::string &path, std::string &data, size_t most); // plain files up to that size only
bool write_file(const std::string &path, const std::string &data);       // the old file stays whole until the new one is
bool move_file(const std::string &from, const std::string &to);          // replaces
void make_folder(const std::string &path);

} // namespace yap8c
