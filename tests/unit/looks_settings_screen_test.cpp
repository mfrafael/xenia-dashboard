// Dashboard looks - Tests for the Settings screen (looks/settings_screen.hpp).
// Copyright (C) 2026 mfrafael
// SPDX-License-Identifier: GPL-3.0-or-later

#include "concept_fixture.hpp"

#include "core/save_file.hpp"
#include "looks/content.hpp"
#include "looks/metadata_sources.hpp"
#include "looks/more.hpp"
#include "looks/settings_screen.hpp"
#include "orion/prefs.hpp"
#include "orion/steamgriddb.hpp"

#include <gtest/gtest.h>

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <set>
#include <string>
#include <thread>

namespace hui
{
namespace
{

class SettingsScreenTest : public testing::ConceptFixture
{
  protected:
    bool step(const InputFrame &input)
    {
        feedback_.clear();
        return screen_.update(context_, input, nullptr, 1.0f / 60.0f, feedback_);
    }
    bool played(audio::Cue cue) const
    {
        return std::any_of(feedback_.cues.begin(), feedback_.cues.end(),
                           [cue](const audio::CueEvent &event) { return event.cue == cue; });
    }

    // A library folder of its own, with no prefs yet.
    void fresh_state(const char *name)
    {
        library_.state_dir = ::testing::TempDir() + name;
        ASSERT_TRUE(save::ensure_directory(library_.state_dir));
        std::remove((library_.state_dir + "/library.json").c_str());
    }
    void add_game(const char *id, const char *system)
    {
        library::Title title;
        title.id = id;
        title.name = "Tin Orchard";
        title.system = system;
        library_.titles.push_back(title);
    }
    std::string row_label(int index) const
    {
        return screen_.row_label(index);
    }

    looks::SettingsScreen screen_;
};

TEST_F(SettingsScreenTest, OpensOnTheTilesPage)
{
    settings_.sfx_volume = 4;
    screen_.open(context_, looks::Role::sound, feedback_);
    EXPECT_TRUE(screen_.is_open());
    step(nav(Direction::down)); // past the music
    EXPECT_TRUE(step(nav(Direction::right)));
    EXPECT_EQ(settings_.sfx_volume, 5);
    EXPECT_TRUE(context_.settings_changed);
}

// Chosen, the page itself is in it at once.
TEST_F(SettingsScreenTest, LanguageIsChosenInSystem)
{
    const std::string file = ::testing::TempDir() + "xx.json";
    save::write_atomic(file, R"({"language": "Xx", "words": {"Language": "Yy"}})");
    context_.languages = {{"en", "English", ""}, {"xx", "Xx", file}};
    screen_.open(context_, looks::Role::system, feedback_);
    int last = 0;
    while (last < screen_.row_count() && row_label(last) != "Language")
        ++last;
    ASSERT_LT(last, screen_.row_count());
    while (screen_.focus() != last)
        step(nav(Direction::down));
    context_.settings_changed = false;
    step(nav(Direction::right));
    EXPECT_EQ(settings_.language, "xx");
    EXPECT_TRUE(context_.settings_changed);
    EXPECT_TRUE(context_.language_changed);
    EXPECT_EQ(row_label(last), "Yy");
    step(nav(Direction::left));
    EXPECT_EQ(settings_.language, "en");
    EXPECT_EQ(row_label(last), "Language");
}

TEST_F(SettingsScreenTest, EndlessScrollingIsOffUntilChosen)
{
    screen_.open(context_, looks::Role::system, feedback_);
    while (row_label(screen_.focus()) != "Endless scrolling")
    {
        const int at = screen_.focus();
        step(nav(Direction::down));
        ASSERT_NE(screen_.focus(), at);
    }
    EXPECT_FALSE(settings_.endless);
    context_.settings_changed = false;
    step(nav(Direction::right));
    EXPECT_TRUE(settings_.endless);
    EXPECT_TRUE(context_.settings_changed);
    step(nav(Direction::left));
    EXPECT_FALSE(settings_.endless);
}

// A controller has no window to close: System ends with leaving.
TEST_F(SettingsScreenTest, ExitToDesktopIsTheLastRowOfSystem)
{
    screen_.open(context_, looks::Role::system, feedback_);
    while (row_label(screen_.focus()) != "Exit to desktop")
    {
        const int at = screen_.focus();
        step(nav(Direction::down));
        ASSERT_NE(screen_.focus(), at);
    }
    EXPECT_EQ(screen_.focus(), screen_.row_count() - 1);
    EXPECT_EQ(context_.request.kind, app::HostRequest::none);
    step(press(Action::confirm));
    EXPECT_EQ(context_.request.kind, app::HostRequest::quit);
}

// On a computer, where PC games go is one more choice of System.
TEST_F(SettingsScreenTest, PcGamesAreChosenInSystemOnADesktop)
{
    screen_.open(context_, looks::Role::system, feedback_);
    while (row_label(screen_.focus()) != "PC games")
    {
        const int at = screen_.focus();
        step(nav(Direction::down));
        ASSERT_NE(screen_.focus(), at);
    }
    EXPECT_EQ(screen_.row_choice(screen_.focus()), "Separate");
    step(nav(Direction::right));
    EXPECT_TRUE(settings_.pc_together);
    EXPECT_EQ(context_.request.kind, app::HostRequest::toggle_pc);
    EXPECT_EQ(screen_.row_choice(screen_.focus()), "Together");
}

// The window's three ways, on a computer only.
TEST_F(SettingsScreenTest, TheWindowModeIsChosenInSystemOnADesktop)
{
    const auto has = [this]
    {
        for (int i = 0; i < screen_.row_count(); ++i)
            if (row_label(i) == "Display mode")
                return true;
        return false;
    };
    screen_.open(context_, looks::Role::system, feedback_);
    ASSERT_TRUE(has());
    while (row_label(screen_.focus()) != "Display mode")
    {
        const int at = screen_.focus();
        step(nav(Direction::down));
        ASSERT_NE(screen_.focus(), at);
    }
    EXPECT_EQ(screen_.row_choice(screen_.focus()), "Windowed");
    step(nav(Direction::right));
    EXPECT_EQ(screen_.row_choice(screen_.focus()), "Borderless fullscreen");
    EXPECT_EQ(settings_.window_mode, 1);
    step(nav(Direction::right));
    EXPECT_EQ(screen_.row_choice(screen_.focus()), "Exclusive fullscreen");
    EXPECT_EQ(settings_.window_mode, 2);
    EXPECT_TRUE(context_.settings_changed);
}

TEST_F(SettingsScreenTest, TheDiscAnimationCanBeTurnedOffOnADesktop)
{
    screen_.open(context_, looks::Role::system, feedback_);
    while (row_label(screen_.focus()) != "Disc boot animation")
    {
        const int at = screen_.focus();
        step(nav(Direction::down));
        ASSERT_NE(screen_.focus(), at);
    }
    EXPECT_EQ(screen_.row_choice(screen_.focus()), "On");
    step(nav(Direction::left));
    EXPECT_EQ(screen_.row_choice(screen_.focus()), "Off");
    EXPECT_FALSE(settings_.disc_animation);
    EXPECT_TRUE(context_.settings_changed);
}

// As the 1.x: the music is on or off, and the other sounds have volumes.
TEST_F(SettingsScreenTest, TheMusicIsTurnedOffAndOnAgain)
{
    screen_.open(context_, looks::Role::sound, feedback_);
    ASSERT_EQ(screen_.row_count(), 3);
    EXPECT_EQ(row_label(0), "Music");
    EXPECT_EQ(row_label(1), "Sound effects");
    EXPECT_EQ(row_label(2), "Menu sounds");
    EXPECT_EQ(screen_.row_choice(0), "On");
    step(nav(Direction::left));
    EXPECT_EQ(screen_.row_choice(0), "Off");
    EXPECT_EQ(settings_.music_volume, 0);
    EXPECT_EQ(settings_.music_gain(), 0.0f);
    step(nav(Direction::right));
    EXPECT_EQ(settings_.music_volume, hui::Settings::kMusicLevel);
    EXPECT_GT(settings_.music_gain(), 0.0f);
}

// The dashboard page shows the picture of the one in focus.
TEST_F(SettingsScreenTest, DashboardRowsShowTheirPicture)
{
    context_.looks = {{"Blades", "2005"}, {"NXE", "2008"}};
    context_.look_pictures = {11, 22};
    looks::SettingsPanel seen;
    screen_.set_panel([&](gfx::DrawList &, const looks::SettingsPanel &panel) { seen = panel; },
                      0.1f);
    screen_.open(context_, looks::Role::dashboard, feedback_);
    gfx::DrawList list;
    step(idle());
    screen_.draw(list, context_);
    EXPECT_EQ(seen.picture, 11u);
    step(nav(Direction::down));
    screen_.draw(list, context_);
    EXPECT_EQ(seen.picture, 22u);
}

TEST_F(SettingsScreenTest, ControlsOpensTheHelp)
{
    screen_.open(context_, looks::Role::system, feedback_);
    while (row_label(screen_.focus()) != "Controls")
    {
        const int at = screen_.focus();
        step(nav(Direction::down));
        ASSERT_NE(screen_.focus(), at);
    }
    EXPECT_FALSE(context_.help_wanted);
    step(press(Action::confirm));
    EXPECT_TRUE(context_.help_wanted);
    EXPECT_TRUE(screen_.is_open()); // there again when the help closes
}

TEST_F(SettingsScreenTest, ButtonsFollowsTheHelp)
{
    settings_.xbox_glyphs = true;
    screen_.open(context_, looks::Role::system, feedback_);
    settings_.xbox_glyphs = false; // Left or Right on the help above it
    step(InputFrame{});
    // Left on the row goes from PlayStation to Xbox, as it shows.
    while (row_label(screen_.focus()) != "Buttons")
    {
        const int at = screen_.focus();
        step(nav(Direction::down));
        ASSERT_NE(screen_.focus(), at);
    }
    step(nav(Direction::left));
    EXPECT_TRUE(settings_.xbox_glyphs);
}

TEST_F(SettingsScreenTest, DashboardChoosesTheLook)
{
    context_.looks = {{"Blades", "2005"}, {"NXE", "2008"}, {"Kinect", "2010"}};
    context_.look = 1;
    screen_.open(context_, looks::Role::dashboard, feedback_);
    ASSERT_EQ(screen_.row_count(), 5); // the looks, the NXE's wallpaper and the wizard
    EXPECT_EQ(screen_.focus(), 1);     // on the one in use
    EXPECT_EQ(screen_.row_text(1), "In use");
    EXPECT_EQ(screen_.row_text(0), "");
    EXPECT_NE(screen_.row_description(2).find("2010"), std::string::npos);
    EXPECT_NE(screen_.row_description(2).find("mouse"), std::string::npos);
    step(nav(Direction::down));
    EXPECT_EQ(context_.look_wanted, -1); // moving changes nothing
    step(press(Action::confirm));
    EXPECT_EQ(context_.look_wanted, 2);

    // The one in use is kept, and the page closes.
    context_.look_wanted = -1;
    screen_.open(context_, looks::Role::dashboard, feedback_);
    step(press(Action::confirm));
    EXPECT_EQ(context_.look_wanted, -1);
    EXPECT_FALSE(screen_.is_open());
}

TEST_F(SettingsScreenTest, CrossOnASettingsTileOpensIt)
{
    looks::Entry tile;
    tile.title = "System";
    tile.role = looks::Role::system;
    feedback_.clear();
    EXPECT_TRUE(screen_.update(context_, press(Action::confirm), &tile, 1.0f / 60.0f, feedback_));
    EXPECT_TRUE(screen_.is_open());

    looks::SettingsScreen other;
    looks::Entry game;
    game.title = "Cobalt Brawlers";
    EXPECT_FALSE(other.update(context_, press(Action::confirm), &game, 1.0f / 60.0f, feedback_));
    EXPECT_FALSE(other.is_open());
}

// Boot video: Off, Classic (the default) or Kinect.
TEST_F(SettingsScreenTest, SystemChoosesTheBootVideo)
{
    screen_.open(context_, looks::Role::system, feedback_);
    ASSERT_TRUE(settings_.boot_video);
    ASSERT_EQ(settings_.boot_intro, 0);
    while (row_label(screen_.focus()) != "Boot video")
    {
        const int at = screen_.focus();
        step(nav(Direction::down));
        ASSERT_NE(screen_.focus(), at);
    }
    step(nav(Direction::right));
    EXPECT_TRUE(settings_.boot_video);
    EXPECT_EQ(settings_.boot_intro, 1);
    EXPECT_TRUE(context_.settings_changed);
    step(nav(Direction::left));
    step(nav(Direction::left));
    EXPECT_FALSE(settings_.boot_video);
}

// Each opening is its own folder of the app's assets.
TEST(BootVideo, EachIntroHasItsFolder)
{
    Settings classic;
    Settings kinect;
    kinect.boot_intro = 1;
    EXPECT_EQ(looks::boot_folder("/app0/assets", classic), "/app0/assets/boot");
    EXPECT_EQ(looks::boot_folder("/app0/assets", kinect), "/app0/assets/boot-kinect");
}

TEST_F(SettingsScreenTest, SystemChoosesPlayStationButtons)
{
    screen_.open(context_, looks::Role::system, feedback_);
    while (row_label(screen_.focus()) != "Buttons")
    {
        const int at = screen_.focus();
        step(nav(Direction::down));
        ASSERT_NE(screen_.focus(), at);
    }
    step(nav(Direction::right));
    EXPECT_FALSE(settings_.xbox_glyphs);
}

TEST_F(SettingsScreenTest, ALookDrawsItsOwn)
{
    fresh_state("xiboca-settings-panel");
    looks::SettingsPanel seen;
    screen_.set_panel([&](gfx::DrawList &, const looks::SettingsPanel &panel) { seen = panel; },
                      0.3f);
    const auto draw = [&]()
    {
        for (int i = 0; i < 30; ++i)
            step({});
        gfx::DrawList list;
        screen_.draw(list, context_);
        EXPECT_TRUE(list.empty()); // nothing of the panel the looks share
    };
    settings_.sfx_volume = 4;
    screen_.open(context_, looks::Role::sound, feedback_);
    draw();
    EXPECT_EQ(seen.name, "Sound");
    EXPECT_EQ(seen.above, "");
    EXPECT_FLOAT_EQ(seen.shown, 1.0f);
    ASSERT_EQ(seen.rows.size(), 3u);
    EXPECT_EQ(seen.focus, 0);
    EXPECT_EQ(seen.rows[1].value, "4");
    EXPECT_TRUE(seen.rows[1].sideways);
    EXPECT_FALSE(seen.description.empty());
    step(nav(Direction::down));
    step(nav(Direction::right));
    draw();
    EXPECT_EQ(seen.rows[1].value, "5");
    // A source's page is named for itself, under Metadata.
    screen_.open(context_, looks::Role::metadata, feedback_);
    step(press(Action::confirm));
    draw();
    EXPECT_EQ(seen.above, "Metadata");
    EXPECT_NE(seen.name, "Metadata");
    EXPECT_TRUE(seen.rows[0].value == "On" || seen.rows[0].value == "Off");
}

TEST_F(SettingsScreenTest, MetadataDownloadsEveryCoverAgain)
{
    fresh_state("xiboca-covers-again");
    looks::SettingsPanel seen;
    screen_.set_panel([&](gfx::DrawList &, const looks::SettingsPanel &panel) { seen = panel; },
                      0.3f);
    screen_.open(context_, looks::Role::metadata, feedback_);
    for (int i = 0; i < 30; ++i)
        step({});
    gfx::DrawList list;
    screen_.draw(list, context_);
    int at = -1;
    for (std::size_t i = 0; i < seen.rows.size(); ++i)
    {
        if (seen.rows[i].label == "Download all covers again")
            at = static_cast<int>(i);
    }
    ASSERT_GE(at, 0);
    for (int i = 0; i < at; ++i)
        step(nav(Direction::down));
    EXPECT_FALSE(context_.covers_again);
    step(press(Action::confirm));
    EXPECT_TRUE(context_.covers_again);
}

// Off while the row is hidden (kOfferNoticeTest, settings_screen.cpp).
TEST_F(SettingsScreenTest, DISABLED_ANotificationCanBeTried)
{
    fresh_state("xiboca-try-notice");
    looks::SettingsPanel seen;
    screen_.set_panel([&](gfx::DrawList &, const looks::SettingsPanel &panel) { seen = panel; },
                      0.3f);
    screen_.open(context_, looks::Role::system, feedback_);
    for (int i = 0; i < 30; ++i)
        step({});
    gfx::DrawList list;
    screen_.draw(list, context_);
    int at = -1;
    for (std::size_t i = 0; i < seen.rows.size(); ++i)
    {
        if (seen.rows[i].label == "Test notification")
            at = static_cast<int>(i);
    }
    ASSERT_GE(at, 0);
    for (int i = 0; i < at; ++i)
        step(nav(Direction::down));
    step(press(Action::confirm));
    EXPECT_TRUE(context_.test_notice);
}

TEST_F(SettingsScreenTest, ANewVersionOfTheDashboardCanBeLookedFor)
{
    screen_.open(context_, looks::Role::system, feedback_);
    const auto go_to = [&](const char *label)
    {
        for (int i = 0; i < 30 && row_label(screen_.focus()) != label; ++i)
            step(nav(Direction::down));
        ASSERT_EQ(row_label(screen_.focus()), label);
    };
    go_to("Dashboard updates");
    step(nav(Direction::right));
    EXPECT_EQ(settings_.app_updates, 2);
    go_to("Look for a new version");
    step(press(Action::confirm));
    EXPECT_EQ(context_.request.kind, app::HostRequest::update_app);
}

TEST_F(SettingsScreenTest, TheNxeOffersItsWallpapers)
{
    context_.looks = {{"Blades", "2005"}, {"NXE", "2008"}};
    context_.look = 1;
    screen_.open(context_, looks::Role::dashboard, feedback_);
    EXPECT_EQ(row_label(2), "Wallpaper");
    step(nav(Direction::down));
    step(nav(Direction::right));
    EXPECT_EQ(settings_.wallpaper, 1);
    EXPECT_TRUE(context_.settings_changed);
}

TEST_F(SettingsScreenTest, TrianglePreviewsTheBootVideo)
{
    settings_.boot_video = true;
    settings_.boot_intro = 0;
    const auto tick = [&](const InputFrame &input)
    {
        context_.boot_preview = 0; // as the shell does each frame
        step(input);
        return context_.boot_preview;
    };
    screen_.open(context_, looks::Role::system, feedback_);
    while (row_label(screen_.focus()) != "Boot video")
    {
        const int at = screen_.focus();
        step(nav(Direction::down));
        ASSERT_NE(screen_.focus(), at);
    }
    EXPECT_EQ(tick({}), 0);
    EXPECT_EQ(tick(press(Action::north)), 1);
    EXPECT_EQ(tick({}), 1);
    // The other video takes its place; Off ends it, and cannot be seen.
    EXPECT_EQ(tick(nav(Direction::right)), 2);
    EXPECT_EQ(settings_.boot_intro, 1);
    tick(nav(Direction::left));
    EXPECT_EQ(tick(nav(Direction::left)), 0);
    EXPECT_FALSE(settings_.boot_video);
    EXPECT_EQ(tick(press(Action::north)), 0);
    tick(nav(Direction::right));
    // Circle closes it before the page; so does its end, and another row.
    EXPECT_EQ(tick(press(Action::north)), 1);
    EXPECT_EQ(tick(press(Action::back)), 0);
    EXPECT_TRUE(screen_.is_open());
    EXPECT_EQ(tick(press(Action::north)), 1);
    context_.boot_preview_ended = true;
    EXPECT_EQ(tick({}), 0);
    context_.boot_preview_ended = false;
    EXPECT_EQ(tick(press(Action::north)), 1);
    EXPECT_EQ(tick(nav(Direction::down)), 0);
    EXPECT_EQ(tick(press(Action::north)), 0);
}

TEST_F(SettingsScreenTest, CircleCloses)
{
    screen_.open(context_, looks::Role::sound, feedback_);
    EXPECT_TRUE(step(press(Action::back)));
    EXPECT_FALSE(screen_.is_open());
    EXPECT_FALSE(step(idle()));
}

TEST_F(SettingsScreenTest, EndsRefuseSoftly)
{
    settings_.sfx_volume = 10;
    screen_.open(context_, looks::Role::sound, feedback_);
    step(nav(Direction::right));
    EXPECT_EQ(settings_.sfx_volume, 10);
    EXPECT_TRUE(played(audio::Cue::error));
}

// Swiping to another look closes it without a sound of its own.
TEST_F(SettingsScreenTest, CloseQuietlyLeavesNothingOpen)
{
    screen_.open(context_, looks::Role::sound, feedback_);
    screen_.close_quietly(context_);
    EXPECT_FALSE(screen_.is_open());
}

TEST_F(SettingsScreenTest, MetadataListsItsSources)
{
    fresh_state("settings-metadata-list");
    screen_.open(context_, looks::Role::metadata, feedback_);
    EXPECT_EQ(row_label(0), "LaunchBox");
    EXPECT_EQ(row_label(1), "SteamGridDB");
    EXPECT_EQ(row_label(screen_.row_count() - 2), "Download all covers again");
    EXPECT_EQ(row_label(screen_.row_count() - 1), "Clean up pictures");
}

// SteamGridDB's page, the second source in a fresh library.
class SteamGridDbPageTest : public SettingsScreenTest
{
  protected:
    void open_page(const char *name)
    {
        fresh_state(name);
        std::remove((library_.state_dir + "/keys.txt").c_str());
        screen_.open(context_, looks::Role::metadata, feedback_);
        step(nav(Direction::down));
        step(press(Action::confirm));
        ASSERT_EQ(row_label(0), "Use SteamGridDB");
    }
    int row_named(const char *label) const
    {
        for (int i = 0; i < screen_.row_count(); ++i)
        {
            if (row_label(i) == label)
                return i;
        }
        return -1;
    }
    void go_to(const char *label)
    {
        const int at = row_named(label);
        ASSERT_GE(at, 0) << label;
        while (screen_.focus() < at)
            step(nav(Direction::down));
    }
};

TEST_F(SteamGridDbPageTest, KeyShowsSet)
{
    open_page("settings-grid-key");
    const int key = row_named("Key");
    ASSERT_GE(key, 0);
    EXPECT_EQ(screen_.row_text(key), "Not set");
    ASSERT_EQ(orion::write_service_key(library_.state_dir, orion::kSteamGridDb, "abc123secret"),
              "");
    step(press(Action::back));
    step(press(Action::confirm)); // SteamGridDB again
    EXPECT_EQ(screen_.row_text(row_named("Key")), "Set");
    for (int i = 0; i < screen_.row_count(); ++i)
    {
        EXPECT_EQ(row_label(i).find("abc123secret"), std::string::npos);
        EXPECT_EQ(screen_.row_text(i).find("abc123secret"), std::string::npos);
        EXPECT_EQ(screen_.row_description(i).find("abc123secret"), std::string::npos);
    }
}

// A computer has a keyboard and a clipboard: the key goes in here.
TEST_F(SteamGridDbPageTest, TheKeyIsTypedOrPastedOnADesktop)
{
    open_page("settings-grid-desktop");
    go_to("Key");
    EXPECT_NE(screen_.row_description(screen_.focus()).find("steamgriddb.com"), std::string::npos);
    step(press(Action::confirm));
    ASSERT_TRUE(screen_.typing().is_open());
    InputFrame pasted;
    pasted.typed = "0123456789abcdef0123456789abcdef";
    step(pasted);
    EXPECT_EQ(screen_.typing().shown().find("0123456789"), std::string::npos); // dots
    step(press(Action::menu)); // Done
    ASSERT_FALSE(screen_.typing().is_open());
    EXPECT_EQ(orion::read_service_key(library_.state_dir, orion::kSteamGridDb),
              "0123456789abcdef0123456789abcdef");
    EXPECT_EQ(screen_.row_text(row_named("Key")), "Set");
    EXPECT_TRUE(context_.grid_refresh);
    // A key brought is a key to use.
    step(press(Action::back));
    EXPECT_TRUE(orion::load_prefs(library_.state_dir).grid_on);
}

// Moving the source whose page is open: the page stays on it.
TEST_F(SteamGridDbPageTest, MoveUpKeepsThePageOnItsSource)
{
    open_page("settings-grid-move");
    go_to("Move up");
    const int move_up = screen_.focus();
    step(press(Action::confirm));
    EXPECT_EQ(row_label(0), "Use SteamGridDB");
    EXPECT_EQ(screen_.focus(), move_up);
    step(press(Action::back));
    EXPECT_EQ(row_label(0), "SteamGridDB");
    EXPECT_EQ(screen_.focus(), 0);
    step(press(Action::back));
    EXPECT_EQ(orion::load_prefs(library_.state_dir).source_order.front(), "steamgriddb");
}

TEST_F(SteamGridDbPageTest, MoveUpAtTheTopRefusesSoftly)
{
    open_page("settings-grid-top");
    go_to("Move up");
    step(press(Action::confirm)); // now first
    step(press(Action::confirm)); // nothing above
    EXPECT_TRUE(played(audio::Cue::error));
    step(press(Action::back));
    step(press(Action::back));
    EXPECT_EQ(orion::load_prefs(library_.state_dir).source_order,
              (std::vector<std::string>{"steamgriddb", "launchbox", "xenia-manager"}));
}

TEST_F(SteamGridDbPageTest, FetchNowAsksForAGridRun)
{
    open_page("settings-grid-fetch");
    go_to("Fetch now");
    step(press(Action::confirm));
    EXPECT_TRUE(context_.grid_refresh);
    EXPECT_FALSE(context_.metadata_refresh);
}

TEST_F(SteamGridDbPageTest, UseSteamGridDbSaves)
{
    open_page("settings-grid-use");
    step(press(Action::confirm)); // Use SteamGridDB: on
    go_to("Square pictures");
    step(press(Action::confirm));
    orion::LibraryPrefs other = orion::load_prefs(library_.state_dir);
    other.title_names.emplace_back("PPSA00001", "Tin Orchard");
    ASSERT_TRUE(orion::save_prefs(library_.state_dir, other));
    screen_.close_quietly(context_);
    const orion::LibraryPrefs saved = orion::load_prefs(library_.state_dir);
    EXPECT_TRUE(saved.grid_on);
    EXPECT_TRUE(saved.grid_covers);
    EXPECT_TRUE(saved.grid_square);
    EXPECT_EQ(saved.title_names.size(), 1u);
}

// A computer has Xbox 360 and PC games only: nothing of arcades or cartridges.
TEST_F(SettingsScreenTest, AComputersLaunchBoxPageHasNoMameNorCartridges)
{
    screen_.open(context_, looks::Role::metadata, feedback_);
    step(press(Action::confirm)); // LaunchBox
    ASSERT_EQ(row_label(0), "Use LaunchBox");
    for (int i = 0; i < screen_.row_count(); ++i)
    {
        EXPECT_NE(row_label(i), "MAME games' names");
        EXPECT_NE(row_label(i), "Cartridge fronts");
    }
}

TEST_F(SettingsScreenTest, LaunchBoxDiscsTurnOnAndAskForARun)
{
    fresh_state("settings-metadata-discs");
    screen_.open(context_, looks::Role::metadata, feedback_);
    step(press(Action::confirm)); // LaunchBox
    // Use LaunchBox, Covers, Discs.
    step(nav(Direction::down));
    step(nav(Direction::down));
    EXPECT_EQ(row_label(2), "Discs");
    step(press(Action::confirm));
    step(press(Action::back)); // to Metadata
    EXPECT_TRUE(screen_.is_open());
    step(press(Action::back)); // closed: saved
    EXPECT_FALSE(screen_.is_open());
    EXPECT_TRUE(orion::load_prefs(library_.state_dir).art_discs);
    EXPECT_TRUE(context_.metadata_changed);
}

// Metadata writes only its own choices: what another screen wrote to the
// same file meanwhile (a name given in More) stays.
TEST_F(SettingsScreenTest, MetadataKeepsWhatOthersWrote)
{
    fresh_state("settings-metadata-merge");
    screen_.open(context_, looks::Role::metadata, feedback_);
    step(press(Action::confirm)); // LaunchBox
    step(nav(Direction::down));
    step(nav(Direction::down));
    step(press(Action::confirm)); // Discs on, not yet written
    orion::LibraryPrefs other = orion::load_prefs(library_.state_dir);
    other.title_names.emplace_back("PPSA00001", "Tin Orchard");
    ASSERT_TRUE(orion::save_prefs(library_.state_dir, other));
    screen_.close_quietly(context_);
    const orion::LibraryPrefs saved = orion::load_prefs(library_.state_dir);
    EXPECT_TRUE(saved.art_discs);
    ASSERT_EQ(saved.title_names.size(), 1u);
    EXPECT_EQ(saved.title_names[0].second, "Tin Orchard");
}

TEST_F(SettingsScreenTest, UpdateNowAsksForANewIndex)
{
    fresh_state("settings-metadata-update");
    screen_.open(context_, looks::Role::metadata, feedback_);
    step(press(Action::confirm)); // LaunchBox
    while (row_label(screen_.focus()) != "Update now")
    {
        const int at = screen_.focus();
        step(nav(Direction::down));
        ASSERT_NE(screen_.focus(), at);
    }
    step(press(Action::confirm));
    EXPECT_TRUE(context_.metadata_refresh);
}

// A computer has no systems to shape one by one: the one choice that still
// counts is on Metadata itself.
TEST_F(SettingsScreenTest, ADesktopHasNoSquarePictureRightOnMetadata)
{
    fresh_state("settings-metadata-desktop");
    screen_.open(context_, looks::Role::metadata, feedback_);
    while (row_label(screen_.focus()) != "No square picture")
    {
        const int at = screen_.focus();
        step(nav(Direction::down));
        ASSERT_NE(screen_.focus(), at);
    }
    EXPECT_EQ(screen_.row_choice(screen_.focus()), "Blur");
    step(nav(Direction::right));
    EXPECT_EQ(screen_.row_choice(screen_.focus()), "Crop");
    step(press(Action::back));
    EXPECT_EQ(orion::load_prefs(library_.state_dir).square_fallback, "crop");
}

// Clean up pictures: what would go, then only on Delete.
TEST_F(SettingsScreenTest, CleanUpPicturesDeletesOnlyWhenAsked)
{
    fresh_state("settings-metadata-clean-up");
    const std::string art = library_.state_dir + "/launchbox-art";
    save::ensure_directory(art);
    ASSERT_EQ(save::write_atomic(art + "/rom-00000000dddd.png", std::string(2000000, 'x')), "");
    add_game("rom-00000000aaaa", "Nintendo - Game Boy Advance");
    screen_.open(context_, looks::Role::metadata, feedback_);
    while (row_label(screen_.focus()) != "Clean up pictures")
        step(nav(Direction::down));
    step(press(Action::confirm));
    ASSERT_EQ(screen_.row_count(), 2);
    EXPECT_EQ(row_label(0), "Games no longer in the library");
    EXPECT_EQ(screen_.row_value(0), "1 game · 2.0 MB");
    EXPECT_EQ(row_label(1), "Delete their pictures");
    std::string kept;
    EXPECT_TRUE(save::read_file(art + "/rom-00000000dddd.png", &kept, 4u << 20));
    while (row_label(screen_.focus()) != "Delete their pictures")
        step(nav(Direction::down));
    step(press(Action::confirm));
    // The page says so while they go, and what is left when they are gone.
    EXPECT_EQ(row_label(0), "Deleting pictures");
    EXPECT_EQ(screen_.row_count(), 1);
    bool saved = false;
    for (int i = 0; i < 1000 && row_label(0) == "Deleting pictures"; ++i)
    {
        std::this_thread::sleep_for(std::chrono::milliseconds(5));
        step({});
        saved = saved || played(audio::Cue::saved);
    }
    EXPECT_TRUE(saved);
    EXPECT_FALSE(save::read_file(art + "/rom-00000000dddd.png", &kept, 4u << 20));
    EXPECT_EQ(row_label(0), "Nothing to clean up");
}

TEST(MetadataSources, MoveSourceReorders)
{
    orion::LibraryPrefs prefs;
    ASSERT_EQ(prefs.source_order, (std::vector<std::string>{"launchbox"}));
    EXPECT_TRUE(looks::move_source(prefs, "steamgriddb", -1));
    EXPECT_EQ(prefs.source_order, (std::vector<std::string>{"steamgriddb", "launchbox", "xenia-manager"}));
    EXPECT_FALSE(looks::move_source(prefs, "steamgriddb", -1));
    EXPECT_EQ(prefs.source_order, (std::vector<std::string>{"steamgriddb", "launchbox", "xenia-manager"}));
    EXPECT_FALSE(looks::move_source(prefs, "xenia-manager", 1));
    EXPECT_TRUE(looks::move_source(prefs, "launchbox", -1));
    EXPECT_EQ(prefs.source_order, (std::vector<std::string>{"launchbox", "steamgriddb", "xenia-manager"}));
}

// The folders a titles picture is looked for in, first first.
TEST(MetadataSources, ArtFoldersFollowTheSourceOrder)
{
    const std::string d = "/s";
    orion::LibraryPrefs prefs;
    EXPECT_EQ(looks::art_folders(d, prefs, true, true),
              (std::vector<std::string>{"/s/custom-art", "/s/launchbox-art/square",
                                        "/s/steamgriddb-art/square", "/s/xeniamanager-art/square",
                                        "/s/launchbox-art", "/s/steamgriddb-art",
                                        "/s/xeniamanager-art"}));
    // A console game's own icon is square: no covers after the Square ones.
    EXPECT_EQ(looks::art_folders(d, prefs, true, false),
              (std::vector<std::string>{"/s/custom-art", "/s/launchbox-art/square",
                                        "/s/steamgriddb-art/square", "/s/xeniamanager-art/square"}));
    prefs.source_order = {"steamgriddb", "launchbox"};
    EXPECT_EQ(looks::art_folders(d, prefs, false, true),
              (std::vector<std::string>{"/s/custom-art", "/s/steamgriddb-art", "/s/launchbox-art",
                                        "/s/xeniamanager-art"}));
}

// Blades' card and list: each title's square picture, by source order.
class SquarePictureTest : public ::testing::Test
{
  protected:
    void SetUp() override
    {
        const auto *info = ::testing::UnitTest::GetInstance()->current_test_info();
        library_.state_dir = ::testing::TempDir() + "square-" + info->name();
        for (const char *sub :
             {"", "/custom-art", "/custom-art/square", "/launchbox-art", "/launchbox-art/square",
              "/steamgriddb-art", "/steamgriddb-art/square"})
            save::ensure_directory(library_.state_dir + sub);
        for (const char *file :
             {"/custom-art/PPSA00012.jpg", "/custom-art/Quiet Bay.PNG",
              "/launchbox-art/PPSA00012.png", "/launchbox-art/square/PPSA00012.png",
              "/steamgriddb-art/square/PPSA00012.png"})
            std::remove((library_.state_dir + file).c_str());
        library::Title title;
        title.id = "PPSA00012";
        title.name = "Quiet Bay";
        library_.titles.push_back(title);
    }

    void put(const std::string &file)
    {
        ASSERT_EQ(save::write_atomic(library_.state_dir + file, "png"), "");
    }

    library::Library library_;
    orion::LibraryPrefs prefs_;
};

TEST_F(SquarePictureTest, SquarePictureFollowsTheSourceOrder)
{
    put("/launchbox-art/square/PPSA00012.png");
    put("/steamgriddb-art/square/PPSA00012.png");
    looks::attach_square_pictures(library_, prefs_);
    EXPECT_EQ(library_.titles[0].square_icon,
              library_.state_dir + "/launchbox-art/square/PPSA00012.png");
    prefs_.source_order = {"steamgriddb", "launchbox"};
    looks::attach_square_pictures(library_, prefs_);
    EXPECT_EQ(library_.titles[0].square_icon,
              library_.state_dir + "/steamgriddb-art/square/PPSA00012.png");
}

TEST_F(SquarePictureTest, ChosenPictureKeepsTheSourcesSquare)
{
    // A portrait picture the player chose shows large; the card stays square.
    put("/steamgriddb-art/square/PPSA00012.png");
    put("/custom-art/Quiet Bay.PNG");
    library_.titles[0].icon = library_.state_dir + "/custom-art/Quiet Bay.PNG";
    looks::attach_square_pictures(library_, prefs_);
    EXPECT_EQ(library_.titles[0].square_icon,
              library_.state_dir + "/steamgriddb-art/square/PPSA00012.png");
}

TEST_F(SquarePictureTest, ChosenSquareWinsOverTheSources)
{
    put("/steamgriddb-art/square/PPSA00012.png");
    put("/custom-art/square/PPSA00012.png");
    looks::attach_square_pictures(library_, prefs_);
    EXPECT_EQ(library_.titles[0].square_icon,
              library_.state_dir + "/custom-art/square/PPSA00012.png");
}

TEST_F(SquarePictureTest, InstalledIconWhenNoSourceHasASquare)
{
    // The package's icon0.png, square, kept aside while another shows.
    library_.titles[0].own_icon = "/user/appmeta/PPSA00012/icon0.png";
    looks::attach_square_pictures(library_, prefs_);
    EXPECT_EQ(library_.titles[0].square_icon, "/user/appmeta/PPSA00012/icon0.png");
    library_.titles[0].own_icon = "-"; // came with none
    looks::attach_square_pictures(library_, prefs_);
    EXPECT_EQ(library_.titles[0].square_icon, "");
}

TEST_F(SquarePictureTest, NoSquareLeavesItEmpty)
{
    put("/launchbox-art/PPSA00012.png");
    library_.titles[0].square_icon = "stale";
    looks::attach_square_pictures(library_, prefs_);
    EXPECT_EQ(library_.titles[0].square_icon, "");
}

TEST(MetadataSources, EverySourceHasAPage)
{
    std::set<std::string> ids;
    for (const looks::MetadataSource &source : looks::metadata_sources())
    {
        EXPECT_NE(source.rows, nullptr);
        EXPECT_NE(source.act, nullptr);
        EXPECT_TRUE(ids.insert(source.id).second) << source.id;
    }
    EXPECT_EQ(ids.count("launchbox"), 1u);
    EXPECT_EQ(ids.count("steamgriddb"), 1u);
}

TEST(MetadataSources, ANewPictureAloneLeavesTheListsAsTheyAre)
{
    library::Library shown;
    shown.titles.resize(1);
    shown.titles[0].name = "puckhop";
    shown.titles[0].texture = 7;
    library::Library read = shown;
    read.titles[0].texture = 0;
    read.titles[0].icon = "/art/puckhop.png";
    read.titles[0].square_icon = "/art/square/puckhop.png";
    read.titles[0].year = "1994";
    read.titles[0].maker = "Lantern Works";
    read.titles[0].released = "1994-05-09";
    EXPECT_FALSE(looks::take_pictures(shown, library::Library(read)));
    EXPECT_EQ(shown.titles[0].icon, "/art/puckhop.png");
    EXPECT_EQ(shown.titles[0].square_icon, "/art/square/puckhop.png");
    EXPECT_EQ(shown.titles[0].year, "1994");
    EXPECT_EQ(shown.titles[0].maker, "Lantern Works");
    EXPECT_EQ(shown.titles[0].released, "1994-05-09");
    EXPECT_EQ(shown.titles[0].texture, 7u); // the drawn one is the caller's
    read.titles[0].name = "Puck Hop";
    EXPECT_TRUE(looks::take_pictures(shown, std::move(read)));
    EXPECT_EQ(shown.titles[0].name, "Puck Hop");
}

} // namespace
} // namespace hui
