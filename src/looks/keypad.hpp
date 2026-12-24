// Dashboard looks - The Xbox 360's on-screen keyboard, as each dashboard drew it.
// Copyright (C) 2026 mfrafael
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Forty keys in the middle, Backspace and Space under them, and three tall
// keys on each side: the cursor, Symbols, Caps, Accents and Done. Placed and
// coloured as on videos of the NXE and of Kinect, and for Blades with the
// key pictures of the MC360 skin, drawn again as shapes.
//
//   keys.open("", 40);
//   ...every frame:
//   keys.update(dt);
//   switch (keys.handle(input, feedback)) ...   // then keys.text()
//   keys.draw(list, context, x, y, scale);

#pragma once

#include "app/concept.hpp"

#include <cstddef>
#include <string>

namespace hui::looks
{

// The dashboard on screen, in the order the looks are listed.
enum class Dashboard
{
    blades,
    nxe,
    kinect,
    metro,
};
Dashboard dashboard_of(const app::Context &context);

// A face button in the dashboard's own drawing, or the PlayStation's when the
// player chose those; `size` across, its left edge at x, centred on cy.
enum class Pad;
float draw_dashboard_button(gfx::DrawList &list, const app::Context &context, Pad button, float x,
                            float cy, float size);

// What a keyboard lies on, in the dashboard's own material. `upper` is the
// height of the greyer part Kinect's and Metro's have over the keys.
void draw_key_sheet(gfx::DrawList &list, const app::Context &context, const gfx::Rect &at,
                    float upper = 0.0f);
// The white field: a line and the caret before its byte `caret` (npos: none).
// A line too long for it is moved so that the caret is in view.
void draw_key_field(gfx::DrawList &list, const app::Context &context, const gfx::Rect &at,
                    const std::string &line, std::size_t caret, float opacity = 1.0f);

class Keypad
{
  public:
    enum class Result
    {
        none,
        changed,   // text() did
        done,      // Done, or Options
        cancelled, // Circle
        up,        // off the top row, with exits_up
    };
    enum class Page
    {
        letters,
        symbols,
        accents,
    };

    // The size of the whole in the videos' units, 1280 across the screen.
    static constexpr float kWide = 799.0f;
    static float tall(Dashboard look);

    // `most` is in bytes. The cursor starts after the text.
    void open(std::string text, std::size_t most);
    void set_exits_up(bool exits)
    {
        exits_up_ = exits;
    }
    void update(float dt);
    Result handle(const InputFrame &input, app::Feedback &feedback);

    const std::string &text() const
    {
        return text_;
    }
    // Where the cursor is, in bytes from the start.
    std::size_t cursor() const
    {
        return cursor_;
    }
    Page page() const
    {
        return page_;
    }
    bool caps() const
    {
        return caps_;
    }
    // What the key in front types; "" when it is not a character.
    std::string focused() const;

    // `scale` is in canvas pixels a unit. Not active: no key is lit.
    void draw(gfx::DrawList &list, const app::Context &context, float x, float y, float scale,
              bool active = true) const;

  private:
    Result type(const std::string &letter, app::Feedback &feedback);
    Result erase(app::Feedback &feedback);
    Result press(app::Feedback &feedback);
    Result press_side(int key, app::Feedback &feedback); // 0..2 left, 3..5 right, downwards
    void step_cursor(bool on, app::Feedback &feedback);
    void turn(Page page, app::Feedback &feedback);
    bool move(Direction way); // false: off the top
    std::string key_at(int row, int column) const;

    std::string text_;
    std::size_t most_ = 64;
    std::size_t cursor_ = 0;
    Page page_ = Page::letters;
    bool caps_ = false;
    bool exits_up_ = false;
    int row_ = 2;       // 0..3 the characters, 4 Backspace and Space
    int column_ = 4;    // 0..9, or -1 and 10 for the tall keys
    float held_ = 0.0f; // until a held Square deletes again
    float dt_ = 0.0f;
};

} // namespace hui::looks
