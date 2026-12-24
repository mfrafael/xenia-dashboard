// Dashboard looks - Metro's page for a title: More as tiles, and its details.
// Copyright (C) 2026 mfrafael
// SPDX-License-Identifier: GPL-3.0-or-later

#include "looks/metro_page.hpp"

#include "core/i18n.hpp"
#include "core/tween.hpp"
#include "looks/light_panels.hpp"
#include "looks/pointer.hpp"

#include <algorithm>
#include <cctype>
#include <string>

namespace hui::looks::metro_page
{

namespace
{

using gfx::Color;
using gfx::Rect;

const Color kWhite = Color::rgb(0xffffff);
const Color kTile = Color::rgb(0x59a31b);
const Color kTileOn = Color::rgb(0x6cab30);
constexpr float kQuiet = 0.7f;

constexpr float kLeft = 286.0f;
constexpr float kRight = 1770.0f;
constexpr float kTop = 331.0f;
constexpr float kTileW = 222.0f;
constexpr float kTileH = 146.5f;
constexpr float kGap = 4.0f;
constexpr int kColumns = 4;
constexpr float kTall = static_cast<float>(kHigh) * (kTileH + kGap) - kGap;

float write(gfx::DrawList &list, const ui::FontRef &font, const std::string &value, float x,
            float baseline, float size, float width, float opacity = 1.0f, int lines = 1,
            gfx::Align align = gfx::Align::left)
{
    if (value.empty())
        return baseline;
    return ui::paragraph(list, font, value, x, baseline, size, width, size * 1.26f,
                         kWhite.with_alpha(opacity), lines, align);
}

void tile(gfx::DrawList &list, const ui::FontRef &font, const Rect &r, const std::string &label,
          const std::string &hint, bool on)
{
    if (on)
    {
        constexpr float kEdge = 3.5f;
        list.shadow({r.x, r.y + 6.0f, r.w, r.h}, 0.0f, 17.0f, Color::rgb(0x000000, 0.4f));
        list.rounded_rect({r.x - kEdge, r.y - kEdge, r.w + 2.0f * kEdge, r.h + 2.0f * kEdge}, 0.0f,
                          Color::rgb(0xdbe9c9));
    }
    list.rounded_rect(r, 0.0f, on ? kTileOn : kTile);
    constexpr float kSize = 28.0f;
    constexpr float kInset = 15.0f;
    const float room = r.w - 2.0f * kInset;
    const ui::ParagraphLines cut = ui::paragraph_lines(font, label, kSize, room, 3);
    const float above = static_cast<float>(std::max<std::size_t>(1, cut.lines.size()) - 1) * 34.0f;
    ui::paragraph(list, font, cut, r.x + kInset, r.y + r.h - 19.0f - above, kSize, 34.0f, kWhite);
    if (!hint.empty())
        write(list, font, hint, r.x + kInset, r.y + 31.0f, 22.0f, room, 0.85f);
}

// The cover in a dark frame as tall as the tiles; gives the frame's width.
float cover_width(float aspect)
{
    return std::clamp(kTall * aspect, 300.0f, kTall);
}
void cover(gfx::DrawList &list, const orion::TitleFacts &title, const Rect &r)
{
    list.rounded_rect(r, 0.0f, Color::rgb(0x141516));
    if (title.texture == 0)
        return;
    const float aspect = std::clamp(title.aspect, 0.3f, 3.0f);
    const float w = std::min(r.w, r.h * aspect);
    const float h = w / aspect;
    list.image(title.texture, {r.x + (r.w - w) / 2.0f, r.y + (r.h - h) / 2.0f, w, h}, gfx::kFullUv,
               kWhite);
}

// More: the tiles, then the cover, in the middle of the screen.
void overview(gfx::DrawList &list, const ui::FontRef &font, const MorePanel &panel)
{
    const int count = static_cast<int>(panel.rows.size());
    const int columns = std::max(1, (count + kHigh - 1) / kHigh);
    const int shown = std::min(columns, kColumns);
    const int first = first_column(panel.choice, count);
    const orion::TitleFacts *title = panel.details != nullptr ? &panel.details->facts() : nullptr;
    const float picture = title != nullptr ? cover_width(title->aspect) : 0.0f;
    const float tiles = static_cast<float>(shown) * (kTileW + kGap);
    const float left = std::max(kLeft, (1920.0f - tiles - picture) / 2.0f);
    const auto place = [&](int i)
    {
        return Rect{left + static_cast<float>(i / kHigh - first) * (kTileW + kGap),
                    kTop + static_cast<float>(i % kHigh) * (kTileH + kGap), kTileW, kTileH};
    };
    const auto draw_one = [&](int i, bool on)
    {
        const MorePanel::Row &item = panel.rows[static_cast<std::size_t>(i)];
        // Square is in the legend, and the sources do not fit a tile.
        const bool said =
            item.hint == i18n::tr("Square") || item.label == i18n::tr("Choose picture…");
        // Across first: from the foot of a column, a shorter last one starts higher.
        const int columns_on = i / kHigh - panel.choice / kHigh;
        const int there = std::min(panel.choice + columns_on * kHigh, count - 1);
        pointer::go(place(i), columns_on, i - there, true);
        tile(list, font, place(i), item.label, said ? std::string() : item.hint, on);
    };
    const int end = std::min(count, (first + kColumns) * kHigh);
    if (title != nullptr)
        cover(list, *title, {left + tiles, kTop, picture, kTall});
    for (int i = first * kHigh; i < end; ++i)
    {
        if (i != panel.choice)
            draw_one(i, false);
    }
    if (panel.choice >= first * kHigh && panel.choice < end) // over its neighbours
        draw_one(panel.choice, panel.front < 0.5f);
}

// The details: what can be done from here, the cover, the facts beside it.
void facts(gfx::DrawList &list, const ui::FontRef &font, const orion::TitleDetails &details)
{
    using i18n::tr;
    const orion::TitleFacts &title = details.facts();
    float y = kTop;
    std::string size;
    const auto actions = [&](bool focused)
    {
        y = kTop;
        for (int i = 0; i < static_cast<int>(details.rows().size()); ++i)
        {
            const orion::DetailRow &item = details.rows()[static_cast<std::size_t>(i)];
            if (item.tag == orion::kDetailsSize)
                size = item.value;
            if (!item.focusable)
                continue;
            const bool on = details.is_open() && i == details.focus();
            pointer::go({kLeft, y, kTileW, kTileH}, 0, steps_to(details, i), true);
            if (on == focused)
                tile(list, font, {kLeft, y, kTileW, kTileH}, item.label, "", on);
            y += kTileH + kGap;
        }
    };
    const float picture = cover_width(title.aspect);
    cover(list, title, {kLeft + kTileW + kGap, kTop, picture, kTall});
    actions(false);
    actions(true);
    const float x = kLeft + kTileW + kGap + picture + 40.0f;
    const float room = kRight - x;
    y = kTop;
    const auto line = [&](const std::string &value, float at, float opacity, int lines)
    {
        if (!value.empty())
            y = write(list, font, value, x, y + at * 0.8f, at, room, opacity, lines) - at * 0.8f;
    };
    line(title.kind, 34.0f, 1.0f, 1);
    if (title.plays_with != title.kind)
        line(title.plays_with, 28.0f, kQuiet, 1);
    line(title.version, 28.0f, kQuiet, 1);
    y += 22.0f;
    const auto fact = [&](const char *label, const std::string &value, int lines)
    {
        if (value.empty())
            return;
        constexpr float kText = 27.0f;
        constexpr float kNames = 150.0f;
        const float baseline = y + kText * 0.8f;
        write(list, font, tr(label), x, baseline, kText, kNames - 10.0f, kQuiet);
        y = write(list, font, value, x + kNames, baseline, kText, room - kNames, 1.0f, lines) -
            kText * 0.8f + 5.0f;
    };
    fact(i18n::marked("Played"), title.play_time.empty() ? tr("Not played yet") : title.play_time,
         1);
    fact(i18n::marked("Last time"), title.last_played, 1);
    fact(i18n::marked("Title ID"), title.id, 1);
    fact(i18n::marked("Size"), size, 1);
    fact(i18n::marked("Drive"),
         !title.drive.empty() && !title.kept_as.empty() ? title.drive + ", " + title.kept_as
                                                        : title.drive,
         1);
    fact(i18n::marked("Released"), title.released, 1);
    fact(i18n::marked("Added"), title.added, 1);
    fact(i18n::marked("Path"), title.path, 3);
}

} // namespace

int first_column(int choice, int count)
{
    const int columns = (count + kHigh - 1) / kHigh;
    return std::clamp(choice / kHigh - kColumns + 1, 0, std::max(0, columns - kColumns));
}

void draw(gfx::DrawList &list, const ui::FontRef &font, const MorePanel &panel)
{
    using i18n::tr;
    const float in = light_panels::ease(panel.shown);
    const float turn = light_panels::ease(panel.front);
    list.push_opacity(in);
    list.push_transform(tween::lerp(0.86f, 1.0f, in), 960.0f, 540.0f, 0.0f, 0.0f);

    const float name =
        std::min(62.0f, 62.0f * 1180.0f / std::max(1.0f, font.measure(panel.name, 62.0f)));
    write(list, font, panel.name, kRight, 196.0f, std::max(40.0f, name), 1184.0f, 1.0f, 1,
          gfx::Align::right);
    if (panel.details != nullptr)
        write(list, font, panel.details->facts().kind, kRight, 243.0f, 29.0f, 600.0f, 0.85f, 1,
              gfx::Align::right);

    constexpr float kPart = 47.0f;
    constexpr float kParts = 271.0f;
    if (panel.tabs.empty())
        write(list, font, panel.favourite ? tr("overview") : i18n::lowercase(panel.heading), kLeft,
              kParts, kPart, 900.0f, 1.0f - turn);
    write(list, font, tr("details"), kLeft, kParts, kPart, 900.0f, turn);

    // One page flies nearer and is gone as the next comes from behind it.
    const auto page = [&](float opacity, float scale, auto content)
    {
        if (opacity <= 0.0f)
            return;
        list.push_opacity(opacity);
        list.push_transform(scale, 960.0f, 540.0f, 0.0f, 0.0f);
        content();
        list.pop_transform();
        list.pop_opacity();
    };
    pointer::cover();
    float x = kLeft;
    for (int i = 0; i < static_cast<int>(panel.tabs.size()); ++i)
    {
        const std::string name = i18n::lowercase(panel.tabs[static_cast<std::size_t>(i)]);
        const float wide = font.measure(name, kPart);
        write(list, font, name, x, kParts, kPart, wide + 2.0f,
              (i == panel.tab ? 1.0f : 0.4f) * (1.0f - turn));
        if (turn <= 0.0f)
            pointer::path({x, kParts - kPart, wide, kPart * 1.3f},
                          {pointer::button(i < panel.tab ? Action::jump_prev : Action::jump_next,
                                           std::abs(i - panel.tab))});
        x += wide + 44.0f;
    }
    page(1.0f - turn, 1.0f + 0.2f * turn, [&]() { overview(list, font, tab_page(panel)); });
    if (panel.details != nullptr)
        page(turn, 0.86f + 0.14f * turn,
             [&]()
             {
                 pointer::cover();
                 facts(list, font, *panel.details);
             });
    list.pop_transform();
    list.pop_opacity();
}

} // namespace hui::looks::metro_page
