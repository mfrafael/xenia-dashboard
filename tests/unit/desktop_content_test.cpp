// Xenia Dashboard - Tests for the desktop tabs: Xbox 360 and PC (looks/content.hpp).
// Copyright (C) 2026 mfrafael
// SPDX-License-Identifier: GPL-3.0-or-later

#include "concept_fixture.hpp"

#include "core/settings.hpp"
#include "gfx/draw_list.hpp"
#include "looks/buttons.hpp"
#include "looks/content.hpp"
#include "looks/help.hpp"

#include <gtest/gtest.h>

#include <string>
#include <vector>

namespace hui
{
namespace
{

class DesktopContentTest : public testing::ConceptFixture
{
  protected:
    void SetUp() override
    {
    }
    library::Title &add(const char *id, const char *name, bool pc = false)
    {
        library::Title title;
        title.id = id;
        title.name = name;
        title.pc = pc;
        library_.titles.push_back(title);
        return library_.titles.back();
    }
};

TEST_F(DesktopContentTest, SeparateTabsForXbox360AndPc)
{
    add("4D5307D5", "Disc Game");
    add("pc1", "Port Game", true);
    const auto all = looks::sections(context_);
    ASSERT_EQ(all.size(), 3u);
    EXPECT_EQ(all[0].kind, looks::Kind::games);
    ASSERT_EQ(all[0].entries.size(), 1u);
    EXPECT_EQ(all[0].entries[0].platform, "Xbox 360");
    EXPECT_EQ(all[1].kind, looks::Kind::retro);
    EXPECT_EQ(all[1].label, "PC");
    ASSERT_EQ(all[1].entries.size(), 1u); // adding is in the legends
    EXPECT_EQ(all[1].entries[0].platform, "PC");
    EXPECT_EQ(all[2].kind, looks::Kind::settings);
    EXPECT_EQ(all[2].entries.front().role, looks::Role::dashboard); // no PC games tile
}

TEST_F(DesktopContentTest, TogetherTheyShareGames)
{
    context_.settings.pc_together = true;
    add("4D5307D5", "Disc Game");
    add("pc1", "Port Game", true);
    const auto all = looks::sections(context_);
    ASSERT_EQ(all.size(), 2u);
    EXPECT_EQ(all[0].kind, looks::Kind::games);
    ASSERT_EQ(all[0].entries.size(), 2u);
}

TEST_F(DesktopContentTest, GamesAreAddedOnTheTabThatHoldsPcGames)
{
    add("4D5307D5", "Disc Game");
    add("pc1", "Port Game", true);
    auto all = looks::sections(context_);
    EXPECT_FALSE(looks::adds_games(context_, all[0]));
    EXPECT_TRUE(looks::adds_games(context_, all[1]));
    context_.settings.pc_together = true;
    all = looks::sections(context_);
    EXPECT_TRUE(looks::adds_games(context_, all[0]));
}

// With none yet there is no tab to show a legend on, so the row stays.
TEST_F(DesktopContentTest, WithNoGamesAGameCanStillBeAdded)
{
    const auto all = looks::sections(context_);
    ASSERT_EQ(all.size(), 2u);
    EXPECT_EQ(all[0].kind, looks::Kind::retro);
    ASSERT_EQ(all[0].entries.size(), 1u);
    EXPECT_EQ(all[0].entries[0].action, looks::EntryAction::add_game);
}

// The legends put their words right beside the button's square.
TEST_F(DesktopContentTest, AKeyStaysInTheSquareOfItsButton)
{
    Settings settings;
    settings.device = Device::keyboard;
    for (const looks::Pad pad : {looks::Pad::confirm, looks::Pad::back, looks::Pad::square})
    {
        gfx::DrawList list;
        ASSERT_TRUE(looks::draw_face(list, fonts_, settings, pad, {100, 100, 40, 40}, true, 0.75f));
        for (const gfx::Instance &shape : list.instances())
        {
            EXPECT_GE(shape.rect[0], 99.0f);
            EXPECT_LE(shape.rect[0] + shape.rect[2], 141.0f);
        }
    }
}

TEST(DesktopHelp, NamesTheDesktopsTabsAndNoEmulators)
{
    const auto text = [](const std::vector<looks::HelpRow> &rows)
    {
        std::string all;
        for (const looks::HelpRow &row : rows)
            all += row.does + "|" + row.more + "\n";
        return all;
    };
    const std::string apart = text(looks::help_rows({"Blades"}, true, {false, false}));
    EXPECT_NE(apart.find("Favorites, Xbox 360, PC, Settings"), std::string::npos) << apart;
    EXPECT_EQ(apart.find("Emulators"), std::string::npos) << apart;
    const std::string keys = text(looks::help_rows({"Blades"}, true, {true, true}));
    EXPECT_NE(keys.find("Favorites, Games, Settings"), std::string::npos) << keys;
    EXPECT_EQ(keys.find("Buttons:"), std::string::npos) << keys;
    EXPECT_NE(keys.find("Move"), std::string::npos) << keys;
}

TEST(DesktopSettings, TogetherIsSaved)
{
    Settings settings;
    settings.pc_together = true;
    Settings back;
    ASSERT_TRUE(decode_settings(encode_settings(settings), &back));
    EXPECT_TRUE(back.pc_together);
}

TEST(DesktopSettings, TheWindowModeIsSavedAndOlderFilesStartWindowed)
{
    Settings settings;
    settings.window_mode = 2;
    std::string bytes = encode_settings(settings);
    Settings back;
    ASSERT_TRUE(decode_settings(bytes, &back));
    EXPECT_EQ(back.window_mode, 2);
    // Version 8 ended two bytes earlier.
    bytes.resize(bytes.size() - 7);
    bytes[0] = 8;
    ASSERT_TRUE(decode_settings(bytes, &back));
    EXPECT_EQ(back.window_mode, 0);
}

TEST(DesktopSettings, TheDiscAnimationIsSavedAndStartsOn)
{
    Settings settings;
    EXPECT_TRUE(settings.disc_animation);
    settings.disc_animation = false;
    std::string bytes = encode_settings(settings);
    Settings back;
    ASSERT_TRUE(decode_settings(bytes, &back));
    EXPECT_FALSE(back.disc_animation);
    // Version 9 ended two bytes earlier.
    bytes.resize(bytes.size() - 6);
    bytes[0] = 9;
    ASSERT_TRUE(decode_settings(bytes, &back));
    EXPECT_TRUE(back.disc_animation);
}

TEST(DesktopSettings, LookingForGameUpdatesIsSavedAndStartsOn)
{
    Settings settings;
    EXPECT_TRUE(settings.check_updates);
    settings.check_updates = false;
    std::string bytes = encode_settings(settings);
    Settings back;
    ASSERT_TRUE(decode_settings(bytes, &back));
    EXPECT_FALSE(back.check_updates);
    // Version 10 ended five bytes earlier.
    bytes.resize(bytes.size() - 5);
    bytes[0] = 10;
    ASSERT_TRUE(decode_settings(bytes, &back));
    EXPECT_TRUE(back.check_updates);
}

} // namespace
} // namespace hui
