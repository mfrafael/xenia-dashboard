// Dashboard looks - A focused title's name too long for its place: it waits, slides to its end and
// back. Copyright (C) 2026 mfrafael SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "gfx/draw_list.hpp"
#include "looks/content.hpp"
#include "ui/fonts.hpp"

#include <string>

namespace hui::looks
{

// How far to the left a name that runs `over` pixels past its place is, so
// many seconds after its title took the focus: still for two seconds, then
// slowly to its end at `speed` pixels a second, where it stays.
float name_shift(float seconds, float over, float speed);

//   names_.update(focused, dt);
//   names_.draw(list, font, title, x, baseline, size, width, color); // the focused one's
class NameScroll
{
  public:
    // The name starts again from its beginning with every other title.
    void update(const Entry *focused, float dt);
    // One line with its baseline at y, never drawn outside x to x + width.
    void draw(gfx::DrawList &list, const ui::FontRef &font, const std::string &name, float x,
              float y, float size, float width, gfx::Color color) const;

  private:
    int title_at_ = -1;
    std::string name_;
    float seconds_ = 0.0f;
};

} // namespace hui::looks
