// ORION Media Center - One file of a ZIP on disk, read in pieces as it inflates.
// Copyright (C) 2026 BlackBearReloaded
// Copyright (C) 2026 mfrafael
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include <functional>
#include <string>
#include <string_view>

namespace hui::sys
{

// Calls `each` with the contents of `entry` in the archive at `zip`, a piece
// at a time, so a file larger than the app's heap (LaunchBox's database is
// several hundred megabytes inflated) never sits in memory. False with
// *error set when the archive or the entry cannot be read, or when `each`
// returned false. Nothing on a PC.
bool read_zip_entry(const std::string &zip, const std::string &entry,
                    const std::function<bool(std::string_view)> &each, std::string *error);

} // namespace hui::sys
