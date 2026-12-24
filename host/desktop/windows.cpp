// Xenia Dashboard - What the Windows build needs of the system.
// Copyright (C) 2026 mfrafael
// SPDX-License-Identifier: GPL-3.0-or-later

#ifdef _WIN32

#include <cstdlib>
#include <fcntl.h>
#define WIN32_LEAN_AND_MEAN
#include <windows.h>

bool replace_file(const char *from, const char *to)
{
    return MoveFileExA(from, to, MOVEFILE_REPLACE_EXISTING) != 0;
}

namespace
{
// Files are bytes, as on Linux: no line ends rewritten.
const int kBinary = _set_fmode(_O_BINARY);
} // namespace

#endif
