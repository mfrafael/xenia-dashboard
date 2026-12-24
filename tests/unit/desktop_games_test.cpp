// Xenia Dashboard - Tests for the games the window reads (host/desktop/games.hpp).
// Copyright (C) 2026 mfrafael
// SPDX-License-Identifier: GPL-3.0-or-later

#include "../../host/desktop/games.hpp"

#include "library/library.hpp"

#include "core/save_file.hpp"
#include "looks/launchbox.hpp"
#include "orion/playtime.hpp"
#include <gtest/gtest.h>

#include <cstdio>
#include <filesystem>
#include <fstream>
#include <string>

namespace hui
{
namespace
{

std::string file_with(const char *name, const char *text)
{
    const std::string path = ::testing::TempDir() + name;
    std::ofstream(path) << text;
    return path;
}

// What was played is kept, a line a session, for the games of both kinds.
TEST(DesktopGames, ASessionIsAddedToThePlayLog)
{
    const std::string data = ::testing::TempDir() + "play-log";
    save::ensure_directory(data);
    std::remove((data + "/play-log.txt").c_str());
    desktop::record_play(data, "58410954", 1'000, 1'600);
    desktop::record_play(data, "pc15263780413087755125", 2'000, 2'060);
    desktop::record_play(data, "58410954", 3'000, 3'300);
    desktop::record_play(data, "58410954", 5'000, 4'000); // the clock went back
    std::string text;
    ASSERT_TRUE(save::read_file(data + "/play-log.txt", &text, 4096));
    orion::PlayLog log = orion::read_play_log(text);
    EXPECT_EQ(log["58410954"].seconds, 900);
    EXPECT_EQ(log["58410954"].last, 3'300);
    EXPECT_EQ(log["58410954"].sessions, 2);
    EXPECT_EQ(log["pc15263780413087755125"].seconds, 60);
}

TEST(DesktopGames, AMissingOrBrokenListGivesNoGames)
{
    library::Library titles;
    EXPECT_FALSE(desktop::read_games("/nonexistent/games.tsv", titles));
    EXPECT_FALSE(desktop::read_games(file_with("broken.tsv", "garbage\n\t\t\n"), titles));
    EXPECT_TRUE(titles.titles.empty());
}

TEST(DesktopGames, ALineIsAGameAndItsKindSaysPc)
{
    library::Library titles;
    const std::string list = file_with("two.tsv", "4D53\tDisc Game\t\t/nowhere/a.iso\txbox\n"
                                                  "p1\tPort Game\t\t/nowhere/b.sh\tnative\n");
    ASSERT_TRUE(desktop::read_games(list, titles));
    ASSERT_EQ(titles.titles.size(), 2u);
    EXPECT_FALSE(titles.titles[0].pc);
    EXPECT_TRUE(titles.titles[1].pc);
    EXPECT_EQ(titles.titles[1].path, "/nowhere/b.sh");
}

TEST(DesktopGames, ALineCarriesEveryDiscOfAGame)
{
    library::Library titles;
    const std::string list =
        file_with("discs.tsv", "4D53\tLong Tale\t\t/r/one.iso\txenia\t/r/one.iso\x1f/r/two.iso\n");
    ASSERT_TRUE(desktop::read_games(list, titles));
    ASSERT_EQ(titles.titles[0].discs.size(), 2u);
    EXPECT_EQ(titles.titles[0].discs[1].label, "Disc 2");
    EXPECT_EQ(titles.titles[0].discs[1].path, "/r/two.iso");
}

// Removed, a game stays off the list: an added one and one the 1.x list brings.
TEST(DesktopGames, ARemovedGameStaysRemoved)
{
    const std::string data = ::testing::TempDir() + "xd2-forget";
    std::filesystem::create_directories(data);
    std::filesystem::remove(data + "/pc-removed.txt");
    std::ofstream(data + "/pc-games.txt") << "/nowhere/A.sh\n/nowhere/B.sh\n";
    desktop::forget_game(data, desktop::pc_title("/nowhere/A.sh"));
    std::string line;
    std::ifstream added(data + "/pc-games.txt");
    ASSERT_TRUE(std::getline(added, line));
    EXPECT_EQ(line, "/nowhere/B.sh");
    EXPECT_FALSE(std::getline(added, line));

    library::Library titles;
    const std::string list = file_with("three.tsv", "p1\tPort\t\t/nowhere/c.sh\tnative\n"
                                                    "p2\tOther\t\t/nowhere/d.sh\tnative\n");
    ASSERT_TRUE(desktop::read_games(list, titles));
    desktop::forget_game(data, titles.titles[0]);
    desktop::drop_removed(data, titles);
    ASSERT_EQ(titles.titles.size(), 1u);
    EXPECT_EQ(titles.titles[0].id, "p2");
}

// Read again after the folders changed: the old list is replaced, what the
// player added or removed stays so.
TEST(DesktopGames, LoadingAgainReplacesTheList)
{
    const std::string data = ::testing::TempDir() + "xd2-reload";
    std::filesystem::create_directories(data);
    std::filesystem::remove(data + "/pc-removed.txt");
    std::ofstream(data + "/pc-games.txt") << "/nowhere/Added.sh\n";
    library::Library titles;
    desktop::load_titles(file_with("one.tsv", "a\tOld\t\t/nowhere/a.iso\txenia\n"), data, titles);
    desktop::load_titles(file_with("new.tsv", "b\tNew\t\t/nowhere/b.iso\txenia\n"), data, titles);
    ASSERT_EQ(titles.titles.size(), 2u);
    EXPECT_EQ(titles.titles[0].name, "New");
    EXPECT_EQ(titles.titles[1].name, "Added");
}

TEST(DesktopGames, AnAddedFileIsAPcGameNamedAfterIt)
{
    const std::string file = file_with("My Port.sh", "true\n");
    const library::Title title = desktop::pc_title(file);
    EXPECT_EQ(title.name, "My Port");
    EXPECT_TRUE(title.pc);
    EXPECT_EQ(title.id.rfind("pc", 0), 0u);
    EXPECT_EQ(desktop::why_cannot_start(title), "");
}

TEST(DesktopGames, AFileThatIsGoneSaysSo)
{
    library::Title title;
    title.name = "Gone";
    title.path = "/nonexistent/gone.exe";
    EXPECT_NE(desktop::why_cannot_start(title).find("Gone"), std::string::npos);
}

// A game that fails at once is reported; one that was played is not.
TEST(DesktopGames, OnlyAnEarlyFailureIsReported)
{
    EXPECT_NE(desktop::failure_notice("Port", 1, 2.0f), "");
    EXPECT_EQ(desktop::failure_notice("Port", 0, 2.0f), "");
    EXPECT_EQ(desktop::failure_notice("Port", 1, 600.0f), "");
}

TEST(DesktopGames, APictureFromAFileBecomesTheGamesOwn)
{
    const std::string state = ::testing::TempDir() + "own-file";
    save::ensure_directory(state);
    save::ensure_directory(state + "/custom-art");
    ASSERT_EQ(save::write_atomic(state + "/custom-art/58410954.jpg", "old"), "");
    library::Image image;
    image.width = 4;
    image.height = 6;
    image.rgba.assign(4 * 6 * 4, 0x80);
    const std::string file = state + "/shot.png";
    ASSERT_EQ(save::write_atomic(file, looks::launchbox::encode_png(image)), "");

    EXPECT_EQ(desktop::use_picture(state, "58410954", file), "");
    std::string bytes;
    EXPECT_TRUE(save::read_file(state + "/custom-art/58410954.png", &bytes, 1u << 20));
    EXPECT_FALSE(save::read_file(state + "/custom-art/58410954.jpg", &bytes, 64));

    // Not a picture: said, and the one there stays.
    ASSERT_EQ(save::write_atomic(file, "not a picture"), "");
    EXPECT_NE(desktop::use_picture(state, "58410954", file), "");
    EXPECT_TRUE(save::read_file(state + "/custom-art/58410954.png", &bytes, 1u << 20));
}

TEST(DesktopGames, APcGameIsNamedAfterItsFileMadeReadable)
{
    EXPECT_EQ(desktop::pc_title("/games/SuperKart_Deluxe-v2.exe").name, "Super Kart Deluxe v2");
    EXPECT_EQ(desktop::pc_title("/games/tin.orchard.AppImage").name, "tin orchard");
    EXPECT_EQ(desktop::pc_title("/games/___.sh").name, "___");
}

} // namespace
} // namespace hui
