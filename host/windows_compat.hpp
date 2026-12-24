// Xenia Dashboard - The POSIX calls Windows names otherwise or lacks. Put
// before every file of the Windows build (tools/build-windows.sh).
// Copyright (C) 2026 mfrafael
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include <cstddef>
#include <ctime>
#include <direct.h>
#include <fcntl.h>
#include <io.h>
#include <sys/types.h>
#include <unistd.h>

#define O_DIRECTORY 0
#define DT_DIR 4
#define DT_REG 8

inline int mkdir(const char *path, int)
{
    return ::_mkdir(path);
}
inline int fchmod(int, int)
{
    return 0; // Windows has no modes to set
}
inline int fsync(int file)
{
    return ::_commit(file);
}
inline std::tm *localtime_r(const std::time_t *time, std::tm *out)
{
    return ::localtime_s(out, time) == 0 ? out : nullptr;
}
// Reads at a place without moving the file's (one reader at a time).
inline ssize_t pread(int file, void *data, std::size_t size, long long at)
{
    if (::_lseeki64(file, at, SEEK_SET) < 0)
        return -1;
    return ::read(file, data, static_cast<unsigned>(size));
}
// rename() that replaces the file there, in one step.
bool replace_file(const char *from, const char *to);
