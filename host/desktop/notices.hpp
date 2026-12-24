// Xenia Dashboard - What the background work says, for the window to show.
// Copyright (C) 2026 mfrafael
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include <string>

namespace hui::desktop
{

// The last thing sys::notify was told since this was asked; "" if nothing.
// Any thread may notify.
std::string take_notice();

} // namespace hui::desktop
