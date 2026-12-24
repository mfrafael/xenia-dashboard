// ORION Media Center - The drives: which one a path is on, and how it is called.
// Copyright (C) 2026 BlackBearReloaded
// Copyright (C) 2026 mfrafael
// SPDX-License-Identifier: GPL-3.0-or-later

#include "orion/drives.hpp"

#include "core/i18n.hpp"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <unordered_map>

namespace hui::orion
{

namespace
{

bool starts_with(const std::string &path, const std::string &root)
{
    return path.size() >= root.size() && path.compare(0, root.size(), root) == 0 &&
           (path.size() == root.size() || path[root.size()] == '/');
}

} // namespace

std::string drive_of(const std::string &path)
{
    for (const char *kind : {"/mnt/usb", "/mnt/ext"})
    {
        const std::string prefix = kind;
        if (path.compare(0, prefix.size(), prefix) != 0 || path.size() <= prefix.size())
            continue;
        const std::size_t end = path.find('/', prefix.size());
        return path.substr(0, end);
    }
    // Everything else Xiboca lists lives on the console's own storage: its
    // homebrew folders, installed packages and the system's copies.
    for (const char *root : {"/data", "/user", "/system_ex", "/app0"})
    {
        if (starts_with(path, root))
            return "/data";
    }
    return "";
}

std::string drive_name(const std::string &root)
{
    if (root == "/data")
        return i18n::tr("The console's storage");
    const auto number = [&](std::size_t at) { return std::atoi(root.c_str() + at) + 1; };
    if (root.rfind("/mnt/usb", 0) == 0 && root.size() > 8)
        return i18n::trf("USB drive {0}", {std::to_string(number(8))});
    if (root == "/mnt/ext0")
        return i18n::tr("Extended storage");
    if (root.rfind("/mnt/ext", 0) == 0 && root.size() > 8)
        return i18n::trf("Extended storage {0}", {std::to_string(number(8))});
    return "";
}

std::string format_bytes(std::uint64_t bytes)
{
    constexpr double kKilo = 1000.0;
    const double value = static_cast<double>(bytes);
    char text[32];
    if (value >= kKilo * kKilo * kKilo * kKilo)
        std::snprintf(text, sizeof(text), "%.1f TB", value / (kKilo * kKilo * kKilo * kKilo));
    else if (value >= kKilo * kKilo * kKilo)
        std::snprintf(text, sizeof(text), "%.0f GB", value / (kKilo * kKilo * kKilo));
    else if (value >= kKilo * kKilo || bytes == 0)
        std::snprintf(text, sizeof(text), "%.0f MB", value / (kKilo * kKilo));
    else // a small file: an ELF program, a cartridge's game
        std::snprintf(text, sizeof(text), "%.0f KB", std::max(1.0, value / kKilo));
    return text;
}

} // namespace hui::orion
