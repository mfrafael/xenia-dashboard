// Dashboard looks - NXE's Xbox Guide: More on its tabs, the details on its wide page.
// Copyright (C) 2026 mfrafael
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "gfx/draw_list.hpp"
#include "looks/more.hpp"
#include "ui/fonts.hpp"

namespace hui::looks::nxe_guide
{

// The two sizes of its sheet, as the console had them.
constexpr gfx::Rect kGuide = {546.0f, 303.0f, 822.0f, 474.0f};
constexpr gfx::Rect kWide = {312.0f, 137.0f, 1296.0f, 788.0f};

void draw_more(gfx::DrawList &list, const ui::FontRef &font, const MorePanel &panel);

} // namespace hui::looks::nxe_guide
