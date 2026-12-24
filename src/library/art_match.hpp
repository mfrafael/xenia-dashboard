// ORION Media Center - Titles compared: a game's name folded, and text for a URL.
// Copyright (C) 2026 BlackBearReloaded
// Copyright (C) 2026 mfrafael
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include <string>
#include <string_view>

namespace hui::library
{

// The title alone, folded for comparison: "Legend of Zelda, The - The Minish
// Cap (USA)" and "The Legend of Zelda - The Minish Cap (U)" both give
// "legendofzeldatheminishcap".
std::string art_key(std::string_view name);

// The name with its numbers written the other way, "Hero 3 - Up" for "Hero III
// - Up" and back: 2 to 20, whole words after the first, and no letter alone
// read as a number. Empty when that changes nothing.
std::string other_numerals(std::string_view name);

// Percent-encodes a path segment for a URL (everything but A-Z a-z 0-9 - _ . ~).
std::string url_encode(std::string_view text);

} // namespace hui::library
