// Dashboard looks - Tests for the install wizard (looks/settings_screen.hpp, Sub::setup).
// Copyright (C) 2026 mfrafael
// SPDX-License-Identifier: GPL-3.0-or-later

#include "concept_fixture.hpp"

#include "core/save_file.hpp"
#include "looks/settings_screen.hpp"
#include "orion/prefs.hpp"

#include <gtest/gtest.h>

#include <cstdio>
#include <string>

namespace hui
{
namespace
{

class SetupTest : public testing::ConceptFixture
{
  protected:
    void SetUp() override
    {
        library_.state_dir =
            ::testing::TempDir() + "setup-" +
            ::testing::UnitTest::GetInstance()->current_test_info()->name();
        ASSERT_TRUE(save::ensure_directory(library_.state_dir));
        std::remove((library_.state_dir + "/library.json").c_str());
        library_.offer_setup = library_.scanned = true;
        context_.engine.present = true;
        context_.looks = {{"Blades", "2005"}, {"NXE", "2008"}};
    }
    void step(const InputFrame &input = idle())
    {
        feedback_.clear();
        screen_.update(context_, input, nullptr, 1.0f / 60.0f, feedback_);
    }
    // Moves to the row of that name and presses it.
    void choose(const std::string &label)
    {
        for (int i = 0; i < screen_.row_count(); ++i)
            step(nav(Direction::up));
        for (int i = 0; i < screen_.row_count() && screen_.row_label(screen_.focus()) != label; ++i)
            step(nav(Direction::down));
        ASSERT_EQ(screen_.row_label(screen_.focus()), label);
        step(press(Action::confirm));
    }
    bool has_row(const std::string &label) const
    {
        for (int i = 0; i < screen_.row_count(); ++i)
            if (screen_.row_label(i) == label)
                return true;
        return false;
    }
    void add_game()
    {
        library::Title title;
        title.id = "41430001";
        title.name = "Tin Orchard";
        library_.titles.push_back(title);
    }
    bool done() const
    {
        return orion::load_prefs(library_.state_dir).setup_done;
    }

    looks::SettingsScreen screen_;
};

TEST_F(SetupTest, OpensByItselfWithNoGames)
{
    step();
    ASSERT_TRUE(screen_.is_open());
    EXPECT_TRUE(has_row("Blades"));
    EXPECT_TRUE(has_row("NXE"));
    EXPECT_TRUE(has_row("Skip setup"));
    EXPECT_FALSE(done());
}

TEST_F(SetupTest, StaysClosedWhereThereAreGamesAlready)
{
    add_game();
    step();
    EXPECT_FALSE(screen_.is_open());
    // And does not come back when the games go.
    EXPECT_TRUE(done());
}

TEST_F(SetupTest, EveryStepCanBeSkipped)
{
    step();
    choose("Blades");
    EXPECT_TRUE(has_row("Install or choose Xenia"));
    choose("Skip this step");
    EXPECT_TRUE(has_row("Choose game folders"));
    choose("Skip this step");
    // No games: no covers to speak of.
    EXPECT_FALSE(screen_.is_open());
    EXPECT_TRUE(done());
}

TEST_F(SetupTest, ChoosingADashboardChangesToIt)
{
    step();
    choose("NXE");
    EXPECT_EQ(context_.look_wanted, 1);
    EXPECT_EQ(context_.setup.step, 1);
}

TEST_F(SetupTest, SkipSetupEndsIt)
{
    step();
    choose("Skip setup");
    step();
    EXPECT_FALSE(screen_.is_open());
    EXPECT_TRUE(done());
}

TEST_F(SetupTest, TheXeniaPageLeadsOnToTheNextStepWhenClosed)
{
    step();
    choose("Blades");
    choose("Install or choose Xenia");
    ASSERT_FALSE(context_.engine.asks.empty());
    EXPECT_NE(context_.engine.asks.back().find("versions"), std::string::npos);
    step(press(Action::back));
    EXPECT_FALSE(screen_.is_open());
    step();
    EXPECT_TRUE(has_row("Choose game folders"));
}

TEST_F(SetupTest, TheFoldersPageIsTheOneInSettings)
{
    step();
    choose("Blades");
    choose("Skip this step");
    choose("Choose game folders");
    ASSERT_FALSE(context_.engine.asks.empty());
    EXPECT_NE(context_.engine.asks.back().find("folders"), std::string::npos);
}

TEST_F(SetupTest, BackGoesToTheStepBefore)
{
    step();
    choose("Blades");
    step(press(Action::back));
    EXPECT_TRUE(has_row("Blades"));
}

TEST_F(SetupTest, BackOnTheFirstStepAsksBeforeGivingUp)
{
    step();
    step(press(Action::back));
    ASSERT_TRUE(screen_.is_open());
    EXPECT_TRUE(has_row("Continue setup"));
    choose("Continue setup");
    EXPECT_TRUE(has_row("Blades"));
    step(press(Action::back));
    choose("Skip setup");
    step();
    EXPECT_FALSE(screen_.is_open());
    EXPECT_TRUE(done());
}

TEST_F(SetupTest, WithoutTheHelperThereIsNoXeniaToSetUp)
{
    context_.engine.present = false;
    step();
    choose("Blades");
    EXPECT_FALSE(screen_.is_open());
    EXPECT_TRUE(done());
}

TEST_F(SetupTest, TheCoversStepSaysHowFarTheyAre)
{
    step();
    choose("Blades");
    choose("Skip this step");
    add_game();
    choose("Skip this step");
    ASSERT_TRUE(has_row("Finish"));
    ASSERT_TRUE(has_row("Covers"));
    context_.covers_busy = true;
    context_.covers_done = 3;
    context_.covers_total = 8;
    step();
    EXPECT_EQ(screen_.row_text(0), "3 of 8");
    context_.covers_busy = false;
    step();
    EXPECT_EQ(screen_.row_text(0), "All downloaded");
    choose("Finish");
    step();
    EXPECT_FALSE(screen_.is_open());
}

// In the title, which every dashboard shows.
TEST_F(SetupTest, TheTitleSaysWhichStepItIs)
{
    std::string name;
    screen_.set_panel([&](gfx::DrawList &, const looks::SettingsPanel &panel) { name = panel.name; },
                      0.01f);
    step();
    step();
    gfx::DrawList list;
    screen_.draw(list, context_);
    EXPECT_EQ(name, "Choose your dashboard (1/3)");
}

TEST_F(SetupTest, TheStepsOwnPageHasARowToGoOn)
{
    step();
    choose("Blades");
    choose("Skip this step");
    choose("Choose game folders");
    choose("Continue");
    EXPECT_FALSE(screen_.is_open());
    step();
    // The folders were the last: no games, so no covers.
    EXPECT_FALSE(screen_.is_open());
    EXPECT_TRUE(done());
}

TEST_F(SetupTest, RunsAgainFromTheDashboardPage)
{
    add_game();
    step();
    screen_.open(context_, looks::Role::dashboard, feedback_);
    choose("Install wizard");
    step();
    EXPECT_TRUE(has_row("Skip setup"));
    EXPECT_EQ(context_.setup.step, 0);
}

} // namespace
} // namespace hui
