// Dashboard looks - Kinect's and Metro's light panels: Settings, the help, Kinect's More.
// Copyright (C) 2026 mfrafael
// SPDX-License-Identifier: GPL-3.0-or-later

#include "looks/light_panels.hpp"
#include "looks/pointer.hpp"

#include "core/i18n.hpp"
#include "core/tween.hpp"

#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

namespace hui::looks::light_panels
{

namespace
{

using gfx::Color;
using gfx::Rect;

const Color kInk = Color::rgb(0x24282c);
const Color kQuietInk = Color::rgb(0x50555b);
const Color kLine = Color::rgb(0x000000, 0.22f);
const Color kWhite = Color::rgb(0xffffff);
constexpr float kQuarter = 1.57079633f;

constexpr float kSize = 34.0f;
constexpr float kSmall = 28.0f;
constexpr float kPad = 45.0f; // from a sheet's edge to its words

float write(gfx::DrawList &list, const ui::FontRef &font, const std::string &value, float x,
            float baseline, float size, float width, Color color, int lines = 1,
            gfx::Align align = gfx::Align::left)
{
    if (value.empty())
        return baseline;
    return ui::paragraph(list, font, value, x, baseline, size, width, size * 1.28f, color, lines,
                         align);
}

void bar(gfx::DrawList &list, const Shades &shades, const Rect &at)
{
    list.gradient_rect(at, 0.0f, shades.focus_top, shades.focus_bottom);
}

// The focused row of a list that shows `most`, kept in view.
int first_row(int focus, int count, int most)
{
    return std::clamp(focus - most / 2, 0, std::max(0, count - most));
}

// More rows above or under the ones shown: the console's small arrows at
// the sheet's lower right corner.
void arrows(gfx::DrawList &list, float right, float y, bool up, bool down)
{
    if (up)
        list.triangle({right - 44.0f, y, 15.0f, 9.0f}, kQuietInk);
    if (down)
        list.triangle({right - 15.0f, y, 15.0f, 9.0f}, kQuietInk, 0.0f, kQuarter * 2.0f);
}

// One row, its corner at x, y, with the line under it.
void row(gfx::DrawList &list, const ui::FontRef &font, const Shades &shades, float x, float y,
         float width, const std::string &label, const std::string &value, bool on, bool sideways,
         bool dim = false, float tall = kRow, float pad = kPad, float indent = 0.0f)
{
    if (on)
        bar(list, shades, {x, y, width, tall});
    else
        list.rounded_rect({x, y + tall - 1.5f, width, 1.5f}, 0.0f, kLine);
    const Color ink = on ? kWhite : kInk.with_alpha(dim ? 0.45f : 1.0f);
    const float baseline = y + tall / 2.0f + kSize * 0.36f;
    float right = x + width - 26.0f;
    float room = width - pad - 26.0f;
    if (on && sideways)
    {
        list.triangle({right - 13.0f, y + tall / 2.0f - 5.0f, 14.0f, 10.0f}, ink, 0.0f, kQuarter);
        right -= 28.0f;
    }
    if (!value.empty())
    {
        const float wide = std::min(font.measure(value, kSmall) + 2.0f, width * 0.5f);
        write(list, font, value, right, baseline, kSmall, wide, ink.with_alpha(ink.a * 0.75f), 1,
              gfx::Align::right);
        if (on && sideways)
            list.triangle({right - wide - 26.0f, y + tall / 2.0f - 5.0f, 14.0f, 10.0f}, ink, 0.0f,
                          -kQuarter);
        room -= wide + (on && sideways ? 68.0f : 24.0f);
    }
    write(list, font, label, x + pad + indent, baseline, kSize, room - indent, ink);
}

// The title's picture inside a square box, at its left; gives its width.
float picture_of(gfx::DrawList &list, const orion::TitleFacts &title, float x, float y, float side)
{
    if (title.texture == 0)
        return 0.0f;
    const float aspect = std::clamp(title.aspect, 0.4f, 1.8f);
    const float w = aspect >= 1.0f ? side : side * aspect;
    const float h = w / aspect;
    list.image(title.texture, {x, y, w, h}, gfx::kFullUv, kWhite);
    return w;
}

// The Guide's closed tabs, its open one's strip and its rows.
constexpr float kTab = 67.5f;
constexpr float kStrip = 95.0f;
constexpr float kGuideRow = 63.0f;

// A tab's name, down its side.
void name_down(gfx::DrawList &list, const ui::FontRef &font, const std::string &name, float x,
               float wide, Color color)
{
    constexpr float kText = 31.0f;
    list.text_down(*font.font, font.texture, font.font->fit(name, kText, kGuide.h - 44.0f),
                   x + wide / 2.0f - kText * 0.36f, kGuide.y + 24.0f, kText, color);
}

// What the Guide has over its sheet: the title's name at the left, its cover
// in the middle and what it is at the right.
void guide_head(gfx::DrawList &list, const ui::FontRef &font, const orion::TitleFacts &title)
{
    constexpr float kCover = 104.0f;
    constexpr float kText = 31.0f;
    const float middle = kGuide.x + kGuide.w / 2.0f;
    float room = kGuide.w;
    if (title.texture != 0)
    {
        const float aspect = std::clamp(title.aspect, 0.4f, 1.8f);
        const float w = aspect >= 1.0f ? kCover : kCover * aspect;
        const float h = w / aspect;
        list.image(title.texture, {middle - w / 2.0f, kGuide.y - 10.0f - h, w, h}, gfx::kFullUv,
                   kWhite);
        room = (kGuide.w - kCover) / 2.0f - 20.0f;
    }
    const std::size_t lines = ui::paragraph_lines(font, title.name, kText, room, 2).lines.size();
    write(list, font, title.name, kGuide.x, kGuide.y - (lines > 1 ? 57.0f : 18.0f), kText, room,
          kWhite, 2);
    if (title.texture != 0)
        write(list, font, title.kind, kGuide.x + kGuide.w, kGuide.y - 18.0f, 27.0f, room,
              kWhite.with_alpha(0.85f), 1, gfx::Align::right);
}

// The closed tabs. As another opens they all slide one place: the one left
// comes out from under the sheet, the new one goes under it.
void guide_tabs(gfx::DrawList &list, const ui::FontRef &font, const MorePanel &panel, float out)
{
    for (int i = 0; i < static_cast<int>(panel.tabs.size()); ++i)
    {
        const float place = static_cast<float>(i) - panel.tab_at;
        if (std::abs(place) < 0.01f)
            continue;
        const bool left = place < 0.0f;
        const float from = (left ? kGuide.x : kGuide.x + kGuide.w - kTab) + kTab * place * out;
        list.rounded_rect({from, kGuide.y, kTab, kGuide.h}, 0.0f, Color::rgb(0x4b5a66));
        list.rounded_rect({left ? from + kTab - 1.5f : from, kGuide.y, 1.5f, kGuide.h}, 0.0f,
                          Color::rgb(0x35434e));
        name_down(list, font, panel.tabs[static_cast<std::size_t>(i)], from, kTab, kWhite);
        pointer::path({from, kGuide.y, kTab, kGuide.h}, {pointer::across(i - panel.tab)});
    }
}

// The rows of one tab; while the tabs slide, of the one left too.
void guide_rows(gfx::DrawList &list, const ui::FontRef &font, const MorePanel &panel, int tab,
                float shift)
{
    const bool tabs = !panel.tabs.empty();
    std::vector<int> shown;
    int focus = 0;
    for (int i = 0; i < static_cast<int>(panel.rows.size()); ++i)
    {
        if (tabs && panel.rows[static_cast<std::size_t>(i)].tab != tab)
            continue;
        if (i == panel.choice)
            focus = static_cast<int>(shown.size());
        shown.push_back(i);
    }
    const int count = static_cast<int>(shown.size());
    constexpr int kMost = 7;
    const int first = first_row(focus, count, kMost);
    const int end = std::min(count, first + kMost);
    const float x = kGuide.x + kStrip + shift;
    for (int n = first; n < end; ++n)
    {
        const int i = shown[static_cast<std::size_t>(n)];
        const MorePanel::Row &item = panel.rows[static_cast<std::size_t>(i)];
        if (!tabs || tab == panel.tab)
            pointer::go({x, kGuide.y + kGuideRow * static_cast<float>(n - first), kGuide.w - kStrip,
                         kGuideRow},
                        0, n - focus, true);
        // Square is in the legend.
        row(list, font, kinect(), x, kGuide.y + kGuideRow * static_cast<float>(n - first),
            kGuide.w - kStrip, item.label,
            item.hint == i18n::tr("Square") ? std::string() : item.hint, i == panel.choice, false,
            false, kGuideRow, 23.0f);
    }
    arrows(list, kGuide.x + kGuide.w - 20.0f, kGuide.y + kGuide.h - 21.0f, first > 0, end < count);
}

// What is on the Guide's sheet: the open tab's name down its strip, and its
// rows.
void guide_contents(gfx::DrawList &list, const ui::FontRef &font, const MorePanel &panel)
{
    constexpr float kShift = 60.0f; // the rows, as the tabs slide
    list.gradient_rect({kGuide.x, kGuide.y, kStrip, kGuide.h}, 0.0f, Color::rgb(0xcacbd0),
                       Color::rgb(0xb0b6ba));
    if (panel.tabs.empty())
    {
        name_down(list, font, panel.heading, kGuide.x, kStrip, kQuietInk);
        guide_rows(list, font, panel, 0, 0.0f);
        return;
    }
    const auto place = [&](int tab) { return static_cast<float>(tab) - panel.tab_at; };
    const auto name = [&](int tab)
    {
        name_down(list, font, panel.tabs[static_cast<std::size_t>(tab)],
                  kGuide.x + kStrip * place(tab), kStrip, kQuietInk);
    };
    if (panel.tab_for >= 1.0f || panel.tab_from == panel.tab)
    {
        name(panel.tab);
        guide_rows(list, font, panel, panel.tab, 0.0f);
        return;
    }
    list.push_clip({kGuide.x, kGuide.y, kStrip, kGuide.h});
    name(panel.tab_from);
    name(panel.tab);
    list.pop_clip();
    list.push_clip({kGuide.x + kStrip, kGuide.y, kGuide.w - kStrip, kGuide.h});
    list.push_opacity(tween::clamp01(1.0f - 1.6f * panel.tab_for));
    guide_rows(list, font, panel, panel.tab_from, kShift * place(panel.tab_from));
    list.pop_opacity();
    list.push_opacity(tween::clamp01(1.6f * panel.tab_for - 0.6f));
    guide_rows(list, font, panel, panel.tab, kShift * place(panel.tab));
    list.pop_opacity();
    list.pop_clip();
}

// Details: everything known, and the rows at the sheet's bottom.
void facts(gfx::DrawList &list, const ui::FontRef &font, const orion::TitleDetails &details)
{
    using i18n::tr;
    const orion::TitleFacts &title = details.facts();
    std::string size;
    int actions = 0;
    for (const orion::DetailRow &item : details.rows())
    {
        if (item.tag == orion::kDetailsSize)
            size = item.value;
        actions += item.focusable ? 1 : 0;
    }
    float y = kWide.y + kWide.h - kRow * static_cast<float>(actions);
    const float bottom = y;
    list.rounded_rect({kWide.x, y - 1.5f, kWide.w, 1.5f}, 0.0f, kLine);
    for (int i = 0; i < static_cast<int>(details.rows().size()); ++i)
    {
        const orion::DetailRow &item = details.rows()[static_cast<std::size_t>(i)];
        if (!item.focusable)
            continue;
        row(list, font, kinect(), kWide.x, y, kWide.w, item.label, "",
            details.is_open() && i == details.focus(), false);
        pointer::go({kWide.x, y, kWide.w, kRow}, 0, steps_to(details, i), true);
        y += kRow;
    }
    const float top = kWide.y + 40.0f;
    const float wide = picture_of(list, title, kWide.x + kPad, top, 340.0f);
    const float x = kWide.x + kPad + (wide > 0.0f ? wide + 45.0f : 0.0f);
    const float room = kWide.x + kWide.w - kPad - x;
    y = write(list, font, title.name, x, top + 32.0f, 38.0f, room, kInk, 2) + 8.0f;
    constexpr float kText = 29.0f;
    constexpr float kNames = 190.0f;
    const auto fact = [&](const char *label, const std::string &value, int lines)
    {
        if (value.empty() || y > bottom - 16.0f)
            return;
        write(list, font, tr(label), x, y, kText, kNames - 10.0f, kQuietInk);
        y = write(list, font, value, x + kNames, y, kText, room - kNames, kInk, lines) + 3.0f;
    };
    fact(i18n::marked("Type"), title.kind, 1);
    if (title.plays_with != title.kind)
        fact(i18n::marked("Plays with"), title.plays_with, 1);
    fact(i18n::marked("Version"), title.version, 1);
    fact(i18n::marked("Played"), title.play_time.empty() ? tr("Not played yet") : title.play_time,
         1);
    fact(i18n::marked("Last time"), title.last_played, 1);
    fact(i18n::marked("Released"), title.released, 1);
    fact(i18n::marked("Added"), title.added, 1);
    fact(i18n::marked("Title ID"), title.id, 1);
    fact(i18n::marked("Size"), size, 1);
    fact(i18n::marked("Drive"),
         !title.drive.empty() && !title.kept_as.empty() ? title.drive + ", " + title.kept_as
                                                        : title.drive,
         1);
    fact(i18n::marked("Path"), title.path, y < bottom - 60.0f ? 2 : 1);
}

// The wide panel's two halves.
void halves(gfx::DrawList &list, const Shades &s)
{
    const float half = kWide.w / 2.0f;
    list.gradient_rect({kWide.x, kWide.y, half, kWide.h}, 0.0f, s.sheet_top, s.sheet_bottom);
    list.gradient_rect({kWide.x + half, kWide.y, half, kWide.h}, 0.0f, s.grey_top, s.grey_bottom);
}

} // namespace

const Shades &kinect()
{
    static const Shades shades = {Color::rgb(0xe3e8e7), Color::rgb(0xc1c7c9), Color::rgb(0x8d9397),
                                  Color::rgb(0x595f63), Color::rgb(0x5b9f00), Color::rgb(0x417304)};
    return shades;
}

const Shades &metro()
{
    static const Shades shades = {Color::rgb(0xe9e8ed), Color::rgb(0xcacbce), Color::rgb(0x969ba1),
                                  Color::rgb(0x6b6d71), Color::rgb(0x68a306), Color::rgb(0x557f18)};
    return shades;
}

float ease(float t)
{
    return 1.0f - std::pow(1.0f - tween::clamp01(t), 3.0f);
}

void draw_more(gfx::DrawList &list, const ui::FontRef &font, const MorePanel &panel)
{
    const Shades &s = kinect();
    const float in = ease(panel.shown);
    const float turn = ease(panel.front);
    const auto between = [](const Rect &l, const Rect &r, float t)
    {
        return Rect{tween::lerp(l.x, r.x, t), tween::lerp(l.y, r.y, t), tween::lerp(l.w, r.w, t),
                    tween::lerp(l.h, r.h, t)};
    };
    // The console's way: an empty sheet grows from the middle, then what is
    // on it and the tabs come; from one page to the next the sheet changes
    // size with nothing on it.
    const Rect small = {kGuide.x + kGuide.w * 0.15f, kGuide.y + kGuide.h * 0.35f, kGuide.w * 0.7f,
                        kGuide.h * 0.3f};
    const float there = tween::clamp01(panel.behind);
    const float guide = there * tween::clamp01(1.0f - panel.front * 2.5f);
    pointer::cover();
    const float page = there * tween::clamp01((panel.front - 0.6f) * 2.5f);
    list.push_opacity(in);
    if (guide > 0.0f)
    {
        list.push_opacity(guide);
        guide_tabs(list, font, panel, ease(guide));
        if (panel.details != nullptr)
            guide_head(list, font, panel.details->facts());
        list.pop_opacity();
    }
    list.gradient_rect(between(between(small, kGuide, in), kWide, turn), 0.0f, s.sheet_top,
                       s.sheet_bottom);
    if (guide > 0.0f)
    {
        list.push_opacity(guide);
        guide_contents(list, font, panel);
        list.pop_opacity();
    }
    if (page > 0.0f && panel.details != nullptr)
    {
        list.push_opacity(page);
        write(list, font, i18n::tr("Details"), kWide.x, kWide.y - 22.0f, 36.0f, kWide.w, kWhite);
        facts(list, font, *panel.details);
        list.pop_opacity();
    }
    list.pop_opacity();
}

void draw_settings(gfx::DrawList &list, const ui::FontRef &font, const Shades &shades,
                   const SettingsPanel &panel, std::uint32_t preview)
{
    const float in = ease(panel.shown);
    const float half = kWide.w / 2.0f;
    list.push_opacity(in);
    list.push_transform(tween::lerp(0.95f, 1.0f, in), kWide.x + half, kWide.y + kWide.h / 2.0f,
                        0.0f, 0.0f);
    halves(list, shades);
    pointer::cover();
    const int count = static_cast<int>(panel.rows.size());
    const int most = count > 10 ? 9 : 10;
    const int first = first_row(panel.focus, count, most);
    const int end = std::min(count, first + most);
    for (int i = first; i < end; ++i)
    {
        const SettingsPanel::Row &item = panel.rows[static_cast<std::size_t>(i)];
        row(list, font, shades, kWide.x, kWide.y + kRow * static_cast<float>(i - first), half,
            item.label, item.value, i == panel.focus, item.sideways, item.dim, kRow, kPad,
            item.pictured ? kRow - 12.0f + 14.0f : 0.0f);
        if (item.pictured)
            draw_row_picture(list, item, kWide.x + kPad,
                             kWide.y + kRow * static_cast<float>(i - first) + 6.0f, kRow - 12.0f);
        if (!item.fixed)
            pointer::go({kWide.x, kWide.y + kRow * static_cast<float>(i - first), half, kRow}, 0,
                        steps_to(panel, i), true);
    }
    arrows(list, kWide.x + half - 26.0f, kWide.y + kWide.h - 46.0f, first > 0, end < count);

    // The grey side: the setting as it is, then what it does.
    const float x = kWide.x + half + kPad;
    const float room = half - 2.0f * kPad;
    float y = kWide.y + 76.0f;
    if (panel.focus >= 0 && panel.focus < count)
    {
        const SettingsPanel::Row &item = panel.rows[static_cast<std::size_t>(panel.focus)];
        if (!item.value.empty())
        {
            write(list, font, i18n::tr("Current Setting"), x, y, 40.0f, room, kWhite);
            write(list, font, item.value, x + 16.0f, y + 52.0f, kSize, room - 16.0f, kWhite);
            y += 112.0f;
        }
    }
    write(list, font, panel.description, x, y, 31.0f, room, kWhite.with_alpha(0.72f), 8);
    if (panel.preview > 0.0f)
    {
        const float shown = ease(panel.preview);
        const float tall = room * 9.0f / 16.0f;
        const Rect at = {x, kWide.y + kWide.h - kPad - tall, room, tall};
        list.push_opacity(shown);
        list.push_transform(tween::lerp(0.9f, 1.0f, shown), at.x + at.w / 2.0f, at.y + at.h / 2.0f,
                            0.0f, 0.0f);
        draw_preview(list, panel.picture != 0 ? panel.picture : preview, at);
        list.pop_transform();
        list.pop_opacity();
    }
    list.pop_transform();
    list.pop_opacity();
}

void draw_help(gfx::DrawList &list, const ui::Fonts &fonts, const Settings &settings,
               const Shades &shades, const HelpPanel &help,
               const std::function<void(Pad, float, float)> &face)
{
    const ui::FontRef &font = fonts.regular;
    const float in = ease(help.shown);
    const float half = kWide.w / 2.0f;
    list.push_opacity(in);
    list.push_transform(tween::lerp(0.95f, 1.0f, in), kWide.x + half, kWide.y + kWide.h / 2.0f,
                        0.0f, 0.0f);
    halves(list, shades);
    pointer::cover();
    const int each = std::max(1, (static_cast<int>(help.rows.size()) + 1) / 2);
    const float tall = kWide.h / static_cast<float>(each);
    for (int i = 0; i < static_cast<int>(help.rows.size()); ++i)
    {
        const HelpRow &item = help.rows[static_cast<std::size_t>(i)];
        const bool grey = i >= each;
        const float left = kWide.x + (grey ? half : 0.0f);
        const float top = kWide.y + tall * static_cast<float>(i % each);
        const float y = top + tall / 2.0f;
        const Color ink = grey ? kWhite : kInk;
        if (i % each > 0)
            list.rounded_rect({left, top - 1.5f, half, 1.5f}, 0.0f, kLine);
        // One button a row on the light side, up to two on the grey one.
        const float words = left + (grey ? 222.0f : 140.0f);
        const float room = left + half - 20.0f - words;
        draw_help_keys(list, fonts, settings, item, left + 34.0f, y, 46.0f, font,
                       ink.with_alpha(0.8f), face);
        constexpr float kMore = 25.0f;
        const bool two = !item.more.empty() &&
                         ui::paragraph_lines(font, item.more, kMore, room, 2).lines.size() > 1;
        const float first = item.more.empty() ? y + kSize * 0.35f : y - (two ? 22.0f : 5.0f);
        write(list, font, item.does, words, first, kSize, room, ink);
        write(list, font, item.more, words, first + 36.0f, kMore, room, ink.with_alpha(0.72f), 2);
    }
    list.pop_transform();
    list.pop_opacity();
}

} // namespace hui::looks::light_panels
