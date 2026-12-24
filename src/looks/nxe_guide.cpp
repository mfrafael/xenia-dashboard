// Dashboard looks - NXE's Xbox Guide: More on its tabs, the details on its wide page.
// Copyright (C) 2026 mfrafael
// SPDX-License-Identifier: GPL-3.0-or-later

#include "looks/nxe_guide.hpp"
#include "looks/pointer.hpp"

#include "core/i18n.hpp"
#include "core/tween.hpp"

#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

namespace hui::looks::nxe_guide
{

namespace
{

using gfx::Color;
using gfx::Rect;

const Color kWhite = Color::rgb(0xffffff);
const Color kText = Color::rgb(0xf0f3f4);
const Color kQuiet = Color::rgb(0xa9b7c0);
const Color kTabInk = Color::rgb(0x465055);
const Color kSheet = Color::rgb(0x263947);
const Color kDark = Color::rgb(0x1c2a35);
const Color kEdge = Color::rgb(0x52636d);

constexpr float kTab = 57.0f;   // what shows of a closed tab
constexpr float kStrip = 69.0f; // the open one's name
constexpr float kRow = 61.0f;
constexpr float kShift = 45.0f; // the rows, as the tabs slide
constexpr float kRound = 8.0f;
constexpr float kPageBend = 4.0f; // the open page's sides
constexpr float kLine = 2.0f;     // along its top and bottom
constexpr float kSlice = 6.0f;
constexpr float kBend = 6.0f; // a tab's sides, at half its height
constexpr float kSize = 35.0f;
constexpr float kSmall = 28.0f;

float ease(float t)
{
    return 1.0f - std::pow(1.0f - tween::clamp01(t), 3.0f);
}

void write(gfx::DrawList &list, const ui::FontRef &font, const std::string &value, float x,
           float baseline, float size, float width, Color color, int lines = 1,
           gfx::Align align = gfx::Align::left)
{
    if (!value.empty())
        ui::paragraph(list, font, value, x, baseline, size, width, size * 1.26f, color, lines,
                      align);
}

// A sheet of the Guide: its sides bend in by `waist` at half its height.
// `fill` draws a slice of it, a few pixels tall, t the way down.
template <typename Fill>
void sheet(gfx::DrawList &list, const Rect &place, float waist, Color top, Color bottom, Fill fill)
{
    // On whole pixels, so that no line shows between two slices as it grows.
    const Rect at = {place.x, std::round(place.y), place.w, std::round(place.h)};
    const float cap = kRound * 3.0f;
    list.rounded_rect({at.x, at.y, at.w, cap}, kRound, top);
    list.rounded_rect({at.x, at.y + at.h - cap, at.w, cap}, kRound, bottom);
    for (float y = kRound; y < at.h - kRound; y += kSlice)
    {
        const float tall = std::min(kSlice, at.h - kRound - y);
        const float t = (y + tall / 2.0f) / at.h;
        const float in = waist * 4.0f * t * (1.0f - t);
        fill(Rect{at.x + in, at.y + y, at.w - 2.0f * in, tall}, t);
    }
}

// The open page: dark slate, a thin light line along its top and bottom.
void page(gfx::DrawList &list, const Rect &at)
{
    sheet(list, at, kPageBend, kEdge, kEdge,
          [&](const Rect &slice, float) { list.slice(slice, kSheet); });
    const float y = std::round(at.y);
    const float h = std::round(at.h);
    constexpr float kCap = kRound * 2.0f;
    list.rounded_rect({at.x, y + kLine, at.w, kCap}, kRound, kSheet);
    list.rounded_rect({at.x, y + h - kLine - kCap, at.w, kCap}, kRound, kSheet);
}

// The open tab's side of the page, darker to its very edge: it bends with
// the page and ends at the same lines, so nothing of the page shows round it.
void strip(gfx::DrawList &list)
{
    constexpr float kFade = 14.0f;
    constexpr float kRight = kGuide.x + kStrip + 2.0f;
    constexpr float kBottom = kGuide.y + kGuide.h;
    const auto cap = [&](float from, float y)
    {
        list.push_clip({kGuide.x, from, kStrip + 2.0f - kFade, kRound});
        list.rounded_rect({kGuide.x, y, kStrip + 40.0f, kRound * 3.0f}, kRound, kDark);
        list.pop_clip();
    };
    cap(kGuide.y, kGuide.y + kLine);
    cap(kBottom - kRound, kBottom - kLine - kRound * 3.0f);
    for (float y = kRound; y < kGuide.h - kRound; y += kSlice)
    {
        const float tall = std::min(kSlice, kGuide.h - kRound - y);
        const float t = (y + tall / 2.0f) / kGuide.h;
        const float x = kGuide.x + kPageBend * 4.0f * t * (1.0f - t);
        list.slice({x, kGuide.y + y, kRight - kFade - x, tall}, kDark);
    }
    list.gradient_rect_h({kRight - kFade, kGuide.y + kLine, kFade, kGuide.h - 2.0f * kLine}, 0.0f,
                         kDark, kSheet);
}

// A closed tab, a white page that bends under the one nearer the middle.
void tab(gfx::DrawList &list, const Rect &at, bool left)
{
    const Color light = Color::rgb(0xd3e2e5);
    const Color lower = Color::rgb(0xc9d8dd);
    sheet(list, at, kBend, Color::rgb(0xe6f1f2), lower, [&](const Rect &slice, float t)
          { list.slice(slice, mix(light, lower, t)); });
    // The fold, wider and darker the further down, to the very ends.
    const Color shade = Color::rgb(0x6d7b81);
    for (float y = 2.0f; y < at.h - 1.0f; y += kSlice)
    {
        const float tall = std::min(kSlice, at.h - 1.0f - y);
        const float t = (y + tall / 2.0f) / at.h;
        const float in = kBend * 4.0f * t * (1.0f - t);
        const float fold = kTab * tween::lerp(0.32f, 0.55f, t);
        const Color near = shade.with_alpha(0.72f);
        const Color far = shade.with_alpha(0.25f * t);
        if (left)
            list.slice_h({at.x + in + kTab - fold, at.y + y, fold, tall}, far, near);
        else
            list.slice_h({at.x + at.w - in - kTab, at.y + y, fold, tall}, near, far);
    }
}

// A name down the middle of a tab.
void name_down(gfx::DrawList &list, const ui::FontRef &font, const std::string &name, float x,
               float wide, Color color)
{
    constexpr float kName = 30.0f;
    const std::string cut = font.font->fit(name, kName, kGuide.h - 60.0f);
    list.text_down(*font.font, font.texture, cut, x + wide / 2.0f - kName * 0.34f,
                   kGuide.y + (kGuide.h - font.measure(cut, kName)) / 2.0f, kName, color);
}

// The closed tabs. As another opens they all slide one place: the one left
// comes out from under the sheet, the new one goes under it.
void tabs(gfx::DrawList &list, const ui::FontRef &font, const MorePanel &panel, float out)
{
    const int count = static_cast<int>(panel.tabs.size());
    const auto one = [&](int i)
    {
        const float place = static_cast<float>(i) - panel.tab_at;
        const float away = std::abs(place);
        if (away < 0.01f)
            return;
        const bool left = place < 0.0f;
        const float lower = 8.0f + 6.0f * (away - 1.0f);
        constexpr float kUnder = 40.0f; // how far it goes on under the next
        const float reach = kTab * away * out;
        const float x = left ? kGuide.x - reach : kGuide.x + kGuide.w + reach - kTab - kUnder;
        tab(list, {x, kGuide.y + lower, kTab + kUnder, kGuide.h - 2.0f * lower}, left);
        name_down(list, font, panel.tabs[static_cast<std::size_t>(i)], left ? x : x + kUnder, kTab,
                  kTabInk.with_alpha(tween::clamp01(out * 3.0f - 2.0f)));
        pointer::path({x, kGuide.y + lower, kTab + kUnder, kGuide.h - 2.0f * lower},
                      {pointer::across(i - panel.tab)});
    };
    // The ones nearer the sheet over the farther ones.
    for (int i = 0; i < count && static_cast<float>(i) < panel.tab_at; ++i)
        one(i);
    for (int i = count - 1; i >= 0 && static_cast<float>(i) > panel.tab_at; --i)
        one(i);
}

// The focus: glossy green, its upper half lighter.
void bar(gfx::DrawList &list, const Rect &at)
{
    list.rounded_rect(at, 5.0f, Color::rgb(0x57a200));
    list.gradient_rect({at.x, at.y, at.w, at.h * 0.5f}, 5.0f, Color::rgb(0x98cc3a),
                       Color::rgb(0x74b41a));
    list.rounded_rect({at.x, at.y + at.h * 0.5f - 6.0f, at.w, 6.0f}, 0.0f, Color::rgb(0x76b51d));
}

void row(gfx::DrawList &list, const ui::FontRef &font, const Rect &at, const std::string &label,
         const std::string &value, bool on)
{
    if (on)
        bar(list, at);
    const float baseline = at.y + at.h / 2.0f + kSize * 0.35f;
    float room = at.w - 28.0f;
    if (!value.empty())
    {
        const float wide = std::min(font.measure(value, kSmall) + 2.0f, at.w * 0.5f);
        write(list, font, value, at.x + at.w - 14.0f, baseline, kSmall, wide, on ? kText : kQuiet,
              1, gfx::Align::right);
        room -= wide + 20.0f;
    }
    write(list, font, label, at.x + 12.0f, baseline, kSize, room, kText);
}

// Over the sheet: the title's name, its cover in the middle, what it is.
void head(gfx::DrawList &list, const ui::FontRef &font, const orion::TitleFacts &title,
          const Rect &at)
{
    constexpr float kCover = 104.0f;
    const float middle = at.x + at.w / 2.0f;
    float room = at.w - 30.0f;
    if (title.texture != 0)
    {
        const float aspect = std::clamp(title.aspect, 0.4f, 1.8f);
        const float w = aspect >= 1.0f ? kCover : kCover * aspect;
        const float h = w / aspect;
        list.image(title.texture, {middle - w / 2.0f, at.y - 12.0f - h, w, h}, gfx::kFullUv,
                   kWhite);
        room = (at.w - kCover) / 2.0f - 30.0f;
        write(list, font, title.kind, at.x + at.w - 8.0f, at.y - 18.0f, 27.0f, room, kText, 1,
              gfx::Align::right);
    }
    const std::size_t lines = ui::paragraph_lines(font, title.name, 31.0f, room, 2).lines.size();
    write(list, font, title.name, at.x + 12.0f, at.y - (lines > 1 ? 57.0f : 18.0f), 31.0f, room,
          kText, 2);
}

// The rows of one tab; while the tabs slide, of the one left too.
void rows(gfx::DrawList &list, const ui::FontRef &font, const MorePanel &panel, int tab,
          float shift)
{
    const bool tabbed = !panel.tabs.empty();
    std::vector<int> shown;
    int focus = 0;
    for (int i = 0; i < static_cast<int>(panel.rows.size()); ++i)
    {
        if (tabbed && panel.rows[static_cast<std::size_t>(i)].tab != tab)
            continue;
        if (i == panel.choice)
            focus = static_cast<int>(shown.size());
        shown.push_back(i);
    }
    constexpr int kMost = 7;
    const int count = static_cast<int>(shown.size());
    const int first = std::clamp(focus - kMost / 2, 0, std::max(0, count - kMost));
    const int end = std::min(count, first + kMost);
    for (int n = first; n < end; ++n)
    {
        const int i = shown[static_cast<std::size_t>(n)];
        const MorePanel::Row &item = panel.rows[static_cast<std::size_t>(i)];
        if (!tabbed || tab == panel.tab)
            pointer::go({kGuide.x + kStrip + 19.0f,
                         kGuide.y + 15.0f + kRow * static_cast<float>(n - first),
                         kGuide.w - kStrip - 41.0f, kRow},
                        0, n - focus, true);
        row(list, font,
            {kGuide.x + kStrip + 19.0f + shift,
             kGuide.y + 15.0f + kRow * static_cast<float>(n - first), kGuide.w - kStrip - 41.0f,
             kRow + 2.0f},
            item.label, item.hint == i18n::tr("Square") ? std::string() : item.hint,
            i == panel.choice);
    }
    const float right = kGuide.x + kGuide.w - 24.0f;
    const float y = kGuide.y + kGuide.h - 22.0f;
    if (first > 0)
        list.triangle({right - 44.0f, y, 15.0f, 9.0f}, kText);
    if (end < count)
        list.triangle({right - 15.0f, y, 15.0f, 9.0f}, kText, 0.0f, 3.14159265f);
}

// What is on the sheet: the open tab's name down its strip, and its rows.
void contents(gfx::DrawList &list, const ui::FontRef &font, const MorePanel &panel)
{
    if (panel.tabs.empty())
    {
        name_down(list, font, panel.heading, kGuide.x, kStrip, kText);
        rows(list, font, panel, 0, 0.0f);
        return;
    }
    const auto place = [&](int tab) { return static_cast<float>(tab) - panel.tab_at; };
    const auto name = [&](int tab)
    {
        name_down(list, font, panel.tabs[static_cast<std::size_t>(tab)],
                  kGuide.x + kStrip * place(tab), kStrip, kText);
    };
    const bool slides = panel.tab_for < 1.0f && panel.tab_from != panel.tab;
    if (!slides)
    {
        name(panel.tab);
        rows(list, font, panel, panel.tab, 0.0f);
        return;
    }
    list.push_clip({kGuide.x + 4.0f, kGuide.y, kStrip - 6.0f, kGuide.h});
    name(panel.tab_from);
    name(panel.tab);
    list.pop_clip();
    list.push_clip({kGuide.x + kStrip, kGuide.y, kGuide.w - kStrip - 5.0f, kGuide.h});
    list.push_opacity(tween::clamp01(1.0f - 1.6f * panel.tab_for));
    rows(list, font, panel, panel.tab_from, kShift * place(panel.tab_from));
    list.pop_opacity();
    list.push_opacity(tween::clamp01(1.6f * panel.tab_for - 0.6f));
    rows(list, font, panel, panel.tab, kShift * place(panel.tab));
    list.pop_opacity();
    list.pop_clip();
}

// The wide page: what is known at the left over the buttons, the cover and
// the time played on the dark box at the right.
void facts(gfx::DrawList &list, const ui::FontRef &font, const orion::TitleDetails &details)
{
    using i18n::tr;
    const orion::TitleFacts &title = details.facts();
    const Rect box = {kWide.x + kWide.w - 492.0f, kWide.y + 20.0f, 470.0f, kWide.h - 40.0f};
    const float left = kWide.x + 22.0f;
    const float wide = box.x - 18.0f - left;
    list.rounded_rect(box, 6.0f, kDark);

    std::string size;
    int actions = 0;
    for (const orion::DetailRow &item : details.rows())
    {
        if (item.tag == orion::kDetailsSize)
            size = item.value;
        actions += item.focusable ? 1 : 0;
    }
    float y = kWide.y + kWide.h - 20.0f - 68.0f * static_cast<float>(actions);
    const float bottom = y;
    for (int i = 0; i < static_cast<int>(details.rows().size()); ++i)
    {
        const orion::DetailRow &item = details.rows()[static_cast<std::size_t>(i)];
        if (!item.focusable)
            continue;
        row(list, font, {left, y, wide, 68.0f}, item.label, "",
            details.is_open() && i == details.focus());
        pointer::go({left, y, wide, 68.0f}, 0, steps_to(details, i), true);
        y += 68.0f;
    }
    y = kWide.y + 58.0f;
    const std::size_t names = ui::paragraph_lines(font, title.name, 40.0f, wide, 2).lines.size();
    write(list, font, title.name, left + 2.0f, y, 40.0f, wide, kText, 2);
    y += 50.0f * static_cast<float>(std::max<std::size_t>(1, names)) + 8.0f;
    constexpr float kFact = 30.0f;
    constexpr float kNames = 190.0f;
    const auto fact = [&](const char *label, const std::string &value, int lines)
    {
        if (value.empty() || y > bottom - 16.0f)
            return;
        const float room = wide - kNames;
        const std::size_t used = ui::paragraph_lines(font, value, kFact, room, lines).lines.size();
        write(list, font, tr(label), left + 2.0f, y, kFact, kNames - 10.0f, kQuiet);
        write(list, font, value, left + kNames, y, kFact, room, kText, lines);
        y += kFact * 1.26f * static_cast<float>(std::max<std::size_t>(1, used)) + 8.0f;
    };
    fact(i18n::marked("Type"), title.kind, 1);
    if (title.plays_with != title.kind)
        fact(i18n::marked("Plays with"), title.plays_with, 1);
    fact(i18n::marked("Version"), title.version, 1);
    fact(i18n::marked("Released"), title.released, 1);
    fact(i18n::marked("Added"), title.added, 1);
    fact(i18n::marked("Title ID"), title.id, 1);
    fact(i18n::marked("Size"), size, 1);
    fact(i18n::marked("Drive"),
         !title.drive.empty() && !title.kept_as.empty() ? title.drive + ", " + title.kept_as
                                                        : title.drive,
         1);
    fact(i18n::marked("Path"), title.path, 3);

    float under = box.y + 60.0f;
    if (title.texture != 0)
    {
        constexpr float kMostW = 430.0f;
        constexpr float kMostH = 560.0f;
        const float aspect = std::clamp(title.aspect, 0.4f, 1.8f);
        const float w = std::min(kMostW, kMostH * aspect);
        const float h = w / aspect;
        list.image(title.texture, {box.x + (box.w - w) / 2.0f, box.y + 20.0f, w, h}, gfx::kFullUv,
                   kWhite);
        under = box.y + 20.0f + h + 58.0f;
    }
    write(list, font, title.play_time.empty() ? tr("Not played yet") : title.play_time,
          box.x + 20.0f, under, kSize, box.w - 40.0f, kText);
    write(list, font, title.last_played, box.x + 20.0f, under + 42.0f, kSmall, box.w - 40.0f,
          kQuiet);
}

Rect between(const Rect &l, const Rect &r, float t)
{
    return {tween::lerp(l.x, r.x, t), tween::lerp(l.y, r.y, t), tween::lerp(l.w, r.w, t),
            tween::lerp(l.h, r.h, t)};
}

} // namespace

void draw_more(gfx::DrawList &list, const ui::FontRef &font, const MorePanel &panel)
{
    // As the console: the empty sheet grows, then the tabs slide out from
    // under it and its words come; it changes size with nothing on it.
    const float in = ease(panel.shown);
    const Rect small = {kGuide.x + kGuide.w * 0.12f, kGuide.y + kGuide.h * 0.15f, kGuide.w * 0.76f,
                        kGuide.h * 0.7f};
    const float there = tween::clamp01(panel.behind);
    const float guide = there * tween::clamp01(1.0f - panel.front * 2.5f);
    const float wide = there * tween::clamp01((panel.front - 0.6f) * 2.5f);
    pointer::cover();
    list.push_opacity(in);
    if (guide > 0.0f)
        tabs(list, font, panel, ease(guide));
    page(list, between(between(small, kGuide, in), kWide, ease(panel.front)));
    if (guide > 0.0f)
    {
        list.push_opacity(guide);
        strip(list);
        contents(list, font, panel);
        if (panel.details != nullptr)
            head(list, font, panel.details->facts(), kGuide);
        list.pop_opacity();
    }
    if (wide > 0.0f && panel.details != nullptr)
    {
        list.push_opacity(wide);
        write(list, font, i18n::tr("Details"), kWide.x + 48.0f, kWide.y - 20.0f, 33.0f, 600.0f,
              kText);
        facts(list, font, *panel.details);
        list.pop_opacity();
    }
    list.pop_opacity();
}

} // namespace hui::looks::nxe_guide
