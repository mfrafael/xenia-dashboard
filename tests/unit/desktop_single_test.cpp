// Xenia Dashboard - Tests for one copy of the app at a time.
// Copyright (C) 2026 mfrafael
// SPDX-License-Identifier: GPL-3.0-or-later

#include "../../host/desktop/single.hpp"

#include "core/save_file.hpp"

#include <gtest/gtest.h>

#include <string>

namespace hui
{
namespace
{

TEST(DesktopSingle, ASecondCopyHandsOverToTheFirst)
{
    const std::string folder = ::testing::TempDir() + "single";
    save::ensure_directory(folder);
    desktop::Single first;
    ASSERT_TRUE(first.claim(folder, ""));
    EXPECT_FALSE(first.asked().has_value());
    desktop::Single second;
    EXPECT_FALSE(second.claim(folder, "leave-123"));
    const auto token = first.asked();
    ASSERT_TRUE(token.has_value());
    EXPECT_EQ(*token, "leave-123");
    EXPECT_FALSE(first.asked().has_value());
    // Asked with nothing to hand over: still asked.
    desktop::Single third;
    EXPECT_FALSE(third.claim(folder, ""));
    EXPECT_TRUE(first.asked().has_value());
}

TEST(DesktopSingle, TheFolderIsFreeOnceTheAppIsClosed)
{
    const std::string folder = ::testing::TempDir() + "single-closed";
    save::ensure_directory(folder);
    {
        desktop::Single first;
        ASSERT_TRUE(first.claim(folder, ""));
    }
    desktop::Single next;
    EXPECT_TRUE(next.claim(folder, ""));
}

} // namespace
} // namespace hui
