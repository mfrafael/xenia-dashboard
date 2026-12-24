// Dashboard looks - Tests for the SteamGridDB fetcher (looks/grid_fetcher.hpp).
// Copyright (C) 2026 mfrafael
// SPDX-License-Identifier: GPL-3.0-or-later

#include "core/save_file.hpp"
#include "library/icon.hpp"
#include "looks/grid_fetcher.hpp"
#include "looks/launchbox.hpp"

#include <gtest/gtest.h>

#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstdio>
#include <functional>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

namespace hui
{
namespace
{

using namespace std::chrono_literals;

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

// SteamGridDB as the fetcher meets it: one game for every name, one cover
// for every game, the picture a small PNG; or 401 for a refused key.
struct FakeGrid
{
    std::atomic<int> calls{0};
    bool refuse = false;
    bool none = false; // knows no game
    int fail_call = 0; // this call (1 = the first) fails as a server error
    std::function<void(int)> on_call;
    std::vector<std::string> urls;
    std::mutex mutex;

    orion::HttpGetWith get()
    {
        return [this](const std::string &url, const std::vector<std::string> &, std::size_t,
                      std::string *body, std::string *error)
        {
            const int call = ++calls;
            if (on_call)
                on_call(call);
            if (call == fail_call)
            {
                *error = "HTTP 500";
                return false;
            }
            {
                std::lock_guard<std::mutex> lock(mutex);
                urls.push_back(url);
            }
            if (refuse)
            {
                *error = "HTTP 401";
                return false;
            }
            if (url.find("/search/") != std::string::npos)
                *body = none ? R"({"success": true, "data": []})"
                             : R"({"success": true, "data": [{"id": 7}]})";
            else if (url.find("/grids/") != std::string::npos)
                *body = R"({"success": true, "data": [
                    {"mime": "image/png", "url": "https://cdn.example/a.png"}]})";
            else
                *body = tiny_png();
            return true;
        };
    }
};

class GridFetcherTest : public ::testing::Test
{
  protected:
    void SetUp() override
    {
        const auto *info = ::testing::UnitTest::GetInstance()->current_test_info();
        state_ = ::testing::TempDir() + "grid-" + info->name();
        for (const char *sub : {"", "/launchbox-art", "/launchbox-art/square", "/steamgriddb",
                                "/steamgriddb-art", "/steamgriddb-art/square"})
            save::ensure_directory(state_ + sub);
        for (const char *file : {"/launchbox-art/rom-a.png", "/steamgriddb-art/rom-a.png",
                                 "/steamgriddb-art/rom-b.png", "/steamgriddb-art/square/rom-a.png",
                                 "/steamgriddb-art/square/rom-b.png", "/steamgriddb/misses.txt",
                                 "/steamgriddb/last-run.txt", "/steamgriddb/refused"})
            std::remove((state_ + file).c_str());
    }

    looks::GridWant want(const char *id, bool square = false)
    {
        looks::GridWant w;
        w.id = id;
        w.name = "Moon Garden";
        w.square = square;
        return w;
    }

    void run(looks::GridFetcher &fetcher, std::vector<looks::GridWant> wants,
             looks::GridChoices choices = {}, bool refresh = false)
    {
        ASSERT_TRUE(fetcher.start(state_, "s3cretkey", std::move(wants), choices, prefs_, refresh));
        fetcher.wait();
        EXPECT_FALSE(fetcher.running());
    }

    std::string state_;
    orion::LibraryPrefs prefs_;
    FakeGrid grid_;
};

TEST_F(GridFetcherTest, SavesACoverLaunchBoxLacked)
{
    looks::GridFetcher fetcher(grid_.get(), 0ms);
    run(fetcher, {want("rom-a")});
    EXPECT_TRUE(exists(state_ + "/steamgriddb-art/rom-a.png"));
    EXPECT_EQ(grid_.calls.load(), 3); // search, covers, picture
    EXPECT_TRUE(fetcher.take_new());
}

TEST_F(GridFetcherTest, SkipsWhatLaunchBoxHas)
{
    ASSERT_EQ(save::write_atomic(state_ + "/launchbox-art/rom-a.png", tiny_png()), "");
    looks::GridFetcher fetcher(grid_.get(), 0ms);
    run(fetcher, {want("rom-a")});
    EXPECT_EQ(grid_.calls.load(), 0);
    EXPECT_FALSE(exists(state_ + "/steamgriddb-art/rom-a.png"));
}

// SteamGridDB first: it is asked even for what LaunchBox has.
TEST_F(GridFetcherTest, FirstSourceAsksForEverything)
{
    ASSERT_EQ(save::write_atomic(state_ + "/launchbox-art/rom-a.png", tiny_png()), "");
    prefs_.source_order = {"steamgriddb", "launchbox"};
    looks::GridFetcher fetcher(grid_.get(), 0ms);
    run(fetcher, {want("rom-a")});
    EXPECT_TRUE(exists(state_ + "/steamgriddb-art/rom-a.png"));
}

// A game that came with its cover still gets the square picture.
TEST_F(GridFetcherTest, KeptCoverAsksOnlyForTheSquare)
{
    std::remove((state_ + "/steamgriddb-art/rom-c.png").c_str());
    std::remove((state_ + "/steamgriddb-art/square/rom-c.png").c_str());
    looks::GridWant kept = want("rom-c");
    kept.keep_cover = true;
    looks::GridChoices choices;
    choices.square = true;
    looks::GridFetcher fetcher(grid_.get(), 0ms);
    run(fetcher, {kept}, choices);
    EXPECT_FALSE(exists(state_ + "/steamgriddb-art/rom-c.png"));
    EXPECT_TRUE(exists(state_ + "/steamgriddb-art/square/rom-c.png"));
}

TEST_F(GridFetcherTest, SquareForEveryTitle)
{
    looks::GridFetcher fetcher(grid_.get(), 0ms);
    looks::GridChoices choices;
    choices.covers = false;
    choices.square = true;
    run(fetcher, {want("rom-a", true), want("rom-b", false)}, choices);
    EXPECT_TRUE(exists(state_ + "/steamgriddb-art/square/rom-a.png"));
    // Blades shows a square picture in its card for every title.
    EXPECT_TRUE(exists(state_ + "/steamgriddb-art/square/rom-b.png"));
    EXPECT_FALSE(exists(state_ + "/steamgriddb-art/rom-a.png"));
    bool square_asked = false;
    for (const std::string &url : grid_.urls)
        square_asked = square_asked || url.find("dimensions=512x512") != std::string::npos ||
                       url.find("1024x1024") != std::string::npos;
    EXPECT_TRUE(square_asked);
}

TEST_F(GridFetcherTest, MissIsNotedAndNotAskedAgain)
{
    grid_.none = true;
    {
        looks::GridFetcher fetcher(grid_.get(), 0ms);
        run(fetcher, {want("rom-a")});
    }
    EXPECT_EQ(grid_.calls.load(), 1);
    grid_.calls = 0;
    looks::GridFetcher again(grid_.get(), 0ms);
    run(again, {want("rom-a")});
    EXPECT_EQ(grid_.calls.load(), 0);
}

TEST_F(GridFetcherTest, RefreshAsksMissesAgain)
{
    grid_.none = true;
    looks::GridFetcher fetcher(grid_.get(), 0ms);
    run(fetcher, {want("rom-a")});
    grid_.none = false;
    grid_.calls = 0;
    run(fetcher, {want("rom-a")}, {}, true);
    EXPECT_EQ(grid_.calls.load(), 3);
    EXPECT_TRUE(exists(state_ + "/steamgriddb-art/rom-a.png"));
}

// "Download all again": what is there is fetched again, and written over.
TEST_F(GridFetcherTest, AgainFetchesWhatIsAlreadyThere)
{
    ASSERT_EQ(save::write_atomic(state_ + "/steamgriddb-art/rom-a.png", "old"), "");
    looks::GridFetcher fetcher(grid_.get(), 0ms);
    looks::GridChoices choices;
    choices.again = true;
    run(fetcher, {want("rom-a")}, choices);
    std::string now;
    ASSERT_TRUE(save::read_file(state_ + "/steamgriddb-art/rom-a.png", &now, 1u << 20));
    EXPECT_NE(now, "old");
}

// A game renamed since is another question.
TEST_F(GridFetcherTest, MissedGameIsAskedAgainUnderAnotherName)
{
    grid_.none = true;
    looks::GridFetcher fetcher(grid_.get(), 0ms);
    run(fetcher, {want("rom-a")});
    grid_.none = false;
    grid_.calls = 0;
    run(fetcher, {want("rom-a")});
    EXPECT_EQ(grid_.calls.load(), 0);
    looks::GridWant renamed = want("rom-a");
    renamed.name = "Lanterns, The";
    run(fetcher, {renamed});
    EXPECT_TRUE(exists(state_ + "/steamgriddb-art/rom-a.png"));
}

// A refused key is not SteamGridDB knowing nothing: no game is put down as
// missing, and the run ends at once.
TEST_F(GridFetcherTest, RefusedKeyNotesNoMisses)
{
    grid_.refuse = true;
    looks::GridFetcher fetcher(grid_.get(), 0ms);
    run(fetcher, {want("rom-a"), want("rom-b")});
    EXPECT_EQ(grid_.calls.load(), 1);
    std::string misses;
    save::read_file(state_ + "/steamgriddb/misses.txt", &misses, 4096);
    EXPECT_EQ(misses, "");
    std::string report;
    ASSERT_TRUE(save::read_file(state_ + "/steamgriddb/last-run.txt", &report, 4096));
    EXPECT_NE(report.find("key was refused"), std::string::npos) << report;
}

// A refused key is remembered until a refresh (a key saved, "Fetch now").
TEST_F(GridFetcherTest, RefusedKeyIsRemembered)
{
    looks::forget_refused_key(state_);
    grid_.refuse = true;
    looks::GridFetcher fetcher(grid_.get(), 0ms);
    run(fetcher, {want("rom-a")});
    EXPECT_TRUE(looks::grid_key_refused(state_));
    grid_.refuse = false;
    run(fetcher, {want("rom-a")}, {}, true);
    EXPECT_FALSE(looks::grid_key_refused(state_));
    EXPECT_TRUE(exists(state_ + "/steamgriddb-art/rom-a.png"));
}

// A server that fails once costs that title only, which is not missing.
TEST_F(GridFetcherTest, PassingErrorSkipsOnlyThatTitle)
{
    grid_.fail_call = 1;
    looks::GridFetcher fetcher(grid_.get(), 0ms);
    run(fetcher, {want("rom-a"), want("rom-b")});
    EXPECT_FALSE(exists(state_ + "/steamgriddb-art/rom-a.png"));
    EXPECT_TRUE(exists(state_ + "/steamgriddb-art/rom-b.png"));
    std::string misses;
    save::read_file(state_ + "/steamgriddb/misses.txt", &misses, 4096);
    EXPECT_EQ(misses.find("rom-a"), std::string::npos);
    EXPECT_FALSE(looks::grid_key_refused(state_));
}

// The app ends without its destructors: a miss is on disk as it is learnt.
TEST_F(GridFetcherTest, MissIsWrittenAtOnce)
{
    grid_.none = true;
    bool written = false;
    grid_.on_call = [&](int call)
    {
        if (call != 2)
            return;
        std::string misses;
        save::read_file(state_ + "/steamgriddb/misses.txt", &misses, 4096);
        written = misses.find("rom-a") != std::string::npos;
    };
    looks::GridFetcher fetcher(grid_.get(), 0ms);
    run(fetcher, {want("rom-a"), want("rom-b")});
    EXPECT_TRUE(written);
}

TEST_F(GridFetcherTest, KeyNeverInLastRun)
{
    grid_.refuse = true;
    looks::GridFetcher fetcher(grid_.get(), 0ms);
    run(fetcher, {want("rom-a")});
    std::string report;
    ASSERT_TRUE(save::read_file(state_ + "/steamgriddb/last-run.txt", &report, 4096));
    EXPECT_EQ(report.find("s3cretkey"), std::string::npos);
}

TEST_F(GridFetcherTest, StopsWhenAsked)
{
    std::mutex mutex;
    std::condition_variable wake;
    bool entered = false;
    bool released = false;
    std::atomic<int> calls{0};
    const orion::HttpGetWith inner = grid_.get();
    const orion::HttpGetWith get = [&](const std::string &url,
                                       const std::vector<std::string> &headers, std::size_t limit,
                                       std::string *body, std::string *error)
    {
        ++calls;
        std::unique_lock<std::mutex> lock(mutex);
        entered = true;
        wake.notify_all();
        wake.wait(lock, [&] { return released; });
        return inner(url, headers, limit, body, error);
    };
    looks::GridFetcher fetcher(get, 0ms);
    ASSERT_TRUE(fetcher.start(state_, "k", {want("rom-a"), want("rom-b")}, {}, prefs_, false));
    {
        std::unique_lock<std::mutex> lock(mutex);
        wake.wait(lock, [&] { return entered; });
    }
    fetcher.stop();
    {
        std::lock_guard<std::mutex> lock(mutex);
        released = true;
    }
    wake.notify_all();
    fetcher.wait();
    EXPECT_EQ(calls.load(), 1);
    EXPECT_FALSE(fetcher.running());
}

} // namespace
} // namespace hui
