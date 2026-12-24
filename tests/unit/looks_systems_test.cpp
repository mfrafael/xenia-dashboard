// Dashboard looks - Tests for the Retro channel's systems (looks/systems.hpp).
// Copyright (C) 2026 mfrafael
// SPDX-License-Identifier: GPL-3.0-or-later

#include "concept_fixture.hpp"

#include "looks/content.hpp"
#include "looks/systems.hpp"

#include <gtest/gtest.h>

#include <string>
#include <vector>

namespace hui
{
namespace
{

class LooksSystemsTest : public testing::ConceptFixture
{
  protected:
    void add(const char *id, const char *name, const char *system)
    {
        library::Title title;
        title.id = id;
        title.name = name;
        title.system = system;
        title.category = library::Category::game;
        library_.titles.push_back(title);
    }

    void SetUp() override
    {
        add("rom-000000000001", "Soulcalibur", "Sega - Dreamcast");
        add("rom-000000000002", "Tetris", "Nintendo - Game Boy");
        add("rom-000000000003", "Pokemon Gold", "Nintendo - Game Boy Color");
        add("rom-000000000004", "Crash", "Sony - PlayStation");
    }

    looks::Section retro()
    {
        for (looks::Section &section : looks::sections(context_))
        {
            if (section.kind == looks::Kind::retro)
                return section;
        }
        return {};
    }

    static std::vector<std::string> names(const looks::Section &section)
    {
        std::vector<std::string> found;
        for (const looks::Entry &entry : section.entries)
            found.push_back(entry.title);
        return found;
    }

    app::Feedback feedback;
};

// Blades shows the maker above and the console on the card; the other looks
// the two together.
TEST(SystemNames, MakerAndConsoleApart)
{
    struct Case
    {
        const char *system, *maker, *console, *full;
    };
    for (const Case &c : {
             Case{"Nintendo - GameCube", "Nintendo", "GameCube", "Nintendo GameCube"},
             Case{"Nintendo - Nintendo DS", "Nintendo", "Nintendo DS", "Nintendo DS"},
             Case{"Sony - PlayStation 2", "Sony", "PlayStation 2", "Sony PlayStation 2"},
             Case{"Sega - Mega Drive - Genesis", "Sega", "Mega Drive / Genesis",
                  "Sega Mega Drive / Genesis"},
             Case{"MAME", "Arcade", "MAME", "Arcade MAME"},
             Case{"FBNeo - Arcade Games", "Arcade", "FBNeo", "Arcade FBNeo"},
             Case{"The 3DO Company - 3DO", "3DO", "3DO", "3DO"},
             Case{"Homebrew", "", "Homebrew", "Homebrew"},
             Case{"", "", "Console", "Console"},
         })
    {
        EXPECT_EQ(looks::system_maker(c.system), c.maker) << c.system;
        EXPECT_EQ(looks::system_console(c.system), c.console) << c.system;
        EXPECT_EQ(looks::system_label(c.system), c.full) << c.system;
    }
}

TEST_F(LooksSystemsTest, L2AndR2DoNothingElsewhere)
{
    looks::SystemSwitch systems;
    InputFrame r2;
    r2.pressed = action_bit(Action::page_next);
    looks::Section games;
    games.kind = looks::Kind::games;
    EXPECT_FALSE(systems.update(context_, r2, &games, 0.016f, feedback));
    EXPECT_FALSE(systems.update(context_, r2, nullptr, 0.016f, feedback));
    EXPECT_TRUE(context_.retro_system.empty());
}

} // namespace
} // namespace hui
