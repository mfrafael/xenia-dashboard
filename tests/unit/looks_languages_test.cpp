// Dashboard looks - Tests for the language files (looks/languages.hpp).
// Copyright (C) 2026 mfrafael
// SPDX-License-Identifier: GPL-3.0-or-later

#include "core/save_file.hpp"
#include "looks/languages.hpp"

#include <gtest/gtest.h>

#include <string>
#include <vector>

namespace hui
{
namespace
{

TEST(Languages, ReadsAFileAndLeavesOutWhatWouldBreakASentence)
{
    std::string name;
    i18n::Words words;
    ASSERT_TRUE(looks::read_language("\xEF\xBB\xBF"
                                     R"({"language": "Deutsch", "words": {
        "Settings": "Einstellungen", "Sound": "", "Move to {0}": "Nach {0} verschieben",
        "Renamed to {0}": "Umbenannt", "Back": "{0}"}})",
                                     &name, &words));
    EXPECT_EQ(name, "Deutsch");
    EXPECT_EQ(words, (i18n::Words{{"Settings", "Einstellungen"},
                                  {"Move to {0}", "Nach {0} verschieben"}}));
    EXPECT_FALSE(looks::read_language("{\"language\": \"Deutsch\"}", &name, &words));
    EXPECT_FALSE(looks::read_language("{\"words\": {}}", &name, &words));
    EXPECT_FALSE(looks::read_language("{\"language\": ", &name, &words));
}

TEST(Languages, AFileInTheFolderIsALanguageAndThePlayersOwnWins)
{
    const std::string root = ::testing::TempDir() + "languages";
    for (const char *folder : {"", "/app", "/own"})
        save::ensure_directory(root + folder);
    const auto put = [&](const std::string &file, const std::string &name, const std::string &word)
    {
        save::write_atomic(root + file, "{\"language\": \"" + name +
                                            "\", \"words\": {\"Settings\": \"" + word + "\"}}");
    };
    put("/app/pt-BR.json", "Portugu\xC3\xAAs", "Ajustes");
    put("/own/pt-BR.json", "Portugu\xC3\xAAs",
        "Op\xC3\xA7\xC3\xB5"
        "es");
    put("/own/de.json", "Deutsch", "Einstellungen");
    put("/own/en.json", "Other", "Other"); // English is the app's own
    save::write_atomic(root + "/own/broken.json", "{");
    const std::vector<looks::Language> all =
        looks::find_languages({root + "/app", root + "/own", root + "/nowhere"});
    ASSERT_EQ(all.size(), 3u);
    EXPECT_EQ(all[0].code, "en");
    EXPECT_EQ(all[1].code, "de");
    EXPECT_EQ(all[2].code, "pt-BR");
    looks::speak(all, "pt-BR");
    EXPECT_EQ(i18n::tr("Settings"), "Op\xC3\xA7\xC3\xB5"
                                    "es");
    looks::speak(all, "de");
    EXPECT_EQ(i18n::tr("Settings"), "Einstellungen");
    EXPECT_EQ(i18n::tr(i18n::kOwnCode), "de");
    looks::speak(all, "gone");
    EXPECT_EQ(i18n::tr("Settings"), "Settings");
}

} // namespace
} // namespace hui
