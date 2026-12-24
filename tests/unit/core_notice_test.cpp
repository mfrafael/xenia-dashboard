// Xenia Dashboard - Tests for how long a notification stays.
// Copyright (C) 2026 mfrafael
// SPDX-License-Identifier: GPL-3.0-or-later

#include "core/settings.hpp"

#include <gtest/gtest.h>

namespace hui
{
namespace
{

TEST(Notices, StayAsLongAsAskedOrNotAtAll)
{
    EXPECT_FLOAT_EQ(notice_seconds(Settings{}.notice_halves, false), 5.0f);
    EXPECT_FLOAT_EQ(notice_seconds(3, false), 1.5f);
    EXPECT_FLOAT_EQ(notice_seconds(0, false), 0.0f);
    // A game that did not start is told all the same.
    EXPECT_FLOAT_EQ(notice_seconds(0, true), 5.0f);
    EXPECT_FLOAT_EQ(notice_seconds(1, true), 5.0f);
}

TEST(Notices, TheChoiceIsKept)
{
    Settings chosen;
    chosen.notice_halves = 3;
    Settings read;
    ASSERT_TRUE(decode_settings(encode_settings(chosen), &read));
    EXPECT_EQ(read.notice_halves, 3);
}

} // namespace
} // namespace hui
