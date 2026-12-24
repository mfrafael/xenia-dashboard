// Dashboard looks - Tests for cleaning up pictures (looks/art_cleanup.hpp).
// Copyright (C) 2026 mfrafael
// SPDX-License-Identifier: GPL-3.0-or-later

#include "looks/art_cleanup.hpp"

#include "core/save_file.hpp"
#include "library/library.hpp"

#include <gtest/gtest.h>

#include <chrono>
#include <string>
#include <sys/stat.h>
#include <thread>
#include <unistd.h>
#include <vector>

namespace hui
{
namespace
{

class ArtCleanupTest : public ::testing::Test
{
  protected:
    void SetUp() override
    {
        state_ = ::testing::TempDir() + "xiboca-art-cleanup";
        save::ensure_directory(state_);
        for (const char *folder : {"launchbox-art", "steamgriddb-art", "custom-art",
                                   "launchbox-pick", "steamgriddb-pick"})
        {
            save::ensure_directory(state_ + "/" + folder);
            for (const save::DirectoryEntry &old : save::list_directory(state_ + "/" + folder))
                ::unlink((state_ + "/" + folder + "/" + old.name).c_str());
        }
        save::ensure_directory(state_ + "/custom-art/square");
        ::unlink((state_ + "/custom-art/square/rom-00000000cccc.png").c_str());
        library::Title kept;
        kept.id = "rom-00000000aaaa";
        titles_.push_back(kept);
    }
    void put(const std::string &path, std::size_t bytes = 10)
    {
        ASSERT_EQ(save::write_atomic(state_ + "/" + path, std::string(bytes, 'x')), "");
    }
    bool there(const std::string &path) const
    {
        struct stat info{};
        return ::stat((state_ + "/" + path).c_str(), &info) == 0;
    }

    std::string state_;
    std::vector<library::Title> titles_;
};

// The covers of emulated games no longer in the library, in every folder of
// pictures, square ones too; a console game's are left (the installed games
// join the library a little after the rest).
TEST_F(ArtCleanupTest, FindsAndDeletesOnlyGoneGamesPictures)
{
    put("launchbox-art/rom-00000000aaaa.png");
    put("launchbox-art/rom-00000000bbbb.png", 1000);
    put("launchbox-art/rom-00000000bbbb.txt", 24);
    put("steamgriddb-art/rom-00000000bbbb.png", 2000);
    put("custom-art/square/rom-00000000cccc.png", 500);
    put("custom-art/PPSA00001.png");
    const looks::Leftovers found = looks::find_leftovers(state_, titles_);
    EXPECT_EQ(found.titles, 2);
    EXPECT_EQ(found.files.size(), 4u);
    EXPECT_EQ(found.bytes, 3524u);
    looks::Cleaner cleaner;
    cleaner.start(found);
    for (int i = 0; i < 1000 && cleaner.busy(); ++i)
        std::this_thread::sleep_for(std::chrono::milliseconds(5));
    ASSERT_FALSE(cleaner.busy());
    EXPECT_TRUE(there("launchbox-art/rom-00000000aaaa.png"));
    EXPECT_FALSE(there("launchbox-art/rom-00000000bbbb.png"));
    EXPECT_FALSE(there("launchbox-art/rom-00000000bbbb.txt"));
    EXPECT_FALSE(there("steamgriddb-art/rom-00000000bbbb.png"));
    EXPECT_FALSE(there("custom-art/square/rom-00000000cccc.png"));
    EXPECT_TRUE(there("custom-art/PPSA00001.png"));
    EXPECT_EQ(looks::find_leftovers(state_, titles_).titles, 0);
}

// Hundreds of files take seconds on the console: they go behind the screen,
// which counts them.
TEST_F(ArtCleanupTest, CleanerDeletesInTheBackgroundAndCounts)
{
    put("launchbox-art/rom-00000000bbbb.png");
    put("steamgriddb-art/rom-00000000cccc.png");
    looks::Cleaner cleaner;
    EXPECT_FALSE(cleaner.busy());
    cleaner.start(looks::find_leftovers(state_, titles_));
    EXPECT_EQ(cleaner.total(), 2);
    for (int i = 0; i < 1000 && cleaner.busy(); ++i)
        std::this_thread::sleep_for(std::chrono::milliseconds(5));
    EXPECT_FALSE(cleaner.busy());
    EXPECT_EQ(cleaner.done(), 2);
    EXPECT_FALSE(there("launchbox-art/rom-00000000bbbb.png"));
    EXPECT_FALSE(there("steamgriddb-art/rom-00000000cccc.png"));
}

TEST(ArtCleanupText, SaysGamesAndMegabytes)
{
    looks::Leftovers one;
    one.titles = 1;
    one.bytes = 1500000;
    EXPECT_EQ(looks::leftovers_text(one), "1 game · 1.5 MB");
    looks::Leftovers many;
    many.titles = 12;
    many.bytes = 340000000;
    EXPECT_EQ(looks::leftovers_text(many), "12 games · 340 MB");
}

// Choose picture's downloads are only for the one choosing: gone at start-up.
TEST_F(ArtCleanupTest, ForgetPicksEmptiesBothPickFolders)
{
    put("launchbox-pick/rom-00000000aaaa-0.png");
    put("steamgriddb-pick/PPSA00001-s3.png");
    put("launchbox-art/rom-00000000aaaa.png");
    looks::forget_picks(state_);
    EXPECT_FALSE(there("launchbox-pick/rom-00000000aaaa-0.png"));
    EXPECT_FALSE(there("steamgriddb-pick/PPSA00001-s3.png"));
    EXPECT_TRUE(there("launchbox-art/rom-00000000aaaa.png"));
}

} // namespace
} // namespace hui
