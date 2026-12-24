// Xenia Dashboard - On Windows, what app.sh does before the app on Linux.
// Copyright (C) 2026 mfrafael
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include <string>
#include <vector>

namespace hui::desktop
{

// The arguments main() takes (assets, data folder, games list, launcher),
// found beside the .exe, with the games looked for first (core/library.js).
// The data is in %APPDATA%, or with a "Xenia Dashboard Data" folder beside the
// .exe in it, as the 1.x's portable build kept it. Messages go to log.txt.
std::vector<std::string> windows_start();

} // namespace hui::desktop
