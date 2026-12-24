// Dashboard looks - One line typed on the on-screen keyboard.
// Copyright (C) 2026 mfrafael
// SPDX-License-Identifier: GPL-3.0-or-later

#include "looks/pointer.hpp"
#include "looks/typing.hpp"

#include "core/i18n.hpp"
#include "looks/buttons.hpp"
#include "looks/more_blade.hpp"
#include "ui/fonts.hpp"
#include "xui/painter.hpp"

#include <vector>
#include <algorithm>
#include <cmath>
#include <utility>

namespace hui::looks
{

using gfx::Color;
using gfx::Rect;
using i18n::tr;

namespace
{

constexpr float kUnit = 1.5f; // canvas pixels to one of the videos' units

bool goes_on(char c) // a UTF-8 character's later bytes
{
    return (static_cast<unsigned char>(c) & 0xc0) == 0x80;
}

Rect units(float x, float y, float w, float h)
{
    return {x * kUnit, y * kUnit, w * kUnit, h * kUnit};
}

void shaded(gfx::DrawList &list, const ui::FontRef &font, const std::string &value, float x,
            float y, float size, gfx::Align align = gfx::Align::left)
{
    ui::text(list, font, value, x + 1.5f, y + 1.5f, size, Color::rgb(0x000000, 0.55f), align);
    ui::text(list, font, value, x, y, size, Color::rgb(0xffffff), align);
}

} // namespace

void Typing::open(std::string heading, std::string hint, std::string text, std::size_t most,
                  bool secret)
{
    heading_ = std::move(heading);
    hint_ = std::move(hint);
    secret_ = secret;
    open_ = true;
    clock_ = 0.0f;
    keys_.open(std::move(text), most);
}

void Typing::update(float dt)
{
    clock_ += dt;
    keys_.update(dt);
}

Typing::Ended Typing::handle(const InputFrame &input, app::Feedback &feedback)
{
    const Keypad::Result result = keys_.handle(input, feedback);
    if (result != Keypad::Result::done && result != Keypad::Result::cancelled)
        return Ended::no;
    open_ = false;
    return result == Keypad::Result::done ? Ended::done : Ended::cancelled;
}

std::string Typing::shown() const
{
    const std::string &text = keys_.text();
    if (!secret_ || text.empty())
        return text;
    std::size_t last = text.size() - 1;
    while (last > 0 && goes_on(text[last]))
        --last;
    std::string out;
    for (std::size_t i = 0; i < last; ++i)
    {
        if (!goes_on(text[i]))
            out += '*';
    }
    return out + text.substr(last);
}

void Typing::draw_field(gfx::DrawList &list, const app::Context &context, const Rect &at) const
{
    std::size_t caret = std::string::npos;
    if (std::fmod(clock_, 1.0f) < 0.6f)
    {
        caret = keys_.cursor();
        if (secret_ && caret < keys_.text().size()) // a dot for each character before it
            caret = static_cast<std::size_t>(std::count_if(
                keys_.text().begin(), keys_.text().begin() + static_cast<std::ptrdiff_t>(caret),
                [](char c) { return !goes_on(c); }));
    }
    draw_key_field(list, context, at, shown(), caret);
}

// Blades's grey blade, as wide as the keyboard needs, from the left.
void Typing::draw_blade(gfx::DrawList &list, const app::Context &context) const
{
    constexpr float kWider = 500.0f;
    constexpr float kLeft = more_blade::kLeft - 40.0f;
    constexpr float kRight = more_blade::kRight + kWider;
    constexpr float kScale = (kRight - kLeft) / Keypad::kWide;
    static const more_blade::Shape shape = more_blade::shape(xui::dashboard(), kWider);
    static const xui::Painter painter(xui::dashboard());
    const ui::FontRef &font = context.fonts.regular;
    const bool still = context.settings.reduced_motion;
    const float in = still ? 1.0f : 1.0f - std::pow(1.0f - std::min(1.0f, clock_ / 0.28f), 3.0f);
    list.push_transform(1.0f, 0.0f, 0.0f, (in - 1.0f) * (more_blade::kTravel + kWider), 0.0f);
    more_blade::draw(list, painter, shape);
    shaded(list, font, heading_, kLeft, 121.0f, 44.0f);
    ui::paragraph(list, font, hint_, kLeft, 200.0f, 28.0f, kRight - kLeft, 34.0f,
                  Color::rgb(0x2b2d2c), 2);
    draw_field(list, context, {kLeft, 270.0f, kRight - kLeft, 72.0f});
    keys_.draw(list, context, kLeft, 420.0f, kScale);
    const auto legend = [&](Pad pad, const char *name, float y, bool right)
    {
        constexpr float kSide = 36.0f;
        const float at = right ? kRight - kSide : kLeft;
        draw_dashboard_button(list, context, pad, at, y, kSide);
        shaded(list, font, tr(name), right ? at - 10.0f : at + kSide + 10.0f, y + 10.0f, 28.0f,
               right ? gfx::Align::right : gfx::Align::left);
    };
    // A real keyboard has its own Space and Backspace: only the ways out.
    if (context.settings.device == Device::typing)
    {
        legend(Pad::back, i18n::marked("Cancel"), 898.0f, true);
        legend(Pad::options, i18n::marked("Done"), 940.0f, true);
    }
    else
    {
        legend(Pad::triangle, i18n::marked("Space"), 898.0f, false);
        legend(Pad::square, i18n::marked("Backspace"), 940.0f, false);
        legend(Pad::back, i18n::marked("Cancel"), 898.0f, true);
        legend(Pad::confirm, i18n::marked("Select"), 940.0f, true);
    }
    list.pop_transform();
}

void Typing::draw(gfx::DrawList &list, const app::Context &context) const
{
    const ui::FontRef &font = context.fonts.regular;
    if (!open_ || font.font == nullptr)
        return;
    pointer::cover();
    const Dashboard look = dashboard_of(context);
    list.rounded_rect({0.0f, 0.0f, 1920.0f, 1080.0f}, 0.0f,
                      Color::rgb(0x000000, look == Dashboard::blades ? 0.62f : 0.9f));
    if (look == Dashboard::blades)
    {
        draw_blade(list, context);
        return;
    }
    // As the videos have them, 1280 across.
    const bool slate = look == Dashboard::nxe;
    const Rect sheet =
        slate ? units(207.0f, 90.0f, 861.0f, 526.0f) : units(207.0f, 88.0f, 863.0f, 528.0f);
    shaded(list, font, heading_, 235.0f * kUnit, 78.0f * kUnit, 24.0f * kUnit);
    draw_key_sheet(list, context, sheet, 226.0f * kUnit);
    const float left = (slate ? 249.0f : 239.0f) * kUnit;
    ui::paragraph(list, font, hint_, left, (slate ? 132.0f : 136.0f) * kUnit, 22.0f * kUnit,
                  780.0f * kUnit, 28.0f * kUnit, Color::rgb(0xf2f5f5), 3);
    draw_field(list, context,
               slate ? units(246.0f, 255.0f, 786.0f, 43.0f) : units(239.0f, 256.0f, 710.0f, 42.0f));
    keys_.draw(list, context, (slate ? 243.0f : 239.0f) * kUnit, (slate ? 358.0f : 347.0f) * kUnit,
               kUnit);
    float x = (slate ? 219.0f : 235.0f) * kUnit;
    const float cy = 637.0f * kUnit;
    using Hint = std::pair<Pad, const char *>;
    const std::vector<Hint> hints =
        context.settings.device == Device::typing
            ? std::vector<Hint>{{Pad::options, i18n::marked("Done")},
                                {Pad::back, i18n::marked("Cancel")}}
            : std::vector<Hint>{{Pad::confirm, i18n::marked("Select")},
                                {Pad::back, i18n::marked("Cancel")},
                                {Pad::square, i18n::marked("Backspace")},
                                {Pad::triangle, i18n::marked("Space")}};
    for (const auto &[pad, name] : hints)
    {
        x += draw_dashboard_button(list, context, pad, x, cy, 24.0f * kUnit) + 10.0f;
        const std::string word = tr(name);
        shaded(list, font, word, x, cy + 11.0f, 21.0f * kUnit);
        x += font.measure(word, 21.0f * kUnit) + 26.0f;
    }
}

} // namespace hui::looks
