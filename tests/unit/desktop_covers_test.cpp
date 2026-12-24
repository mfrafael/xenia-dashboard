// Xenia Dashboard - Tests for covers of games that already have one, and their notices.
// Copyright (C) 2026 mfrafael
// SPDX-License-Identifier: GPL-3.0-or-later

#include "../../host/desktop/notices.hpp"

#include "core/save_file.hpp"
#include "looks/cover_fetcher.hpp"
#include "looks/launchbox.hpp"
#include "platform/system.hpp"

#include <gtest/gtest.h>

#include <cstdio>
#include <string>

namespace hui
{
namespace
{

TEST(DesktopNotices, TheWindowTakesTheLastOneOnce)
{
    desktop::take_notice();
    sys::notify("first");
    sys::notify("second");
    EXPECT_EQ(desktop::take_notice(), "second");
    EXPECT_EQ(desktop::take_notice(), "");
}

// A game that came with its cover, asked for nothing else: no cover is looked for.
TEST(DesktopCovers, ACoverIsKept)
{
    const std::string state = ::testing::TempDir() + "keep-cover";
    save::ensure_directory(state);
    std::remove((state + "/launchbox/last-run.txt").c_str());
    save::ensure_directory(state + "/launchbox");
    save::ensure_directory(state + "/launchbox-art");
    // Without it the fetcher takes the pictures for an older format's and drops them.
    ASSERT_EQ(save::write_atomic(state + "/launchbox/art-version.txt", "2"), "");
    // Its release date already noted: nothing is left to ask about.
    ASSERT_EQ(save::write_atomic(state + "/launchbox-art/58410954.txt",
                                 "2009\tSomeone\t\t2009-05-04\n"),
              "");
    looks::launchbox::Want want;
    want.id = "58410954";
    want.names = {"Moon Garden"};
    want.platforms = {"Microsoft Xbox 360"};
    want.keep_cover = true;
    looks::CoverFetcher fetcher;
    ASSERT_TRUE(fetcher.start(state, {want}, looks::launchbox::FetchChoices{}));
    fetcher.wait();
    std::string report;
    ASSERT_TRUE(save::read_file(state + "/launchbox/last-run.txt", &report, 4096));
    EXPECT_EQ(report.rfind("asked 0,", 0), 0u) << report;
}

// A game that came with its cover is still asked what it is, once, and its
// cover is left as it is.
TEST(DesktopCovers, AKeptCoverStillGetsItsReleaseDate)
{
    const std::string state = ::testing::TempDir() + "kept-date";
    save::ensure_directory(state);
    save::ensure_directory(state + "/launchbox");
    save::ensure_directory(state + "/launchbox-art");
    for (const char *file : {"/launchbox/misses.txt", "/launchbox/last-run.txt",
                             "/launchbox-art/58410954.txt", "/launchbox-art/58410954.png"})
        std::remove((state + file).c_str());
    looks::launchbox::IndexBuilder builder({"Microsoft Xbox 360"});
    builder.feed("<LaunchBox><Game><Name>Moon Garden</Name>"
                 "<ReleaseDate>2010-03-05T00:00:00-05:00</ReleaseDate><DatabaseID>1</DatabaseID>"
                 "<Platform>Microsoft Xbox 360</Platform></Game><GameImage><DatabaseID>1</DatabaseID>"
                 "<FileName>front.jpg</FileName><Type>Box - Front</Type></GameImage></LaunchBox>");
    ASSERT_EQ(save::write_atomic(state + "/launchbox/index.tsv", builder.finish()), "");
    ASSERT_EQ(save::write_atomic(state + "/launchbox/art-version.txt", "2"), "");
    looks::launchbox::Want want;
    want.id = "58410954";
    want.names = {"Moon Garden"};
    want.platforms = {"Microsoft Xbox 360"};
    want.keep_cover = true;
    const auto run = [&]
    {
        looks::CoverFetcher fetcher;
        EXPECT_TRUE(fetcher.start(state, {want}, looks::launchbox::FetchChoices{}));
        fetcher.wait();
        std::string report;
        EXPECT_TRUE(save::read_file(state + "/launchbox/last-run.txt", &report, 4096));
        return report;
    };
    run();
    EXPECT_EQ(looks::launchbox::read_known(state, "58410954").released, "2010-03-05");
    std::string cover;
    EXPECT_FALSE(save::read_file(state + "/launchbox-art/58410954.png", &cover, 64));
    EXPECT_EQ(run().rfind("asked 0,", 0), 0u);
}

// "Download all again" asks for a game that has its cover.
TEST(DesktopCovers, AgainAsksForACoverAlreadyThere)
{
    const std::string state = ::testing::TempDir() + "again-cover";
    save::ensure_directory(state);
    save::ensure_directory(state + "/launchbox");
    save::ensure_directory(state + "/launchbox-art");
    std::remove((state + "/launchbox/misses.txt").c_str());
    std::remove((state + "/launchbox/last-run.txt").c_str());
    looks::launchbox::IndexBuilder builder({"Microsoft Xbox 360"});
    builder.feed("<LaunchBox><Game><Name>Another One</Name><DatabaseID>1</DatabaseID>"
                 "<Platform>Microsoft Xbox 360</Platform></Game></LaunchBox>");
    ASSERT_EQ(save::write_atomic(state + "/launchbox/index.tsv", builder.finish()), "");
    ASSERT_EQ(save::write_atomic(state + "/launchbox/art-version.txt", "2"), "");
    ASSERT_EQ(save::write_atomic(state + "/launchbox-art/58410954.png", "old"), "");
    ASSERT_EQ(save::write_atomic(state + "/launchbox-art/58410954.txt", "2009\tSomeone\t\t\n"), "");
    looks::launchbox::Want want;
    want.id = "58410954";
    want.names = {"Moon Garden"};
    want.platforms = {"Microsoft Xbox 360"};
    looks::launchbox::FetchChoices choices;
    const auto report_of = [&]
    {
        looks::CoverFetcher fetcher;
        EXPECT_TRUE(fetcher.start(state, {want}, choices));
        fetcher.wait();
        std::string report;
        EXPECT_TRUE(save::read_file(state + "/launchbox/last-run.txt", &report, 4096));
        return report;
    };
    EXPECT_EQ(report_of().rfind("asked 0,", 0), 0u);
    choices.again = true;
    EXPECT_EQ(report_of().rfind("asked 1,", 0), 0u);
    // Nothing found for it: what was there stays.
    std::string kept;
    ASSERT_TRUE(save::read_file(state + "/launchbox-art/58410954.png", &kept, 64));
    EXPECT_EQ(kept, "old");
}

} // namespace
} // namespace hui
