// Dashboard looks - Tests for the order the looks show titles in (looks/order.hpp).
// Copyright (C) 2026 mfrafael
// SPDX-License-Identifier: GPL-3.0-or-later

#include "concept_fixture.hpp"

#include "core/save_file.hpp"
#include "looks/content.hpp"
#include "looks/order.hpp"
#include "orion/drives.hpp"
#include "orion/playtime.hpp"

#include <gtest/gtest.h>

#include <cstdio>
#include <string>
#include <vector>

namespace hui
{
namespace
{

class LooksOrderTest : public testing::ConceptFixture
{
  protected:
    library::Title &add(const char *id, const char *name)
    {
        library::Title title;
        title.id = id;
        title.name = name;
        library_.titles.push_back(title);
        return library_.titles.back();
    }

    std::vector<std::string> games(looks::Order order)
    {
        settings_.title_order = static_cast<int>(order);
        std::vector<std::string> names;
        const std::vector<looks::Section> all = looks::sections(context_);
        for (const looks::Entry &entry : all[0].entries)
            names.push_back(entry.title);
        return names;
    }

    void SetUp() override
    {
        library::Title &b = add("PPSA00002", "Beta");
        b.added = 300;
        b.bytes = 10;
        b.last_played = 0;
        b.platform = library::Platform::ps4;
        library::Title &a = add("PPSA00001", "alpha");
        a.added = 100;
        a.bytes = 30;
        a.last_played = 50;
        a.platform = library::Platform::ps5;
        library::Title &c = add("PPSA00003", "Gamma");
        c.added = 200;
        c.bytes = 0; // unknown
        c.last_played = 90;
        c.platform = library::Platform::ps5;
    }
};

using Names = std::vector<std::string>;

TEST_F(LooksOrderTest, TheSystemsPlayTimeIsPutOnTheTitles)
{
    library_.state_dir = ::testing::TempDir() + "looks-order-facts";
    ASSERT_TRUE(save::ensure_directory(library_.state_dir));
    const std::string file = library_.state_dir + "/system-playtime.txt";
    ASSERT_EQ(save::write_atomic(file, "PPSA00001\t5400\t2026-10-12T13:44:10\n"), "");
    looks::apply_system_facts(library_);
    EXPECT_EQ(library_.titles[1].played_seconds, 5400);
    EXPECT_GT(library_.titles[1].last_played, 0);
    EXPECT_EQ(library_.titles[0].played_seconds, 0);
    std::remove(file.c_str());
}

// A game on a network drive is not a file here: the drive's list says how big
// it is, all its discs together, however often the facts are put on.
TEST_F(LooksOrderTest, AGameOnANetworkDriveHasTheSizeItsDriveSays)
{
    library::Title &game = add("rom", "Tin Orchard");
    game.system = "Sony - PlayStation";
    game.path = "/nowhere/Tin Orchard (Disc 1).chd";
    game.remote = "smb://s1/psx/Tin Orchard (Disc 1).chd";
    game.remote_bytes = 500;
    game.discs.resize(2);
    game.discs[1].path = "/nowhere/Tin Orchard (Disc 2).chd";
    game.discs[1].remote_bytes = 300;
    looks::apply_system_facts(library_);
    looks::apply_system_facts(library_);
    EXPECT_EQ(library_.titles.back().bytes, 800u);
}

TEST_F(LooksOrderTest, ByNameIgnoresCase)
{
    EXPECT_EQ(games(looks::Order::name), (Names{"alpha", "Beta", "Gamma"}));
    EXPECT_EQ(games(looks::Order::name_reversed), (Names{"Gamma", "Beta", "alpha"}));
}

TEST_F(LooksOrderTest, ByNameLeavesTheOut)
{
    add("PPSA00004", "The Delta");
    add("PPSA00005", "Theme Park");
    EXPECT_EQ(games(looks::Order::name),
              (Names{"alpha", "Beta", "The Delta", "Gamma", "Theme Park"}));
}

TEST_F(LooksOrderTest, ByTheFactsTheSystemKeeps)
{
    EXPECT_EQ(games(looks::Order::installed), (Names{"Beta", "Gamma", "alpha"}));
    EXPECT_EQ(games(looks::Order::played), (Names{"Gamma", "alpha", "Beta"}));
    EXPECT_EQ(games(looks::Order::largest), (Names{"alpha", "Beta", "Gamma"}));
}

TEST_F(LooksOrderTest, MostPlayedPutsTheLongestPlayedFirst)
{
    for (library::Title &title : library_.titles)
        title.played_seconds = title.name == "Gamma" ? 900 : title.name == "Beta" ? 60 : 0;
    EXPECT_EQ(games(looks::Order::most), (Names{"Gamma", "Beta", "alpha"}));
}

TEST_F(LooksOrderTest, AnOrderSaysWhyATitleIsWhereItIs)
{
    using looks::Order;
    library::Title title;
    const std::int64_t now = 1'797'600'000; // 2026-12-18, 13:20 UTC
    EXPECT_EQ(looks::order_reason(Order::played, title, now), "Never played");
    EXPECT_EQ(looks::order_reason(Order::most, title, now), "Never played");
    EXPECT_EQ(looks::order_reason(Order::installed, title, now), ""); // not known
    EXPECT_EQ(looks::order_reason(Order::largest, title, now), "");
    title.added = now - 4 * 86'400;
    title.last_played = now - 86'400;
    title.played_seconds = 9'000;
    title.bytes = 45'000'000'000;
    EXPECT_EQ(looks::order_reason(Order::installed, title, now), "Installed Dec 14, 2026");
    EXPECT_EQ(looks::order_reason(Order::played, title, now), "Last played yesterday");
    EXPECT_EQ(looks::order_reason(Order::most, title, now),
              "Played " + orion::play_time_text(9'000));
    EXPECT_EQ(looks::order_reason(Order::largest, title, now), orion::format_bytes(45'000'000'000));
    for (const Order order : {Order::name, Order::name_reversed, Order::system})
        EXPECT_EQ(looks::order_reason(order, title, now), "");
}

TEST_F(LooksOrderTest, BySystemPutsPs5FirstAndKeepsTiesByName)
{
    EXPECT_EQ(games(looks::Order::system), (Names{"alpha", "Gamma", "Beta"}));
}

TEST_F(LooksOrderTest, AnOrderOutOfRangeReadsAsByName)
{
    EXPECT_EQ(looks::order_of(99), looks::Order::name);
    EXPECT_EQ(looks::order_of(-1), looks::Order::name);
}

TEST_F(LooksOrderTest, R3StepsThroughTheOrdersAndSavesTheChoice)
{
    looks::OrderSwitch order;
    app::Feedback feedback;
    InputFrame input;
    input.pressed = action_bit(Action::r3);
    for (int step = 1; step <= static_cast<int>(looks::Order::count); ++step)
    {
        context_.settings_changed = false;
        EXPECT_TRUE(order.update(context_, input, 1.0f / 60.0f, feedback));
        EXPECT_EQ(settings_.title_order, step % static_cast<int>(looks::Order::count));
        EXPECT_TRUE(context_.settings_changed);
    }
    InputFrame idle;
    EXPECT_FALSE(order.update(context_, idle, 1.0f / 60.0f, feedback));
}

} // namespace
} // namespace hui
