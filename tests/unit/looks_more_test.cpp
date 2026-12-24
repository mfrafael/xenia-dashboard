// Dashboard looks - Tests for More, favourites and channels (looks/more.hpp).
// Copyright (C) 2026 mfrafael
// SPDX-License-Identifier: GPL-3.0-or-later

#include "concept_fixture.hpp"

#include "core/save_file.hpp"
#include "orion/drives.hpp"
#include "orion/prefs.hpp"
#include "looks/content.hpp"
#include "looks/launch.hpp"
#include "looks/more.hpp"

#include <gtest/gtest.h>

#include <algorithm>
#include <filesystem>
#include <tuple>

#include <sys/stat.h>

#include <cstdio>
#include <string>
#include <vector>

namespace hui
{
namespace
{

class LooksMoreTest : public testing::ConceptFixture
{
  protected:
    void SetUp() override
    {
        library_.state_dir = ::testing::TempDir() + "xiboca-channels";
        ::mkdir(library_.state_dir.c_str(), 0755);
        std::remove((library_.state_dir + "/channels.txt").c_str());
        std::remove((library_.state_dir + "/favourites.json").c_str());
        std::remove((library_.state_dir + "/library.json").c_str()); // names, hidden
        std::remove((library_.state_dir + "/custom-art/PPSA00001.png").c_str());
        library::Title game;
        game.id = "PPSA00001";
        game.name = "Astro";
        game.category = library::Category::game;
        library_.titles.push_back(game);
        library::Title app;
        app.id = "PPSA00002";
        app.name = "Recomp";
        app.category = library::Category::app;
        library_.titles.push_back(app);
    }

    std::vector<std::string> names(looks::Kind kind)
    {
        std::vector<std::string> found;
        for (const looks::Section &section : looks::sections(context_))
        {
            if (section.kind != kind)
                continue;
            for (const looks::Entry &entry : section.entries)
                found.push_back(entry.title);
        }
        return found;
    }

    // Presses one button, or moves, for a frame.
    bool press(looks::MoreMenu &menu, const looks::Entry &entry, Action action)
    {
        InputFrame input;
        input.pressed = action_bit(action);
        return menu.update(context_, input, &entry, 0.016f, feedback, launcher);
    }
    void down(looks::MoreMenu &menu, const looks::Entry &entry, int times)
    {
        InputFrame input;
        input.nav = Direction::down;
        for (int i = 0; i < times; ++i)
            menu.update(context_, input, &entry, 0.016f, feedback, launcher);
    }

    // The rows of the list open, as a look gets them.
    std::vector<std::string> rows(looks::MoreMenu &menu, const looks::Entry &entry,
                                  const looks::MorePanel &seen)
    {
        menu.update(context_, InputFrame{}, &entry, 0.016f, feedback, launcher); // coming in
        gfx::DrawList list;
        menu.draw(list, context_);
        std::vector<std::string> labels;
        for (const looks::MorePanel::Row &row : seen.rows)
            labels.push_back(row.label);
        return labels;
    }

    // The rows on one of the tabs.
    static std::vector<std::string> tab(const looks::MorePanel &seen, int which)
    {
        std::vector<std::string> out;
        for (const looks::MorePanel::Row &row : seen.rows)
        {
            if (row.tab == which)
                out.push_back(row.label);
        }
        return out;
    }

    // Goes to the row named and presses it. False when there is none.
    bool choose(looks::MoreMenu &menu, const looks::Entry &entry, const looks::MorePanel &seen,
                const std::string &wanted)
    {
        const std::vector<std::string> labels = rows(menu, entry, seen);
        const auto at = std::find(labels.begin(), labels.end(), wanted);
        if (at == labels.end())
            return false;
        const int to = static_cast<int>(at - labels.begin());
        InputFrame input;
        const auto tab_of = [&](int row) { return seen.rows[static_cast<std::size_t>(row)].tab; };
        for (int i = 0; i < 4 && !seen.tabs.empty() && tab_of(seen.choice) != tab_of(to); ++i)
        {
            input.nav = tab_of(seen.choice) < tab_of(to) ? Direction::right : Direction::left;
            menu.update(context_, input, &entry, 0.016f, feedback, launcher);
            gfx::DrawList list;
            menu.draw(list, context_);
        }
        for (int i = 0; i < 20; ++i)
        {
            input.nav = seen.choice < to ? Direction::down : Direction::up;
            if (seen.choice == to)
                break;
            menu.update(context_, input, &entry, 0.016f, feedback, launcher);
            gfx::DrawList list;
            menu.draw(list, context_);
        }
        press(menu, entry, Action::confirm);
        return true;
    }

    // The row named, on whichever tab has it.
    bool pick(looks::MoreMenu &menu, const looks::Entry &entry, const std::string &wanted)
    {
        menu.set_panel([this](gfx::DrawList &, const looks::MorePanel &panel) { picked_ = panel; },
                       0.2f);
        return choose(menu, entry, picked_, wanted);
    }

    looks::MorePanel picked_;
    app::Feedback feedback;
    looks::Launcher launcher;
};

// A rename is read back when the app opens again.
TEST_F(LooksMoreTest, ARenamedTitleKeepsItsNameNextTime)
{
    orion::LibraryPrefs prefs;
    prefs.set_title_name("PPSA00002", "Moon Garden");
    ASSERT_TRUE(orion::save_prefs(library_.state_dir, prefs));
    looks::load_choices(library_); // as the app does when it opens
    EXPECT_EQ(library_.titles[1].name, "Moon Garden");
    EXPECT_EQ(library_.titles[1].own_name, "Recomp");
    std::remove((library_.state_dir + "/library.json").c_str());
}

TEST_F(LooksMoreTest, AConsoleGameOffersItsAchievementsAndItsFacts)
{
    context_.engine.present = true;
    for (const auto &[wanted, kind] : {std::pair{"Achievements…", "achievements"},
                                       std::pair{"About this game…", "about"},
                                       std::pair{"Game patches…", "patches"}})
    {
        looks::MoreMenu menu;
        looks::MorePanel seen;
        menu.set_panel([&](gfx::DrawList &, const looks::MorePanel &panel) { seen = panel; }, 0.3f);
        looks::Entry entry;
        entry.title_at = 0;
        press(menu, entry, Action::menu);
        ASSERT_TRUE(choose(menu, entry, seen, wanted)) << wanted;
        EXPECT_EQ(context_.engine.open_kind, kind);
        EXPECT_EQ(context_.engine.open_game, "PPSA00001");
    }
}

// The page about a game has the details in it, so a computer has no Details.
TEST_F(LooksMoreTest, OnAComputerTheAboutPageTakesTheDetailsPlace)
{
    context_.engine.present = true;
    looks::MoreMenu menu;
    looks::MorePanel seen;
    menu.set_panel([&](gfx::DrawList &, const looks::MorePanel &panel) { seen = panel; }, 0.3f);
    looks::Entry entry;
    entry.title_at = 0;
    press(menu, entry, Action::menu);
    rows(menu, entry, seen);
    const std::vector<std::string> got = tab(seen, 1);
    ASSERT_GE(got.size(), 3u);
    EXPECT_EQ(got[0], "Open case");
    EXPECT_EQ(got[1], "About this game…");
    EXPECT_EQ(got[2], "Rename…"); // the cover and the name are told here too
    ASSERT_TRUE(choose(menu, entry, seen, "About this game…"));
    EXPECT_EQ(context_.engine.about.name, "Astro");
}

// A keyboard's I: the game's Information without going through More.
TEST_F(LooksMoreTest, TheKeyOpensInformationAndBackClosesIt)
{
    context_.engine.present = true;
    looks::MoreMenu menu;
    looks::MorePanel seen;
    menu.set_panel([&](gfx::DrawList &, const looks::MorePanel &panel) { seen = panel; }, 0.3f);
    looks::Entry entry;
    entry.title_at = 0;
    InputFrame key;
    key.info = true;
    EXPECT_TRUE(menu.update(context_, key, &entry, 0.016f, feedback, launcher));
    const std::vector<std::string> got = rows(menu, entry, seen);
    ASSERT_FALSE(got.empty());
    ASSERT_EQ(seen.tabs, (std::vector<std::string>{"Play", "Information", "Xenia"}));
    EXPECT_EQ(seen.tab, 1);
    EXPECT_EQ(got[static_cast<std::size_t>(seen.choice)], "Open case"); // its first row
    press(menu, entry, Action::back);
    EXPECT_FALSE(menu.is_open());
    // Through More it starts on Play.
    press(menu, entry, Action::menu);
    rows(menu, entry, seen);
    EXPECT_EQ(seen.tab, 0);
}

// After a cover, a source's other name for the game is offered; keeping is first.
TEST_F(LooksMoreTest, ASourcesNameIsOfferedAfterItsCover)
{
    looks::MoreMenu menu;
    looks::MorePanel seen;
    menu.set_panel([&](gfx::DrawList &, const looks::MorePanel &panel) { seen = panel; }, 0.3f);
    looks::Entry entry;
    entry.title_at = 0;
    press(menu, entry, Action::menu);
    menu.offer_name(context_, "Astro: The Long Way", feedback);
    EXPECT_EQ(rows(menu, entry, seen),
              (std::vector<std::string>{"Keep Astro", "Use Astro: The Long Way"}));
    EXPECT_EQ(seen.heading, "Which name?");
    ASSERT_TRUE(choose(menu, entry, seen, "Use Astro: The Long Way"));
    ASSERT_EQ(context_.new_names.size(), 1u);
    EXPECT_EQ(context_.new_names[0].second, "Astro: The Long Way");
    EXPECT_FALSE(menu.is_open());
}

TEST_F(LooksMoreTest, KeepingOrBackLeavesTheNameAndTheSameNameIsNotAsked)
{
    looks::MoreMenu menu;
    looks::MorePanel seen;
    menu.set_panel([&](gfx::DrawList &, const looks::MorePanel &panel) { seen = panel; }, 0.3f);
    looks::Entry entry;
    entry.title_at = 0;
    press(menu, entry, Action::menu);
    menu.offer_name(context_, "Astro: The Long Way", feedback);
    ASSERT_TRUE(choose(menu, entry, seen, "Keep Astro"));
    EXPECT_FALSE(menu.is_open());
    press(menu, entry, Action::menu);
    menu.offer_name(context_, "Astro: The Long Way", feedback);
    press(menu, entry, Action::back);
    EXPECT_FALSE(menu.is_open());
    EXPECT_TRUE(context_.new_names.empty());
    press(menu, entry, Action::menu);
    menu.offer_name(context_, "ASTRO", feedback); // only the letters' size
    menu.offer_name(context_, "", feedback);
    const std::vector<std::string> got = rows(menu, entry, seen);
    EXPECT_NE(seen.heading, "Which name?");
}

// Nothing to tell about a Settings tile, and no sound of refusal for a key.
TEST_F(LooksMoreTest, TheKeyDoesNothingWithoutAGame)
{
    looks::MoreMenu menu;
    looks::Entry tile;
    InputFrame key;
    key.info = true;
    feedback.cues.clear();
    EXPECT_FALSE(menu.update(context_, key, &tile, 0.016f, feedback, launcher));
    EXPECT_FALSE(menu.is_open());
    EXPECT_TRUE(feedback.cues.empty());
}

// Back from a screen More opened lands on the row that opened it.
TEST_F(LooksMoreTest, BackFromAPageComesBackToItsRow)
{
    context_.engine.present = true;
    looks::MoreMenu menu;
    looks::MorePanel seen;
    menu.set_panel([&](gfx::DrawList &, const looks::MorePanel &panel) { seen = panel; }, 0.3f);
    looks::Entry entry;
    entry.title_at = 0;
    press(menu, entry, Action::menu);
    ASSERT_TRUE(choose(menu, entry, seen, "About this game…"));
    ASSERT_FALSE(menu.is_open());
    context_.engine.back_to_more = true;
    menu.update(context_, InputFrame{}, &entry, 0.016f, feedback, launcher);
    ASSERT_TRUE(menu.is_open());
    EXPECT_FALSE(context_.engine.back_to_more);
    const std::vector<std::string> got = rows(menu, entry, seen);
    EXPECT_EQ(got[static_cast<std::size_t>(seen.choice)], "About this game…");
    EXPECT_EQ(seen.tab, 1);
}

// Back from renaming too; the name is left as it was.
TEST_F(LooksMoreTest, BackFromRenamingComesBackToMore)
{
    looks::MoreMenu menu;
    looks::MorePanel seen;
    menu.set_panel([&](gfx::DrawList &, const looks::MorePanel &panel) { seen = panel; }, 0.3f);
    looks::Entry entry;
    entry.title_at = 0;
    press(menu, entry, Action::menu);
    ASSERT_TRUE(choose(menu, entry, seen, "Rename…"));
    press(menu, entry, Action::back);
    EXPECT_TRUE(menu.is_open());
    EXPECT_EQ(rows(menu, entry, seen).at(static_cast<std::size_t>(seen.choice)).substr(0, 6),
              "Rename");
}

TEST_F(LooksMoreTest, APendingUpdateIsInstalledFromTheTopOfMore)
{
    context_.engine.present = true;
    library_.titles[0].update_pending = true;
    looks::MoreMenu menu;
    looks::MorePanel seen;
    menu.set_panel([&](gfx::DrawList &, const looks::MorePanel &panel) { seen = panel; }, 0.3f);
    looks::Entry entry;
    entry.title_at = 0;
    press(menu, entry, Action::menu);
    EXPECT_EQ(rows(menu, entry, seen).at(1), "Install update");
    ASSERT_TRUE(choose(menu, entry, seen, "Install update"));
    EXPECT_EQ(context_.engine.open_kind, "tu");
    EXPECT_EQ(context_.engine.open_game, "PPSA00001");
}

// Starting a game with an update waiting asks first, in every way of starting
// it: yes installs it and then plays, no plays it as it is, Back does neither.
class UpdateQuestionTest : public LooksMoreTest
{
  protected:
    void SetUp() override
    {
        LooksMoreTest::SetUp();
        context_.engine.present = true;
        library_.titles[0].update_pending = true;
        menu.set_panel([this](gfx::DrawList &, const looks::MorePanel &panel) { seen = panel; },
                       0.3f);
        entry.title_at = 0;
        launcher.press(context_, entry, feedback);
        menu.update(context_, InputFrame{}, &entry, 0.016f, feedback, launcher);
    }
    looks::MoreMenu menu;
    looks::MorePanel seen;
    looks::Entry entry;
};

TEST_F(UpdateQuestionTest, ItAsksBeforeStarting)
{
    EXPECT_EQ(context_.request.kind, app::HostRequest::none);
    ASSERT_TRUE(menu.is_open());
    EXPECT_EQ(rows(menu, entry, seen),
              (std::vector<std::string>{"Yes, update first", "No, just play"}));
    EXPECT_EQ(seen.heading, "Install the update?");
}

TEST_F(UpdateQuestionTest, NoPlaysItAsItIs)
{
    ASSERT_TRUE(choose(menu, entry, seen, "No, just play"));
    EXPECT_EQ(context_.request.kind, app::HostRequest::launch);
    EXPECT_TRUE(context_.engine.asks.empty());
}

TEST_F(UpdateQuestionTest, YesInstallsItAndThenPlays)
{
    ASSERT_TRUE(choose(menu, entry, seen, "Yes, update first"));
    ASSERT_EQ(context_.engine.asks.size(), 1u);
    EXPECT_NE(context_.engine.asks[0].find("\"tu\""), std::string::npos);
    press(menu, entry, Action::jump_next); // still installing
    EXPECT_EQ(context_.request.kind, app::HostRequest::none);
    context_.engine.answer(R"({"view":{"kind":"content","categories":[]}})");
    press(menu, entry, Action::jump_next);
    EXPECT_EQ(context_.request.kind, app::HostRequest::launch);
    EXPECT_FALSE(menu.is_open());
}

TEST_F(UpdateQuestionTest, AnUpdateThatFailsDoesNotStartTheGame)
{
    ASSERT_TRUE(choose(menu, entry, seen, "Yes, update first"));
    context_.engine.answer(R"({"error":"XboxUnity took too long"})");
    press(menu, entry, Action::jump_next);
    EXPECT_EQ(context_.request.kind, app::HostRequest::none);
    // Asked again, with the reason: it can still be played as it is.
    EXPECT_TRUE(menu.is_open());
    ASSERT_TRUE(choose(menu, entry, seen, "No, just play"));
    EXPECT_EQ(context_.request.kind, app::HostRequest::launch);
}

TEST_F(UpdateQuestionTest, BackStartsNothing)
{
    press(menu, entry, Action::back);
    EXPECT_FALSE(menu.is_open());
    EXPECT_EQ(context_.request.kind, app::HostRequest::none);
}

// What goes together is a tab: Left and Right change it, Up and Down stay on it.
TEST_F(LooksMoreTest, TheRowsAreInTabs)
{
    context_.engine.present = true;
    looks::MoreMenu menu;
    looks::MorePanel seen;
    menu.set_panel([&](gfx::DrawList &, const looks::MorePanel &panel) { seen = panel; }, 0.3f);
    looks::Entry entry;
    entry.title_at = 0;
    press(menu, entry, Action::menu);
    const std::vector<std::string> labels = rows(menu, entry, seen);
    const auto step = [&](Direction way)
    {
        InputFrame input;
        input.nav = way;
        menu.update(context_, input, &entry, 0.016f, feedback, launcher);
        rows(menu, entry, seen);
    };
    EXPECT_EQ(seen.tabs, (std::vector<std::string>{"Play", "Information", "Xenia"}));
    EXPECT_EQ(tab(seen, 0), (std::vector<std::string>{"Launch", "Add to Favorites", "Achievements…",
                                               "Hide this title"}));
    EXPECT_EQ(tab(seen, 2), (std::vector<std::string>{"Xenia Settings…", "DLC and updates…",
                                               "Game patches…", "Optimized settings…"}));
    for (int i = 0; i < 10; ++i)
        step(Direction::down);
    EXPECT_EQ(labels[static_cast<std::size_t>(seen.choice)], "Hide this title");
    step(Direction::right);
    EXPECT_EQ(seen.tab, 1);
    EXPECT_EQ(labels[static_cast<std::size_t>(seen.choice)], "Open case");
    step(Direction::up);
    EXPECT_EQ(seen.tab, 1);
    step(Direction::right);
    step(Direction::right);
    EXPECT_EQ(seen.tab, 2);
    step(Direction::left);
    EXPECT_EQ(seen.tab, 1);
    // Circle closes More from any tab.
    press(menu, entry, Action::back);
    EXPECT_FALSE(menu.is_open());
}

// With tiles, Left and Right walk the columns first, then the tabs.
TEST_F(LooksMoreTest, TilesGoToTheNextTabPastTheLastColumn)
{
    context_.engine.present = true;
    looks::MoreMenu menu;
    menu.set_columns(3);
    looks::MorePanel seen;
    menu.set_panel([&](gfx::DrawList &, const looks::MorePanel &panel) { seen = panel; }, 0.3f);
    looks::Entry entry;
    entry.title_at = 0;
    press(menu, entry, Action::menu);
    const auto step = [&](Direction way)
    {
        InputFrame input;
        input.nav = way;
        menu.update(context_, input, &entry, 0.016f, feedback, launcher);
        rows(menu, entry, seen);
    };
    step(Direction::right); // Play's second column
    EXPECT_EQ(seen.tab, 0);
    EXPECT_EQ(seen.choice, 3);
    step(Direction::right);
    EXPECT_EQ(seen.tab, 1);
    step(Direction::left);
    EXPECT_EQ(seen.tab, 0);
}

TEST_F(LooksMoreTest, SquareMakesAFavouriteShownFirstAndAgainTakesItOut)
{
    looks::MoreMenu menu;
    looks::Entry entry;
    entry.title_at = 1;
    InputFrame square;
    square.pressed = action_bit(Action::west);
    EXPECT_TRUE(menu.update(context_, square, &entry, 0.016f, feedback, launcher));
    EXPECT_FALSE(menu.is_open());
    looks::load_choices(library_);
    ASSERT_TRUE(looks::is_favourite(library_, "PPSA00002"));
    const std::vector<looks::Section> all = looks::sections(context_);
    ASSERT_FALSE(all.empty());
    EXPECT_EQ(all[0].kind, looks::Kind::favourites);
    EXPECT_EQ(names(looks::Kind::favourites), std::vector<std::string>{"Recomp"});
    EXPECT_EQ(names(looks::Kind::games), (std::vector<std::string>{"Astro", "Recomp"})); // still there

    menu.update(context_, square, &entry, 0.016f, feedback, launcher);
    looks::load_choices(library_);
    EXPECT_FALSE(looks::is_favourite(library_, "PPSA00002"));
    EXPECT_TRUE(names(looks::Kind::favourites).empty()); // no channel while empty
}

TEST_F(LooksMoreTest, CircleClosesMoreAndATileHasNone)
{
    looks::MoreMenu menu;
    looks::Entry entry;
    entry.title_at = 0;
    InputFrame options;
    options.pressed = action_bit(Action::menu);
    InputFrame circle;
    circle.pressed = action_bit(Action::back);
    menu.update(context_, options, &entry, 0.016f, feedback, launcher);
    EXPECT_TRUE(menu.update(context_, circle, &entry, 0.016f, feedback, launcher));
    EXPECT_FALSE(menu.is_open());

    looks::Entry tile; // Settings' tiles are not titles
    menu.update(context_, options, &tile, 0.016f, feedback, launcher);
    EXPECT_FALSE(menu.is_open());
}

TEST_F(LooksMoreTest, HideTakesATitleToHiddenAndShowBringsItBack)
{
    looks::MoreMenu menu;
    looks::Entry entry;
    entry.title_at = 1; // Recomp
    press(menu, entry, Action::menu);
    ASSERT_TRUE(pick(menu, entry, "Hide this title"));
    EXPECT_FALSE(menu.is_open());
    EXPECT_TRUE(context_.choices_changed);
    looks::load_choices(library_);
    EXPECT_TRUE(looks::is_hidden(library_, "PPSA00002"));
    EXPECT_EQ(names(looks::Kind::games), std::vector<std::string>{"Astro"});
    EXPECT_EQ(names(looks::Kind::hidden), std::vector<std::string>{"Recomp"});
    const std::vector<looks::Section> all = looks::sections(context_);
    ASSERT_GE(all.size(), 2u);
    EXPECT_EQ(all[all.size() - 2].kind, looks::Kind::hidden); // last, before Settings
    // ORION's library reads the same file.
    EXPECT_TRUE(orion::load_prefs(library_.state_dir).title_hidden("PPSA00002"));

    press(menu, entry, Action::menu);
    ASSERT_TRUE(pick(menu, entry, "Show this title"));
    looks::load_choices(library_);
    EXPECT_FALSE(looks::is_hidden(library_, "PPSA00002"));
    EXPECT_EQ(names(looks::Kind::games), (std::vector<std::string>{"Astro", "Recomp"}));
    EXPECT_TRUE(names(looks::Kind::hidden).empty());
}

TEST_F(LooksMoreTest, RenameTypesANameOptionsKeepsItAndCircleDropsIt)
{
    looks::MoreMenu menu;
    looks::Entry entry;
    entry.title_at = 1; // Recomp
    press(menu, entry, Action::menu);
    ASSERT_TRUE(pick(menu, entry, "Rename\xE2\x80\xA6"));
    EXPECT_TRUE(menu.is_open());      // the keyboard
    press(menu, entry, Action::west); // Square deletes: "Recom"
    press(menu, entry, Action::menu); // Options is Done
    EXPECT_FALSE(menu.is_open());
    ASSERT_EQ(context_.new_names.size(), 1u);
    EXPECT_EQ(context_.new_names[0].first, "PPSA00002");
    EXPECT_EQ(context_.new_names[0].second, "Recom");
    EXPECT_EQ(orion::load_prefs(library_.state_dir).title_name("PPSA00002"), "Recom");

    context_.new_names.clear();
    press(menu, entry, Action::menu);
    ASSERT_TRUE(pick(menu, entry, "Rename\xE2\x80\xA6"));
    press(menu, entry, Action::west);
    press(menu, entry, Action::back); // Circle: nothing changes, back to More
    EXPECT_TRUE(menu.is_open());
    EXPECT_TRUE(context_.new_names.empty());
}

TEST_F(LooksMoreTest, DetailsOpenOnTheTitleAndCircleClosesThem)
{
    looks::MoreMenu menu;
    looks::Entry entry;
    entry.title_at = 0; // Astro
    press(menu, entry, Action::menu);
    ASSERT_TRUE(pick(menu, entry, "Details\xE2\x80\xA6"));
    EXPECT_TRUE(menu.is_open());
    press(menu, entry, Action::back);
    for (int i = 0; i < 60 && menu.is_open(); ++i)
        menu.update(context_, InputFrame{}, &entry, 0.016f, feedback, launcher);
    EXPECT_FALSE(menu.is_open());
}

TEST_F(LooksMoreTest, OpenCaseShowsTheCaseUntilAButtonShutsIt)
{
    looks::MoreMenu menu;
    looks::Entry entry;
    entry.title_at = 0; // Astro, a game
    press(menu, entry, Action::menu);
    ASSERT_TRUE(pick(menu, entry, "Open case"));
    EXPECT_TRUE(launcher.playing());
    EXPECT_TRUE(menu.is_open());
    press(menu, entry, Action::back);
    for (int i = 0; i < 600 && launcher.playing(); ++i)
        launcher.update(context_, 0.016f);
    EXPECT_FALSE(launcher.playing());
    menu.update(context_, InputFrame{}, &entry, 0.016f, feedback, launcher);
    EXPECT_FALSE(menu.is_open());
    EXPECT_FALSE(context_.exit_requested);
}

TEST_F(LooksMoreTest, OnAComputerAPictureCanComeFromAFile)
{
    looks::MoreMenu menu;
    looks::MorePanel seen;
    menu.set_panel([&](gfx::DrawList &, const looks::MorePanel &panel) { seen = panel; }, 0.3f);
    looks::Entry entry;
    entry.title_at = 0;
    press(menu, entry, Action::menu);
    ASSERT_TRUE(choose(menu, entry, seen, "Picture from a file…"));
    EXPECT_FALSE(menu.is_open());
    EXPECT_EQ(context_.request.kind, app::HostRequest::pick_picture);
    EXPECT_EQ(context_.request.id, "PPSA00001");
}

TEST_F(LooksMoreTest, AGameJustAddedIsAskedItsName)
{
    looks::MoreMenu menu;
    looks::Entry entry;
    entry.title_at = 0;
    context_.ask_name = "PPSA00002";
    menu.update(context_, InputFrame{}, &entry, 0.016f, feedback, launcher);
    EXPECT_TRUE(menu.is_open());
    EXPECT_TRUE(context_.ask_name.empty());
    // Circle drops the question and the game keeps the name it has.
    press(menu, entry, Action::back);
    EXPECT_FALSE(menu.is_open());
    EXPECT_TRUE(context_.new_names.empty());
}

TEST_F(LooksMoreTest, AGameOnSeveralDiscsAsksWhichToStart)
{
    library_.titles[0].discs = {{"Disc 1", "/one", "/one"}, {"Disc 2", "/two", "/two"}};
    looks::MoreMenu menu;
    looks::Entry entry;
    entry.title_at = 0;
    launcher.press(context_, entry, feedback);
    EXPECT_FALSE(launcher.playing());
    InputFrame idle;
    EXPECT_TRUE(menu.update(context_, idle, &entry, 0.016f, feedback, launcher));
    EXPECT_TRUE(menu.is_open());
    // Circle leaves it, and nothing starts.
    press(menu, entry, Action::back);
    EXPECT_FALSE(menu.is_open());
    EXPECT_FALSE(menu.update(context_, idle, &entry, 0.016f, feedback, launcher));
    EXPECT_FALSE(launcher.playing());
    launcher.press(context_, entry, feedback);
    menu.update(context_, idle, &entry, 0.016f, feedback, launcher);
    down(menu, entry, 1);
    press(menu, entry, Action::confirm);
    EXPECT_FALSE(menu.is_open());
    EXPECT_TRUE(launcher.playing()); // the launch scene: the start is under way
}

TEST_F(LooksMoreTest, ItClosesWhenItsTitleIsNoLongerThere)
{
    looks::MoreMenu menu;
    looks::Entry entry;
    entry.title_at = 0;
    press(menu, entry, Action::menu);
    ASSERT_TRUE(menu.is_open());
    library_.titles.erase(library_.titles.begin()); // the next one is at its place now
    InputFrame idle;
    menu.update(context_, idle, &entry, 0.016f, feedback, launcher);
    EXPECT_FALSE(menu.is_open());
}

TEST_F(LooksMoreTest, SquareAmongTheCoversGivesTheAutomaticOneBack)
{
    for (const char *sub : {"/custom-art", "/custom-art/square"})
        ::mkdir((library_.state_dir + sub).c_str(), 0755);
    const std::string main = library_.state_dir + "/custom-art/PPSA00001.png";
    const std::string second = library_.state_dir + "/custom-art/square/PPSA00001.png";
    looks::MoreMenu menu;
    menu.set_square_choice(true);
    looks::Entry entry;
    entry.title_at = 0;
    struct stat info{};
    for (const int item : {6, 7}) // the main cover, then the secondary one
    {
        ASSERT_EQ(save::write_atomic(main, "png"), "");
        ASSERT_EQ(save::write_atomic(second, "png"), "");
        context_.custom_art_changed = false;
        press(menu, entry, Action::menu);
        ASSERT_TRUE(pick(menu, entry, item == 6 ? "Choose main cover\xE2\x80\xA6"
                                             : "Choose secondary cover\xE2\x80\xA6"));
        press(menu, entry, Action::west);
        EXPECT_FALSE(menu.is_open());
        EXPECT_TRUE(context_.custom_art_changed);
        EXPECT_EQ(::stat(main.c_str(), &info) == 0, item == 7);
        EXPECT_EQ(::stat(second.c_str(), &info) == 0, item == 6);
    }
    // With none chosen there is nothing to undo.
    std::remove(main.c_str());
    context_.custom_art_changed = false;
    press(menu, entry, Action::menu);
    ASSERT_TRUE(pick(menu, entry, "Choose main cover\xE2\x80\xA6"));
    press(menu, entry, Action::west);
    EXPECT_TRUE(menu.is_open());
    EXPECT_FALSE(context_.custom_art_changed);
}

TEST_F(LooksMoreTest, ALookDrawsItsOwnMore)
{
    looks::MoreMenu menu;
    looks::MorePanel seen;
    int drawn = 0;
    menu.set_panel(
        [&](gfx::DrawList &, const looks::MorePanel &panel)
        {
            seen = panel;
            ++drawn;
        },
        0.3f);
    looks::Entry entry;
    entry.title_at = 0;
    gfx::DrawList list;
    menu.draw(list, context_);
    EXPECT_EQ(drawn, 0);
    press(menu, entry, Action::menu);
    down(menu, entry, 1);
    InputFrame idle;
    for (int i = 0; i < 30; ++i)
        menu.update(context_, idle, &entry, 0.016f, feedback, launcher);
    menu.draw(list, context_);
    EXPECT_EQ(drawn, 1);
    EXPECT_TRUE(list.empty()); // nothing of the panel the looks share
    EXPECT_EQ(seen.name, library_.titles[0].name);
    EXPECT_EQ(seen.choice, 1);
    EXPECT_FLOAT_EQ(seen.shown, 1.0f);
    ASSERT_GE(seen.rows.size(), 4u);
    EXPECT_EQ(seen.rows[0].label, "Launch");
    // Still drawn as it goes.
    press(menu, entry, Action::back);
    menu.update(context_, idle, &entry, 0.016f, feedback, launcher);
    menu.draw(list, context_);
    EXPECT_EQ(drawn, 2);
    EXPECT_LT(seen.shown, 1.0f);
}

TEST_F(LooksMoreTest, ALookDrawsItsOwnDetails)
{
    looks::MoreMenu menu;
    int drawn = 0;
    int focus = -1;
    std::string name;
    float shown = 0.0f;
    menu.set_details_panel(
        [&](gfx::DrawList &, const orion::TitleDetails &details, float in)
        {
            ++drawn;
            focus = details.focus();
            name = details.facts().name;
            shown = in;
        });
    looks::Entry entry;
    entry.title_at = 0;
    InputFrame idle;
    gfx::DrawList list;
    press(menu, entry, Action::menu);
    menu.draw(list, context_);
    EXPECT_EQ(drawn, 0);
    InputFrame to_tab;
    to_tab.nav = Direction::right;
    menu.update(context_, to_tab, &entry, 0.016f, feedback, launcher); // Information
    press(menu, entry, Action::confirm); // Details
    for (int i = 0; i < 60; ++i)
        menu.update(context_, idle, &entry, 0.016f, feedback, launcher);
    list.clear();
    menu.draw(list, context_);
    EXPECT_EQ(drawn, 1);
    EXPECT_TRUE(list.empty()); // nor the kit's sheet
    EXPECT_EQ(name, library_.titles[0].name);
    EXPECT_FLOAT_EQ(shown, 1.0f);
    EXPECT_EQ(focus, 0);
    down(menu, entry, 3); // Favourites is the last that takes the focus
    menu.draw(list, context_);
    EXPECT_EQ(focus, 1);
    press(menu, entry, Action::back);
    EXPECT_FALSE(menu.is_open());
    menu.update(context_, idle, &entry, 0.016f, feedback, launcher);
    menu.draw(list, context_);
    EXPECT_LT(shown, 1.0f);
}

TEST_F(LooksMoreTest, ThePageComesInAfterThePanelAndGoesWithIt)
{
    looks::MoreMenu menu;
    looks::MorePanel seen;
    bool open = false;
    menu.set_panel(
        [&](gfx::DrawList &, const looks::MorePanel &panel)
        {
            seen = panel;
            open = panel.details != nullptr && panel.details->is_open();
        },
        0.2f);
    menu.set_page();
    looks::Entry entry;
    entry.title_at = 0;
    const auto rest = [&]()
    {
        for (int i = 0; i < 60; ++i)
            menu.update(context_, InputFrame{}, &entry, 0.016f, feedback, launcher);
        gfx::DrawList list;
        menu.draw(list, context_);
        EXPECT_TRUE(list.empty()); // nor the kit's sheet
    };
    const auto go = [&](Direction way)
    {
        InputFrame input;
        input.nav = way;
        menu.update(context_, input, &entry, 0.016f, feedback, launcher);
    };
    press(menu, entry, Action::menu);
    {
        gfx::DrawList list;
        menu.update(context_, InputFrame{}, &entry, 0.016f, feedback, launcher);
        menu.draw(list, context_);
        EXPECT_FLOAT_EQ(seen.behind, 0.0f); // More comes in first
    }
    rest();
    ASSERT_NE(seen.details, nullptr);
    EXPECT_EQ(seen.details->facts().name, library_.titles[0].name);
    EXPECT_FALSE(seen.details->rows().empty());
    EXPECT_FALSE(open);
    EXPECT_FLOAT_EQ(seen.behind, 1.0f);
    EXPECT_FLOAT_EQ(seen.front, 0.0f);
    // Only its row opens it; Circle brings More back, its row kept.
    go(Direction::right);
    EXPECT_FALSE(open);
    InputFrame to_tab;
    to_tab.nav = Direction::right;
    menu.update(context_, to_tab, &entry, 0.016f, feedback, launcher); // Information
    press(menu, entry, Action::confirm); // Details
    rest();
    EXPECT_TRUE(open);
    EXPECT_FLOAT_EQ(seen.front, 1.0f);
    EXPECT_FLOAT_EQ(seen.shown, 1.0f);
    press(menu, entry, Action::back);
    rest();
    EXPECT_TRUE(menu.is_open());
    EXPECT_FALSE(open);
    EXPECT_FLOAT_EQ(seen.front, 0.0f);
    EXPECT_EQ(seen.tab, 1); // Information
    EXPECT_EQ(seen.rows[static_cast<std::size_t>(seen.choice)].label, "Details…");
    press(menu, entry, Action::back);
    EXPECT_FALSE(menu.is_open());
    rest();
    EXPECT_FLOAT_EQ(menu.shown(), 0.0f);
    // Opened again it starts on More.
    press(menu, entry, Action::menu);
    rest();
    EXPECT_FLOAT_EQ(seen.front, 0.0f);
}

TEST_F(LooksMoreTest, AsTilesItWalksTheColumnsAndStops)
{
    looks::MoreMenu menu;
    looks::MorePanel seen;
    menu.set_panel([&](gfx::DrawList &, const looks::MorePanel &panel) { seen = panel; }, 0.2f);
    menu.set_page();
    menu.set_columns(3);
    context_.engine.present = true; // four rows on Play
    looks::Entry entry;
    entry.title_at = 0;
    press(menu, entry, Action::menu);
    const auto go = [&](Direction way)
    {
        InputFrame input;
        input.nav = way;
        menu.update(context_, input, &entry, 0.016f, feedback, launcher);
        gfx::DrawList list;
        menu.draw(list, context_);
        return seen.choice;
    };
    EXPECT_EQ(go(Direction::up), 0);
    EXPECT_EQ(go(Direction::left), 0);
    EXPECT_EQ(go(Direction::down), 1);
    EXPECT_EQ(go(Direction::down), 2);
    EXPECT_EQ(go(Direction::down), 2); // the column ends
    EXPECT_EQ(go(Direction::right), 3); // the shorter last column
    EXPECT_EQ(seen.tab, 0);
    EXPECT_FALSE(seen.details->is_open());
    EXPECT_EQ(go(Direction::left), 0);
    for (std::size_t i = 0; i < seen.rows.size(); ++i)
        go(Direction::right);
    EXPECT_EQ(seen.tab, static_cast<int>(seen.tabs.size()) - 1);
    EXPECT_FALSE(seen.details->is_open()); // nothing past the last tab
}

TEST_F(LooksMoreTest, APageOfDetailsOpensFromItsRowAndCircleComesBack)
{
    looks::MoreMenu menu;
    looks::MorePanel seen;
    menu.set_panel([&](gfx::DrawList &, const looks::MorePanel &panel) { seen = panel; }, 0.2f);
    menu.set_page();
    looks::Entry entry;
    entry.title_at = 0;
    const auto send = [&](Direction way, std::uint32_t pressed)
    {
        InputFrame input;
        input.nav = way;
        input.pressed = pressed;
        menu.update(context_, input, &entry, 0.016f, feedback, launcher);
        gfx::DrawList list;
        menu.draw(list, context_);
    };
    press(menu, entry, Action::menu);
    send(Direction::right, 0);
    ASSERT_NE(seen.details, nullptr);
    EXPECT_FALSE(seen.details->is_open());
    send(Direction::right, 0); // Information
    send(Direction::none, action_bit(Action::confirm)); // Details
    EXPECT_TRUE(seen.details->is_open());
    send(Direction::left, 0);
    EXPECT_TRUE(seen.details->is_open());
    send(Direction::none, action_bit(Action::back));
    EXPECT_FALSE(seen.details->is_open());
    EXPECT_TRUE(menu.is_open());
    EXPECT_EQ(seen.tab, 1); // Information
    EXPECT_EQ(seen.rows[static_cast<std::size_t>(seen.choice)].label, "Details…"); // on its row still
    send(Direction::none, action_bit(Action::back));
    EXPECT_FALSE(menu.is_open());
}

TEST_F(LooksMoreTest, WithoutADeckRightDoesNothingInMore)
{
    looks::MoreMenu menu;
    looks::MorePanel seen;
    menu.set_panel([&](gfx::DrawList &, const looks::MorePanel &panel) { seen = panel; }, 0.2f);
    looks::Entry entry;
    entry.title_at = 0;
    press(menu, entry, Action::menu);
    InputFrame right;
    right.nav = Direction::right;
    menu.update(context_, right, &entry, 0.016f, feedback, launcher);
    gfx::DrawList list;
    menu.draw(list, context_);
    EXPECT_EQ(seen.details, nullptr);
    EXPECT_FLOAT_EQ(seen.front, 0.0f);
}

TEST_F(LooksMoreTest, SquareChoiceOffersBothCovers)
{
    // Blades: Choose main cover, then Choose secondary cover, which opens a picker as the first does.
    looks::MoreMenu menu;
    menu.set_square_choice(true);
    looks::Entry entry;
    entry.title_at = 0;
    press(menu, entry, Action::menu);
    ASSERT_TRUE(pick(menu, entry, "Choose secondary cover\xE2\x80\xA6"));
    EXPECT_TRUE(menu.is_open());
    EXPECT_FALSE(context_.choices_changed);
}

// The first cover a player ever chooses may be a secondary one: its folder is
// two deep and neither level is there yet.
TEST(LooksMore, ASecondaryCoverIsKeptWithNoCoverChosenBefore)
{
    const std::string state = ::testing::TempDir() + "xiboca-first-square";
    std::filesystem::remove_all(state);
    ::mkdir(state.c_str(), 0755);
    EXPECT_EQ(looks::keep_cover(state, "PPSA00001", "png", true), "");
    struct stat info{};
    EXPECT_EQ(::stat((state + "/custom-art/square/PPSA00001.png").c_str(), &info), 0);
}

TEST_F(LooksMoreTest, ChoosePictureShowsLaunchBoxsCoversAndCircleGoesBack)
{
    looks::MoreMenu menu;
    looks::Entry entry;
    entry.title_at = 0; // Astro
    press(menu, entry, Action::menu);
    ASSERT_TRUE(pick(menu, entry, "Choose picture\xE2\x80\xA6"));
    EXPECT_TRUE(menu.is_open());
    press(menu, entry, Action::confirm); // nothing fetched yet: refused
    EXPECT_TRUE(menu.is_open());
    press(menu, entry, Action::back); // back to More
    EXPECT_TRUE(menu.is_open());
    EXPECT_TRUE(context_.backdrop_path.empty());
    press(menu, entry, Action::back);
    EXPECT_FALSE(menu.is_open());
}

TEST(LooksInput, L1AndR1StepTheChannelAlongTheLooksDirection)
{
    InputFrame r1;
    r1.pressed = action_bit(Action::jump_next);
    EXPECT_EQ(looks::look_input(false, r1, Direction::right).nav, Direction::right);
    InputFrame l1;
    l1.pressed = action_bit(Action::jump_prev);
    EXPECT_EQ(looks::look_input(false, l1, Direction::down).nav, Direction::up);
    EXPECT_EQ(looks::look_input(false, l1, Direction::none).nav, Direction::none);
    EXPECT_EQ(looks::look_input(true, r1, Direction::right).pressed, 0u);
}

} // namespace
} // namespace hui
