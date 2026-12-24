// Xenia Dashboard - Tests for animations: chosen, or as the computer asks.
// Copyright (C) 2026 mfrafael
// SPDX-License-Identifier: GPL-3.0-or-later

#include "../../host/desktop/games.hpp"

#include "core/save_file.hpp"
#include "core/settings.hpp"

#include <gtest/gtest.h>

#include <string>

namespace hui
{
namespace
{

TEST(Motion, TheChoiceAndTheComputerDecide)
{
    Settings s;
    s.system_reduces = true;
    apply_motion(s);
    EXPECT_FALSE(s.reduced_motion); // on, whatever the computer asks
    s.animations = 1;
    apply_motion(s);
    EXPECT_TRUE(s.reduced_motion);
    s.system_reduces = false;
    apply_motion(s);
    EXPECT_FALSE(s.reduced_motion);
    s.animations = 2;
    apply_motion(s);
    EXPECT_TRUE(s.reduced_motion);
    Settings read;
    ASSERT_TRUE(decode_settings(encode_settings(s), &read));
    EXPECT_EQ(read.animations, 2);
    EXPECT_TRUE(read.reduced_motion);
}

TEST(Wallpaper, TheChoiceIsKept)
{
    Settings chosen;
    chosen.wallpaper = 4;
    Settings read;
    ASSERT_TRUE(decode_settings(encode_settings(chosen), &read));
    EXPECT_EQ(read.wallpaper, 4);
}

TEST(Motion, KdeAndGtkSayWhetherTheComputerDoesWithout)
{
    const std::string config = ::testing::TempDir() + "motion";
    save::ensure_directory(config);
    save::ensure_directory(config + "/gtk-3.0");
    ASSERT_EQ(save::write_atomic(config + "/gtk-3.0/settings.ini", "[Settings]\n"), "");
    ASSERT_EQ(save::write_atomic(config + "/kdeglobals",
                                 "[KDE]\nAnimationDurationFactor=0.5\n"),
              "");
    EXPECT_FALSE(desktop::reduces_motion(config));
    ASSERT_EQ(save::write_atomic(config + "/kdeglobals", "[KDE]\nAnimationDurationFactor=0\n"), "");
    EXPECT_TRUE(desktop::reduces_motion(config));
    ASSERT_EQ(save::write_atomic(config + "/kdeglobals", ""), "");
    ASSERT_EQ(save::write_atomic(config + "/gtk-3.0/settings.ini",
                                 "[Settings]\ngtk-enable-animations = false\n"),
              "");
    EXPECT_TRUE(desktop::reduces_motion(config));
}

} // namespace
} // namespace hui
