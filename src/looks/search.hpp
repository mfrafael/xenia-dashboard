// Dashboard looks - Triangle: any title on the console found by its name, in every look.
// Copyright (C) 2026 mfrafael
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "app/concept.hpp"
#include "looks/content.hpp"
#include "looks/launch.hpp"
#include "looks/more.hpp"
#include "looks/keypad.hpp"

#include <string>
#include <string_view>

namespace hui::looks
{

// A name as it is compared: lower case, no accents, one space between words
// and nothing else ("Pokémon: Red" is "pokemon red").
std::string search_text(std::string_view name);

// The card of the cover in that column of the results.
gfx::Rect search_card(int column);

// The titles whose names have every word typed, of every channel and system
// but the hidden ones: names that begin with the text first, then those with
// words that do, then the rest, each by name. Entry::detail says the system.
Section find_titles(const app::Context &context, std::string_view typed);

// The search over a look: a keyboard, and above it what was found so far. It
// stands between a look and its More, which it opens on a title found too.
class Search
{
  public:
    // In place of MoreMenu::update: Triangle opens the search, which takes
    // the input while it is up; without it all goes to menu.
    bool update(app::Context &context, const InputFrame &input, const Entry *focused, float dt,
                app::Feedback &feedback, Launcher &launcher, MoreMenu &menu);
    // Over everything the look drew, under More and the launch scene.
    void draw(gfx::DrawList &list, const app::Context &context) const;
    bool is_open() const
    {
        return open_;
    }

  private:
    void type(app::Context &context, const InputFrame &input, app::Feedback &feedback);
    void choose(app::Context &context, const InputFrame &input, app::Feedback &feedback,
                Launcher &launcher);
    void find(const app::Context &context);
    void want_covers(app::Context &context) const;
    void draw_found(gfx::DrawList &list, const app::Context &context, float a) const;
    void draw_hints(gfx::DrawList &list, const app::Context &context, float a) const;

    bool open_ = false;
    bool choosing_ = false; // the focus is on what was found, not on the keys
    Section found_;
    int at_ = 0;
    int generation_ = -1; // of the library found_ points into
    Keypad keys_;         // its text is what is looked for
    float clock_ = 0.0f;
    float shown_ = 0.0f; // 0..1, fading in and out
};

} // namespace hui::looks
