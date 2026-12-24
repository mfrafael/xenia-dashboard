// ORION Media Center - Tests: names folded for comparison, and text for a URL.
// Copyright (C) 2026 BlackBearReloaded
// Copyright (C) 2026 mfrafael
// SPDX-License-Identifier: GPL-3.0-or-later

#include "library/art_match.hpp"

#include <gtest/gtest.h>

namespace hui
{
namespace
{

TEST(ArtMatch, FoldsTheNamesOfOneGameToOneKey)
{
    using library::art_key;
    EXPECT_EQ(art_key("Legend of Zelda, The - The Minish Cap (USA)"), "legendofzeldatheminishcap");
    EXPECT_EQ(art_key("The Legend of Zelda - The Minish Cap (U)"), "legendofzeldatheminishcap");
    EXPECT_EQ(art_key("3055 - Chrono Trigger (U)(XenoPhobia)"), art_key("Chrono Trigger [!]"));
    EXPECT_EQ(art_key("Ratchet & Clank"), "ratchetandclank");
    EXPECT_EQ(art_key("(USA)"), "");
}

// A sequel's number is a figure in one place and a Roman numeral in another.
TEST(ArtMatch, WritesANamesNumbersTheOtherWay)
{
    using library::other_numerals;
    EXPECT_EQ(other_numerals("Lantern Hero 3 - Up"), "Lantern Hero III - Up");
    EXPECT_EQ(other_numerals("Lantern Hero III - Up"), "Lantern Hero 3 - Up");
    EXPECT_EQ(other_numerals("Lantern Hero IV"), "Lantern Hero 4");
    EXPECT_EQ(other_numerals("Lantern Hero 10"), "Lantern Hero X");
    EXPECT_EQ(other_numerals("Lantern Hero 2, The"), "Lantern Hero II, The");
    // A letter alone is as often a letter: "Lantern X" is not "Lantern 10".
    EXPECT_EQ(other_numerals("Lantern X"), "");
    EXPECT_EQ(other_numerals("Lantern I"), "");
    // Nor is a year, a first word or a part of a word a sequel's number.
    EXPECT_EQ(other_numerals("Lantern 2004"), "");
    EXPECT_EQ(other_numerals("3 Lanterns"), "");
    EXPECT_EQ(other_numerals("Lantern 3D"), "");
    EXPECT_EQ(other_numerals("Lantern 2.5"), "");
    EXPECT_EQ(other_numerals("Lantern"), "");
}

TEST(ArtMatch, EncodesUrls)
{
    EXPECT_EQ(library::url_encode("Nintendo - Nintendo DS"), "Nintendo%20-%20Nintendo%20DS");
    EXPECT_EQ(library::url_encode("A&B (USA).png"), "A%26B%20%28USA%29.png");
}

} // namespace
} // namespace hui
