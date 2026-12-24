// Dashboard looks - Kinect's and Metro's light panels: Settings, the help, Kinect's More.
// Copyright (C) 2026 mfrafael
// SPDX-License-Identifier: GPL-3.0-or-later
//
// From the Kinect update on, the console's panels are flat: a light sheet
// with a line under each row, a grey one beside it, a green bar on the
// focus. Sizes and colours measured on videos of the console, in canvas
// pixels.

#pragma once

#include "gfx/draw_list.hpp"
#include "looks/help.hpp"
#include "looks/more.hpp"
#include "looks/settings_screen.hpp"
#include "ui/fonts.hpp"

#include <functional>
#include <string>

namespace hui::looks::light_panels
{

// The shades that differ between the two dashboards.
struct Shades
{
    gfx::Color sheet_top, sheet_bottom; // the light side
    gfx::Color grey_top, grey_bottom;   // the one beside it
    gfx::Color focus_top, focus_bottom; // the bar on the focused row
};
const Shades &kinect();
const Shades &metro();

// The wide panel's place: the settings' and the help's.
inline constexpr gfx::Rect kWide = {300.0f, 172.0f, 1320.0f, 720.0f};
inline constexpr float kRow = 70.5f;

// Fast, then settling, as both dashboards move.
float ease(float t);

// Where the Guide's sheet is, as small as the console had it.
inline constexpr gfx::Rect kGuide = {547.0f, 303.0f, 823.0f, 473.0f};

// Kinect's options of a title, as its Xbox Guide: a small sheet over the
// darkened screen, the other tabs on their sides next to it. Its details turn
// it into the wide sheet, what can be done at the bottom.
void draw_more(gfx::DrawList &list, const ui::FontRef &font, const MorePanel &panel);

void draw_settings(gfx::DrawList &list, const ui::FontRef &font, const Shades &shades,
                   const SettingsPanel &panel, std::uint32_t preview);

// What each button does, half of them on each side. `face` draws a face
// button centred on a point.
void draw_help(gfx::DrawList &list, const ui::Fonts &fonts, const Settings &settings,
               const Shades &shades, const HelpPanel &help,
               const std::function<void(Pad, float, float)> &face);

} // namespace hui::looks::light_panels
