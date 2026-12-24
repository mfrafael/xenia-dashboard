// Dashboard looks - Tests for Choose picture over every source (looks/picture_picker.hpp).
// Copyright (C) 2026 mfrafael
// SPDX-License-Identifier: GPL-3.0-or-later

#include "core/save_file.hpp"
#include "library/icon.hpp"
#include "looks/launchbox.hpp"
#include "looks/picture_picker.hpp"

#include <gtest/gtest.h>

#include <unistd.h>

#include <atomic>
#include <chrono>
#include <condition_variable>
#include <mutex>
#include <string>
#include <thread>

namespace hui
{
namespace
{

namespace lb = looks::launchbox;

std::string tiny_png()
{
    library::Image image;
    image.width = 4;
    image.height = 6;
    image.rgba.assign(4 * 6 * 4, 0x80);
    return lb::encode_png(image);
}

template <typename Done> bool wait_for(Done done)
{
    for (int i = 0; i < 500 && !done(); ++i)
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
    return done();
}

// SteamGridDB with three covers for any name; the search can be held.
struct FakeGrid
{
    bool hold_search = false;
    std::atomic<int> calls{0};
    std::mutex mutex;
    std::condition_variable released;
    bool release = false;
    std::vector<std::string> urls;

    orion::HttpGetWith get()
    {
        return [this](const std::string &url, const std::vector<std::string> &, std::size_t,
                      std::string *body, std::string *)
        {
            ++calls;
            {
                std::lock_guard<std::mutex> lock(mutex);
                urls.push_back(url);
            }
            if (url.find("/search/") != std::string::npos)
            {
                if (hold_search)
                {
                    std::unique_lock<std::mutex> lock(mutex);
                    released.wait(lock, [this] { return release; });
                }
                *body = R"({"success": true, "data": [{"id": 7}]})";
            }
            else if (url.find("/grids/") != std::string::npos)
                *body = R"({"success": true, "data": [
                    {"mime": "image/png", "url": "https://cdn.example/0.png"},
                    {"mime": "image/png", "url": "https://cdn.example/1.png"},
                    {"mime": "image/png", "url": "https://cdn.example/2.png"}]})";
            else
                *body = tiny_png();
            return true;
        };
    }

    void let_go()
    {
        {
            std::lock_guard<std::mutex> lock(mutex);
            release = true;
        }
        released.notify_all();
    }
};

class PicturePickerTest : public ::testing::Test
{
  protected:
    void SetUp() override
    {
        const auto *info = ::testing::UnitTest::GetInstance()->current_test_info();
        state_ = ::testing::TempDir() + "pictures-" + info->name();
        save::ensure_directory(state_);
        save::ensure_directory(state_ + "/launchbox");
        // Two LaunchBox fronts, both there from before (the PC has no network).
        lb::IndexBuilder builder({"Sony Playstation 5"});
        builder.feed("<LaunchBox>\n  <Game>\n    <Name>Quiet Bay</Name>\n"
                     "    <DatabaseID>12</DatabaseID>\n"
                     "    <Platform>Sony Playstation 5</Platform>\n  </Game>\n"
                     "  <GameImage>\n    <DatabaseID>12</DatabaseID>\n"
                     "    <FileName>usa.jpg</FileName>\n    <Type>Box - Front</Type>\n"
                     "    <Region>North America</Region>\n  </GameImage>\n"
                     "  <GameImage>\n    <DatabaseID>12</DatabaseID>\n"
                     "    <FileName>europe.jpg</FileName>\n    <Type>Box - Front</Type>\n"
                     "    <Region>Europe</Region>\n  </GameImage>\n</LaunchBox>\n");
        ASSERT_EQ(save::write_atomic(state_ + "/launchbox/index.tsv", builder.finish()), "");
        save::ensure_directory(state_ + "/launchbox-pick");
        for (const char *n : {"0", "1"})
            ASSERT_EQ(save::write_atomic(state_ + "/launchbox-pick/PPSA00012-" + n + ".png", "png"),
                      "");
        want_.id = "PPSA00012";
        want_.names = {"Quiet Bay"};
        want_.platforms = {"Sony Playstation 5"};
        prefs_.grid_on = true;
    }

    std::string state_;
    lb::Want want_;
    orion::LibraryPrefs prefs_;
};

TEST_F(PicturePickerTest, ListsLaunchBoxThenSteamGridDb)
{
    FakeGrid grid;
    looks::PicturePicker picker(grid.get());
    picker.start(state_, prefs_, "key", want_, false, false);
    ASSERT_TRUE(wait_for([&] { return picker.found() == 8; }));
    picker.wait();
    EXPECT_EQ(picker.source(0), "LaunchBox");
    EXPECT_EQ(picker.source(1), "LaunchBox");
    EXPECT_EQ(picker.source(2), "SteamGridDB");
    EXPECT_EQ(picker.file(0), state_ + "/launchbox-pick/PPSA00012-0.png");
    EXPECT_EQ(picker.file(2), state_ + "/steamgriddb-pick/PPSA00012-0.png");
    EXPECT_EQ(picker.state(4), looks::ArtPicker::State::ready);
    EXPECT_EQ(picker.note(), "");
}

// Xenia Manager's box art, one more picture for an Xbox 360 game while it is on.
TEST_F(PicturePickerTest, OffersXeniaManagersBoxArtForAnXboxGame)
{
    prefs_.grid_on = false;
    prefs_.xenia_on = true;
    want_.id = "4D5307D5";
    want_.platforms = {"Microsoft Xbox 360"};
    FakeGrid grid;
    looks::PicturePicker picker(grid.get());
    picker.start(state_, prefs_, "", want_, false, false);
    ASSERT_TRUE(wait_for([&] { return picker.found() == 1; }));
    picker.wait();
    EXPECT_EQ(picker.source(0), "Xenia Manager");
    EXPECT_EQ(picker.file(0), state_ + "/xeniamanager-pick/4D5307D5-0.png");
    EXPECT_EQ(looks::picture_sources(prefs_, false), "LaunchBox · Xenia Manager");
}

TEST_F(PicturePickerTest, FollowsTheSourceOrder)
{
    prefs_.source_order = {"steamgriddb", "launchbox"};
    FakeGrid grid;
    looks::PicturePicker picker(grid.get());
    picker.start(state_, prefs_, "key", want_, false, false);
    ASSERT_TRUE(wait_for([&] { return picker.found() == 8; }));
    picker.wait();
    EXPECT_EQ(picker.source(0), "SteamGridDB");
    EXPECT_EQ(picker.source(3), "LaunchBox");
    EXPECT_EQ(picker.file(3), state_ + "/launchbox-pick/PPSA00012-0.png");
}

TEST_F(PicturePickerTest, NoKeyListsOnlyLaunchBoxAndSaysSo)
{
    FakeGrid grid;
    looks::PicturePicker picker(grid.get());
    picker.start(state_, prefs_, "", want_, false, false);
    ASSERT_TRUE(wait_for([&] { return picker.found() == 2; }));
    picker.wait();
    EXPECT_EQ(picker.found(), 2);
    EXPECT_EQ(picker.note(), "SteamGridDB: no key");
    EXPECT_EQ(grid.calls.load(), 0);
}

TEST_F(PicturePickerTest, OffListsOnlyLaunchBox)
{
    prefs_.grid_on = false;
    FakeGrid grid;
    looks::PicturePicker picker(grid.get());
    picker.start(state_, prefs_, "key", want_, false, false);
    ASSERT_TRUE(wait_for([&] { return picker.found() == 2; }));
    picker.wait();
    EXPECT_EQ(picker.note(), "");
    EXPECT_EQ(grid.calls.load(), 0);
}

TEST_F(PicturePickerTest, LaterSourceWaitsForTheEarlierCount)
{
    prefs_.source_order = {"steamgriddb", "launchbox"};
    FakeGrid grid;
    grid.hold_search = true;
    looks::PicturePicker picker(grid.get());
    picker.start(state_, prefs_, "key", want_, false, false);
    // LaunchBox knows its two long before SteamGridDB answers; the list
    // still waits, so nothing listed now changes place later.
    std::this_thread::sleep_for(std::chrono::milliseconds(300));
    EXPECT_EQ(picker.found(), -1);
    EXPECT_EQ(picker.state(0), looks::ArtPicker::State::waiting);
    grid.let_go();
    ASSERT_TRUE(wait_for([&] { return picker.found() == 8; }));
    picker.wait();
    EXPECT_EQ(picker.source(0), "SteamGridDB");
}

TEST_F(PicturePickerTest, NothingFoundWaitsForEverySource)
{
    // LaunchBox first, and it has nothing (no index): while SteamGridDB is
    // still asked, the picker is still looking, not empty.
    ::unlink((state_ + "/launchbox/index.tsv").c_str());
    FakeGrid grid;
    grid.hold_search = true;
    looks::PicturePicker picker(grid.get());
    picker.start(state_, prefs_, "key", want_, false, false);
    std::this_thread::sleep_for(std::chrono::milliseconds(300));
    EXPECT_TRUE(picker.index_missing());
    EXPECT_EQ(picker.found(), -1);
    grid.let_go();
    ASSERT_TRUE(wait_for([&] { return picker.found() == 6; }));
    picker.wait();
    EXPECT_EQ(picker.source(0), "SteamGridDB");
}

TEST(PictureSources, NamesTheSourcesChoosePictureLooksIn)
{
    orion::LibraryPrefs prefs;
    EXPECT_EQ(looks::picture_sources(prefs, true), "LaunchBox");
    prefs.grid_on = true;
    EXPECT_EQ(looks::picture_sources(prefs, true), "LaunchBox · SteamGridDB");
    EXPECT_EQ(looks::picture_sources(prefs, false), "LaunchBox");
    prefs.source_order = {"steamgriddb", "launchbox"};
    EXPECT_EQ(looks::picture_sources(prefs, true), "SteamGridDB · LaunchBox");
}

TEST_F(PicturePickerTest, EveryShapeIsListedTheWantedOneOfEverySourceFirst)
{
    lb::IndexBuilder builder({"Sony Playstation 5"});
    builder.feed("<LaunchBox>\n  <Game>\n    <Name>" + want_.names.front() +
                 "</Name>\n    <DatabaseID>12</DatabaseID>\n"
                 "    <Platform>Sony Playstation 5</Platform>\n  </Game>\n"
                 "  <GameImage>\n    <DatabaseID>12</DatabaseID>\n"
                 "    <FileName>usa.jpg</FileName>\n    <Type>Box - Front</Type>\n"
                 "    <Region>North America</Region>\n  </GameImage>\n"
                 "  <GameImage>\n    <DatabaseID>12</DatabaseID>\n"
                 "    <FileName>square.png</FileName>\n    <Type>Square</Type>\n"
                 "  </GameImage>\n</LaunchBox>\n");
    ASSERT_EQ(save::write_atomic(state_ + "/launchbox/index.tsv", builder.finish()), "");
    for (const bool secondary : {false, true})
    {
        FakeGrid grid;
        looks::PicturePicker picker(grid.get());
        picker.start(state_, prefs_, "key", want_, false, secondary);
        ASSERT_TRUE(wait_for([&] { return picker.found() == 8; }));
        picker.wait();
        // One of LaunchBox and three of SteamGridDB in the wanted shape,
        // then the same in the other.
        for (const int first : {0, 4})
        {
            EXPECT_EQ(picker.source(first), "LaunchBox");
            EXPECT_EQ(picker.source(first + 1), "SteamGridDB");
            EXPECT_EQ(picker.source(first + 3), "SteamGridDB");
        }
        const std::string tag = secondary ? "-s" : "-";
        EXPECT_EQ(picker.file(0), state_ + "/launchbox-pick/PPSA00012" + tag + "0.png");
        EXPECT_EQ(picker.file(4), state_ + "/launchbox-pick/PPSA00012" + tag + "1.png");
        EXPECT_EQ(picker.file(5), state_ + "/steamgriddb-pick/PPSA00012" + tag + "3.png");
    }
}

TEST_F(PicturePickerTest, SquareListTakesEverySourcesPictures)
{
    FakeGrid grid;
    looks::PicturePicker picker(grid.get());
    picker.start(state_, prefs_, "key", want_, false, true);
    ASSERT_TRUE(wait_for([&] { return picker.found() >= 8; }));
    picker.wait();
    // SteamGridDB's three square covers (LaunchBox has none), then
    // LaunchBox's two fronts and SteamGridDB's portrait ones.
    EXPECT_EQ(picker.found(), 8);
    EXPECT_EQ(picker.file(0), state_ + "/steamgriddb-pick/PPSA00012-s0.png");
    EXPECT_EQ(picker.source(3), "LaunchBox");
    EXPECT_EQ(picker.source(5), "SteamGridDB");
    bool square = false;
    bool portrait = false;
    for (const std::string &url : grid.urls)
    {
        square = square || url.find("512x512") != std::string::npos;
        portrait = portrait || url.find("600x900") != std::string::npos;
    }
    EXPECT_TRUE(square);
    EXPECT_TRUE(portrait);
}

} // namespace
} // namespace hui
