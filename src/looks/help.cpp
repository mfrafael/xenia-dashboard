// Dashboard looks - The help a click on the touchpad opens: what each button does.
// Copyright (C) 2026 mfrafael
// SPDX-License-Identifier: GPL-3.0-or-later

#include "looks/help.hpp"

#include "core/i18n.hpp"
#include "ui/glyphs.hpp"

#include <utility>

namespace hui::looks
{

using i18n::tr;

bool turn_buttons(const InputFrame &input, Settings &settings)
{
    if (input.nav != Direction::left && input.nav != Direction::right)
        return false;
    settings.xbox_glyphs = !settings.xbox_glyphs;
    return true;
}

std::vector<HelpRow> help_rows(const std::vector<std::string> &looks, bool xbox, HelpFor where)
{
    using Touch = HelpRow::Touch;
    std::vector<HelpRow> rows = {
        {{Pad::confirm}, Touch::none, tr("Open"), tr("The game, app or setting you are on")},
        {{Pad::back}, Touch::none, tr("Back"), ""},
        {{Pad::square}, Touch::none, tr("Favorite"), tr("Adds to Favorites, or removes")},
        {{Pad::triangle}, Touch::none, tr("Search"), tr("Finds a title by its name")},
        {{Pad::options}, Touch::none, tr("More"), tr("Details, rename, choose picture, hide")},
        {{Pad::r3}, Touch::none, tr("Sort"), tr("Changes the order")},
    };
    rows.push_back({{Pad::jump_prev, Pad::jump_next},
                    Touch::none,
                    tr("Change section"),
                    where.pc_together ? tr("Favorites, Games, Settings")
                                        : tr("Favorites, Xbox 360, PC, Settings")});
    if (looks.size() > 1)
    {
        std::string names;
        for (const std::string &look : looks)
            names += (names.empty() ? "" : ", ") + look;
        rows.push_back({{}, Touch::swipe, tr("Switch dashboard"), std::move(names)});
    }
    if (where.keyboard) // no buttons to choose the names of
        rows.push_back({{}, Touch::sides, tr("Move"), ""});
    else
        rows.push_back({{},
                        Touch::sides,
                        i18n::trf("Buttons: {0}", {xbox ? "Xbox" : "PlayStation"}),
                        tr("Left and right change them, here")});
    rows.push_back({{}, Touch::click, tr("Help"), tr("Opens and closes this page")});
    return rows;
}

void draw_help_keys(gfx::DrawList &list, const ui::Fonts &fonts, const Settings &settings,
                    const HelpRow &row, float x, float cy, float height, const ui::FontRef &font,
                    gfx::Color ink, const std::function<void(Pad, float, float)> &face)
{
    for (const Pad key : row.keys)
    {
        const bool round =
            key == Pad::confirm || key == Pad::back || key == Pad::square || key == Pad::triangle;
        if (round && face && settings.device == Device::pad)
        {
            face(key, x + height / 2.0f, cy);
            x += height + 8.0f;
        }
        else
            x += draw_hint_button(list, fonts, settings, key, x, cy, height) + 8.0f;
    }
    if (row.touch == HelpRow::Touch::none)
        return;
    if (settings.device != Device::pad && row.touch != HelpRow::Touch::swipe)
    {
        const float size = height * 0.55f;
        ui::text(list, font, row.touch == HelpRow::Touch::sides ? "Arrows / WASD" : "H", x,
                 cy + size * 0.35f, size, ink);
        return;
    }
    ui::GlyphStyle pad = ui::GlyphStyle::dark();
    pad.edge = gfx::Color::rgb(0xffffff, 0.85f); // as bright as the key caps beside it
    if (row.touch == HelpRow::Touch::sides)
    {
        ui::draw_button(list, fonts, pad, ui::Button::dpad, x, cy, height);
        return;
    }
    ui::draw_button(list, fonts, pad, ui::Button::touchpad, x, cy, height);
    x += ui::button_width(ui::Button::touchpad, height) + 10.0f;
    const float size = height * 0.55f;
    ui::text(list, font, row.touch == HelpRow::Touch::swipe ? tr("Swipe") : tr("Click"), x,
             cy + size * 0.35f, size, ink);
}

} // namespace hui::looks
