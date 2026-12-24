// Xenia Dashboard - A notification, the same in every dashboard.
// Copyright (C) 2026 mfrafael
// SPDX-License-Identifier: GPL-3.0-or-later
//
// The 1.x's: a grey pill in the style of the Xbox 360's "Achievement
// unlocked" that slides in at the top right, stays and goes.

#pragma once

#include "gfx/draw_list.hpp"
#include "ui/fonts.hpp"

#include <string_view>

namespace hui::ui
{

// Where the pill is, `age` seconds after it came with `left` still to stay.
// still: it fades where it is, without sliding (reduced motion).
gfx::Rect toast_box(const Fonts &fonts, std::string_view title, std::string_view text, float age,
                    float left, bool still);

void draw_toast(gfx::DrawList &list, const Fonts &fonts, std::string_view title,
                std::string_view text, float age, float left, bool still);

} // namespace hui::ui
