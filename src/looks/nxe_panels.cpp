// Dashboard looks - NXE's panels: Settings and the help.
// Copyright (C) 2026 mfrafael
// SPDX-License-Identifier: GPL-3.0-or-later

#include "looks/nxe_panels.hpp"
#include "looks/pointer.hpp"

#include "core/i18n.hpp"
#include "core/tween.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <vector>

namespace hui::looks::nxe_panels
{

namespace
{

using gfx::Color;
using gfx::Rect;

constexpr const char *kSetting = "XuiButton"; // the console's settings

constexpr float u(float units)
{
    return units * kUnit;
}

constexpr float kWideW = 889.0f;
constexpr float kWideH = 484.0f;
constexpr float kRow = 46.0f;
constexpr float kRowW = 415.0f;

// The scenes' text, (235, 235, 235) over a dark shadow; 70 % without focus.
const Color kText = Color::rgb(0xebebeb);
constexpr float kRest = 0.7f;
constexpr float kSize = 31.0f;  // 18 points
constexpr float kSmall = 26.0f; // 16
constexpr float kHead = 38.0f;  // 22

// Fast, then settling, as everything in the NXE moves.
float ease(float t)
{
    return 1.0f - std::pow(1.0f - tween::clamp01(t), 3.0f);
}

xui::Scene &skin()
{
    static xui::Scene scene;
    return scene;
}

void write(gfx::DrawList &list, const ui::FontRef &font, const std::string &value, float x,
           float baseline, float size, float width, float opacity = 1.0f, int lines = 1,
           gfx::Align align = gfx::Align::left)
{
    const ui::ParagraphLines cut = ui::paragraph_lines(font, value, size, width, lines);
    const float leading = size * 1.25f;
    ui::paragraph(list, font, cut, x + 1.5f, baseline + 1.5f, size, leading,
                  Color::rgb(0x0f0f0f, 0.5f * opacity), align);
    ui::paragraph(list, font, cut, x, baseline, size, leading, kText.with_alpha(opacity), align);
}

// More rows above or under the ones shown: the original's small arrows, at
// the panel's lower right corner.
void arrows(gfx::DrawList &list, float right, float y, bool up, bool down)
{
    constexpr float kW = 16.0f;
    constexpr float kH = 10.0f;
    constexpr float kTurned = 3.14159265f;
    if (up)
        list.triangle({right - kW * 2.6f, y, kW, kH}, kText);
    if (down)
        list.triangle({right - kW, y, kW, kH}, kText, 0.0f, kTurned);
}

} // namespace

int first_row(int focus, int count, int most)
{
    return std::clamp(focus - most / 2, 0, std::max(0, count - most));
}

bool load_skin(const std::string &assets)
{
    std::string error;
    return skin().load_skin(assets + "/looks/nxe/skin.xur", {kSetting}, &error);
}

Panels::Panels() : painter_(skin())
{
}

void draw_panel(gfx::DrawList &list, const Rect &at)
{
    const Picture border = picture("nxe/panel");
    if (border.texture == 0)
    {
        list.rounded_rect(at, 6.0f, Color::rgb(0x34444f, 0.97f));
        return;
    }
    // The picture's border, its soft edge included, is 15 wide and 20 tall
    // and reaches 8 out of the panel.
    constexpr float kOut = 8.0f;
    constexpr float kSide = 15.0f;
    constexpr float kEnd = 20.0f;
    const Rect all = {at.x - u(kOut), at.y - u(kOut), at.w + u(kOut * 2.0f), at.h + u(kOut * 2.0f)};
    const std::array<float, 4> x = {all.x, all.x + u(kSide), all.x + all.w - u(kSide),
                                    all.x + all.w};
    const std::array<float, 4> y = {all.y, all.y + u(kEnd), all.y + all.h - u(kEnd), all.y + all.h};
    const float su = kSide / static_cast<float>(border.width);
    const float sv = kEnd / static_cast<float>(border.height);
    const std::array<float, 4> s = {0.0f, su, 1.0f - su, 1.0f};
    const std::array<float, 4> t = {0.0f, sv, 1.0f - sv, 1.0f};
    for (std::size_t j = 0; j < 3; ++j)
    {
        for (std::size_t i = 0; i < 3; ++i)
            list.image(border.texture, {x[i], y[j], x[i + 1] - x[i], y[j + 1] - y[j]},
                       {s[i], t[j], s[i + 1] - s[i], t[j + 1] - t[j]}, Color::rgb(0xffffff));
    }
}

// One row, its corner at x, y: the button of the skin, then its words. The
// focused one's shine runs round and round; `clock` below zero holds it.
void Panels::row(gfx::DrawList &list, const ui::FontRef &font, const char *visual, float x, float y,
                 const std::string &label, const std::string &value, bool on, bool sideways,
                 float clock, float indent) const
{
    const xui::Scene &scene = skin();
    if (scene.loaded())
    {
        const int from = scene.frame_in(visual, on ? "FocusLoop" : "Normal");
        int frame = from;
        if (on && clock >= 0.0f)
        {
            const int length = std::max(1, scene.frame_in(visual, "EndFocus") - from);
            frame += static_cast<int>(clock * 60.0f) % length;
        }
        painter_.draw_visual(list, visual, x / kUnit, y / kUnit, kRowW, 47.0f, frame, kUnit, kUnit);
    }
    else if (on)
        list.rounded_rect({x, y, u(kRowW), u(47.0f)}, 5.0f, Color::rgb(0x569b00));
    const float opacity = on ? 1.0f : kRest;
    const float baseline = y + u(26.0f) + kSize * 0.36f;
    float right = x + u(kRowW - 14.0f);
    if (on && sideways)
    {
        constexpr float kHalf = 1.57079633f;
        list.triangle({right - 14.0f, y + u(26.0f) - 5.0f, 14.0f, 10.0f}, kText, 0.0f, kHalf);
        right -= 24.0f;
    }
    float room = u(kRowW - 28.0f);
    if (!value.empty())
    {
        const float wide = std::min(font.measure(value, kSmall) + 2.0f, u(kRowW) * 0.55f);
        write(list, font, value, right, baseline, kSmall, wide, opacity, 1, gfx::Align::right);
        if (on && sideways)
        {
            constexpr float kHalf = 1.57079633f;
            list.triangle({right - wide - 22.0f, y + u(26.0f) - 5.0f, 14.0f, 10.0f}, kText, 0.0f,
                          -kHalf);
        }
        room -= wide + 60.0f;
    }
    write(list, font, label, x + u(14.0f) + indent, baseline, kSize, room - indent, opacity);
}

void Panels::draw_settings(gfx::DrawList &list, const ui::FontRef &font, const SettingsPanel &panel,
                           std::uint32_t preview, float clock) const
{
    constexpr float kX = u(194.0f);
    constexpr float kY = u(109.0f);
    const float in = ease(panel.shown);
    list.push_opacity(in);
    list.push_transform(tween::lerp(0.97f, 1.0f, in), kX + u(kWideW) / 2.0f, kY + u(kWideH) / 2.0f,
                        0.0f, 0.0f);
    draw_panel(list, {kX, kY, u(kWideW), u(kWideH)});

    pointer::cover();
    constexpr int kMost = 9;
    const int count = static_cast<int>(panel.rows.size());
    const int first = first_row(panel.focus, count, kMost);
    const int end = std::min(count, first + kMost);
    const auto draw = [&](int i)
    {
        const SettingsPanel::Row &item = panel.rows[static_cast<std::size_t>(i)];
        if (item.dim)
            list.push_opacity(0.57f);
        row(list, font, kSetting, kX + u(17.0f),
            kY + u(15.0f + kRow * static_cast<float>(i - first)), item.label, item.value,
            i == panel.focus, item.sideways, clock, item.pictured ? u(38.0f) + 14.0f : 0.0f);
        if (item.pictured)
            draw_row_picture(list, item, kX + u(17.0f) + u(12.0f),
                             kY + u(15.0f + kRow * static_cast<float>(i - first) + 7.0f), u(38.0f));
        if (!item.fixed)
            pointer::go({kX + u(17.0f), kY + u(15.0f + kRow * static_cast<float>(i - first)),
                         u(kRowW), u(kRow)},
                        0, steps_to(panel, i), true);
        if (item.dim)
            list.pop_opacity();
    };
    for (int i = first; i < end; ++i)
    {
        if (i != panel.focus)
            draw(i);
    }
    if (panel.focus >= first && panel.focus < end)
        draw(panel.focus);
    arrows(list, kX + u(430.0f), kY + u(456.0f), first > 0, end < count);

    // The right side: the setting as it is, then what it does.
    const float x = kX + u(462.0f);
    const float room = u(395.0f);
    float y = kY + u(38.0f) + kHead * 0.3f;
    if (panel.focus >= 0 && panel.focus < count)
    {
        const SettingsPanel::Row &item = panel.rows[static_cast<std::size_t>(panel.focus)];
        if (!item.value.empty())
        {
            write(list, font, i18n::tr("Current Setting"), x, y, 35.0f, room);
            write(list, font, item.value, x + u(8.0f), y + u(31.0f), kSize, room);
            y += u(88.0f);
        }
    }
    write(list, font, panel.description, x + u(8.0f), y, kSize, room - u(12.0f), 0.9f, 7);
    if (panel.preview > 0.0f)
    {
        const float shown = ease(panel.preview);
        constexpr float kVideo = u(400.0f);
        constexpr float kTall = kVideo * 9.0f / 16.0f;
        list.push_opacity(shown);
        list.push_transform(tween::lerp(0.9f, 1.0f, shown), x + kVideo / 2.0f,
                            kY + u(kWideH - 14.0f) - kTall / 2.0f, 0.0f, 0.0f);
        draw_preview(list, panel.picture != 0 ? panel.picture : preview,
                     {x, kY + u(kWideH - 14.0f) - kTall, kVideo, kTall});
        list.pop_transform();
        list.pop_opacity();
    }
    list.pop_transform();
    list.pop_opacity();
}

void Panels::draw_help(gfx::DrawList &list, const ui::Fonts &fonts, const Settings &settings,
                       const HelpPanel &help,
                       const std::function<void(Pad, float, float)> &face) const
{
    constexpr float kX = u(194.0f);
    constexpr float kY = u(109.0f);
    constexpr float kEdge = 40.0f;
    // One button a row at the left, up to two at the right.
    constexpr float kKeys[2] = {104.0f, 176.0f};
    constexpr float kRight = 590.0f; // where the second column starts
    const ui::FontRef &font = fonts.regular;
    const float in = ease(help.shown);
    list.push_opacity(in);
    list.push_transform(tween::lerp(0.97f, 1.0f, in), kX + u(kWideW) / 2.0f, kY + u(kWideH) / 2.0f,
                        0.0f, 0.0f);
    draw_panel(list, {kX, kY, u(kWideW), u(kWideH)});
    pointer::cover();
    const int half = (static_cast<int>(help.rows.size()) + 1) / 2;
    const float tall = (u(kWideH) - 2.0f * 30.0f) / static_cast<float>(std::max(1, half));
    for (int i = 0; i < static_cast<int>(help.rows.size()); ++i)
    {
        const HelpRow &row = help.rows[static_cast<std::size_t>(i)];
        const bool second = i >= half;
        const float x = kX + kEdge + (second ? kRight : 0.0f);
        const float y = kY + 30.0f + tall * (static_cast<float>(i % half) + 0.5f);
        draw_help_keys(list, fonts, settings, row, x, y, 44.0f, font, kText.with_alpha(kRest),
                       face);
        const float words = x + kKeys[second ? 1 : 0];
        const float room = (second ? kX + u(kWideW) - 20.0f : kX + kEdge + kRight - 16.0f) - words;
        const bool two = !row.more.empty() &&
                         ui::paragraph_lines(font, row.more, kSmall, room, 2).lines.size() > 1;
        const float first = row.more.empty() ? y + kSize * 0.35f : y - (two ? 22.0f : 6.0f);
        write(list, font, row.does, words, first, kSize, room);
        write(list, font, row.more, words, first + 34.0f, kSmall, room, kRest, 2);
    }
    list.pop_transform();
    list.pop_opacity();
}

} // namespace hui::looks::nxe_panels
