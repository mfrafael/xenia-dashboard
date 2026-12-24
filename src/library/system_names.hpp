// Dashboard - The names of game systems.
// Copyright (C) 2026 BlackBearReloaded
// Copyright (C) 2026 mfrafael
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include <string>
#include <string_view>

namespace hui::library
{

// "Nintendo - Game Boy Advance" as its tab says it: "GBA".
std::string short_system_name(std::string_view database);
// The system a game shows on: Game Boy games on the Game Boy Color's.
std::string shelf_system(std::string_view system);
const std::string &shelf_of(const std::string &system);

} // namespace hui::library
