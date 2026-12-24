// Dashboard looks - Blades's More: the grey blade that slid over the original dashboard.
// Copyright (C) 2026 mfrafael
// SPDX-License-Identifier: GPL-3.0-or-later
//
// The Xbox 360's Guide was a system program, not part of the dashboard, so
// its scene is not among the files here. Its edge, though, is a closed grey
// blade of the dashboard's skin ("blade_grey_rt") cut along its tab: this
// draws that one, larger, and the brushed panel beside it, measured on the
// reference video (owner, 2026-12-18).

#pragma once

#include "gfx/draw_list.hpp"
#include "xui/painter.hpp"

#include <vector>

namespace hui::looks::more_blade
{

// Where things go on the panel, in canvas pixels once it is all the way in.
constexpr float kLeft = 147.0f;
constexpr float kRight = 705.0f;
constexpr float kHeaderEnd = 136.0f;
constexpr float kFooterTop = 855.0f;
// How far left it starts from.
constexpr float kTravel = 900.0f;

// The blade at a height: where the panel ends and it begins, and where its
// tab ends, in canvas pixels.
struct Edge
{
    float y = 0.0f;
    float left = 0.0f;
    float right = 0.0f;
};
// A point of the line the tab is cut along, and the way out of the blade.
struct RimPoint
{
    float x = 0.0f;
    float y = 0.0f;
    float out_x = 1.0f;
    float out_y = 0.0f;
};
struct Shape
{
    std::vector<Edge> edges;   // down the screen, from above its top to below its bottom
    std::vector<RimPoint> rim; // up the screen, one line without a break
    float wider = 0.0f;        // than More's: how far right all of it is
};
// Straight when the skin is not there.
Shape shape(const xui::Scene &scene, float wider = 0.0f);

// The panel and its blade, empty, over what the look drew. From the right it
// is the same one mirrored: what it holds goes from 1920 - kRight on.
enum class Side
{
    left,
    right,
};
void draw(gfx::DrawList &list, const xui::Painter &painter, const Shape &shape,
          Side side = Side::left);

} // namespace hui::looks::more_blade
