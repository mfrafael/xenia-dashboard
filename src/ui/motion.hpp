// ORION Media Center - Where a sound is heard, by where it is made on the screen.
// Copyright (C) 2026 BlackBearReloaded
// Copyright (C) 2026 mfrafael
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include <algorithm>

namespace hui::ui
{

// Stereo position for a sound made at virtual x (0..1920): subtle on purpose.
inline float pan_for_x(float x)
{
    return std::clamp((x - 960.0f) / 960.0f, -1.0f, 1.0f) * 0.55f;
}

} // namespace hui::ui
