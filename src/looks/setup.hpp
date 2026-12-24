// Dashboard looks - Where the install wizard is.
// Copyright (C) 2026 mfrafael
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

namespace hui::looks
{

// The wizard is a page of Settings (looks/setup_settings.cpp). Where it is
// lives here, outside any look, so that changing dashboard keeps the place.
struct SetupState
{
    int step = -1;       // the step that is on; below zero, none
    bool away = false;   // in a page of Settings the step opened
    bool looked = false; // whether to open by itself was decided
};

} // namespace hui::looks
