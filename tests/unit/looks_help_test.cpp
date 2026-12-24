// Dashboard looks - Tests for the touchpad's help (looks/help.hpp).
// Copyright (C) 2026 mfrafael
// SPDX-License-Identifier: GPL-3.0-or-later

#include "concept_fixture.hpp"

#include "looks/help.hpp"

#include <gtest/gtest.h>

#include <algorithm>
#include <set>

namespace hui
{
namespace
{

class LooksHelpTest : public testing::ConceptFixture
{
};

TEST_F(LooksHelpTest, EveryButtonTheLooksUseIsThereOnce)
{
    const auto rows = looks::help_rows({"Blades", "NXE", "Kinect"});
    std::multiset<looks::Pad> keys;
    for (const looks::HelpRow &row : rows)
    {
        keys.insert(row.keys.begin(), row.keys.end());
        EXPECT_FALSE(row.does.empty());
    }
    for (const looks::Pad key :
         {looks::Pad::confirm, looks::Pad::back, looks::Pad::square, looks::Pad::triangle,
          looks::Pad::options, looks::Pad::r3,
          looks::Pad::jump_prev, looks::Pad::jump_next})
        EXPECT_EQ(keys.count(key), 1u) << looks::button_name(settings_, key);
}

TEST_F(LooksHelpTest, TheSwipeNamesTheLooksThereAre)
{
    const auto swipe = [](const std::vector<looks::HelpRow> &rows)
    {
        return std::find_if(rows.begin(), rows.end(), [](const looks::HelpRow &row)
                            { return row.touch == looks::HelpRow::Touch::swipe; });
    };
    const auto rows = looks::help_rows({"Blades", "NXE"});
    ASSERT_NE(swipe(rows), rows.end());
    EXPECT_EQ(swipe(rows)->more, "Blades, NXE");
    const auto one = looks::help_rows({"Blades"});
    EXPECT_EQ(swipe(one), one.end()); // nothing to switch to
    EXPECT_EQ(one.back().touch, looks::HelpRow::Touch::click);
}

TEST_F(LooksHelpTest, LeftAndRightChangeTheButtonsAndARowSaysSo)
{
    settings_.xbox_glyphs = true;
    InputFrame input;
    EXPECT_FALSE(looks::turn_buttons(input, settings_));
    input.nav = Direction::down;
    EXPECT_FALSE(looks::turn_buttons(input, settings_));
    for (const Direction side : {Direction::right, Direction::left})
    {
        const bool before = settings_.xbox_glyphs;
        input.nav = side;
        EXPECT_TRUE(looks::turn_buttons(input, settings_));
        EXPECT_NE(settings_.xbox_glyphs, before);
    }
    const auto rows = looks::help_rows({"Blades"}, false);
    EXPECT_TRUE(std::any_of(rows.begin(), rows.end(), [](const looks::HelpRow &row)
                            { return row.does == "Buttons: PlayStation"; }));
}

// Every look has a panel of its own for it, and both buttons' kinds fit
// there; what one opens it must close (no transform left behind).
TEST_F(LooksHelpTest, EveryLookDrawsItOnItsOwnPanel)
{
    for (const app::ConceptFactory factory : app::concept_registry())
    {
        const std::unique_ptr<app::Concept> design = factory(context_);
        const std::string id = design->info().id;
        design->enter();
        for (const bool xbox : {true, false})
        {
            settings_.xbox_glyphs = xbox;
            for (const float shown : {0.0f, 0.4f, 1.0f})
            {
                gfx::DrawList empty;
                design->draw_help(empty, {{}, "", shown});
                gfx::DrawList list;
                design->draw_help(list, {looks::help_rows({"Blades", "NXE"}), "Xiboca 1", shown});
                EXPECT_GT(list.instances().size(), empty.instances().size()) << id;
            }
        }
    }
}

} // namespace
} // namespace hui
