// ORION Media Center - Factories of every UI design in the app.
// Copyright (C) 2026 BlackBearReloaded
// Copyright (C) 2026 mfrafael
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "app/concept.hpp"

#include <memory>

namespace hui::concepts
{

// One function per design, each defined in its own file in this directory.
// To add a design: write the file, declare its factory here and list it in
// registry.cpp. Nothing else in the app needs to change.
std::unique_ptr<app::Concept> make_nxe(app::Context &context);
std::unique_ptr<app::Concept> make_kinect(app::Context &context);
std::unique_ptr<app::Concept> make_metro(app::Context &context);
std::unique_ptr<app::Concept> make_blades(app::Context &context);

} // namespace hui::concepts
