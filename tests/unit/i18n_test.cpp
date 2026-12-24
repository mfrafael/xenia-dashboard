// ORION Media Center - Tests: sentences with blanks to fill.
// Copyright (C) 2026 BlackBearReloaded
// Copyright (C) 2026 mfrafael
// SPDX-License-Identifier: GPL-3.0-or-later

#include "core/i18n.hpp"

#include <gtest/gtest.h>

namespace hui
{
namespace
{

TEST(I18n, FillsTheBlanks)
{
    EXPECT_EQ(i18n::tr("Settings"), "Settings");
    EXPECT_EQ(i18n::trf("Renamed to {0}", {"Zed"}), "Renamed to Zed");
    EXPECT_EQ(i18n::trf("{1}: {0}", {"3", "9"}), "9: 3");
    EXPECT_EQ(i18n::trf("{0} and {2}", {"a"}), "a and {2}");
}

TEST(I18n, SaysTheLanguagesWordsAndEnglishForTheRest)
{
    i18n::set_words(
        {{"Settings", "Ajustes"}, {"{0} {1}, {2}", "{1} de {0} de {2}"}, {"Mar", "mar."}});
    EXPECT_EQ(i18n::tr("Settings"), "Ajustes");
    EXPECT_EQ(i18n::tr("Sound"), "Sound");
    EXPECT_EQ(i18n::date_text(2004, 3, 2), "2 de mar. de 2004");
    i18n::set_words({});
    EXPECT_EQ(i18n::tr("Settings"), "Settings");
    EXPECT_EQ(i18n::date_text(2004, 3, 2), "Mar 2, 2004");
    EXPECT_EQ(i18n::date_text(2004, 13, 2), "");
}

TEST(I18n, MakesAccentedLettersSmallToo)
{
    EXPECT_EQ(i18n::lowercase("Game Library 2"), "game library 2");
    EXPECT_EQ(i18n::lowercase("CONFIGURA\xC3\x87\xC3\x95"
                              "ES \xC3\x97"),
              "configura\xC3\xA7\xC3\xB5"
              "es \xC3\x97");
    EXPECT_EQ(i18n::lowercase("\xC5\xB9r\xC3\xB3"
                              "d\xC5\x81o \xD0\x98\xD0\xB3\xD1\x80\xD1\x8B"),
              "\xC5\xBAr\xC3\xB3"
              "d\xC5\x82o \xD0\xB8\xD0\xB3\xD1\x80\xD1\x8B");
}

} // namespace
} // namespace hui
