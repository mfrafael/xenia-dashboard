// Dashboard looks - Tests for Choose picture's SteamGridDB covers (looks/grid_art_picker.hpp).
// Copyright (C) 2026 mfrafael
// SPDX-License-Identifier: GPL-3.0-or-later

#include "core/save_file.hpp"
#include "library/icon.hpp"
#include "looks/grid_art_picker.hpp"
#include "looks/launchbox.hpp"

#include <gtest/gtest.h>

#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstdio>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

namespace hui
{
namespace
{

std::string tiny_png()
{
    library::Image image;
    image.width = 4;
    image.height = 6;
    image.rgba.assign(4 * 6 * 4, 0x80);
    return looks::launchbox::encode_png(image);
}

bool exists(const std::string &path)
{
    std::string text;
    return save::read_file(path, &text, 64u << 20);
}

template <typename Done> bool wait_for(Done done)
{
    for (int i = 0; i < 500 && !done(); ++i)
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
    return done();
}

// SteamGridDB with one game and `covers` covers; a picture request can be
// held until `release` (to stop the picker in the middle).
struct FakeGrid
{
    int covers = 3;
    int hold_picture = 0; // this picture request (1 = the first) waits
    std::atomic<int> calls{0};
    std::atomic<int> pictures{0};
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
                *body = R"({"success": true, "data": [{"id": 7}]})";
            else if (url.find("/grids/") != std::string::npos)
            {
                std::string json = R"({"success": true, "data": [)";
                for (int i = 0; i < covers; ++i)
                    json += std::string(i == 0 ? "" : ",") +
                            R"({"mime": "image/png", "url": "https://cdn.example/)" +
                            std::to_string(i) + R"(.png"})";
                *body = json + "]}";
            }
            else
            {
                if (++pictures == hold_picture)
                {
                    std::unique_lock<std::mutex> lock(mutex);
                    released.wait(lock, [this] { return release; });
                }
                *body = tiny_png();
            }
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

class GridArtPickerTest : public ::testing::Test
{
  protected:
    void SetUp() override
    {
        const auto *info = ::testing::UnitTest::GetInstance()->current_test_info();
        state_ = ::testing::TempDir() + "grid-pick-" + info->name();
        save::ensure_directory(state_);
    }

    std::string state_;
};

TEST_F(GridArtPickerTest, OffersTheGamesCoversUpToTwelveOfEachShape)
{
    FakeGrid grid;
    grid.covers = 15;
    looks::GridArtPicker picker(grid.get());
    picker.start(state_, "key", "PPSA00012", "Quiet Bay", false);
    ASSERT_TRUE(wait_for([&] { return picker.state(23) != looks::ArtPicker::State::waiting; }));
    picker.wait();
    EXPECT_EQ(picker.found(), 24);
    EXPECT_EQ(picker.first_shape(), 12);
    EXPECT_EQ(picker.state(0), looks::ArtPicker::State::ready);
    EXPECT_EQ(picker.file(0), state_ + "/steamgriddb-pick/PPSA00012-0.png");
    EXPECT_TRUE(exists(picker.file(0)));
    EXPECT_TRUE(exists(picker.file(23)));
    EXPECT_EQ(grid.pictures.load(), 24);
}

TEST_F(GridArtPickerTest, NoKeyFindsNothingAndSaysWhy)
{
    FakeGrid grid;
    looks::GridArtPicker picker(grid.get());
    picker.start(state_, "", "PPSA00012", "Quiet Bay", false);
    ASSERT_TRUE(wait_for([&] { return picker.found() >= 0; }));
    picker.wait();
    EXPECT_EQ(picker.found(), 0);
    EXPECT_EQ(picker.error(), "no SteamGridDB key");
    EXPECT_EQ(grid.calls.load(), 0);
}

TEST_F(GridArtPickerTest, SquareAsksForSquareCovers)
{
    FakeGrid grid;
    looks::GridArtPicker picker(grid.get());
    picker.start(state_, "key", "PPSA00012", "Quiet Bay", true);
    ASSERT_TRUE(wait_for([&] { return picker.found() >= 0; }));
    picker.wait();
    bool square = false;
    for (const std::string &url : grid.urls)
        square = square || (url.find("/grids/") != std::string::npos &&
                            url.find("512x512") != std::string::npos);
    EXPECT_TRUE(square);
}

TEST_F(GridArtPickerTest, ForgetsAnotherTitlesPictures)
{
    save::ensure_directory(state_ + "/steamgriddb-pick");
    ASSERT_EQ(save::write_atomic(state_ + "/steamgriddb-pick/PPSA00099-0.png", "png"), "");
    FakeGrid grid;
    looks::GridArtPicker picker(grid.get());
    picker.start(state_, "key", "PPSA00012", "Quiet Bay", false);
    ASSERT_TRUE(wait_for([&] { return picker.found() >= 0; }));
    picker.wait();
    EXPECT_FALSE(exists(state_ + "/steamgriddb-pick/PPSA00099-0.png"));
}

TEST_F(GridArtPickerTest, StopsWhenAsked)
{
    FakeGrid grid;
    grid.covers = 5;
    grid.hold_picture = 2;
    looks::GridArtPicker picker(grid.get());
    picker.start(state_, "key", "PPSA00012", "Quiet Bay", false);
    ASSERT_TRUE(wait_for([&] { return grid.pictures.load() >= 2; }));
    picker.stop();
    grid.let_go();
    picker.wait();
    EXPECT_EQ(picker.state(0), looks::ArtPicker::State::ready);
    EXPECT_NE(picker.state(2), looks::ArtPicker::State::ready);
    EXPECT_LE(grid.pictures.load(), 2);
}

TEST_F(GridArtPickerTest, StartDoesNotWaitForTheRunBefore)
{
    FakeGrid grid;
    grid.covers = 3;
    grid.hold_picture = 1;
    looks::GridArtPicker picker(grid.get());
    picker.start(state_, "key", "PPSA00012", "Quiet Bay", false);
    ASSERT_TRUE(wait_for([&] { return grid.pictures.load() >= 1; }));
    // The first run is stuck in a download; opening another title must not
    // wait for it (it is the UI thread that starts the picker).
    std::atomic<bool> started{false};
    std::thread other(
        [&]
        {
            picker.start(state_, "key", "PPSA00034", "Loud Bay", false);
            started = true;
        });
    const bool quick = wait_for([&] { return started.load(); });
    grid.let_go();
    other.join();
    picker.wait();
    EXPECT_TRUE(quick);
}

TEST_F(GridArtPickerTest, SquarePicksKeepTheirOwnFiles)
{
    FakeGrid grid;
    looks::GridArtPicker picker(grid.get());
    picker.start(state_, "key", "PPSA00012", "Quiet Bay", true);
    ASSERT_TRUE(wait_for([&] { return picker.state(0) != looks::ArtPicker::State::waiting; }));
    picker.wait();
    EXPECT_EQ(picker.file(0), state_ + "/steamgriddb-pick/PPSA00012-s0.png");
}

} // namespace
} // namespace hui
