// ORION Media Center - Save container and atomic write tests.
// Copyright (C) 2026 BlackBearReloaded
// Copyright (C) 2026 mfrafael
// SPDX-License-Identifier: GPL-3.0-or-later

#include "core/save_file.hpp"
#include "core/settings.hpp"

#include <gtest/gtest.h>

#include <sys/stat.h>
#include <unistd.h>

#include <filesystem>

#include <algorithm>
#include <cstdlib>
#include <string>
#include <unistd.h>
#include <vector>

namespace
{

using hui::save::Kind;

TEST(SaveFile, LeavesFilesAndFoldersOpenToAnFtpServer)
{
    const std::string root = ::testing::TempDir() + "hui-open-up";
    hui::save::remove_tree(root);
    const mode_t before = ::umask(022); // what most processes run with
    ASSERT_TRUE(hui::save::ensure_directory(root));
    ASSERT_TRUE(hui::save::write_atomic(root + "/keys.txt", "k").empty());
    struct stat info = {};
    ASSERT_EQ(::stat(root.c_str(), &info), 0);
    EXPECT_EQ(info.st_mode & 07777, 0777u);
    ASSERT_EQ(::stat((root + "/keys.txt").c_str(), &info), 0);
    EXPECT_EQ(info.st_mode & 07777, 0666u);
    ::umask(before);
    hui::save::remove_tree(root);
}

TEST(SaveFile, Crc32MatchesReferenceVector)
{
    EXPECT_EQ(hui::save::crc32("123456789"), 0xcbf43926u);
    EXPECT_EQ(hui::save::crc32(""), 0u);
}

TEST(SaveFile, RoundTripsPayloadAndVersion)
{
    const std::string payload("game\0state", 10);
    const std::string encoded = hui::save::encode(Kind::game, 3, payload);
    const auto decoded = hui::save::decode(Kind::game, encoded);
    ASSERT_TRUE(decoded.ok) << decoded.error;
    EXPECT_EQ(decoded.version, 3);
    EXPECT_EQ(decoded.payload, payload);
}

TEST(SaveFile, RejectsCorruptionTruncationKindAndTrailingBytes)
{
    const std::string encoded = hui::save::encode(Kind::settings, 1, "volume=7");
    std::string flipped = encoded;
    flipped[14] ^= 0x01;
    EXPECT_FALSE(hui::save::decode(Kind::settings, flipped).ok);
    EXPECT_FALSE(hui::save::decode(Kind::settings, encoded.substr(0, encoded.size() - 1)).ok);
    EXPECT_FALSE(hui::save::decode(Kind::settings, encoded + "x").ok);
    EXPECT_FALSE(hui::save::decode(Kind::stats, encoded).ok);
    EXPECT_FALSE(hui::save::decode(Kind::settings, "HUIL").ok);
    EXPECT_FALSE(hui::save::decode(Kind::settings, "").ok);
}

TEST(SaveFile, AQuickWriteReplacesTheFileToo)
{
    char directory[] = "/tmp/hui-save-XXXXXX";
    ASSERT_NE(mkdtemp(directory), nullptr);
    const std::string path = std::string(directory) + "/log.txt";
    EXPECT_EQ(hui::save::write_quick(path, "first"), "");
    EXPECT_EQ(hui::save::write_quick(path, "second"), "");
    std::string data;
    ASSERT_TRUE(hui::save::read_file(path, &data));
    EXPECT_EQ(data, "second");
    EXPECT_NE(access((path + ".tmp").c_str(), F_OK), 0);
}

TEST(SaveFile, WritesAtomicallyAndReadsBack)
{
    char directory[] = "/tmp/hui-save-XXXXXX";
    ASSERT_NE(mkdtemp(directory), nullptr);
    const std::string root = std::string(directory) + "/data";
    ASSERT_TRUE(hui::save::ensure_directory(root));
    ASSERT_TRUE(hui::save::ensure_directory(root));
    const std::string path = root + "/settings.bin";

    EXPECT_EQ(hui::save::write_atomic(path, "first"), "");
    EXPECT_EQ(hui::save::write_atomic(path, "second"), "");
    std::string data;
    ASSERT_TRUE(hui::save::read_file(path, &data));
    EXPECT_EQ(data, "second");
    EXPECT_NE(access((path + ".tmp").c_str(), F_OK), 0);
    EXPECT_FALSE(hui::save::read_file(root + "/missing.bin", &data));
    EXPECT_FALSE(hui::save::read_file(path, &data, 3));

    unlink(path.c_str());
    rmdir(root.c_str());
    rmdir(directory);
}

// A string grown by doubling holds up to three times a large file while it
// is copied over; the console's heap is of a fixed size.
TEST(SaveFile, ReadsALargeFileIntoAStringOfItsSize)
{
    const std::string path = ::testing::TempDir() + "large.bin";
    ASSERT_EQ(hui::save::write_atomic(path, std::string(300'000, 'x')), "");
    std::string data;
    ASSERT_TRUE(hui::save::read_file(path, &data));
    EXPECT_EQ(data.size(), 300'000u);
    EXPECT_LE(data.capacity(), data.size() + 64u); // the allocator's rounding
}

// What the versions before 6 wrote: no language, and no endless scrolling.
std::string before_language(const hui::Settings &settings)
{
    std::string data = hui::encode_settings(settings);
    data.resize(data.size() - 10 - settings.language.size()); // nor anything newer
    return data;
}

TEST(Settings, RoundTripsEveryField)
{
    hui::Settings settings;
    settings.music_volume = 3;
    settings.sfx_volume = 9;
    settings.ui_volume = 1;
    settings.reduced_motion = true;
    settings.swap_confirm = true;
    settings.show_fps = true;
    settings.haptics = false;
    settings.light_bar = false;
    settings.resolution = 1;
    settings.hint_size = 2;
    settings.concept_index = 7;
    settings.title_volume = 9;
    settings.title_order = 4;
    settings.language = "pt-BR";
    settings.endless = true;
    hui::Settings read;
    ASSERT_TRUE(hui::decode_settings(hui::encode_settings(settings), &read));
    EXPECT_EQ(read.music_volume, 3);
    EXPECT_EQ(read.sfx_volume, 9);
    EXPECT_EQ(read.ui_volume, 1);
    EXPECT_TRUE(read.reduced_motion);
    EXPECT_TRUE(read.swap_confirm);
    EXPECT_TRUE(read.show_fps);
    EXPECT_FALSE(read.haptics);
    EXPECT_FALSE(read.light_bar);
    EXPECT_EQ(read.resolution, 1);
    EXPECT_EQ(read.hint_size, 2);
    EXPECT_EQ(read.concept_index, 7);
    EXPECT_EQ(read.title_volume, 9);
    EXPECT_EQ(read.title_order, 4);
    EXPECT_EQ(read.language, "pt-BR");
    EXPECT_TRUE(read.endless);
    EXPECT_FLOAT_EQ(hui::Settings::gain(10), 1.0f);
    EXPECT_FLOAT_EQ(hui::Settings::gain(0), 0.0f);
}

// A file from before the title music volume (version 1) still reads, the
// new volume at its default.
TEST(Settings, ReadsTheFormatBeforeTitleVolume)
{
    hui::Settings settings;
    settings.music_volume = 3;
    std::string data = before_language(settings);
    data[0] = 1;                  // version 1
    data.resize(data.size() - 3); // which had no boot video, glyphs or intro,
    data.pop_back();              // no title order
    data.pop_back();              // and no title volume
    hui::Settings read;
    ASSERT_TRUE(hui::decode_settings(data, &read));
    EXPECT_EQ(read.music_volume, 3);
    EXPECT_EQ(read.title_volume, hui::Settings{}.title_volume);
}

TEST(Settings, ReadsTheFormatBeforeTitleOrder)
{
    hui::Settings settings;
    settings.title_volume = 9;
    std::string data = before_language(settings);
    data[0] = 2;                  // version 2
    data.resize(data.size() - 3); // which had no boot video, glyphs or intro
    data.pop_back();              // and no title order
    hui::Settings read;
    ASSERT_TRUE(hui::decode_settings(data, &read));
    EXPECT_EQ(read.title_volume, 9);
    EXPECT_EQ(read.title_order, hui::Settings{}.title_order);
}

TEST(Settings, ReadsTheFormatBeforeEndlessScrolling)
{
    hui::Settings settings;
    settings.language = "pt-BR";
    std::string data = hui::encode_settings(settings);
    data[0] = 6;                  // version 6
    data.resize(data.size() - 9); // nothing added after the language
    hui::Settings read;
    ASSERT_TRUE(hui::decode_settings(data, &read));
    EXPECT_EQ(read.language, "pt-BR");
    EXPECT_FALSE(read.endless);
}

TEST(Settings, ClampsOutOfRangeValuesAndRejectsGarbage)
{
    std::string data = hui::encode_settings(hui::Settings{});
    data[1] = 99;  // music volume
    data[9] = 99;  // resolution
    data[10] = 99; // hint size
    hui::Settings read;
    ASSERT_TRUE(hui::decode_settings(data, &read));
    EXPECT_EQ(read.music_volume, 10);
    EXPECT_EQ(read.resolution, hui::Settings::kResolutionCount - 1);
    EXPECT_EQ(read.hint_size, 2);

    hui::Settings untouched;
    untouched.music_volume = 2;
    EXPECT_FALSE(hui::decode_settings("", &untouched));
    EXPECT_FALSE(hui::decode_settings(data.substr(0, 5), &untouched));
    data[0] = 77; // unknown version
    EXPECT_FALSE(hui::decode_settings(data, &untouched));
    EXPECT_EQ(untouched.music_volume, 2);
}

TEST(SaveFile, RemovesATreeButNothingOutsideIt)
{
    const std::filesystem::path root = std::filesystem::temp_directory_path() / "hui-remove-tree";
    std::filesystem::remove_all(root);
    std::filesystem::create_directories(root / "stage/assets/audio");
    std::filesystem::create_directories(root / "keep");
    hui::save::write_atomic((root / "stage/eboot.bin").string(), "eboot");
    hui::save::write_atomic((root / "stage/assets/audio/song.ogg").string(), "ogg");
    hui::save::write_atomic((root / "keep/log.txt").string(), "log");
    EXPECT_TRUE(hui::save::remove_tree((root / "stage").string()));
    EXPECT_FALSE(std::filesystem::exists(root / "stage"));
    EXPECT_TRUE(std::filesystem::exists(root / "keep/log.txt"));
    EXPECT_TRUE(hui::save::remove_tree((root / "stage").string())); // already gone
    EXPECT_FALSE(hui::save::remove_tree("relative/path"));
    EXPECT_FALSE(hui::save::remove_tree("/"));
    EXPECT_FALSE(hui::save::remove_tree((root / "keep/../keep").string()));
    EXPECT_TRUE(std::filesystem::exists(root / "keep/log.txt"));
    std::filesystem::remove_all(root);
}

TEST(SaveFile, ListFilesPrefersTheIndex)
{
    const std::string dir = ::testing::TempDir() + "hui_list_files";
    ASSERT_TRUE(hui::save::ensure_directory(dir));
    ::unlink((dir + "/index.txt").c_str());
    ASSERT_EQ(hui::save::write_atomic(dir + "/b.wav", "x"), "");
    ASSERT_EQ(hui::save::write_atomic(dir + "/a.wav", "x"), "");
    std::vector<std::string> listed = hui::save::list_files(dir);
    std::sort(listed.begin(), listed.end());
    EXPECT_EQ(listed, (std::vector<std::string>{"a.wav", "b.wav"}));

    ASSERT_EQ(hui::save::write_atomic(dir + "/index.txt", "one.ogg\r\ntwo.ogg\n\n../x\n"), "");
    EXPECT_EQ(hui::save::list_files(dir), (std::vector<std::string>{"one.ogg", "two.ogg"}));
    EXPECT_TRUE(hui::save::list_files(dir + "/missing").empty());
}

TEST(SaveFile, ListsADirectorySortedWithItsFolders)
{
    const std::string dir = std::string(HUI_SOURCE_DIR) + "/tests/fixtures/library/homebrew";
    const std::vector<hui::save::DirectoryEntry> entries = hui::save::list_directory(dir);
    ASSERT_GE(entries.size(), 10u);
    EXPECT_TRUE(std::is_sorted(entries.begin(), entries.end(),
                               [](const auto &a, const auto &b) { return a.name < b.name; }));
    const auto find = [&](const std::string &name)
    {
        return std::find_if(entries.begin(), entries.end(),
                            [&](const auto &entry) { return entry.name == name; });
    };
    ASSERT_NE(find("PPSA90101"), entries.end());
    EXPECT_TRUE(find("PPSA90101")->directory);
    ASSERT_NE(find("readme.txt"), entries.end());
    EXPECT_FALSE(find("readme.txt")->directory);
    EXPECT_EQ(find("."), entries.end());
    EXPECT_EQ(find(".."), entries.end());
    EXPECT_TRUE(hui::save::list_directory(dir + "/missing").empty());
}

TEST(SaveFile, AnAbsolutePathStartsAtARootOfEitherSystem)
{
    EXPECT_TRUE(hui::save::is_absolute("/home/x"));
    EXPECT_TRUE(hui::save::is_absolute("C:/Games"));
    EXPECT_TRUE(hui::save::is_absolute("d:/x"));
    EXPECT_FALSE(hui::save::is_absolute("games/x"));
    EXPECT_FALSE(hui::save::is_absolute("C:games"));
    EXPECT_FALSE(hui::save::is_absolute(""));
    // Never a whole drive.
    EXPECT_FALSE(hui::save::remove_tree("C:/"));
}

} // namespace

// Version 4 keeps the dashboard looks' boot video and button names.
TEST(Settings, VersionFourKeepsBootVideoAndGlyphs)
{
    hui::Settings settings;
    settings.boot_video = false;
    settings.xbox_glyphs = false;
    hui::Settings read;
    ASSERT_TRUE(hui::decode_settings(hui::encode_settings(settings), &read));
    EXPECT_FALSE(read.boot_video);
    EXPECT_FALSE(read.xbox_glyphs);
}

// Version 5 keeps which opening plays: the classic one or the Kinect one.
TEST(Settings, VersionFiveKeepsTheBootIntro)
{
    hui::Settings settings;
    settings.boot_intro = 1;
    hui::Settings read;
    ASSERT_TRUE(hui::decode_settings(hui::encode_settings(settings), &read));
    EXPECT_EQ(read.boot_intro, 1);
}

TEST(Settings, VersionFiveFileStaysInEnglish)
{
    hui::Settings settings;
    settings.boot_intro = 1;
    std::string data = before_language(settings);
    data[0] = 5;
    hui::Settings read;
    ASSERT_TRUE(hui::decode_settings(data, &read));
    EXPECT_EQ(read.boot_intro, 1);
    EXPECT_EQ(read.language, "en");
}

TEST(Settings, VersionFourFileGetsTheClassicIntro)
{
    hui::Settings settings;
    settings.boot_intro = 1;
    std::string data = before_language(settings);
    data[0] = 4;
    data.pop_back(); // no intro
    hui::Settings read;
    ASSERT_TRUE(hui::decode_settings(data, &read));
    EXPECT_EQ(read.boot_intro, 0);
}

TEST(Settings, VersionThreeFileGetsTheDefaults)
{
    hui::Settings settings;
    settings.boot_video = false;
    settings.xbox_glyphs = false;
    std::string data = before_language(settings);
    data[0] = 3;
    data.pop_back(); // no intro
    data.pop_back(); // no glyphs
    data.pop_back(); // and no boot video
    hui::Settings read;
    ASSERT_TRUE(hui::decode_settings(data, &read));
    EXPECT_TRUE(read.boot_video);
    EXPECT_TRUE(read.xbox_glyphs);
}

// A log line goes on the end, after the time, and the earlier lines stay.
TEST(SaveFile, AppendsLogLines)
{
    const std::string path = ::testing::TempDir() + "append-log.txt";
    std::remove(path.c_str());
    hui::save::append_log(path, "first");
    hui::save::append_log(path, "second");
    hui::save::append_log("", "nowhere");
    std::string text;
    ASSERT_TRUE(hui::save::read_file(path, &text));
    const std::size_t first = text.find("  first\n");
    const std::size_t second = text.find("  second\n");
    ASSERT_NE(first, std::string::npos);
    ASSERT_NE(second, std::string::npos);
    EXPECT_LT(first, second);
}

TEST(Settings, TheDashboardUpdatesItselfUnlessToldOtherwise)
{
    EXPECT_EQ(hui::Settings{}.app_updates, 2);
}

TEST(Settings, TheMusicPlaysAsLoudAsTheOneDotXsUnlessTurnedOff)
{
    hui::Settings settings;
    EXPECT_EQ(settings.music_volume, hui::Settings::kMusicLevel);
    EXPECT_NEAR(settings.music_gain(), 0.5f, 0.02f); // 0.2 with the player's 40%
    settings.music_volume = 4; // saved by a trial version: on is on
    EXPECT_NEAR(settings.music_gain(), 0.5f, 0.02f);
}
