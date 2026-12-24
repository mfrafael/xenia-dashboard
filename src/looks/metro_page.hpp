// Dashboard looks - Metro's page for a title: More as tiles, and its details.
// Copyright (C) 2026 mfrafael
// SPDX-License-Identifier: GPL-3.0-or-later
//
// The 2011 dashboard had no menu for a game but a page: its name at the top
// right, the page's at the left, green tiles three high and the cover beside
// them. Its details are a page of their own. Measured on a video of the console, in canvas
// pixels.

#pragma once

#include "gfx/draw_list.hpp"
#include "looks/more.hpp"
#include "ui/fonts.hpp"

namespace hui::looks::metro_page
{

// Tiles to a column, filled column by column (MoreMenu::set_columns).
inline constexpr int kHigh = 3;

// The first column of tiles shown: four are, the focused one among them.
int first_column(int choice, int count);

void draw(gfx::DrawList &list, const ui::FontRef &font, const MorePanel &panel);

} // namespace hui::looks::metro_page
