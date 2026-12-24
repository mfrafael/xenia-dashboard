// Xenia Dashboard - "About this game": one page to read about a title.
// Copyright (C) 2026 mfrafael
// SPDX-License-Identifier: GPL-3.0-or-later

#include "looks/about_page.hpp"

#include "core/i18n.hpp"

#include <algorithm>

namespace hui::looks
{

namespace
{

constexpr const char *kBetween = "   ·   ";

void add(std::string &line, const std::string &more)
{
    if (!more.empty())
        line += (line.empty() ? "" : " · ") + more;
}

// A path that does not fit keeps its end: the file's name.
std::string tail(const ui::FontRef &font, const std::string &path, float size, float width)
{
    if (font.font->measure(path, size) <= width)
        return path;
    for (std::size_t from = 1; from < path.size(); ++from)
    {
        if ((static_cast<unsigned char>(path[from]) & 0xC0) == 0x80)
            continue;
        const std::string cut = "…" + path.substr(from);
        if (font.font->measure(cut, size) <= width)
            return cut;
    }
    return {};
}

} // namespace

AboutPage about_page(const orion::TitleDetails &details, const std::string &released,
                     const EngineView &view)
{
    AboutPage page;
    const orion::TitleFacts &file = details.facts();
    page.name = file.name;
    page.cover = file.texture;
    page.aspect = file.aspect;
    page.path = file.path;
    for (const orion::DetailRow &row : details.rows())
    {
        if (!row.header && !row.focusable && !row.value.empty() && row.value != file.path)
            page.facts.emplace_back(row.label, row.value);
    }

    std::string developer, publisher, date, genre, rating;
    if (view.kind == "about" && !view.categories.empty())
    {
        for (const EngineRow &row : view.categories.front().rows)
        {
            const std::string value = row.choices.empty() ? std::string() : row.choices.front();
            if (row.id.rfind("about:text:", 0) == 0)
                page.description += (page.description.empty() ? "" : " ") + row.label;
            else if (row.id == "about:why")
                page.problem = row.description;
            else if (row.id == "about:Developer")
                developer = value;
            else if (row.id == "about:Publisher")
                publisher = value;
            else if (row.id == "about:Release date")
                date = value;
            else if (row.id == "about:Genre")
                genre = value;
            else if (row.id == "about:Rating")
                rating = std::string(i18n::tr(row.label.c_str())) + " " + value;
            else if ((row.id == "about:Saves" || row.id == "about:DLC" ||
                      row.id == "about:Title updates") &&
                     value != "0")
                add(page.held, std::string(i18n::tr(row.label.c_str())) + " " + value);
        }
    }
    add(page.credits, developer);
    add(page.credits, publisher);
    add(page.credits, date.empty() ? released : date);
    add(page.tags, genre);
    add(page.tags, rating);
    return page;
}

int draw_about_body(gfx::DrawList &list, const ui::FontRef &font, const AboutPage &page,
                    const gfx::Rect &at, const AboutInk &ink)
{
    if (font.font == nullptr)
        return 0;
    float cover_w = 0.0f;
    if (page.cover != 0)
    {
        cover_w = std::min(360.0f, at.w * 0.27f);
        const float aspect = std::clamp(page.aspect, 0.4f, 1.8f);
        const float cover_h = std::min(cover_w / aspect, at.h);
        cover_w = cover_h * aspect;
        list.image(page.cover, {at.x, at.y, cover_w, cover_h}, gfx::kFullUv,
                   gfx::Color::rgb(0xffffff), 6.0f);
        cover_w += 44.0f;
    }
    const float x = at.x + cover_w;
    const float width = at.w - cover_w;

    // From the bottom: the file's facts, under what Xenia holds.
    constexpr float kSmall = 23.0f;
    constexpr float kSmallLine = 31.0f;
    // A fact is never cut in two: each line takes the whole ones that fit.
    std::vector<std::string> facts;
    for (const auto &[label, value] : page.facts)
    {
        const std::string fact = label + " " + value;
        if (!facts.empty() &&
            font.font->measure(facts.back() + kBetween + fact, kSmall) <= width)
            facts.back() += kBetween + fact;
        else
            facts.push_back(font.font->fit(fact, kSmall, width));
    }
    if (!page.path.empty())
        facts.push_back(tail(font, page.path, kSmall, width));
    float bottom =
        at.y + at.h - 6.0f -
        kSmallLine * static_cast<float>(facts.empty() ? 0 : facts.size() - 1);
    for (std::size_t i = 0; i < facts.size(); ++i)
        ui::text(list, font, facts[i], x, bottom + kSmallLine * static_cast<float>(i), kSmall,
                 ink.dim);
    if (!page.held.empty())
    {
        bottom -= 42.0f;
        ui::text(list, font, page.held, x, bottom, 27.0f, ink.accent);
    }

    float y = at.y + 26.0f;
    if (!page.credits.empty())
    {
        ui::text(list, font, font.font->fit(page.credits, 28.0f, width), x, y, 28.0f, ink.text);
        y += 40.0f;
    }
    if (!page.tags.empty())
    {
        ui::text(list, font, font.font->fit(page.tags, 26.0f, width), x, y, 26.0f, ink.accent);
        y += 40.0f;
    }
    y += 22.0f;

    const std::string words = page.waiting          ? std::string(i18n::tr("Reading…"))
                              : !page.problem.empty() ? page.problem
                                                      : page.description;
    if (words.empty())
        return 0;
    constexpr float kSize = 27.0f;
    constexpr float kLine = 38.0f;
    const std::vector<std::string> lines = font.font->wrap(words, kSize, width - 40.0f);
    const int count = static_cast<int>(lines.size());
    const int room = std::max(1, static_cast<int>((bottom - 50.0f - y) / kLine) + 1);
    const int last = std::max(0, count - room);
    const int from = std::clamp(page.scroll, 0, last);
    for (int i = from; i < count && i < from + room; ++i)
        ui::text(list, font, lines[static_cast<std::size_t>(i)], x,
                 y + kLine * static_cast<float>(i - from), kSize, ink.text);
    // More above or below.
    if (from > 0)
        list.triangle({at.x + at.w - 22.0f, y - 20.0f, 20.0f, 14.0f}, ink.accent);
    if (from < last)
        list.triangle({at.x + at.w - 22.0f, y + kLine * static_cast<float>(room - 1) - 10.0f, 20.0f,
                       14.0f},
                      ink.accent, 0.0f, 3.14159f);
    return last;
}

} // namespace hui::looks
