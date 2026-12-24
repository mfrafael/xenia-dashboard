// Dashboard looks - A focused title's name too long for its place: it waits, slides to its end and
// back. Copyright (C) 2026 mfrafael SPDX-License-Identifier: GPL-3.0-or-later

#include "looks/name_scroll.hpp"

#include <algorithm>
#include <string_view>

namespace hui::looks
{

float name_shift(float seconds, float over, float speed)
{
    constexpr float kWait = 2.0f; // before it moves
    if (over <= 0.5f)
        return 0.0f;
    return std::clamp((seconds - kWait) * speed, 0.0f, over);
}

void NameScroll::update(const Entry *focused, float dt)
{
    const int title_at = focused != nullptr ? focused->title_at : -1;
    const std::string_view name = focused != nullptr ? std::string_view(focused->title) : "";
    seconds_ += dt;
    if (title_at == title_at_ && name == name_)
        return;
    title_at_ = title_at;
    name_ = name;
    seconds_ = 0.0f;
}

void NameScroll::draw(gfx::DrawList &list, const ui::FontRef &font, const std::string &name,
                      float x, float y, float size, float width, gfx::Color color) const
{
    const float over = font.measure(name, size) - width;
    if (over <= 0.0f)
    {
        ui::text(list, font, name, x, y, size, color);
        return;
    }
    list.push_clip({x, y - size * 1.2f, width, size * 1.7f});
    ui::text(list, font, name, x - name_shift(seconds_, over, size * 2.0f), y, size, color);
    list.pop_clip();
}

} // namespace hui::looks
