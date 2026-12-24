// Xenia Dashboard - Every dashboard can add a game, move PC games and be changed.
// Copyright (C) 2026 mfrafael
// SPDX-License-Identifier: GPL-3.0-or-later

#include "concept_fixture.hpp"

#include "concepts/concepts.hpp"
#include "looks/blades.hpp"
#include "looks/content.hpp"

#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <cstdint>
#include <memory>
#include <string>

namespace hui
{
namespace
{

class DesktopLooksTest : public testing::ConceptFixture
{
  protected:
    void SetUp() override
    {
    }
    void TearDown() override
    {
        looks::blades::set_slots(false);
    }
    // Presses at random (always the same way) until the look asks for `wanted`.
    bool reaches(app::Concept &design, app::HostRequest::Kind wanted)
    {
        design.enter();
        std::uint32_t seed = 12345;
        for (int i = 0; i < 4000; ++i)
        {
            seed = seed * 1103515245u + 12345u;
            const std::uint32_t pick = (seed >> 16) % 9;
            InputFrame input;
            if (pick < 4)
                input = nav(static_cast<Direction>(static_cast<int>(Direction::up) + pick));
            else
                input.pressed = action_bit(pick == 6   ? Action::back
                                           : pick == 7 ? Action::l3
                                           : pick == 8 ? Action::menu
                                                       : Action::confirm);
            send(design, input, 0.3f);
            if (context_.request.kind == wanted)
                return true;
            context_.request = {};
        }
        return false;
    }
    void every_look(app::HostRequest::Kind wanted)
    {
        for (const auto make : {concepts::make_blades, concepts::make_nxe, concepts::make_kinect,
                                concepts::make_metro})
        {
            context_.request = {};
            const auto design = make(context_);
            EXPECT_TRUE(reaches(*design, wanted)) << design->info().name;
        }
    }
};

// The window lists the games again each time the tabs are joined or split,
// wherever the player is standing; the sanitizers watch.
TEST_F(DesktopLooksTest, JoiningAndSplittingAnywhereIsSafe)
{
    for (int i = 0; i < 12; ++i)
    {
        library::Title title;
        title.id = "t" + std::to_string(i);
        title.name = "Game " + std::to_string(i);
        title.pc = i % 3 == 0;
        library_.titles.push_back(title);
    }
    for (const auto make :
         {concepts::make_blades, concepts::make_nxe, concepts::make_kinect, concepts::make_metro})
    {
        const auto design = make(context_);
        design->enter();
        std::uint32_t seed = 777;
        for (int i = 0; i < 1500; ++i)
        {
            seed = seed * 1103515245u + 12345u;
            const std::uint32_t pick = (seed >> 16) % 11;
            InputFrame input;
            if (pick < 4)
                input = nav(static_cast<Direction>(static_cast<int>(Direction::up) + pick));
            else if (pick < 10)
                input.pressed = action_bit(std::array{Action::confirm, Action::back,
                                                      Action::page_next, Action::jump_next,
                                                      Action::jump_prev, Action::menu}[pick - 4]);
            else
            {
                context_.settings.pc_together = !context_.settings.pc_together;
                ++library_.generation;
            }
            send(*design, input, 0.2f);
            context_.request = {};
        }
    }
}

TEST_F(DesktopLooksTest, EveryDashboardCanAddAGame)
{
    // A PC game there already: the legend's button adds another.
    library::Title title;
    title.id = "pc1";
    title.name = "Port Game";
    title.pc = true;
    library_.titles.push_back(title);
    every_look(app::HostRequest::add_game);
}

TEST_F(DesktopLooksTest, EveryDashboardCanMovePcGames)
{
    every_look(app::HostRequest::toggle_pc);
}

TEST_F(DesktopLooksTest, EveryDashboardCanRemoveAGame)
{
    library::Title title;
    title.id = "pc1";
    title.name = "Port Game";
    title.pc = true;
    library_.state_dir = ::testing::TempDir() + "xd2-remove-looks";
    // Walked by hand: to the game, its More, down to the row, twice.
    for (const auto make :
         {concepts::make_blades, concepts::make_nxe, concepts::make_kinect, concepts::make_metro})
    {
        bool removed = false;
        library_.titles = {title};
        for (int way = 0; way < 25 && !removed; ++way)
        {
            // Tiles and tabs are walked sideways, lists downwards.
            for (int at = 0; at < 4 * 14 && !removed; ++at)
            {
                const int across = at / 14, downs = at % 14;
                context_.request = {};
                context_.place_kind = -1;
                const auto design = make(context_);
                design->enter();
                for (int i = 0; i < way / 5; ++i)
                    send(*design, nav(Direction::right));
                for (int i = 0; i < way % 5; ++i)
                    send(*design, nav(Direction::down));
                send(*design, press(Action::menu));
                for (int i = 0; i < across; ++i)
                    send(*design, nav(Direction::right), 0.1f);
                for (int i = 0; i < downs; ++i)
                    send(*design, nav(Direction::down), 0.1f);
                send(*design, press(Action::confirm), 0.1f);
                send(*design, press(Action::confirm), 0.1f);
                removed = context_.request.kind == app::HostRequest::remove_game;
                if (removed)
                {
                    // As the window does it; the sanitizers watch the rest.
                    library_.titles.clear();
                    ++library_.generation;
                    send(*design, idle());
                    expect_drawable(*design);
                }
            }
        }
        EXPECT_TRUE(removed) << make(context_)->info().name;
    }
}

// A tile that is not a title still has a picture on it, the games'.
TEST_F(DesktopLooksTest, RowsThatAskSomethingHaveTheGamesIcon)
{
    for (const looks::Section &section : looks::sections(context_))
    {
        for (const looks::Entry &entry : section.entries)
        {
            if (entry.action != looks::EntryAction::none)
                EXPECT_EQ(looks::art_role(entry), looks::Role::add_game) << entry.title;
            else
                EXPECT_EQ(looks::art_role(entry), entry.role) << entry.title;
        }
    }
}

TEST_F(DesktopLooksTest, SettingsOffersTheDashboard)
{
    const auto all = looks::sections(context_);
    const auto &settings = all.back().entries;
    EXPECT_TRUE(std::any_of(settings.begin(), settings.end(), [](const looks::Entry &one)
                            { return one.role == looks::Role::dashboard; }));
}

} // namespace
} // namespace hui
