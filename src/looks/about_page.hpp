// Xenia Dashboard - "About this game": one page to read about a title.
// Copyright (C) 2026 mfrafael
// SPDX-License-Identifier: GPL-3.0-or-later
//
// What the catalogue says of it, what Xenia holds and the facts of its file,
// put together once; each look draws the page's frame and calls
// draw_about_body for what is inside.

#pragma once

#include "gfx/draw_list.hpp"
#include "looks/engine.hpp"
#include "orion/title_details.hpp"
#include "ui/fonts.hpp"

#include <cstdint>
#include <string>
#include <utility>
#include <vector>

namespace hui::looks
{

struct AboutPage
{
    std::string name;
    std::uint32_t cover = 0;
    float aspect = 1.0f;
    std::string credits;     // developer, publisher, release date
    std::string tags;        // genre, rating
    std::string description; // the catalogue's
    std::string held;        // saves, DLC, title updates
    std::vector<std::pair<std::string, std::string>> facts; // of the file
    std::string path;
    std::string problem;  // why the catalogue did not answer
    bool waiting = false; // and it has not yet
    int scroll = 0;       // the description's first line
    float shown = 1.0f;   // 0..1, coming in
};

AboutPage about_page(const orion::TitleDetails &details, const std::string &released,
                     const EngineView &view);

struct AboutInk
{
    gfx::Color text, dim, accent;
};

// The cover, then the words and facts beside it, inside `at`. Returns the last
// line the description can start on: how far it scrolls.
int draw_about_body(gfx::DrawList &list, const ui::FontRef &font, const AboutPage &page,
                    const gfx::Rect &at, const AboutInk &ink);

} // namespace hui::looks
