// Dashboard looks - Where the looks' texture names are kept (no GL here).
// Copyright (C) 2026 mfrafael
// SPDX-License-Identifier: GPL-3.0-or-later

#include "looks/gallery.hpp"

#include <map>

namespace hui::looks
{

namespace
{

std::map<std::string, Picture, std::less<>> &pictures()
{
    static std::map<std::string, Picture, std::less<>> all;
    return all;
}

} // namespace

Picture picture(std::string_view key)
{
    const auto &all = pictures();
    const auto found = all.find(key);
    return found == all.end() ? Picture{} : found->second;
}

void store_picture(const std::string &key, const Picture &value)
{
    pictures()[key] = value;
}

} // namespace hui::looks
