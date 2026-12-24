// Dashboard looks - Tests for More's Choose picture (looks/art_picker.hpp).
// Copyright (C) 2026 mfrafael
// SPDX-License-Identifier: GPL-3.0-or-later

#include "core/save_file.hpp"
#include "looks/art_picker.hpp"

#include <gtest/gtest.h>

#include <sys/stat.h>

#include <chrono>
#include <mutex>
#include <string>
#include <thread>

namespace hui
{
namespace
{

namespace lb = looks::launchbox;

// Waits for the picker's thread, a few seconds at most.
template <typename Done> bool wait_for(Done done)
{
    for (int i = 0; i < 500 && !done(); ++i)
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
    return done();
}

TEST(ArtPicker, OffersTheTitlesCoversInTheIndexBestFirst)
{
    const std::string state = ::testing::TempDir() + "xiboca-picker";
    ::mkdir(state.c_str(), 0755);
    ::mkdir((state + "/launchbox").c_str(), 0755);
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
    ASSERT_EQ(save::write_atomic(state + "/launchbox/index.tsv", builder.finish()), "");
    lb::Want want;
    want.id = "PPSA00012";
    want.names = {"Quiet Bay"};
    want.platforms = {"Sony Playstation 5"};

    looks::ArtPicker picker;
    // The first is there from before, so it is not fetched again; the PC has
    // no network, so the second cannot be fetched.
    ::mkdir((state + "/launchbox-pick").c_str(), 0755);
    ASSERT_EQ(save::write_atomic(state + "/launchbox-pick/PPSA00012-0.png", "png"), "");
    ASSERT_EQ(save::write_atomic(state + "/launchbox-pick/PPSA00099-0.png", "png"), "");
    picker.start(state, want);
    ASSERT_TRUE(wait_for([&] { return picker.state(1) != looks::ArtPicker::State::waiting; }));
    EXPECT_EQ(picker.found(), 2);
    EXPECT_FALSE(picker.index_missing());
    EXPECT_EQ(picker.state(0), looks::ArtPicker::State::ready);
    EXPECT_EQ(picker.file(0), state + "/launchbox-pick/PPSA00012-0.png");
    EXPECT_EQ(picker.state(1), looks::ArtPicker::State::failed);
    // Another title's pictures are gone.
    struct stat info{};
    EXPECT_NE(::stat((state + "/launchbox-pick/PPSA00099-0.png").c_str(), &info), 0);
}

TEST(ArtPicker, OffersTheTitlesSquarePictures)
{
    const std::string state = ::testing::TempDir() + "xiboca-picker-square";
    ::mkdir(state.c_str(), 0755);
    ::mkdir((state + "/launchbox").c_str(), 0755);
    lb::IndexBuilder builder({"Sony Playstation 5"});
    builder.feed("<LaunchBox>\n  <Game>\n    <Name>Quiet Bay</Name>\n"
                 "    <DatabaseID>12</DatabaseID>\n"
                 "    <Platform>Sony Playstation 5</Platform>\n  </Game>\n"
                 "  <GameImage>\n    <DatabaseID>12</DatabaseID>\n"
                 "    <FileName>usa.jpg</FileName>\n    <Type>Box - Front</Type>\n"
                 "    <Region>North America</Region>\n  </GameImage>\n"
                 "  <GameImage>\n    <DatabaseID>12</DatabaseID>\n"
                 "    <FileName>square.png</FileName>\n    <Type>Square</Type>\n"
                 "  </GameImage>\n</LaunchBox>\n");
    ASSERT_EQ(save::write_atomic(state + "/launchbox/index.tsv", builder.finish()), "");
    lb::Want want;
    want.id = "PPSA00012";
    want.names = {"Quiet Bay"};
    want.platforms = {"Sony Playstation 5"};
    ::mkdir((state + "/launchbox-pick").c_str(), 0755);
    // A portrait pick of the same title is kept apart from the square one.
    ASSERT_EQ(save::write_atomic(state + "/launchbox-pick/PPSA00012-0.png", "front"), "");
    ASSERT_EQ(save::write_atomic(state + "/launchbox-pick/PPSA00012-s0.png", "square"), "");
    looks::ArtPicker picker;
    picker.start(state, want, true);
    ASSERT_TRUE(wait_for([&] { return picker.state(0) != looks::ArtPicker::State::waiting; }));
    // Its Square pictures first, then its fronts: a front can be square too
    // (a Dreamcast box), and any of them may be the one wanted.
    EXPECT_EQ(picker.found(), 2);
    EXPECT_EQ(picker.file(0), state + "/launchbox-pick/PPSA00012-s0.png");
    EXPECT_EQ(picker.state(0), looks::ArtPicker::State::ready);
}

TEST(ArtPicker, WaitsWhileAnotherIndexIsInMemory)
{
    // Two indexes at once ran the console out of memory: a picker opened
    // while another (or the covers' run) holds one waits for it.
    const std::string state = ::testing::TempDir() + "xiboca-picker-one-index";
    ::mkdir(state.c_str(), 0755);
    ::mkdir((state + "/launchbox").c_str(), 0755);
    lb::IndexBuilder builder({"Sony Playstation 5"});
    builder.feed("<LaunchBox>\n  <Game>\n    <Name>Quiet Bay</Name>\n"
                 "    <DatabaseID>12</DatabaseID>\n"
                 "    <Platform>Sony Playstation 5</Platform>\n  </Game>\n</LaunchBox>\n");
    ASSERT_EQ(save::write_atomic(state + "/launchbox/index.tsv", builder.finish()), "");
    lb::Want want;
    want.id = "PPSA00012";
    want.names = {"Quiet Bay"};
    want.platforms = {"Sony Playstation 5"};
    looks::ArtPicker picker;
    {
        const std::lock_guard<std::mutex> busy(lb::index_lock());
        picker.start(state, want);
        std::this_thread::sleep_for(std::chrono::milliseconds(200));
        EXPECT_EQ(picker.found(), -1);
    }
    ASSERT_TRUE(wait_for([&] { return picker.found() >= 0; }));
    EXPECT_FALSE(picker.index_missing());
}

TEST(ArtPicker, SaysWhenThereIsNoIndexYet)
{
    looks::ArtPicker picker;
    lb::Want want;
    want.id = "PPSA00012";
    picker.start(::testing::TempDir() + "xiboca-no-index", want);
    ASSERT_TRUE(wait_for([&] { return picker.found() >= 0; }));
    EXPECT_EQ(picker.found(), 0);
    EXPECT_TRUE(picker.index_missing());
}

} // namespace
} // namespace hui
