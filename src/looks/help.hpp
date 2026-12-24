// Dashboard looks - The help a click on the touchpad opens: what each button does.
// Copyright (C) 2026 mfrafael
// SPDX-License-Identifier: GPL-3.0-or-later
//
// One page for every look, as the buttons do the same in all of them: this
// is what it says. The shell opens and closes it (app/shell.cpp). A look
// draws it on a panel of its own (Concept::draw_help: Blades on the Guide's
// grey blade, the NXE on its settings panel).

#pragma once

#include "core/input.hpp"
#include "core/settings.hpp"
#include "gfx/draw_list.hpp"
#include "looks/buttons.hpp"
#include "ui/fonts.hpp"

#include <functional>
#include <string>
#include <vector>

namespace hui::looks
{

struct HelpRow
{
    enum class Touch
    {
        none,
        swipe,
        click,
        sides, // the d-pad's left and right
    };
    std::vector<Pad> keys; // beside each other: L1 and R1
    Touch touch = Touch::none;
    std::string does;
    std::string more; // a few words on it
};

// What a look draws its help from.
struct HelpPanel
{
    std::vector<HelpRow> rows;
    std::string version; // "Xiboca 01.000.000", or empty
    float shown = 0.0f;  // 0 to 1 at an even pace: the look gives it its curve
};

// A row's buttons in a look's panel, from x on and centred on cy. `face`
// draws one of the four face buttons the look's own way.
void draw_help_keys(gfx::DrawList &list, const ui::Fonts &fonts, const Settings &settings,
                    const HelpRow &row, float x, float cy, float height, const ui::FontRef &font,
                    gfx::Color ink, const std::function<void(Pad, float, float)> &face = {});

// `looks`: the names a swipe goes through; with fewer than two it is left out.
// `xbox`: whose buttons the page shows now (Settings::xbox_glyphs), which Left
// and Right change while it is open (turn_buttons).
// The desktop's differences: its tabs, and keys where buttons would be.
struct HelpFor
{
    bool pc_together = false;
    bool keyboard = false;
};
std::vector<HelpRow> help_rows(const std::vector<std::string> &looks, bool xbox = true,
                               HelpFor where = {});

// Left or Right with the help open: the other buttons, Xbox or PlayStation.
// False when neither was pressed.
bool turn_buttons(const InputFrame &input, Settings &settings);

} // namespace hui::looks
