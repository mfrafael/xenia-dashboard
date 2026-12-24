// Dashboard looks - Tests for the covers to choose from, as tiles (looks/cover_grid.hpp).
// Copyright (C) 2026 mfrafael
// SPDX-License-Identifier: GPL-3.0-or-later

#include "concept_fixture.hpp"

#include "core/save_file.hpp"
#include "library/icon.hpp"
#include "looks/cover_grid.hpp"
#include "looks/launchbox.hpp"

#include <gtest/gtest.h>

#include <sys/stat.h>

#include <chrono>
#include <string>
#include <thread>

namespace hui
{
namespace
{

using looks::CoverGrid;

constexpr int kCovers = 24; // the index keeps fifteen of them

// SteamGridDB with twelve covers of each shape for any name.
bool grid_get(const std::string &url, const std::vector<std::string> &, std::size_t,
              std::string *body, std::string *)
{
    if (url.find("/search/") != std::string::npos)
        *body = R"({"success": true, "data": [{"id": 7, "name": "Quiet Bay: Deluxe"}]})";
    else if (url.find("/grids/") != std::string::npos)
    {
        *body = R"({"success": true, "data": [)";
        for (int n = 0; n < 12; ++n)
            *body += std::string(n > 0 ? "," : "") +
                     R"({"mime": "image/png", "url": "https://cdn.example/a.png"})";
        *body += "]}";
    }
    else
    {
        library::Image image;
        image.width = 4;
        image.height = 6;
        image.rgba.assign(4 * 6 * 4, 0x80);
        *body = looks::launchbox::encode_png(image);
    }
    return true;
}

class LooksCoverGridTest : public testing::ConceptFixture
{
  protected:
    // LaunchBox's index with forty fronts for one game, all fetched before.
    void SetUp() override
    {
        state_ = ::testing::TempDir() + "xiboca-cover-grid";
        for (const char *sub : {"", "/launchbox", "/launchbox-pick"})
            ::mkdir((state_ + sub).c_str(), 0755);
        std::string xml = "<LaunchBox>\n  <Game>\n    <Name>Quiet Bay</Name>\n"
                          "    <DatabaseID>12</DatabaseID>\n"
                          "    <Platform>Sony Playstation 5</Platform>\n  </Game>\n";
        for (int n = 0; n < kCovers; ++n)
        {
            xml += "  <GameImage>\n    <DatabaseID>12</DatabaseID>\n    <FileName>p" +
                   std::to_string(n) + ".jpg</FileName>\n    <Type>" +
                   (n % 2 == 0 ? "Box - Front" : "Square") +
                   "</Type>\n    <Region>World</Region>\n  </GameImage>\n";
            ASSERT_EQ(save::write_atomic(state_ + "/launchbox-pick/PPSA00012-" + std::to_string(n) +
                                             ".png",
                                         "cover " + std::to_string(100 + n)),
                      "");
        }
        looks::launchbox::IndexBuilder builder({"Sony Playstation 5"});
        builder.feed(xml + "</LaunchBox>\n");
        ASSERT_EQ(save::write_atomic(state_ + "/launchbox/index.tsv", builder.finish()), "");
    }
    // The grid on that game, once every cover is there; how many there are.
    int open(bool chosen, const std::string &in_use = "", bool both = false)
    {
        looks::launchbox::Want want;
        want.id = "PPSA00012";
        want.names = {"Quiet Bay"};
        want.platforms = {"Sony Playstation 5"};
        orion::LibraryPrefs prefs;
        prefs.grid_on = both;
        grid.open(state_, prefs, both ? "key" : "", want, false, false, in_use, chosen, "Quiet Bay",
                  "Choose main cover");
        std::size_t before = 0;
        for (int i = 0, still = 0; i < 500 && still < 20; ++i)
        {
            std::this_thread::sleep_for(std::chrono::milliseconds(5));
            step();
            still = !context_.thumbs.empty() && context_.thumbs.size() == before ? still + 1 : 0;
            before = context_.thumbs.size();
        }
        int count = 1;
        while (grid.focused() + 1 == count)
        {
            step(Action::count, Direction::right);
            if (grid.focused() == count)
                ++count;
            else
                break;
        }
        while (grid.focused() > 0)
            step(Action::count, Direction::left);
        settle();
        return count;
    }
    CoverGrid::Done step(Action action = Action::count, Direction nav = Direction::none)
    {
        InputFrame input;
        input.pressed = action == Action::count ? 0u : action_bit(action);
        input.nav = nav;
        context_.thumbs.clear();
        return grid.update(context_, input, 0.016f, feedback);
    }
    void settle()
    {
        for (int i = 0; i < 120; ++i)
            step();
    }

    std::string state_;
    app::Feedback feedback;
    CoverGrid grid{grid_get};
};

TEST_F(LooksCoverGridTest, MovesOverSixAcrossAndKeepsOnlyTheRowsNear)
{
    const int count = open(false, "", true);
    ASSERT_EQ(count, 15 + 24);
    step(Action::count, Direction::down);
    step(Action::count, Direction::right);
    EXPECT_EQ(grid.focused(), CoverGrid::kAcross + 1);
    // Three rows on screen and the one below.
    EXPECT_EQ(context_.thumbs.size(), 4u * CoverGrid::kAcross);
    for (int i = 0; i < 20; ++i)
        step(Action::count, Direction::down);
    EXPECT_GE(grid.focused(), count - CoverGrid::kAcross);
    EXPECT_LT(grid.focused(), count);
    settle();
    EXPECT_LE(context_.thumbs.size(), 5u * CoverGrid::kAcross);
    EXPECT_GE(context_.thumbs.size(), 2u * CoverGrid::kAcross);
    gfx::DrawList list;
    grid.draw(list, context_);
    EXPECT_FALSE(list.empty());
}

// Only a source that looked the game up by name knows what it is called.
TEST_F(LooksCoverGridTest, ACoverSaysWhatItsSourceCallsTheGame)
{
    const int count = open(false, "", true);
    EXPECT_EQ(grid.found_name(), ""); // LaunchBox's, matched by this very name
    for (int i = 0; i < count; ++i)
        step(Action::count, Direction::right);
    for (int i = 0; i < 20; ++i)
        step(Action::count, Direction::down);
    for (int i = 0; i < CoverGrid::kAcross; ++i)
        step(Action::count, Direction::right);
    EXPECT_EQ(grid.found_name(), "Quiet Bay: Deluxe");
}

TEST_F(LooksCoverGridTest, ACoverIsViewedBeforeItIsTaken)
{
    open(false);
    step(Action::count, Direction::right);
    EXPECT_EQ(step(Action::confirm), CoverGrid::Done::no);
    EXPECT_TRUE(grid.viewing());
    step(Action::count, Direction::right); // the next one, still large
    EXPECT_TRUE(grid.viewing());
    EXPECT_EQ(step(Action::back), CoverGrid::Done::no);
    EXPECT_FALSE(grid.viewing());
    EXPECT_EQ(grid.focused(), 2);
    step(Action::confirm);
    EXPECT_EQ(step(Action::confirm), CoverGrid::Done::taken);
    EXPECT_EQ(grid.file(), state_ + "/launchbox-pick/PPSA00012-2.png");
    step(Action::back);
    EXPECT_EQ(step(Action::back), CoverGrid::Done::back);
}

TEST_F(LooksCoverGridTest, TheAutomaticCoverIsOfferedOnlyOverAChosenOne)
{
    open(false);
    EXPECT_EQ(step(Action::west), CoverGrid::Done::no);
    open(true);
    EXPECT_EQ(step(Action::west), CoverGrid::Done::automatic);
}

TEST_F(LooksCoverGridTest, MarksTheCoverInUse)
{
    const std::string mine = state_ + "/mine.png";
    ASSERT_EQ(save::write_atomic(mine, "cover 104"), "");
    open(true, mine);
    settle();
    EXPECT_EQ(grid.in_use(), 4);
    ASSERT_EQ(save::write_atomic(mine, "cover 999"), "");
    open(true, mine);
    settle();
    EXPECT_EQ(grid.in_use(), -1);
}

} // namespace
} // namespace hui
