// Dashboard - Tests for the names of game systems.
// Copyright (C) 2026 mfrafael
// SPDX-License-Identifier: GPL-3.0-or-later

#include "library/system_names.hpp"

#include <gtest/gtest.h>

using namespace hui;

TEST(SystemNames, ShortNamesForTheTabs)
{
    EXPECT_EQ(library::short_system_name("Nintendo - Game Boy Advance"), "GBA");
    EXPECT_EQ(library::short_system_name("Sony - PlayStation 2"), "PS2");
    EXPECT_EQ(library::short_system_name("ScummVM"), "ScummVM");
    EXPECT_EQ(library::short_system_name("Maker - Unknown"), "Unknown");
}

TEST(SystemNames, GameBoyGamesShowOnTheColorsShelf)
{
    EXPECT_EQ(library::shelf_system("Nintendo - Game Boy"), "Nintendo - Game Boy Color");
    EXPECT_EQ(library::shelf_system("Nintendo - Game Boy Advance"), "Nintendo - Game Boy Advance");
    EXPECT_EQ(library::shelf_of("Nintendo - Game Boy"), "Nintendo - Game Boy Color");
}
