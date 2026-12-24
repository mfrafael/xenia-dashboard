// Dashboard looks - L1 and R1: the system the Emulators channel shows.
// Copyright (C) 2026 mfrafael
// SPDX-License-Identifier: GPL-3.0-or-later

#include "looks/pointer.hpp"
#include "looks/systems.hpp"

#include "core/i18n.hpp"
#include "looks/buttons.hpp"
#include "looks/content.hpp"
#include "ui/fonts.hpp"
#include "ui/glyphs.hpp"

#include <algorithm>
#include <cstddef>

namespace hui::looks
{
namespace
{

constexpr float kShowFor = 1.6f;
constexpr float kFadeFor = 0.3f;

} // namespace

bool SystemSwitch::update(app::Context &context, const InputFrame &input, const Section *open,
                          float dt, app::Feedback &feedback)
{
    shown_ = std::max(0.0f, shown_ - dt);
    const bool next = input.is_pressed(Action::page_next);
    if (!next && !input.is_pressed(Action::page_prev))
        return false;
    if (!switches_systems(open))
        return false;
    const int count = static_cast<int>(open->systems.size());
    const int at = (open->system_at + (next ? 1 : -1) + count) % count;
    const std::string &system = open->systems[static_cast<std::size_t>(at)];
    context.retro_system = system;
    label_ = i18n::tr(system_label(system)) + "  " + std::to_string(at + 1) + " / " +
             std::to_string(count);
    shown_ = kShowFor;
    feedback.play(audio::Cue::tab, 1.0f, next ? 0.3f : -0.3f);
    return true;
}

bool switches_systems(const Section *open)
{
    return open != nullptr && open->kind == Kind::retro && open->systems.size() >= 2;
}

float key_width(const app::Context &context, Pad key, float height)
{
    if (!context.settings.xbox_glyphs && context.settings.device == Device::pad &&
        key == Pad::options)
        return ui::button_width(ui::Button::options, height);
    const ui::FontRef &bold = context.fonts.semibold;
    const float h = height * 0.78f;
    const float least = height * 1.45f;
    return bold.font == nullptr
               ? least
               : std::max(least,
                          bold.measure(button_name(context.settings, key), h * 0.62f) + h * 0.9f);
}

float draw_key(gfx::DrawList &list, const app::Context &context, Pad key, float x, float cy,
               float height)
{
    // PlayStation's Options is its three-line mark, not a word on a cap.
    if (!context.settings.xbox_glyphs && context.settings.device == Device::pad &&
        key == Pad::options)
        return draw_hint_button(list, context.fonts, context.settings, key, x, cy, height);
    const ui::FontRef &bold = context.fonts.semibold;
    const char *name = button_name(context.settings, key);
    const float h = height * 0.78f;
    const float size = h * 0.62f;
    const float w = key_width(context, key, height);
    const gfx::Rect cap = {x, cy - h / 2.0f, w, h};
    list.rounded_rect(cap, h * 0.38f, gfx::Color::rgb(0xd8dbe0, 0.95f));
    list.rounded_rect({cap.x + 1.5f, cap.y + 1.5f, cap.w - 3.0f, cap.h - 3.0f}, h * 0.34f,
                      gfx::Color::rgb(0x2b2e33));
    pointer::press({x, cy - height / 2.0f, w, height}, key);
    if (bold.font != nullptr)
        ui::text(list, bold, name, cap.x + w / 2.0f, cy + h * 0.24f, size,
                 gfx::Color::rgb(0xffffff), gfx::Align::center);
    return w;
}

// Between the two keys of a pair, of their height.
constexpr float kPairGap = 0.18f;

static float draw_keys(gfx::DrawList &list, const app::Context &context, Pad first, Pad second,
                       float x, float cy, float height)
{
    float at = x;
    for (const Pad key : {first, second})
        at += draw_key(list, context, key, at, cy, height) + height * kPairGap;
    return pair_width(context, first, second, height);
}

float pair_width(const app::Context &context, Pad first, Pad second, float height)
{
    return key_width(context, first, height) + height * kPairGap +
           key_width(context, second, height);
}

float draw_bumpers(gfx::DrawList &list, const app::Context &context, float x, float cy,
                   float height)
{
    return draw_keys(list, context, Pad::page_prev, Pad::page_next, x, cy, height);
}

float draw_triggers(gfx::DrawList &list, const app::Context &context, float x, float cy,
                    float height)
{
    return draw_keys(list, context, Pad::jump_prev, Pad::jump_next, x, cy, height);
}

void SystemSwitch::draw(gfx::DrawList &list, const app::Context &context) const
{
    if (shown_ <= 0.0f || context.fonts.semibold.font == nullptr)
        return;
    const float alpha = std::min(1.0f, shown_ / kFadeFor);
    constexpr float kSize = 30.0f;
    constexpr float kPad = 34.0f;
    constexpr float kHeight = 64.0f;
    const float width = context.fonts.semibold.measure(label_, kSize) + kPad * 2.0f;
    const gfx::Rect pill = {(1920.0f - width) / 2.0f, 72.0f, width, kHeight};
    list.rounded_rect(pill, kHeight / 2.0f, gfx::Color::rgb(0x000000, 0.72f * alpha));
    ui::text(list, context.fonts.semibold, label_, 960.0f, pill.y + 43.0f, kSize,
             gfx::Color::rgb(0xffffff, alpha), gfx::Align::center);
}

} // namespace hui::looks
