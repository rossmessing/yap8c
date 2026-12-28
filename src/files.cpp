// yap8c - Copyright (C) 2026 yap8c contributors. GPL-3.0-or-later.
#include "files.h"
#include "cart.h"
#include <algorithm>
#include <cerrno>
#include <cstdio>
#include <sys/types.h>
#include <sys/stat.h>
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <direct.h>
#include <io.h>
#else
#include <unistd.h>
#endif

namespace yap8c {

#ifdef _WIN32
static std::wstring wide(const std::string &s)
{
    std::wstring out(size_t(MultiByteToWideChar(CP_UTF8, 0, s.data(), int(s.size()), nullptr, 0)), 0);
    if (!out.empty()) MultiByteToWideChar(CP_UTF8, 0, s.data(), int(s.size()), &out[0], int(out.size()));
    return out;
}
static std::FILE *open(const std::string &path, bool write) { return _wfopen(wide(path).c_str(), write ? L"wb" : L"rb"); }
static bool settle(std::FILE *f) { return !std::fflush(f) && !_commit(_fileno(f)); }
bool move_file(const std::string &from, const std::string &to)
{
    return MoveFileExW(wide(from).c_str(), wide(to).c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH);
}
void make_folder(const std::string &path) { _wmkdir(wide(path).c_str()); }
#else
static std::FILE *open(const std::string &path, bool write) { return std::fopen(path.c_str(), write ? "wb" : "rb"); }
static bool settle(std::FILE *f) { return !std::fflush(f) && (!fsync(fileno(f)) || errno == EINVAL); } // some systems can't
bool move_file(const std::string &from, const std::string &to) { return !std::rename(from.c_str(), to.c_str()); }
void make_folder(const std::string &path) { mkdir(path.c_str(), 0777); }
#endif

Read read_file(const std::string &path, std::string &data, size_t most)
{
#ifdef _WIN32
    struct _stat64 about;
    const int bad = _wstat64(wide(path).c_str(), &about);
#else
    struct stat about;
    const int bad = stat(path.c_str(), &about);
#endif
    if (bad) return errno == ENOENT || errno == ENOTDIR ? Read::NONE : Read::FAILED;
    if ((about.st_mode & S_IFMT) != S_IFREG || about.st_size < 0 || (unsigned long long)about.st_size > most) return Read::FAILED;
    std::FILE *f = open(path, false);
    if (!f) return errno == ENOENT ? Read::NONE : Read::FAILED;
    data.resize(size_t(about.st_size));
    data.resize(data.empty() ? 0 : std::fread(&data[0], 1, data.size(), f));
    const bool ok = !std::ferror(f);
    std::fclose(f);
    return ok ? Read::OK : Read::FAILED;
}

bool write_file(const std::string &path, const std::string &data)
{
    const std::string part = path + ".part";
    std::FILE *f = open(part, true);
    if (!f) return false;
    bool ok = std::fwrite(data.data(), 1, data.size(), f) == data.size();
    ok = settle(f) && ok; // on the card before it takes the old one's place, or a power cut can leave it empty
    ok = !std::fclose(f) && ok;
    return ok && move_file(part, path);
}

bool read_beside(const std::string &folder, const std::string &name, std::string &data)
{
    if (name.empty() || name[0] == '/' || name[0] == '\\' || name.find('\0') != std::string::npos) return false;
#ifdef _WIN32
    if (name.find(':') != std::string::npos) return false; // another drive
#endif
    for (size_t at = 0; at < name.size(); ) {
        const size_t end = std::min(name.find_first_of("/\\", at), name.size());
        if (name.compare(at, end - at, "..") == 0) return false;
        at = end + 1;
    }
    return read_file(folder + name, data, 4 << 20) == Read::OK;
}

} // namespace yap8c
