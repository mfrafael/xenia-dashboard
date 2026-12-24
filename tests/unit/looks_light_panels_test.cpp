// Dashboard looks - Tests for Kinect's and Metro's panels (looks/light_panels.hpp, metro_page.hpp).
// Copyright (C) 2026 mfrafael
// SPDX-License-Identifier: GPL-3.0-or-later

#include "looks/light_panels.hpp"
#include "looks/metro_page.hpp"

#include "concept_fixture.hpp"

#include <gtest/gtest.h>

#include <cstring>

namespace hui
{
namespace
{

namespace light = looks::light_panels;

class LooksLightPanelsTest : public testing::ConceptFixture
{
};

TEST(LooksLightPanels, MetrosTilesKeepTheFocusInView)
{
    EXPECT_EQ(looks::metro_page::first_column(0, 11), 0);
    EXPECT_EQ(looks::metro_page::first_column(10, 11), 0); // four columns fit
    EXPECT_EQ(looks::metro_page::first_column(0, 14), 0);
    EXPECT_EQ(looks::metro_page::first_column(13, 14), 1);
    EXPECT_EQ(looks::metro_page::first_column(0, 0), 0);
}

TEST_F(LooksLightPanelsTest, LongAndEmptyPanelsDrawAndCloseWhatTheyOpen)
{
    looks::SettingsPanel settings;
    looks::MorePanel more;
    more.behind = 1.0f;
    for (const int rows : {0, 1, 30})
    {
        settings.rows.assign(
            static_cast<std::size_t>(rows),
            {"A label far too long for half of the panel", "A long value too", true, false});
        more.rows.assign(static_cast<std::size_t>(rows), {"Launch", "RetroArch"});
        settings.focus = more.choice = rows - 1;
        for (const float shown : {0.3f, 1.0f})
        {
            settings.shown = more.shown = shown;
            gfx::DrawList list;
            light::draw_settings(list, fonts_.regular, light::kinect(), settings, 0);
            light::draw_settings(list, fonts_.regular, light::metro(), settings, 0);
            light::draw_more(list, fonts_.regular, more);
            looks::metro_page::draw(list, fonts_.regular, more);
            EXPECT_FALSE(list.empty());
            // Nothing scaled or faded is left on for what comes after.
            list.rounded_rect({10.0f, 20.0f, 30.0f, 40.0f}, 0.0f, gfx::Color::rgb(0xffffff));
            gfx::DrawList plain;
            plain.rounded_rect({10.0f, 20.0f, 30.0f, 40.0f}, 0.0f, gfx::Color::rgb(0xffffff));
            EXPECT_EQ(std::memcmp(&list.instances().back(), &plain.instances().back(),
                                  sizeof(gfx::Instance)),
                      0);
        }
    }
}

} // namespace
} // namespace hui
