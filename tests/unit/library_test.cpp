// Dashboard - Tests: favourites, ids, the player's names and pictures.
// Copyright (C) 2026 BlackBearReloaded
// Copyright (C) 2026 mfrafael
// SPDX-License-Identifier: GPL-3.0-or-later

#include "core/save_file.hpp"
#include "library/favourites.hpp"
#include "library/library.hpp"

#include <gtest/gtest.h>

#include <cstdio>
#include <string>
#include <vector>

namespace hui
{
namespace
{

TEST(Library, FavouritesRoundTripAndIgnoreJunk)
{
    const std::string dir = ::testing::TempDir() + "orion-favourites";
    ASSERT_TRUE(save::ensure_directory(dir));
    std::remove((dir + "/favourites.json").c_str());
    EXPECT_TRUE(library::load_favourites(dir).empty());

    ASSERT_TRUE(library::save_favourites(dir, {"PPSA90101", "CUSA90106", "not an id"}));
    EXPECT_EQ(library::load_favourites(dir), (std::vector<std::string>{"PPSA90101", "CUSA90106"}));

    // A hand-edited file: duplicates, other keys and wrong types are ignored.
    ASSERT_TRUE(
        save::write_atomic(dir + "/favourites.json",
                           R"({"note": 1, "favourites": ["PPSA90101", 7, "PPSA90101", "x"]})")
            .empty());
    EXPECT_EQ(library::load_favourites(dir), (std::vector<std::string>{"PPSA90101"}));

    ASSERT_TRUE(save::write_atomic(dir + "/favourites.json", "{broken").empty());
    EXPECT_TRUE(library::load_favourites(dir).empty());
    EXPECT_FALSE(library::save_favourites("", {"PPSA90101"}));
}

TEST(Library, RecognisesTitleIds)
{
    EXPECT_TRUE(library::is_title_id("PPSA01234"));
    EXPECT_TRUE(library::is_title_id("CUSA99999"));
    EXPECT_FALSE(library::is_title_id("PPSA0123"));
    EXPECT_FALSE(library::is_title_id("PPSA012345"));
    EXPECT_FALSE(library::is_title_id("ppsa01234"));
    EXPECT_FALSE(library::is_title_id("PPS101234"));
}

// The player's names for titles: applied over the names they came with, and
// an empty one gives the title its own back.
TEST(Library, AppliesThePlayersNamesForTitles)
{
    library::Library shelf;
    shelf.titles.resize(2);
    shelf.titles[0].id = "PPSA90180";
    shelf.titles[0].name = "Quiet Bay";
    shelf.titles[1].id = "rom-0000000000aa";
    shelf.titles[1].name = "Moon Garden";
    EXPECT_EQ(library::apply_names(shelf, {{"PPSA90180", "Bay"}, {"CUSA00000", "Nobody"}}), 1);
    EXPECT_EQ(shelf.titles[0].name, "Bay");
    EXPECT_EQ(shelf.titles[0].own_name, "Quiet Bay");
    EXPECT_EQ(library::apply_names(shelf, {{"PPSA90180", "Bay"}}), 0); // already so
    EXPECT_EQ(library::apply_names(shelf, {{"PPSA90180", ""}}), 1);
    EXPECT_EQ(shelf.titles[0].name, "Quiet Bay");
    EXPECT_EQ(shelf.titles[1].name, "Moon Garden");
}

TEST(Library, ShowsThePlayersOwnPictures)
{
    const std::string folder = ::testing::TempDir() + "orion-custom-art";
    std::remove((folder + "/PPSA90180.png").c_str());
    std::remove((folder + "/Moon Garden!.JPG").c_str());
    ASSERT_TRUE(save::ensure_directory(folder));
    ASSERT_TRUE(save::write_atomic(folder + "/PPSA90180.png", "png").empty());
    ASSERT_TRUE(save::write_atomic(folder + "/Moon Garden!.JPG", "jpg").empty()); // folded
    ASSERT_TRUE(save::write_atomic(folder + "/notes.txt", "not a picture").empty());

    library::Library shelf;
    shelf.titles.resize(3);
    shelf.titles[0].id = "PPSA90180";
    shelf.titles[0].name = "Quiet Bay";
    shelf.titles[0].icon = "/data/homebrew/PPSA90180/sce_sys/icon0.png";
    shelf.titles[1].id = "rom-0000000000aa";
    shelf.titles[1].name = "moon garden";
    shelf.titles[2].id = "PPSA90181";
    shelf.titles[2].name = "Paper Kites";
    shelf.titles[2].icon = "kites.png";

    const std::vector<std::string> changed = library::apply_custom_art(shelf, folder);
    EXPECT_EQ(changed, (std::vector<std::string>{"PPSA90180", "rom-0000000000aa"}));
    EXPECT_EQ(shelf.titles[0].icon, folder + "/PPSA90180.png");
    EXPECT_EQ(shelf.titles[0].own_icon, "/data/homebrew/PPSA90180/sce_sys/icon0.png");
    EXPECT_EQ(shelf.titles[1].icon, folder + "/Moon Garden!.JPG");
    EXPECT_EQ(shelf.titles[2].icon, "kites.png");
    EXPECT_TRUE(library::apply_custom_art(shelf, folder).empty()); // nothing new

    // Its file gone, a title has its own picture back, or none if it had none.
    std::remove((folder + "/PPSA90180.png").c_str());
    std::remove((folder + "/Moon Garden!.JPG").c_str());
    EXPECT_EQ(library::apply_custom_art(shelf, folder).size(), 2u);
    EXPECT_EQ(shelf.titles[0].icon, "/data/homebrew/PPSA90180/sce_sys/icon0.png");
    EXPECT_TRUE(shelf.titles[0].own_icon.empty());
    EXPECT_EQ(shelf.titles[1].icon, "");
}

} // namespace
} // namespace hui
