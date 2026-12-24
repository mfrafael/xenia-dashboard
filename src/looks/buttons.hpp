// Dashboard looks - The controller's buttons by name, the Xbox way or the PlayStation way.
// Copyright (C) 2026 mfrafael
// SPDX-License-Identifier: GPL-3.0-or-later
//
// The looks were Xbox 360 dashboards, and say A, B, LB and RB; a player who
// would rather read the pad in hand chooses PlayStation in Settings, System
// (Settings::xbox_glyphs) and reads Cross, Circle, L1 and R1.

#pragma once

#include "core/settings.hpp"
#include "gfx/draw_list.hpp"
#include "ui/fonts.hpp"

namespace hui::looks
{

enum class Pad
{
    confirm,
    back,
    page_prev, // L1
    page_next, // R1
    jump_prev, // L2
    jump_next, // R2
    l3,        // a press on a stick, which has a name and no picture
    r3,
    options,
    square,   // Xbox X
    triangle, // Xbox Y
};

const char *button_name(const Settings &settings, Pad button);

// The looks' face buttons are pictures of the Xbox ones. With PlayStation
// chosen this draws the face instead, from shapes (ui/glyphs.hpp), in the
// square `at`, fainter when it is not `lit` (the looks' "-off" pictures),
// and returns true; with Xbox it draws nothing and the look draws its own.
// `fill` is how much of its square the look's picture fills with the button
// (its margin is transparent), so both choices show buttons of one size.
bool draw_face(gfx::DrawList &list, const ui::Fonts &fonts, const Settings &settings, Pad button,
               const gfx::Rect &at, bool lit = true, float fill = 1.0f);

// A hint's button in the screens every look shares (Settings, Choose
// picture), `height` tall, its left edge at x and centred on cy; returns its
// width. PlayStation draws the pad's own mark (Options its three lines),
// Xbox the 360's coloured A, B, X or Y, or a key cap with LB, Start and such.
float draw_hint_button(gfx::DrawList &list, const ui::Fonts &fonts, const Settings &settings,
                       Pad button, float x, float cy, float height);

} // namespace hui::looks
