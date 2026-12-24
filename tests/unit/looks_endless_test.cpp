// Dashboard looks - Tests for endless scrolling (looks/endless.hpp), in every look.
// Copyright (C) 2026 mfrafael
// SPDX-License-Identifier: GPL-3.0-or-later

#include "concept_fixture.hpp"

#include "concepts/concepts.hpp"
#include "looks/blades.hpp"
#include "looks/content.hpp"
#include "looks/endless.hpp"

#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <set>
#include <string>
#include <utility>
#include <vector>

namespace hui
{
namespace
{

namespace endless = looks::endless;

TEST(Endless, AStepPastAnEndGoesToTheOther)
{
    EXPECT_EQ(endless::step(4, 1, 5, true), 0);
    EXPECT_EQ(endless::step(0, -1, 5, true), 4);
    EXPECT_EQ(endless::step(2, 1, 5, true), 3);
    EXPECT_EQ(endless::step(4, 1, 5, false), 4);
    EXPECT_EQ(endless::step(0, -1, 5, false), 0);
    EXPECT_EQ(endless::step(0, 1, 1, true), 0);
    EXPECT_EQ(endless::step(0, 1, 0, true), 0);
}

// Whatever the focus and the count, each title has a place of its own, the
// next one is at the right and (from three on) the one before at the left.
TEST(Endless, EveryTitleIsOnTheRoundOnce)
{
    for (int count = 1; count <= 20; ++count)
    {
        for (int focus = 0; focus < count; ++focus)
        {
            std::set<int> places;
            for (int i = 0; i < count; ++i)
                places.insert(endless::offset(i, focus, count, 5, true));
            EXPECT_EQ(static_cast<int>(places.size()), count);
            EXPECT_EQ(*places.rbegin() - *places.begin(), count - 1);
            EXPECT_EQ(endless::offset(focus, focus, count, 5, true), 0);
            if (count > 1)
                EXPECT_EQ(endless::offset((focus + 1) % count, focus, count, 5, true), 1);
            if (count > 2)
                EXPECT_EQ(endless::offset((focus + count - 1) % count, focus, count, 5, true), -1);
        }
    }
    EXPECT_EQ(endless::offset(7, 2, 9, 5, false), 5);
}

TEST(Endless, TheBladesPageHasNoEnds)
{
    using looks::blades::first_shown;
    EXPECT_EQ(first_shown(0, 20, true), -3);
    EXPECT_EQ(first_shown(19, 20, true), 16);
    EXPECT_EQ(first_shown(7, 8, true), 0); // all on the page: nothing to go round
}

class EndlessLooksTest : public testing::ConceptFixture
{
  protected:
    void add_games(int count)
    {
        for (int i = 0; i < count; ++i)
        {
            library::Title title;
            title.id = "PPSA0" + std::to_string(1000 + i);
            title.name = "Game " + std::to_string(1000 + i);
            title.icon = "/art/game.png";
            library_.titles.push_back(title);
        }
    }

    // A look on the first game of its list, and the ways along it.
    struct Ways
    {
        Direction on, back;
        int stride;
    };
    Ways start(app::Concept &look)
    {
        look.enter();
        send(look, idle(), 3.0f);
        const std::string id = look.info().id;
        if (id != "blades")
            return {Direction::right, Direction::left, id == "metro" ? 2 : 1};
        // To the blade with the games, down to its library, and in.
        for (int i = 0; i < 6 && context_.place_kind != static_cast<int>(looks::Kind::games); ++i)
            send(look, nav(Direction::right), 2.0f);
        for (int i = 0; i < 12; ++i)
            send(look, nav(Direction::down), 0.3f);
        send(look, press(Action::confirm), 2.0f);
        // It opens on the blade's own title: up to the list's first.
        const bool endless = std::exchange(settings_.endless, false);
        for (int i = 0; i < 12; ++i)
            send(look, nav(Direction::up), 0.1f);
        settings_.endless = endless;
        return {Direction::down, Direction::up, 1};
    }
    std::string place() const
    {
        return context_.place_title;
    }
};

TEST_F(EndlessLooksTest, TheLastGameLeadsToTheFirstAndBack)
{
    add_games(60);
    settings_.endless = true;
    for (app::ConceptFactory factory : app::concept_registry())
    {
        context_.place_kind = -1;
        context_.place_title.clear();
        const std::unique_ptr<app::Concept> look = factory(context_);
        SCOPED_TRACE(look->info().id);
        const Ways ways = start(*look);
        const std::string first = place();
        ASSERT_FALSE(first.empty());
        send(*look, nav(ways.back), 0.5f);
        const std::string last = place();
        EXPECT_NE(last, first);
        expect_drawable(*look);
        send(*look, nav(ways.on), 0.5f);
        EXPECT_EQ(place(), first);
        // All the way round, three times, held.
        std::set<std::string> seen;
        for (int i = 0; i < 3 * 60 / ways.stride; ++i)
        {
            InputFrame held = nav(ways.on);
            held.nav_repeat = true;
            send(*look, held, 0.05f);
            expect_drawable(*look);
            seen.insert(place());
        }
        EXPECT_EQ(place(), first);
        EXPECT_EQ(static_cast<int>(seen.size()), 60 / ways.stride);
        EXPECT_EQ(seen.count(last), 1u);
    }
}

TEST_F(EndlessLooksTest, WithoutItTheListsKeepTheirEnds)
{
    add_games(12);
    for (app::ConceptFactory factory : app::concept_registry())
    {
        context_.place_kind = -1;
        context_.place_title.clear();
        const std::unique_ptr<app::Concept> look = factory(context_);
        SCOPED_TRACE(look->info().id);
        const Ways ways = start(*look);
        const std::string first = place();
        InputFrame held = nav(ways.back);
        held.nav_repeat = true; // Metro: a press would go to another channel
        send(*look, held, 0.5f);
        EXPECT_EQ(place(), first);
    }
}

// Home and End: the first and the last, also where the list has no ends.
TEST_F(EndlessLooksTest, HomeAndEndGoToTheFirstAndTheLastGame)
{
    add_games(30);
    for (const bool round : {false, true})
    {
        settings_.endless = round;
        for (app::ConceptFactory factory : app::concept_registry())
        {
            context_.place_kind = -1;
            context_.place_title.clear();
            const std::unique_ptr<app::Concept> look = factory(context_);
            SCOPED_TRACE(std::string(look->info().id) + (round ? " round" : ""));
            const Ways ways = start(*look);
            const std::string first = place();
            InputFrame home, end;
            home.ends = -1;
            end.ends = 1;
            send(*look, end, 0.5f);
            EXPECT_EQ(place(), "PPSA01029");
            expect_drawable(*look);
            send(*look, end, 0.5f);
            EXPECT_EQ(place(), "PPSA01029");
            send(*look, home, 0.5f);
            EXPECT_EQ(place(), first);
            send(*look, nav(ways.on), 0.5f);
            send(*look, home, 0.5f);
            EXPECT_EQ(place(), first);
        }
    }
}

// A few games, fewer than the screen holds: round all the same, none lost.
TEST_F(EndlessLooksTest, AFewGamesGoRoundToo)
{
    settings_.endless = true;
    for (int count = 1; count <= 9; ++count)
    {
        library_.titles.clear();
        add_games(count);
        for (app::ConceptFactory factory : app::concept_registry())
        {
            context_.place_kind = -1;
            context_.place_title.clear();
            const std::unique_ptr<app::Concept> look = factory(context_);
            SCOPED_TRACE(std::string(look->info().id) + " " + std::to_string(count));
            if (std::string(look->info().id) == "metro" && count <= 2)
                continue; // one column: sideways is the next channel
            const Ways ways = start(*look);
            const std::string first = place();
            const int steps = (count + ways.stride - 1) / ways.stride;
            for (int i = 0; i < steps; ++i)
            {
                send(*look, nav(ways.on), 0.1f);
                expect_drawable(*look);
            }
            EXPECT_EQ(place(), first);
        }
    }
}

// Metro's last columns are drawn beside the first, and the screen stays full
// all the way round, with no tile over another.
TEST_F(EndlessLooksTest, MetrosGridHasNoSeam)
{
    add_games(61); // the last column has one tile
    settings_.endless = true;
    const std::unique_ptr<app::Concept> metro = concepts::make_metro(context_);
    metro->enter();
    send(*metro, idle(), 1.0f);
    for (int i = 0; i < 70; ++i)
    {
        app::Frame frame;
        metro->draw(frame);
        std::vector<float> top; // the tiles of the first row, from the left
        for (const gfx::Instance &shape : frame.scene.instances())
        {
            if (std::abs(shape.rect[3] - 0.2083f * 1080.0f) < 0.5f &&
                std::abs(shape.rect[1] - 0.308f * 1080.0f) < 0.5f)
                top.push_back(shape.rect[0]);
        }
        std::sort(top.begin(), top.end());
        ASSERT_GE(top.size(), 8u) << i;
        EXPECT_LE(top.front(), 5.0f) << i;
        const float step = top[1] - top[0];
        EXPECT_GE(top.back() + step, 1915.0f) << i;
        for (std::size_t t = 1; t < top.size(); ++t)
            EXPECT_NEAR(top[t] - top[t - 1], step, 0.5f) << i;
        send(*metro, nav(i < 35 ? Direction::right : Direction::left), 1.0f);
    }
}

// The pictures of the titles past the end are asked for too.
TEST_F(EndlessLooksTest, SharpPicturesGoRound)
{
    add_games(20);
    const std::vector<looks::Section> all = looks::sections(context_);
    looks::want_sharp(context_, all[0], -2, 3, 0, {}, true);
    ASSERT_EQ(context_.sharp_icons.size(), 5u);
    const auto asked = [&](int at)
    {
        const std::string &id = library_
                                    .titles[static_cast<std::size_t>(
                                        all[0].entries[static_cast<std::size_t>(at)].title_at)]
                                    .id;
        return std::count(context_.sharp_icons.begin(), context_.sharp_icons.end(), id);
    };
    for (const int at : {18, 19, 0, 1, 2})
        EXPECT_EQ(asked(at), 1) << at;
    looks::want_sharp(context_, all[0], -30, 30, 0, {}, true);
    EXPECT_EQ(context_.sharp_icons.size(), 20u);
}

} // namespace
} // namespace hui
