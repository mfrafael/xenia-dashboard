// Dashboard looks - One line typed on the on-screen keyboard.
// Copyright (C) 2026 mfrafael
// SPDX-License-Identifier: GPL-3.0-or-later
//
// A field and the keyboard (looks/keypad.hpp) on the dashboard's own sheet,
// over the darkened screen: More's Rename, a network drive's address, user
// and password. While it is open it takes the input.
//
//   typing_.open(tr("Rename"), hint, name, 64);
//   ...every frame:
//   typing_.update(dt);
//   if (typing_.handle(input, feedback) == Typing::Ended::done) use(typing_.text());
//   typing_.draw(list, context);

#pragma once

#include "app/concept.hpp"
#include "looks/keypad.hpp"

#include <cstddef>
#include <string>

namespace hui::looks
{

class Typing
{
  public:
    enum class Ended
    {
        no,
        done,      // Done, or Options: text() is it
        cancelled, // Circle
    };

    // secret: shown as dots, but for the character typed last.
    void open(std::string heading, std::string hint, std::string text, std::size_t most,
              bool secret = false);
    void close()
    {
        open_ = false;
    }
    bool is_open() const
    {
        return open_;
    }
    void update(float dt);
    Ended handle(const InputFrame &input, app::Feedback &feedback);
    const std::string &text() const
    {
        return keys_.text();
    }
    const std::string &heading() const
    {
        return heading_;
    }
    // What the field shows.
    std::string shown() const;
    void draw(gfx::DrawList &list, const app::Context &context) const;

  private:
    void draw_blade(gfx::DrawList &list, const app::Context &context) const;
    void draw_field(gfx::DrawList &list, const app::Context &context, const gfx::Rect &at) const;

    Keypad keys_;
    std::string heading_;
    std::string hint_;
    bool secret_ = false;
    bool open_ = false;
    float clock_ = 0.0f;
};

} // namespace hui::looks
