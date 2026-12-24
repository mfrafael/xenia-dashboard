// Xenia Dashboard - Tests for Xenia Manager's names and covers (looks/xenia_manager.hpp).
// Copyright (C) 2026 mfrafael
// SPDX-License-Identifier: GPL-3.0-or-later

#include "core/save_file.hpp"
#include "library/icon.hpp"
#include "looks/launchbox.hpp"
#include "looks/xenia_manager.hpp"

#include <gtest/gtest.h>

#include <filesystem>
#include <string>
#include <vector>

namespace hui
{
namespace
{

std::string tiny()
{
    library::Image image;
    image.width = 4;
    image.height = 6;
    image.rgba.assign(4 * 6 * 4, 0x80);
    return looks::launchbox::encode_png(image);
}

bool there(const std::string &path)
{
    return std::filesystem::exists(path);
}

class XeniaManagerTest : public ::testing::Test
{
  protected:
    void SetUp() override
    {
        state_ = ::testing::TempDir() + "xenia-manager";
        std::filesystem::remove_all(state_);
        save::ensure_directory(state_);
    }

    orion::HttpGetWith get()
    {
        return [this](const std::string &url, const std::vector<std::string> &, std::size_t,
                      std::string *body, std::string *error)
        {
            urls_.push_back(url);
            if (offline_)
            {
                *error = "Couldn't resolve host name";
                return false;
            }
            if (url.ends_with("/games.json"))
                *body = R"([{"id": "4D5307D5", "title": " Tin Orchard: The Long Row "},
                            {"id": "nothex", "title": "Odd"}])";
            else
                *body = tiny();
            return true;
        };
    }

    void run(std::vector<looks::XeniaWant> wants, bool covers, bool refresh = false,
             bool again = false)
    {
        orion::LibraryPrefs prefs;
        prefs.xenia_on = covers;
        looks::XeniaFetcher fetcher(get(), std::chrono::milliseconds(0));
        ASSERT_TRUE(fetcher.start(state_, std::move(wants), prefs, refresh, again));
        fetcher.wait();
    }

    std::string state_;
    std::vector<std::string> urls_;
    bool offline_ = false;
};

library::Library shelf(const std::string &state)
{
    library::Library library;
    library.state_dir = state;
    library::Title game;
    game.id = "4D5307D5";
    game.name = "TINORCHARD";
    library.titles.push_back(game);
    return library;
}

TEST_F(XeniaManagerTest, OnlyXboxGamesKnownByTheirIdAreAsked)
{
    library::Library library = shelf(state_);
    library::Title other;
    other.id = "pc123";
    other.name = "Kite";
    other.pc = true;
    library.titles.push_back(other);
    other.id = "0123456789abcdef0123";
    other.pc = false;
    library.titles.push_back(other);
    const std::vector<looks::XeniaWant> wants = looks::xenia_wants(library);
    ASSERT_EQ(wants.size(), 1u);
    EXPECT_EQ(wants[0].id, "4D5307D5");
}

TEST_F(XeniaManagerTest, AGameTakesTheCataloguesName)
{
    run({{"4D5307D5"}}, false);
    ASSERT_EQ(urls_.size(), 1u); // the catalogue, and no cover while it is off
    library::Library library = shelf(state_);
    EXPECT_EQ(looks::apply_xenia_names(library), 1);
    EXPECT_EQ(library.titles[0].name, "Tin Orchard: The Long Row");
    EXPECT_EQ(looks::apply_xenia_names(library), 0);

    // Kept: the catalogue is not fetched again.
    run({{"4D5307D5"}}, false);
    EXPECT_EQ(urls_.size(), 1u);
}

TEST_F(XeniaManagerTest, TheCataloguesNameCanBeAsked)
{
    run({{"4D5307D5"}}, false);
    EXPECT_EQ(looks::xenia_name(state_, "4D5307D5"), "Tin Orchard: The Long Row");
    EXPECT_EQ(looks::xenia_name(state_, "11111111"), "");
}

TEST_F(XeniaManagerTest, ThePlayersNameStays)
{
    run({{"4D5307D5"}}, false);
    library::Library library = shelf(state_);
    library::apply_names(library, {{"4D5307D5", "My Orchard"}});
    looks::apply_xenia_names(library);
    EXPECT_EQ(library.titles[0].name, "My Orchard");
    EXPECT_EQ(library.titles[0].own_name, "Tin Orchard: The Long Row");
}

TEST_F(XeniaManagerTest, ACoverIsSavedUnlessTheGameHasOne)
{
    run({{"4D5307D5", true}}, true);
    EXPECT_FALSE(there(state_ + "/xeniamanager-art/4D5307D5.png"));
    run({{"4D5307D5"}}, true);
    EXPECT_TRUE(there(state_ + "/xeniamanager-art/4D5307D5.png"));
    EXPECT_NE(urls_.back().find("/titles/4D5307D5/artwork/boxart.jpg"), std::string::npos);
}

TEST_F(XeniaManagerTest, AgainFetchesACoverAlreadyThere)
{
    run({{"4D5307D5"}}, true);
    const std::size_t asked = urls_.size();
    run({{"4D5307D5"}}, true);
    EXPECT_EQ(urls_.size(), asked);
    run({{"4D5307D5"}}, true, false, true);
    EXPECT_EQ(urls_.size(), asked + 1);
}

TEST_F(XeniaManagerTest, AGameTheCatalogueLacksAsksForNoCover)
{
    run({{"11111111"}}, true);
    run({{"11111111"}}, true);
    EXPECT_EQ(urls_.size(), 1u);
}

TEST_F(XeniaManagerTest, WithNoNetworkNothingIsNotedMissing)
{
    offline_ = true;
    run({{"4D5307D5"}}, true);
    offline_ = false;
    run({{"4D5307D5"}}, true);
    EXPECT_TRUE(there(state_ + "/xeniamanager-art/4D5307D5.png"));
}

} // namespace
} // namespace hui
