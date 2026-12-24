// ORION Media Center - Tests: which drive a path is on, and sizes.
// Copyright (C) 2026 BlackBearReloaded
// Copyright (C) 2026 mfrafael
// SPDX-License-Identifier: GPL-3.0-or-later

#include "orion/drives.hpp"

#include <gtest/gtest.h>

#include <string>
#include <vector>

namespace hui
{
namespace
{

constexpr std::uint64_t kGb = 1000ull * 1000ull * 1000ull;

// A title counts on the drive its folder, image or game file is on; the
// console's own folders are its storage.
TEST(Drives, TellsWhichDriveAPathIsOn)
{
    EXPECT_EQ(orion::drive_of("/mnt/usb1/homebrew/PPSA07570-app"), "/mnt/usb1");
    EXPECT_EQ(orion::drive_of("/mnt/ext0/homebrew/game.ffpfsc"), "/mnt/ext0");
    EXPECT_EQ(orion::drive_of("/mnt/usb0"), "/mnt/usb0");
    EXPECT_EQ(orion::drive_of("/data/homebrew/PPSA99062"), "/data");
    EXPECT_EQ(orion::drive_of("/user/app/PPSA01234"), "/data");
    EXPECT_EQ(orion::drive_of("/database"), ""); // not /data
    EXPECT_EQ(orion::drive_of(""), "");
}

TEST(Drives, WritesSizesAsDrivesAreSold)
{
    EXPECT_EQ(orion::format_bytes(512ull * 1000 * 1000), "512 MB");
    EXPECT_EQ(orion::format_bytes(312 * kGb), "312 GB");
    EXPECT_EQ(orion::format_bytes(1800 * kGb), "1.8 TB");
    EXPECT_EQ(orion::format_bytes(0), "0 MB");
    EXPECT_EQ(orion::format_bytes(148000), "148 KB"); // an ELF program
    EXPECT_EQ(orion::format_bytes(12), "1 KB");
}

} // namespace
} // namespace hui
