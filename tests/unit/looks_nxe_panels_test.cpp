// Dashboard looks - Tests for NXE's panels (looks/nxe_panels.hpp, nxe_guide.hpp).
// Copyright (C) 2026 mfrafael
// SPDX-License-Identifier: GPL-3.0-or-later

#include "looks/nxe_guide.hpp"
#include "looks/nxe_panels.hpp"

#include "concept_fixture.hpp"

#include <gtest/gtest.h>

#include <algorithm>
#include <cstring>
#include <string>

#ifndef HUI_SOURCE_DIR
#define HUI_SOURCE_DIR "."
#endif

namespace hui
{
namespace
{

namespace nxe = looks::nxe_panels;

class LooksNxePanelsTest : public testing::ConceptFixture
{
};

TEST(LooksNxePanels, ALongListKeepsTheFocusInView)
{
    EXPECT_EQ(nxe::first_row(7, 8, 8), 0);
    EXPECT_EQ(nxe::first_row(0, 11, 8), 0);
    EXPECT_EQ(nxe::first_row(10, 11, 8), 3);
    EXPECT_EQ(nxe::first_row(5, 11, 8), 1);
    EXPECT_EQ(nxe::first_row(-1, 0, 8), 0);
}

TEST_F(LooksNxePanelsTest, DrawsWithTheSkinAndWithoutIt)
{
    looks::SettingsPanel settings;
    settings.rows = {{"Effects", "5", true, false}, {"Clean up", "", false, true}};
    settings.focus = 0;
    settings.shown = 1.0f;
    for (const char *assets : {HUI_SOURCE_DIR "/assets", "/nonexistent"})
    {
        EXPECT_EQ(nxe::load_skin(assets), std::string(assets) != "/nonexistent");
        const nxe::Panels panels;
        gfx::DrawList list;
        panels.draw_settings(list, fonts_.regular, settings, 0, 0.0f);
        EXPECT_FALSE(list.instances().empty());
    }
}

// How far the Guide reaches at each side: its sheet and the tabs beside it.
TEST_F(LooksNxePanelsTest, TheGuidesClosedTabsAreBesideItsSheet)
{
    namespace guide = looks::nxe_guide;
    looks::MorePanel more;
    more.rows = {{"Launch", "", 0}, {"Rename...", "", 1}, {"Hide this title", "", 2}};
    more.tabs = {"Play", "Edit", "Organize"};
    more.shown = more.behind = 1.0f;
    float left = 0.0f;
    float right = 0.0f;
    const auto draw = [&](int tab, float at)
    {
        more.tab = more.choice = tab;
        more.tab_at = at;
        gfx::DrawList list;
        guide::draw_more(list, fonts_.regular, more);
        left = right = 960.0f;
        for (const gfx::Instance &one : list.instances())
        {
            left = std::min(left, one.rect[0]);
            right = std::max(right, one.rect[0] + one.rect[2]);
        }
    };
    const float sheet_right = guide::kGuide.x + guide::kGuide.w;
    draw(0, 0.0f);
    EXPECT_NEAR(left, guide::kGuide.x, 2.0f);
    EXPECT_NEAR(right, sheet_right + 114.0f, 2.0f);
    draw(1, 1.0f);
    EXPECT_NEAR(left, guide::kGuide.x - 57.0f, 2.0f);
    EXPECT_NEAR(right, sheet_right + 57.0f, 2.0f);
    // Half way to the last one they are half way along.
    more.tab_from = 1;
    more.tab_for = 0.5f;
    draw(2, 1.5f);
    EXPECT_NEAR(left, guide::kGuide.x - 85.5f, 2.0f);
    EXPECT_NEAR(right, sheet_right + 28.5f, 2.0f);
    more.tab_for = 1.0f;
    draw(2, 2.0f);
    EXPECT_NEAR(left, guide::kGuide.x - 114.0f, 2.0f);
    EXPECT_NEAR(right, sheet_right, 2.0f);
}

TEST_F(LooksNxePanelsTest, TheGuideDrawsLongAndEmptyListsAndClosesWhatItOpens)
{
    looks::MorePanel more;
    more.heading = "Choose a disc";
    more.behind = 1.0f;
    for (const int rows : {0, 1, 30})
    {
        more.rows.assign(static_cast<std::size_t>(rows),
                         {"A label far too long for the width of the sheet", "RetroArch"});
        more.choice = rows - 1;
        for (const float shown : {0.3f, 1.0f})
        {
            more.shown = shown;
            for (const float front : {0.0f, 0.5f, 1.0f})
            {
                more.front = front;
                gfx::DrawList list;
                looks::nxe_guide::draw_more(list, fonts_.regular, more);
                EXPECT_FALSE(list.empty());
                list.rounded_rect({10.0f, 20.0f, 30.0f, 40.0f}, 0.0f, gfx::Color::rgb(0xffffff));
                gfx::DrawList plain;
                plain.rounded_rect({10.0f, 20.0f, 30.0f, 40.0f}, 0.0f, gfx::Color::rgb(0xffffff));
                EXPECT_EQ(std::memcmp(&list.instances().back(), &plain.instances().back(),
                                      sizeof(gfx::Instance)),
                          0);
            }
        }
    }
}

} // namespace
// The Guide's sheets are cut in thin slices to bend. A slice smoothed at its
// top and bottom leaves a line where it meets the next, at any window size but
// 1920x1080: the slices say they are not to be (params[1] below zero).
TEST_F(LooksNxePanelsTest, TheGuidesSlicesLeaveNoLinesBetweenThem)
{
    looks::MorePanel more;
    more.rows = {{"Launch", "", 0}, {"Rename...", "", 1}, {"Hide this title", "", 2}};
    more.tabs = {"Play", "Information", "Xenia"};
    more.shown = more.behind = 1.0f;
    more.choice = -1; // the focus bar is not of the sheets
    gfx::DrawList list;
    looks::nxe_guide::draw_more(list, fonts_.regular, more);
    int slices = 0;
    for (const gfx::Instance &one : list.instances())
    {
        const bool rect = static_cast<int>(one.params[3]) ==
                          static_cast<int>(gfx::Shape::rounded_rect);
        if (!rect || one.params[0] != 0.0f || one.rect[3] != 6.0f || one.rect[2] < 20.0f)
            continue;
        ++slices;
        EXPECT_LT(one.params[1], 0.0f) << one.rect[1];
    }
    EXPECT_GT(slices, 100);
}

} // namespace hui
