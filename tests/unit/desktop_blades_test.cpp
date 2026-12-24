// Xenia Dashboard - Tests for the Blades with Xbox 360 and PC (looks/blades.hpp).
// Copyright (C) 2026 mfrafael
// SPDX-License-Identifier: GPL-3.0-or-later

#include "concept_fixture.hpp"

#include "concepts/concepts.hpp"
#include "looks/blades.hpp"

#include <gtest/gtest.h>

#include <string>
#include <vector>

namespace hui
{
namespace
{

using looks::Kind;
namespace blades = looks::blades;

class DesktopBladesTest : public testing::ConceptFixture
{
  protected:
    void SetUp() override
    {
        library::Title title;
        title.id = "4D5307D5";
        title.name = "Disc Game";
        library_.titles.push_back(title);
    }
    void TearDown() override
    {
        blades::set_slots(false);
    }
    // Right until the last blade refuses.
    void to_the_end(app::Concept &design)
    {
        for (int i = 0; i < 6; ++i)
            send(design, nav(Direction::right));
    }
};

TEST_F(DesktopBladesTest, FourBladesOrThree)
{
    EXPECT_EQ(blades::slots(false),
              (std::vector<Kind>{Kind::favourites, Kind::games, Kind::retro, Kind::settings}));
    EXPECT_EQ(blades::slots(true),
              (std::vector<Kind>{Kind::favourites, Kind::games, Kind::settings}));
}

// The last blade is System, in System's colour, whatever place it is in.
TEST_F(DesktopBladesTest, ABladeKeepsItsNameAndColourWhereverItIs)
{
    blades::set_slots(false);
    EXPECT_EQ(std::string(blades::label_of(3)), "system");
    EXPECT_EQ(blades::colour_of(3), 4);
    EXPECT_EQ(blades::label_of(4), nullptr);
    blades::set_slots(true);
    EXPECT_EQ(std::string(blades::label_of(2)), "system");
}

TEST_F(DesktopBladesTest, JoiningTheTabsWhileOnSystemStaysOnSystem)
{
    auto design = concepts::make_blades(context_);
    design->enter();
    to_the_end(*design);
    context_.settings.pc_together = true;
    ++library_.generation;
    send(*design, InputFrame{});
    ASSERT_EQ(blades::kSlots.size(), 3u);
    // On the last blade: right refuses, left does not.
    send(*design, nav(Direction::right));
    EXPECT_TRUE(played(audio::Cue::error));
    send(*design, nav(Direction::left));
    EXPECT_FALSE(played(audio::Cue::error));
}

} // namespace
} // namespace hui
