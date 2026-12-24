// Dashboard looks - Blades: the five fixed blades, where it opens, moving between them.
// Copyright (C) 2026 mfrafael
// SPDX-License-Identifier: GPL-3.0-or-later

#include "concept_fixture.hpp"

#include "audio/cues.hpp"
#include "audio/wav.hpp"
#include "concepts/concepts.hpp"
#include "core/save_file.hpp"
#include "looks/blades.hpp"
#include "looks/order.hpp"
#include "looks/content.hpp"
#include "orion/drives.hpp"
#include "xui/painter.hpp"

#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>

namespace hui
{
namespace
{

class BladesTest : public testing::ConceptFixture
{
  protected:
    library::Title &add(const char *id, const char *name)
    {
        library::Title title;
        title.id = id;
        title.name = name;
        library_.titles.push_back(title);
        return library_.titles.back();
    }
    library::Title &add_rom(const char *id, const char *name, const char *system)
    {
        library::Title &title = add(id, name);
        title.system = system;
        title.rom = std::string("/roms/") + id;
        title.category = library::Category::game;
        return title;
    }
};

TEST_F(BladesTest, TheFiveSlotsInTheOwnersOrder)
{
    using looks::Kind;
    const auto &slots = looks::blades::kSlots;
    ASSERT_EQ(slots.size(), 5u);
    EXPECT_EQ(slots[0], Kind::favourites);
    EXPECT_EQ(slots[1], Kind::games);
    EXPECT_EQ(slots[2], Kind::retro);
    EXPECT_EQ(slots[3], Kind::apps);
    EXPECT_EQ(slots[4], Kind::settings);
}

TEST_F(BladesTest, StartsOnFavoritesWhenItHasTitles)
{
    add("PPSA90101", "Invented Game");
    library_.favourites = {"PPSA90101"};
    EXPECT_EQ(looks::blades::start_slot(looks::sections(context_)), 0);
}

TEST_F(BladesTest, StartsOnGamesWhenFavoritesIsEmpty)
{
    add("PPSA90101", "Invented Game");
    EXPECT_EQ(looks::blades::start_slot(looks::sections(context_)), 1);
    library_.titles.clear();
    EXPECT_EQ(looks::blades::start_slot(looks::sections(context_)), 1);
}

TEST_F(BladesTest, EachSlotHasTheOriginalsColour)
{
    // The dashboard numbers its blade colours 1 gold, 2 green, 3 teal,
    // 4 purple, 5 orange.
    const int want[] = {5, 2, 1, 3, 4};
    for (int slot = 0; slot < 5; ++slot)
        EXPECT_EQ(looks::blades::colour_of(slot), want[slot]) << slot;
}

TEST_F(BladesTest, KeepsFourBladesWhenChannelsAreEmpty)
{
    auto design = concepts::make_blades(context_);
    design->enter();
    // Right from Games twice reaches System, the fourth; a third refuses.
    send(*design, nav(Direction::right));
    send(*design, nav(Direction::right));
    EXPECT_FALSE(played(audio::Cue::error));
    send(*design, nav(Direction::right));
    EXPECT_TRUE(played(audio::Cue::error));
}

TEST_F(BladesTest, RightThenLeftReturns)
{
    auto design = concepts::make_blades(context_);
    design->enter();
    send(*design, nav(Direction::left)); // Games to Favorites
    EXPECT_FALSE(played(audio::Cue::error));
    send(*design, nav(Direction::left));
    EXPECT_TRUE(played(audio::Cue::error));
    send(*design, nav(Direction::right));
    EXPECT_FALSE(played(audio::Cue::error));
}

TEST(BladesContent, TheOriginalsChannelPagesAreHidden)
{
    // Their pages (Xbox LIVE's, the System menu...) are not ours; Xiboca's
    // content comes in milestone 3.
    for (int slot = 0; slot < 5; ++slot)
    {
        const auto o = looks::blades::overrides_for(slot);
        for (const char *tab : {"Tab1", "Tab2", "Tab3", "Tab4", "Tab5", "Tab6"})
            EXPECT_NE(std::find(o.hidden.begin(), o.hidden.end(), tab), o.hidden.end()) << tab;
    }
}

TEST(BladesContent, TheSwirlReplacesTheOriginalsBackgrounds)
{
    // The original's rings are 3D planes seen through a camera we do not
    // have; the first Blades look's swirl (centred, as the owner remembers) is drawn
    // instead, under the scene's own colour layers.
    for (int slot = 0; slot < 5; ++slot)
    {
        const auto o = looks::blades::overrides_for(slot);
        for (const char *bg : {"Background", "BackgroundMarketplace"})
            EXPECT_NE(std::find(o.hidden.begin(), o.hidden.end(), bg), o.hidden.end()) << bg;
    }
}

TEST(BladesContent, TheOpenTabsGlassShowsTheBladeThrough)
{
    // Calibrated on the reference video: the tab's green glass (jewel1, at
    // 0.75 in the skin) lets the silver through, about 0.54 in all.
    for (int slot = 0; slot < 5; ++slot)
    {
        const auto o = looks::blades::overrides_for(slot);
        const auto it = std::find_if(o.fade.begin(), o.fade.end(),
                                     [](const auto &f) { return f.first == "jewel1"; });
        ASSERT_NE(it, o.fade.end());
        EXPECT_NEAR(it->second, 0.72f, 1e-6f);
    }
}

TEST(BladesContent, AMoveKeepsTheScenesOwnColours)
{
    // While a move plays, the scene's own timeline gives the leaving blade
    // its colour on one side and the arriving one on the other (as in the
    // reference video): only the colour swap of places 2 and 3 applies.
    const xui::Overrides moving = looks::blades::overrides_moving(2);
    const xui::Overrides rest = looks::blades::overrides_for(2);
    EXPECT_TRUE(moving.visual_of.empty());
    EXPECT_EQ(moving.rename, rest.rename);
    EXPECT_EQ(moving.hidden, rest.hidden);
    EXPECT_EQ(moving.fade, rest.fade);
}

TEST_F(BladesTest, ABladeListsTheFirstFourOfALargeChannelInTheOrderChosen)
{
    for (int i = 0; i < 6; ++i)
    {
        const std::string n = std::to_string(i);
        add(("PPSA9010" + n).c_str(), ("Game " + n).c_str()).last_played = i == 5 ? 0 : 100 + i;
    }
    auto all = looks::sections(context_);
    ASSERT_EQ(all[0].kind, looks::Kind::games);
    EXPECT_TRUE(looks::blades::has_page(all[0]));
    looks::Section list = looks::blades::blade_list(all[0]);
    ASSERT_EQ(list.entries.size(), 4u);
    EXPECT_EQ(list.kind, looks::Kind::games);
    EXPECT_EQ(list.entries[0].title, "Game 0");
    EXPECT_EQ(list.entries[3].title, "Game 3");
    settings_.title_order = static_cast<int>(looks::Order::played);
    all = looks::sections(context_);
    list = looks::blades::blade_list(all[0]);
    EXPECT_EQ(list.entries[0].title, "Game 4");
    EXPECT_EQ(list.entries[3].title, "Game 1");
}

TEST_F(BladesTest, ABladeListsASmallChannelWholeInItsOrder)
{
    for (int i = 0; i < 5; ++i)
    {
        const std::string n = std::to_string(i);
        add(("PPSA9010" + n).c_str(), ("Game " + n).c_str()).last_played = 100 + i;
    }
    const auto all = looks::sections(context_);
    EXPECT_FALSE(looks::blades::has_page(all[0]));
    const looks::Section list = looks::blades::blade_list(all[0]);
    ASSERT_EQ(list.entries.size(), 5u);
    EXPECT_EQ(list.entries[0].title, "Game 0");
    // Settings' tiles never make a page.
    ASSERT_EQ(all.back().kind, looks::Kind::settings);
    EXPECT_FALSE(looks::blades::has_page(all.back()));
}

TEST(BladesPage, TheFirstBladesContentSitsWhereTheSceneMovesIt)
{
    // dashmain's timeline rests Tab1 at -85: its header, at 229 in the page,
    // is at 144 on the blade, and its legends stay inside it.
    const looks::blades::Corner first = looks::blades::corner_of(0);
    EXPECT_FLOAT_EQ(first.header_x, 144.0f);
    EXPECT_FLOAT_EQ(first.x, 135.0f);
    EXPECT_FLOAT_EQ(first.legend_x, 129.0f);
    EXPECT_FLOAT_EQ(looks::blades::corner_of(1).header_x, 191.0f);
}

TEST_F(BladesTest, TheBoxSaysOnlyWhatThePageDoesNot)
{
    constexpr std::int64_t kNow = 1'790'000'000;
    library::Title title;
    title.released = "2004-03-09";
    title.maker = "Lantern Works";
    title.bytes = 4'194'304;
    looks::Section section;
    looks::Entry entry;
    entry.platform = "GameCube";
    section.kind = looks::Kind::retro;
    looks::blades::BoxFacts facts = looks::blades::box_facts(section, entry, title, kNow);
    EXPECT_EQ(facts.released, "Mar 9, 2004");
    EXPECT_EQ(facts.maker, "Lantern Works");
    EXPECT_EQ(facts.played, "Never played");
    EXPECT_EQ(facts.size, orion::format_bytes(4'194'304));
    // Favorites mixes the consoles: each title says its own.
    section.kind = looks::Kind::favourites;
    EXPECT_EQ(looks::blades::box_facts(section, entry, title, kNow).released,
              "GameCube \xC2\xB7 Mar 9, 2004");
    // Games stands under "PS5": only a PS4 game says what it is.
    section.kind = looks::Kind::games;
    entry.platform = "PlayStation 5";
    title.last_played = kNow - 86'400;
    facts = looks::blades::box_facts(section, entry, title, kNow);
    EXPECT_EQ(facts.released, "Mar 9, 2004");
    EXPECT_EQ(facts.played, "Played yesterday");
    entry.platform = "PlayStation 4";
    title.released.clear();
    title.bytes = 0;
    facts = looks::blades::box_facts(section, entry, title, kNow);
    EXPECT_EQ(facts.released, "PlayStation 4");
    EXPECT_EQ(facts.size, "");
}

TEST_F(BladesTest, APagesFirstCoverWaitsToBeSharp)
{
    looks::blades::CoverEntrance cover;
    cover.update("games", false, 0.016f);
    EXPECT_FLOAT_EQ(cover.shown(), 0.0f); // the small copy is not shown
    cover.update("games", false, 0.1f);
    EXPECT_FLOAT_EQ(cover.shown(), 0.0f);
    cover.update("games", true, 0.05f);
    EXPECT_GT(cover.shown(), 0.0f);
    EXPECT_LT(cover.shown(), 1.0f);
    cover.update("games", true, 0.5f);
    EXPECT_FLOAT_EQ(cover.shown(), 1.0f);
    // Down the same list nothing hides it again, sharp or not.
    cover.update("games", false, 0.016f);
    EXPECT_FLOAT_EQ(cover.shown(), 1.0f);
    // Another list whose cover is sharp already: there at once.
    cover.update("emulators", true, 0.016f);
    EXPECT_FLOAT_EQ(cover.shown(), 1.0f);
    // A slow drive: the small copy after all, after half a second.
    cover.update("apps", false, 0.016f);
    for (int i = 0; i < 60; ++i)
        cover.update("apps", false, 0.016f);
    EXPECT_FLOAT_EQ(cover.shown(), 1.0f);
}

TEST_F(BladesTest, TheNextChannelIsTheNextWithTitlesBeforeSystem)
{
    using looks::blades::next_channel;
    add("PPSA90101", "A");
    add_rom("rom-1", "B", "Sega - Dreamcast");
    auto all = looks::sections(context_);
    EXPECT_EQ(next_channel(all, 1, true), 2);
    EXPECT_EQ(next_channel(all, 2, false), 1);
    EXPECT_EQ(next_channel(all, 1, false), -1); // no favourites
    EXPECT_EQ(next_channel(all, 2, true), -1);  // no apps, and not System
    library_.favourites = {"PPSA90101"};
    all = looks::sections(context_);
    EXPECT_EQ(next_channel(all, 1, false), 0);
}

TEST(BladesPage, TheNamesShownAreTheOnesThatFitAroundTheOneInFront)
{
    using looks::blades::names_shown;
    const std::vector<float> widths(10, 80.0f); // five fit in 480 with gaps of 20
    EXPECT_EQ(names_shown(widths, 20.0f, 0, 480.0f), (std::pair{0, 5}));
    EXPECT_EQ(names_shown(widths, 20.0f, 5, 480.0f), (std::pair{3, 8}));
    EXPECT_EQ(names_shown(widths, 20.0f, 9, 480.0f), (std::pair{5, 10}));
    EXPECT_EQ(names_shown(widths, 20.0f, 4, 5000.0f), (std::pair{0, 10}));
    EXPECT_EQ(names_shown(widths, 20.0f, 4, 10.0f), (std::pair{4, 5})); // always the one in front
}

TEST(BladesPage, TheListFollowsTheFocusUntilItsEnds)
{
    using looks::blades::first_shown;
    EXPECT_EQ(first_shown(0, 5), 0);
    EXPECT_EQ(first_shown(4, 5), 0);
    EXPECT_EQ(first_shown(3, 20), 0);
    EXPECT_EQ(first_shown(4, 20), 1);
    EXPECT_EQ(first_shown(19, 20), 12);
    EXPECT_EQ(first_shown(0, 0), 0);
}

TEST(BladesClock, TheSwirlRunsItsSixtyOneFramesEverySeventyMilliseconds)
{
    EXPECT_EQ(looks::blades::swirl_frame(0.0, false), 0);
    EXPECT_EQ(looks::blades::swirl_frame(0.071, false), 1);
    EXPECT_EQ(looks::blades::swirl_frame(61 * 0.07 + 0.001, false), 0);
    EXPECT_EQ(looks::blades::swirl_frame(3.0, true), 0);
}

TEST(BladesNames, EachPlaceShowsItsChannelsName)
{
    using looks::blades::label_of;
    EXPECT_STREQ(label_of(0), "favorites");
    EXPECT_STREQ(label_of(1), "games");
    EXPECT_STREQ(label_of(2), "emulators");
    EXPECT_STREQ(label_of(3), "system");
    EXPECT_EQ(label_of(4), nullptr);
}

TEST(BladesNames, TheScenesNameTextsGiveTheirPlace)
{
    using looks::blades::place_of_text;
    EXPECT_EQ(place_of_text("blade_0_txt"), 0);
    EXPECT_EQ(place_of_text("blade_4_txt"), 4);
    // blade_5_txt is the boot sequence's, not a place.
    EXPECT_EQ(place_of_text("blade_5_txt"), -1);
    EXPECT_EQ(place_of_text("txt_Header"), -1);
    EXPECT_EQ(place_of_text("blade_1_txt_color"), -1);
}

TEST(BladesFit, TheSceneFillsTheWidthAndOverflowsTopAndBottomEvenly)
{
    // As in the reference video: one scale for both axes, set by the width;
    // the scene's 770 lines come out 1320 tall, 120 cut at each edge.
    const auto fit = looks::blades::fit(1920.0f, 1080.0f);
    EXPECT_NEAR(fit.scale, 1920.0f / 1120.0f, 1e-4f);
    EXPECT_NEAR(fit.top, -120.0f, 1e-3f);
}

TEST(BladesClock, TheBackgroundPlaysAtSixtyFramesASecond)
{
    // XUI counts 60 frames a second (the video's blade moves take as many
    // frames as the scene's). With reduced motion the visuals hold still.
    EXPECT_EQ(looks::blades::visual_frame(0.0, false), 0);
    EXPECT_EQ(looks::blades::visual_frame(1.0, false), 60);
    EXPECT_EQ(looks::blades::visual_frame(15.5, false), 930);
    EXPECT_EQ(looks::blades::visual_frame(15.5, true), -1);
}

TEST(BladesClock, TheSceneRunsAtSixtyFramesASecond)
{
    using looks::blades::scene_frame;
    EXPECT_EQ(scene_frame(44, 68, 0.0, false), 44);
    EXPECT_EQ(scene_frame(44, 68, 0.1, false), 50);
    EXPECT_EQ(scene_frame(44, 68, 1.0, false), 68);
    EXPECT_EQ(scene_frame(44, 68, 0.0, true), 68);
}

TEST(BladesMoves, LeftAndRightPlayTheMoveBetweenNeighbours)
{
    using looks::blades::move_frame;
    EXPECT_STREQ(move_frame(1, 2), "2To3");
    EXPECT_STREQ(move_frame(2, 1), "3To2");
    EXPECT_STREQ(move_frame(0, 1), "1To2");
    EXPECT_STREQ(move_frame(4, 3), "5To4");
    EXPECT_EQ(move_frame(1, 3), nullptr);
    EXPECT_EQ(move_frame(4, 5), nullptr);
}

TEST(BladesMoves, OpenAndCloseArePerPlace)
{
    EXPECT_STREQ(looks::blades::open_frame(2), "3Open");
    EXPECT_STREQ(looks::blades::close_frame(2), "3Close");
    EXPECT_STREQ(looks::blades::open_frame(0), "1Open");
    EXPECT_STREQ(looks::blades::close_frame(4), "5Close");
}

TEST(BladesSounds, TheScenesFilesAreTheSetsRecordings)
{
    using audio::Cue;
    looks::blades::SoundCue sound;
    ASSERT_TRUE(looks::blades::cue_for("dash_BladeSwitch_3.xma", &sound));
    EXPECT_EQ(sound.cue, Cue::tab);
    EXPECT_EQ(sound.variation, 2);
    ASSERT_TRUE(looks::blades::cue_for("dash_2ndLevelOpen.xma", &sound));
    EXPECT_EQ(sound.cue, Cue::open);
    EXPECT_EQ(sound.variation, 0);
    ASSERT_TRUE(looks::blades::cue_for("dash_2ndLevelClose.xma", &sound));
    EXPECT_EQ(sound.cue, Cue::modal_close); // back is the button's own sound
    EXPECT_FALSE(looks::blades::cue_for("x.xma", &sound));
}

TEST(BladesSounds, TheRecordingsShip)
{
    audio::SoundBank bank;
    const audio::SoundBank::Stats stats =
        bank.load(std::string(HUI_SOURCE_DIR) + "/assets/audio/sfx");
    EXPECT_EQ(stats.rejected, 0);
    for (audio::Cue cue :
         {audio::Cue::tab, audio::Cue::open, audio::Cue::back, audio::Cue::modal_open,
          audio::Cue::modal_close, audio::Cue::reveal, audio::Cue::place,
          // The buttons': without them another look's would play.
          audio::Cue::focus, audio::Cue::select, audio::Cue::error})
        EXPECT_TRUE(bank.has_recording(cue, audio::SoundSet::blades)) << audio::cue_name(cue);
}

// The loudest tenth of a second, as the ear weighs it (ITU-R BS.1770).
double loudness(const std::string &name)
{
    std::string data;
    EXPECT_TRUE(
        save::read_file(std::string(HUI_SOURCE_DIR) + "/assets/audio/sfx/blades/" + name + ".wav",
                        &data, 1u << 20));
    const audio::DecodedWav wav = audio::decode_wav(data);
    EXPECT_TRUE(wav.ok()) << name;
    constexpr double kStages[2][5] = {{1.53512485958697, -2.69169618940638, 1.19839281085285,
                                       -1.69065929318241, 0.73248077421585},
                                      {1.0, -2.0, 1.0, -1.99004745483398, 0.99007225036621}};
    std::vector<double> power(wav.frames, 0.0);
    for (std::size_t channel = 0; channel < 2; ++channel)
    {
        double held[2][2] = {};
        for (std::size_t i = 0; i < wav.frames; ++i)
        {
            double x = static_cast<double>(wav.samples[i * 2 + channel]);
            for (int s = 0; s < 2; ++s)
            {
                const double *k = kStages[s];
                const double y = k[0] * x + held[s][0];
                held[s][0] = k[1] * x - k[3] * y + held[s][1];
                held[s][1] = k[2] * x - k[4] * y;
                x = y;
            }
            power[i] += x * x;
        }
    }
    constexpr std::size_t kWindow = 4800;
    double sum = 0.0;
    double most = 0.0;
    for (std::size_t i = 0; i < power.size(); ++i)
    {
        sum += power[i] - (i >= kWindow ? power[i - kWindow] : 0.0);
        most = std::max(most, sum);
    }
    return -0.691 + 10.0 * std::log10(most / static_cast<double>(kWindow) + 1e-12);
}

// The owner's choice over the reference video's mix: every sound as loud as
// the others, and none for a refusal (a silent file: with none, another
// look's would play).
TEST(BladesSounds, AllAreAsLoud)
{
    EXPECT_LT(loudness("error_01"), -100.0);
    for (const char *name : {"focus_01", "select_01", "back_01", "tab_01", "tab_02", "tab_03",
                             "tab_04", "tab_05", "open_01", "modal_open_01", "modal_close_01"})
        EXPECT_NEAR(loudness(name), -20.0, 0.5) << name;
}

TEST(BladesList, ThePanelFollowsTheFocusedRow)
{
    using looks::blades::panel_frame;
    // Under the card, the card is the panel's first place.
    EXPECT_EQ(panel_frame(-1, 0, true), "1To2End");
    EXPECT_EQ(panel_frame(0, 1, true), "2To3");
    EXPECT_EQ(panel_frame(1, 0, true), "3To2");
    EXPECT_EQ(panel_frame(-1, 4, true), "5To6End");
    // System's list starts at the top.
    EXPECT_EQ(panel_frame(-1, 0, false), "Default");
    EXPECT_EQ(panel_frame(0, 1, false), "1To2");
    EXPECT_EQ(panel_frame(1, 0, false), "2To1");
    EXPECT_EQ(panel_frame(0, 3, true), "4To5End"); // not a step: at rest
}

TEST_F(BladesTest, DrawsWithoutSceneFiles)
{
    auto design = concepts::make_blades(context_);
    design->enter();
    expect_drawable(*design);
}

// With the dashboard's scene loaded: its timelines move the blades and
// start the sounds. Unloaded again after, as the other tests expect.
class BladesScene : public BladesTest
{
  protected:
    void SetUp() override
    {
        ASSERT_TRUE(xui::load_dashboard(std::string(HUI_SOURCE_DIR) + "/assets"));
    }
    void TearDown() override
    {
        xui::load_dashboard("/nonexistent");
    }
    std::vector<audio::CueEvent> cues() const
    {
        return last_cues_;
    }
    void fill(int count)
    {
        for (int i = 0; i < count; ++i)
        {
            const std::string n = std::to_string(i);
            add(("PPSA9010" + n).c_str(), ("Game " + n).c_str()).last_played = 100 + i;
        }
    }
    void to_last_row(app::Concept &design)
    {
        for (int i = 0; i < 4; ++i)
            send(design, nav(Direction::down));
    }
};

TEST_F(BladesScene, TheSkinHasThePanelForEveryRow)
{
    const xui::Scene &scene = xui::dashboard();
    for (const bool card : {true, false})
    {
        const char *panel = looks::blades::panel_of(card);
        // The page's list has no card either, and is longer.
        const int rows = card ? looks::blades::kRows : looks::blades::kPageRows;
        for (int row = 0; row < rows; ++row)
        {
            for (int from = -1; from < rows; ++from)
            {
                const std::string frame = looks::blades::panel_frame(from, row, card);
                EXPECT_GE(scene.frame_in(panel, frame), 0) << panel << " " << frame;
            }
        }
    }
}

TEST_F(BladesScene, MovingRightPlaysTheSwitchSoundOfThatGap)
{
    auto design = concepts::make_blades(context_); // opens on Games
    design->enter();
    send(*design, nav(Direction::right), 1.0f);
    ASSERT_EQ(cues().size(), 1u);
    EXPECT_EQ(cues()[0].cue, audio::Cue::tab);
    EXPECT_EQ(cues()[0].variation, 1); // dash_BladeSwitch_2: between places 2 and 3
    send(*design, nav(Direction::left), 1.0f);
    ASSERT_EQ(cues().size(), 1u);
    EXPECT_EQ(cues()[0].variation, 1);
    send(*design, nav(Direction::left), 1.0f);
    ASSERT_EQ(cues().size(), 1u);
    EXPECT_EQ(cues()[0].variation, 0);
}

TEST_F(BladesScene, OpeningAndClosingPlayTheSecondLevelSounds)
{
    fill(6);
    auto design = concepts::make_blades(context_);
    design->enter();
    to_last_row(*design);
    send(*design, press(Action::confirm), 1.0f);
    // As in the original: the button's sound, then the blade's.
    ASSERT_EQ(cues().size(), 2u);
    EXPECT_EQ(cues()[0].cue, audio::Cue::select);
    EXPECT_EQ(cues()[1].cue, audio::Cue::open);
    send(*design, press(Action::back), 1.0f);
    ASSERT_EQ(cues().size(), 2u);
    EXPECT_EQ(cues()[0].cue, audio::Cue::back);
    EXPECT_EQ(cues()[1].cue, audio::Cue::modal_close);
    // On the blade itself Back has nowhere to go, as in Blades.
    send(*design, press(Action::back), 1.0f);
    ASSERT_EQ(cues().size(), 1u);
    EXPECT_EQ(cues()[0].cue, audio::Cue::back);
}

TEST_F(BladesScene, OnThePageUpAndDownWalkTheList)
{
    fill(8);
    auto design = concepts::make_blades(context_);
    design->enter();
    to_last_row(*design);
    send(*design, press(Action::confirm), 1.0f);
    const std::string from = context_.place_title;
    send(*design, nav(Direction::up));
    ASSERT_EQ(cues().size(), 1u);
    EXPECT_EQ(cues()[0].cue, audio::Cue::focus);
    EXPECT_NE(context_.place_title, from);
    expect_drawable(*design);
    // Back on the blade, Right is the next blade again.
    send(*design, press(Action::back), 1.0f);
    send(*design, nav(Direction::right), 1.0f);
    ASSERT_EQ(cues().size(), 1u);
    EXPECT_EQ(cues()[0].cue, audio::Cue::tab);
    EXPECT_EQ(cues()[0].variation, 1);
}

// Each row asked alone, and each asking put the one before out: only the last
// row's square cover was ever loaded.
TEST_F(BladesScene, EveryRowOfThePageAsksForItsSquareCover)
{
    fill(8);
    for (library::Title &title : library_.titles)
        title.square_icon = "/s/square/" + title.id + ".png";
    auto design = concepts::make_blades(context_);
    design->enter();
    to_last_row(*design);
    send(*design, press(Action::confirm), 1.0f);
    for (const library::Title &title : library_.titles)
        EXPECT_EQ(std::count(context_.square_icons.begin(), context_.square_icons.end(), title.id),
                  1)
            << title.id;
}

TEST_F(BladesScene, OnTheBladeR3ChangesTheOrderOfItsRows)
{
    fill(8);
    auto design = concepts::make_blades(context_);
    design->enter();
    send(*design, nav(Direction::down), 0.5f);
    EXPECT_EQ(context_.place_title, "PPSA90101");
    settings_.title_order = static_cast<int>(looks::Order::installed);
    send(*design, press(Action::r3));
    EXPECT_EQ(context_.place_title, "PPSA90107");
    expect_drawable(*design);
    // System lists no titles: nothing there to sort.
    for (int i = 0; i < 3; ++i)
        send(*design, nav(Direction::right), 1.0f);
    const int order = settings_.title_order;
    send(*design, press(Action::r3));
    EXPECT_EQ(settings_.title_order, order);
}

TEST_F(BladesScene, OnThePageR3ChangesTheOrder)
{
    fill(8); // "Game 7" was played last
    auto design = concepts::make_blades(context_);
    design->enter();
    to_last_row(*design);
    send(*design, press(Action::confirm), 1.0f);
    settings_.title_order = static_cast<int>(looks::Order::installed);
    send(*design, press(Action::r3));
    EXPECT_EQ(settings_.title_order, static_cast<int>(looks::Order::played));
    EXPECT_EQ(context_.place_title, "PPSA90107");
    send(*design, nav(Direction::down));
    EXPECT_EQ(context_.place_title, "PPSA90106");
    expect_drawable(*design);
}

TEST_F(BladesScene, ASmallChannelHasNoPage)
{
    fill(5);
    auto design = concepts::make_blades(context_);
    design->enter();
    for (int i = 0; i < 4; ++i)
        send(*design, nav(Direction::down));
    EXPECT_TRUE(played(audio::Cue::focus));
    send(*design, nav(Direction::down));
    EXPECT_TRUE(played(audio::Cue::error));
    send(*design, press(Action::confirm), 0.1f);
    EXPECT_FALSE(played(audio::Cue::open)); // the fifth title starts instead
    expect_drawable(*design);
}

TEST_F(BladesScene, AnEmptyBladeRefusesEveryPress)
{
    fill(1);
    auto design = concepts::make_blades(context_);
    design->enter();
    send(*design, nav(Direction::left), 1.0f); // Favorites, with none
    expect_drawable(*design);
    for (Action action : {Action::confirm, Action::menu, Action::west})
    {
        send(*design, press(action));
        ASSERT_EQ(cues().size(), 1u);
        EXPECT_EQ(cues()[0].cue, audio::Cue::error);
        expect_drawable(*design);
    }
    send(*design, nav(Direction::right), 1.0f);
    EXPECT_TRUE(played(audio::Cue::tab));
}

TEST_F(BladesScene, ThePageClosesWhenItsChannelEmpties)
{
    fill(8);
    auto design = concepts::make_blades(context_);
    design->enter();
    to_last_row(*design);
    send(*design, press(Action::confirm), 1.0f);
    for (int i = 0; i < 7; ++i)
        send(*design, nav(i % 2 ? Direction::right : Direction::down), 0.1f);
    // Two left: the focus stays inside.
    library_.titles.resize(2);
    ++library_.generation;
    send(*design, idle());
    expect_drawable(*design);
    library_.titles.resize(1);
    library_.hidden = {library_.titles[0].id};
    ++library_.generation;
    send(*design, idle(), 1.0f);
    expect_drawable(*design);
    send(*design, nav(Direction::right), 1.0f);
    EXPECT_TRUE(played(audio::Cue::tab)); // the blades again
}

TEST_F(BladesScene, SystemsLastRowOpensTheHiddenTitles)
{
    fill(3);
    library_.hidden = {"PPSA90100"};
    ++library_.generation;
    auto design = concepts::make_blades(context_);
    design->enter();
    for (int i = 0; i < 3; ++i)
        send(*design, nav(Direction::right), 1.0f);
    for (int i = 0; i < 12; ++i)
        send(*design, nav(Direction::down));
    expect_drawable(*design);
    send(*design, press(Action::confirm), 1.0f);
    EXPECT_TRUE(played(audio::Cue::open));
    EXPECT_EQ(context_.place_kind, static_cast<int>(looks::Kind::hidden));
    expect_drawable(*design);
    // Shown again: the page has nothing left and closes.
    library_.hidden.clear();
    ++library_.generation;
    send(*design, idle(), 1.0f);
    expect_drawable(*design);
    send(*design, nav(Direction::left), 1.0f);
    EXPECT_TRUE(played(audio::Cue::tab));
}

TEST_F(BladesScene, ArrivingFromAnotherLookTheBladeStaysWhenTheLibraryChanges)
{
    fill(8);
    library_.favourites = {"PPSA90100"};
    // Another look was on Game 6, in Games.
    context_.place_kind = static_cast<int>(looks::Kind::games);
    context_.place_title = "PPSA90106";
    auto design = concepts::make_blades(context_);
    design->enter();
    send(*design, idle());
    ++library_.generation; // a cover arrived
    send(*design, idle());
    EXPECT_EQ(context_.place_kind, static_cast<int>(looks::Kind::games));
    EXPECT_EQ(context_.place_title, "PPSA90106");
}

TEST_F(BladesScene, ArrivingOnATitleTheBladeDoesNotListKeepsIt)
{
    fill(8); // the blade lists 0, 1, 2 and 3
    context_.place_kind = static_cast<int>(looks::Kind::games);
    context_.place_title = "PPSA90106";
    auto design = concepts::make_blades(context_);
    design->enter();
    send(*design, idle());
    EXPECT_EQ(context_.place_title, "PPSA90106");
    send(*design, press(Action::confirm), 1.0f); // "All games" opens on it
    EXPECT_TRUE(played(audio::Cue::open));
    EXPECT_EQ(context_.place_title, "PPSA90106");
}

TEST_F(BladesScene, SettingsOpensAndClosesWithOneSound)
{
    auto design = concepts::make_blades(context_);
    design->enter();
    for (int i = 0; i < 3; ++i)
        send(*design, nav(Direction::right), 1.0f);
    send(*design, press(Action::confirm), 1.0f);
    EXPECT_EQ(cues().size(), 1u);
    send(*design, press(Action::back), 1.0f);
    EXPECT_EQ(cues().size(), 1u);
}

TEST_F(BladesScene, MoreAndFavoriteDuringAMoveAreNotRefused)
{
    fill(6);
    auto design = concepts::make_blades(context_);
    design->enter();
    send(*design, nav(Direction::left), 1.0f);
    send(*design, nav(Direction::right), 0.02f); // Games is on its way
    for (Action action : {Action::menu, Action::west})
    {
        send(*design, press(action), 0.0f);
        EXPECT_FALSE(played(audio::Cue::error));
    }
}

TEST_F(BladesScene, APressDuringAMoveStartsTheNextFromTheBladeBeingOpened)
{
    fill(6);
    auto design = concepts::make_blades(context_);
    design->enter();
    send(*design, nav(Direction::right), 0.05f); // 2To3
    send(*design, press(Action::confirm), 0.0f); // its content is not up yet
    EXPECT_TRUE(cues().empty());
    send(*design, nav(Direction::right), 1.0f); // 3To4
    ASSERT_EQ(cues().size(), 1u);
    EXPECT_EQ(cues()[0].variation, 2);
}

TEST_F(BladesScene, SystemOpensASettingsPageAndClosesWithIt)
{
    auto design = concepts::make_blades(context_);
    design->enter();
    for (int i = 0; i < 3; ++i)
        send(*design, nav(Direction::right), 1.0f);
    send(*design, press(Action::confirm), 1.0f);
    const std::vector<audio::CueEvent> heard = cues();
    EXPECT_EQ(std::count_if(heard.begin(), heard.end(), [](const audio::CueEvent &e)
                            { return e.cue == audio::Cue::modal_open; }),
              1);
    send(*design, nav(Direction::left), 1.0f);
    EXPECT_FALSE(played(audio::Cue::tab)); // Settings has the input
    send(*design, press(Action::back), 1.0f);
    send(*design, nav(Direction::left), 1.0f);
    EXPECT_TRUE(played(audio::Cue::tab));
    expect_drawable(*design);
}

TEST_F(BladesScene, ALongFramePlaysTheMovesSoundOnce)
{
    auto design = concepts::make_blades(context_);
    design->enter();
    feedback_.clear();
    design->update(nav(Direction::right), 0.5f, feedback_);
    EXPECT_EQ(feedback_.cues.size(), 1u);
    feedback_.clear();
    design->update(idle(), 0.5f, feedback_);
    EXPECT_TRUE(feedback_.cues.empty());
    expect_drawable(*design);
}

TEST_F(BladesScene, ReducedMotionLandsAtOnceWithItsSound)
{
    settings_.reduced_motion = true;
    auto design = concepts::make_blades(context_);
    design->enter();
    send(*design, nav(Direction::right), 0.0f);
    ASSERT_EQ(cues().size(), 1u);
    EXPECT_EQ(cues()[0].cue, audio::Cue::tab);
}

} // namespace
} // namespace hui
