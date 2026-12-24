// Dashboard looks - Tests for the launch scene before a title starts (looks/launch.hpp).
// Copyright (C) 2026 mfrafael
// SPDX-License-Identifier: GPL-3.0-or-later

#include "concept_fixture.hpp"

#include "looks/content.hpp"
#include "core/save_file.hpp"
#include "looks/launch.hpp"
#include "orion/prefs.hpp"

#include <gtest/gtest.h>

#include <unistd.h>

#include <atomic>
#include <chrono>
#include <cstdio>
#include <string>
#include <thread>

namespace hui
{
namespace
{

class LooksLaunchTest : public testing::ConceptFixture
{
  protected:
    looks::Entry add(const char *id, library::Category category, const char *system = "")
    {
        library::Title title;
        title.id = id;
        title.name = id;
        title.category = category;
        title.system = system;
        if (*system != '\0')
            title.rom = std::string("/data/roms/") + id + ".gba";
        library_.titles.push_back(title);
        looks::Entry entry;
        entry.title = id;
        entry.title_at = static_cast<int>(library_.titles.size()) - 1;
        return entry;
    }

    app::Feedback feedback;
};

// Off the console nothing starts, but a game's scene shows (for pictures),
// plays its length and ends; the app is not asked to close.
TEST_F(LooksLaunchTest, AGamePlaysTheSceneOffTheConsole)
{
    looks::Launcher launcher;
    launcher.press(context_, add("PPSA00001", library::Category::game), feedback);
    EXPECT_TRUE(launcher.playing());
    for (int i = 0; i < 200; ++i)
        launcher.update(context_, 1.0f / 60.0f);
    EXPECT_FALSE(launcher.playing());
    EXPECT_FALSE(context_.exit_requested);
}

TEST_F(LooksLaunchTest, AnEmulatorGameHasTheSceneToo)
{
    looks::Launcher launcher;
    launcher.press(context_, add("GBA", library::Category::game, "Nintendo - Game Boy Advance"),
                   feedback);
    EXPECT_TRUE(launcher.playing());
}

TEST_F(LooksLaunchTest, AnAppAndReducedMotionHaveNone)
{
    looks::Launcher launcher;
    launcher.press(context_, add("PPSA00002", library::Category::app), feedback);
    EXPECT_FALSE(launcher.playing());
    settings_.reduced_motion = true;
    launcher.press(context_, add("PPSA00003", library::Category::game), feedback);
    EXPECT_FALSE(launcher.playing());
}

// LaunchBox's disc goes into the scene only when the player asked for discs
// (Settings, Metadata) and one was saved.
TEST_F(LooksLaunchTest, DiscPictureOnlyWhenChosenAndThere)
{
    library_.state_dir = ::testing::TempDir() + "looks-launch-disc";
    const std::string discs = library_.state_dir + "/launchbox-art/disc";
    ASSERT_TRUE(save::ensure_directory(library_.state_dir));
    ASSERT_TRUE(save::ensure_directory(library_.state_dir + "/launchbox-art"));
    ASSERT_TRUE(save::ensure_directory(discs));
    std::remove((library_.state_dir + "/library.json").c_str());
    std::remove((discs + "/rom-00000000aaaa.png").c_str());
    add("rom-00000000aaaa", library::Category::game, "Sony - PlayStation");
    const library::Title &title = library_.titles.back();

    EXPECT_EQ(looks::disc_picture(context_, title), "");
    ASSERT_TRUE(save::write_atomic(discs + "/rom-00000000aaaa.png", "png").empty());
    EXPECT_EQ(looks::disc_picture(context_, title), ""); // discs are off
    orion::LibraryPrefs prefs = orion::load_prefs(library_.state_dir);
    prefs.art_discs = true;
    ASSERT_TRUE(orion::save_prefs(library_.state_dir, prefs));
    EXPECT_EQ(looks::disc_picture(context_, title), discs + "/rom-00000000aaaa.png");
    EXPECT_EQ(looks::cart_picture(context_, title), ""); // carts are off, and none saved
}

// A cartridge's front, taller than a label, gives the label its middle.
TEST(LooksLaunchLabel, CartFrontIsCroppedToTheLabel)
{
    const gfx::Rect uv = looks::label_uv(400, 800);
    EXPECT_FLOAT_EQ(uv.w, 1.0f);
    EXPECT_LT(uv.h, 1.0f);
    EXPECT_NEAR(uv.y + uv.h / 2.0f, 0.5f, 1e-4f);
    const gfx::Rect wide = looks::label_uv(1600, 400);
    EXPECT_FLOAT_EQ(wide.h, 1.0f);
    EXPECT_NEAR(wide.x + wide.w / 2.0f, 0.5f, 1e-4f);
}

} // namespace
} // namespace hui
