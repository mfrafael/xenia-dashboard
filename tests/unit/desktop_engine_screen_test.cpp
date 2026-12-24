// Xenia Dashboard - Tests of the Xenia Settings pages (looks/engine_settings.cpp).
// Copyright (C) 2026 mfrafael
// SPDX-License-Identifier: GPL-3.0-or-later

#include "concept_fixture.hpp"

#include "concepts/concepts.hpp"

#include "looks/content.hpp"
#include "looks/settings_screen.hpp"

#include <gtest/gtest.h>

#include <algorithm>
#include <string>

namespace hui
{
namespace
{

const char *const kSettings =
    R"({"view":{"title":"","game":"","kind":"settings","categories":[)"
    R"({"name":"Display","description":"Picture","rows":[)"
    R"({"id":"Display.fullscreen","label":"Fullscreen","description":"d","choices":["On","Off"],"choice":0},)"
    R"({"id":"Storage.content_root","label":"Content folder","description":"","text":"/a"}]},)"
    R"({"name":"Advanced: GPU","description":"","rows":[)"
    R"({"id":"GPU.gpu","label":"gpu","description":"","choices":["any","vulkan"],"choice":0}]}]}})";

class EngineScreenTest : public testing::ConceptFixture
{
  protected:
    void SetUp() override
    {
        context_.engine.present = true;
    }
    void step(const InputFrame &input)
    {
        feedback_.clear();
        screen_.update(context_, input, nullptr, 1.0f / 60.0f, feedback_);
    }
    void answer(const char *reply)
    {
        context_.engine.answer(reply);
        step(InputFrame{});
    }
    void opened()
    {
        screen_.open(context_, looks::Role::xenia, feedback_);
        context_.engine.asks.clear();
        answer(kSettings);
    }
    looks::SettingsScreen screen_;
};

const char *const kAbout =
    R"({"view":{"title":"Tin Orchard","game":"g1","kind":"about","categories":[)"
    R"({"name":"About this game","description":"","rows":[)"
    R"({"id":"about:Developer","label":"Developer","description":"","choices":["Tin Works"],"choice":0},)"
    R"({"id":"about:Publisher","label":"Publisher","description":"","choices":["Orchard House"],"choice":0},)"
    R"({"id":"about:Genre","label":"Genre","description":"","choices":["Puzzle"],"choice":0},)"
    R"({"id":"about:Release date","label":"Release date","description":"","choices":["2009-03-12"],"choice":0},)"
    R"({"id":"about:Saves","label":"Saves","description":"","choices":["2"],"choice":0},)"
    R"({"id":"about:DLC","label":"DLC","description":"","choices":["0"],"choice":0},)"
    R"({"id":"about:text:0","label":"A keeper rows out","description":"","choices":[""],"choice":0},)"
    R"({"id":"about:text:1","label":"every night.","description":"","choices":[""],"choice":0}]}]}})";

// "About this game" is a page to read: one screen with the catalogue's words,
// what Xenia holds and the file's facts.
class AboutScreenTest : public EngineScreenTest
{
  protected:
    void SetUp() override
    {
        EngineScreenTest::SetUp();
        library::Title game;
        game.id = "g1";
        game.name = "Tin Orchard";
        library_.titles.push_back(game);
        screen_.set_about(
            [this](gfx::DrawList &, const looks::AboutPage &page)
            {
                seen_ = page;
                return 2; // two lines past what fits
            });
    }
    void ask()
    {
        context_.engine.about = {};
        context_.engine.about.name = "Tin Orchard";
        context_.engine.about.id = "4D000001";
        context_.engine.about.path = "/games/orchard.iso";
        context_.engine.about.play_time = "3 h 20 m";
        context_.engine.open_game = "g1";
        context_.engine.open_kind = "about";
        step(InputFrame{});
    }
    void draw()
    {
        step(InputFrame{});
        gfx::DrawList list;
        screen_.draw(list, context_);
    }
    void move(Direction way)
    {
        InputFrame input;
        input.nav = way;
        step(input);
        draw();
    }
    std::string fact(const std::string &label) const
    {
        for (const auto &[name, value] : seen_.facts)
            if (name == label)
                return value;
        return {};
    }
    looks::AboutPage seen_;
};

TEST_F(AboutScreenTest, EverythingIsOnOnePage)
{
    ask();
    answer(kAbout);
    draw();
    EXPECT_EQ(seen_.name, "Tin Orchard");
    EXPECT_EQ(seen_.credits, "Tin Works · Orchard House · 2009-03-12");
    EXPECT_EQ(seen_.tags, "Puzzle");
    EXPECT_EQ(seen_.description, "A keeper rows out every night.");
    EXPECT_EQ(seen_.held, "Saves 2"); // none of a kind: not told
    EXPECT_EQ(fact("Title ID"), "4D000001");
    EXPECT_EQ(fact("Played for"), "3 h 20 m");
    EXPECT_EQ(seen_.path, "/games/orchard.iso");
}

TEST_F(AboutScreenTest, APcGameAsksTheHelperNothing)
{
    library_.titles.back().pc = true;
    context_.engine.asks.clear();
    ask();
    draw();
    EXPECT_TRUE(context_.engine.asks.empty());
    EXPECT_EQ(seen_.name, "Tin Orchard");
    EXPECT_FALSE(seen_.waiting);
}

TEST_F(AboutScreenTest, DownScrollsNoFurtherThanTheEnd)
{
    ask();
    answer(kAbout);
    draw();
    for (int i = 0; i < 5; ++i)
        move(Direction::down);
    EXPECT_EQ(seen_.scroll, 2);
    move(Direction::up);
    EXPECT_LT(seen_.scroll, 2);
}

TEST_F(AboutScreenTest, BackClosesThePage)
{
    ask();
    InputFrame input;
    input.pressed = action_bit(Action::back);
    step(input);
    EXPECT_FALSE(screen_.is_open());
    // It was opened from More: that is where Back leads.
    EXPECT_TRUE(context_.engine.back_to_more);
}

TEST_F(AboutScreenTest, TheMoreButtonClosesEverything)
{
    ask();
    InputFrame input;
    input.pressed = action_bit(Action::menu);
    step(input);
    EXPECT_FALSE(screen_.is_open());
    EXPECT_FALSE(context_.engine.back_to_more);
}

TEST_F(EngineScreenTest, AnAchievementsPictureIsAskedForAndDrawnOnItsRow)
{
    library::Title game;
    game.id = "g1";
    library_.titles.push_back(game);
    looks::SettingsPanel seen;
    screen_.set_panel([&](gfx::DrawList &, const looks::SettingsPanel &panel) { seen = panel; },
                      0.2f);
    context_.engine.open_game = "g1";
    context_.engine.open_kind = "achievements";
    step(InputFrame{});
    answer(R"({"view":{"title":"T","game":"g1","kind":"achievements","categories":[)"
           R"({"name":"Achievements","description":"","rows":[)"
           R"({"id":"about:achievement:1","label":"Far Shore","description":"","choices":["Locked"],)"
           R"("choice":0,"icon":"/i/7.png","faded":true}]}]}})");
    library_.thumbs["/i/7.png"].texture = 9;
    context_.thumbs.clear();
    step(InputFrame{});
    EXPECT_EQ(context_.thumbs, std::vector<std::string>{"/i/7.png"});
    gfx::DrawList list;
    screen_.draw(list, context_);
    ASSERT_EQ(seen.rows.size(), 1u);
    EXPECT_TRUE(seen.rows[0].pictured);
    EXPECT_EQ(seen.rows[0].picture, 9u);
    EXPECT_TRUE(seen.rows[0].faded);
}

TEST_F(EngineScreenTest, TheGamesWithAnUpdatePendingDisturbNoPage)
{
    context_.engine.ask("x");
    context_.engine.answer(R"({"updates":["g1","g2"]})");
    EXPECT_EQ(context_.engine.updates, (std::vector<std::string>{"g1", "g2"}));
    EXPECT_TRUE(context_.engine.waiting);
    context_.engine.answer(R"({"updates":[]})");
    EXPECT_TRUE(context_.engine.updates.empty());
}

TEST_F(EngineScreenTest, TheTileIsOnlyThereWithAHelper)
{
    const auto has = [this]
    {
        const auto all = looks::sections(context_);
        for (const looks::Entry &entry : all.back().entries)
            if (entry.role == looks::Role::xenia)
                return true;
        return false;
    };
    EXPECT_TRUE(has());
    context_.engine.present = false;
    EXPECT_FALSE(has());
}

TEST_F(EngineScreenTest, OpeningAsksAndWaitsForTheAnswer)
{
    screen_.open(context_, looks::Role::xenia, feedback_);
    ASSERT_EQ(context_.engine.asks.size(), 1u);
    EXPECT_EQ(context_.engine.asks[0], R"({"cmd":"open","game":""})");
    ASSERT_EQ(screen_.row_count(), 3); // Version and updates, the folders, reading
    answer(kSettings);
    ASSERT_EQ(screen_.row_count(), 4);
    EXPECT_EQ(screen_.row_label(0), "Version and updates"); // getting Xenia comes first
    EXPECT_EQ(screen_.row_label(1), "Game folders");
    EXPECT_EQ(screen_.row_label(2), "Display");
    EXPECT_EQ(screen_.row_label(3), "Advanced");
}

TEST_F(EngineScreenTest, LeftAndRightSendTheChoice)
{
    opened();
    step(nav(Direction::down));
    step(nav(Direction::down));
    step(press(Action::confirm));
    ASSERT_EQ(screen_.row_count(), 2);
    EXPECT_EQ(screen_.row_choice(0), "On");
    EXPECT_EQ(screen_.row_text(1), "/a");
    step(nav(Direction::right));
    ASSERT_EQ(context_.engine.asks.size(), 1u);
    EXPECT_EQ(context_.engine.asks[0],
              R"({"cmd":"set","game":"","id":"Display.fullscreen","choice":1})");
    EXPECT_EQ(screen_.row_choice(0), "Off");
}

TEST_F(EngineScreenTest, BackGoesUpAPageAtATime)
{
    opened();
    step(nav(Direction::down));
    step(nav(Direction::down));
    step(nav(Direction::down));
    step(press(Action::confirm)); // Advanced
    ASSERT_EQ(screen_.row_count(), 1);
    EXPECT_EQ(screen_.row_label(0), "GPU");
    step(press(Action::confirm));
    EXPECT_EQ(screen_.row_label(0), "gpu");
    step(press(Action::back));
    EXPECT_EQ(screen_.row_label(0), "GPU");
    step(press(Action::back));
    EXPECT_EQ(screen_.row_label(screen_.focus()), "Advanced");
    step(press(Action::back));
    EXPECT_FALSE(screen_.is_open());
}

TEST_F(EngineScreenTest, AGamesPatchesOpenWhenMoreAsks)
{
    context_.engine.open_game = "4D5307D5";
    context_.engine.open_kind = "patches";
    step(InputFrame{});
    EXPECT_TRUE(screen_.is_open());
    ASSERT_EQ(context_.engine.asks.size(), 1u);
    EXPECT_EQ(context_.engine.asks[0], R"({"cmd":"patches","game":"4D5307D5"})");
    context_.engine.asks.clear();
    answer(R"({"view":{"title":"T","game":"4D5307D5","kind":"patches","categories":[{"name":"Patches",)"
           R"("description":"","rows":[{"id":"patch:60 FPS","label":"60 FPS","description":"","choices":["Off","On"],"choice":0},)"
           R"({"id":"download","label":"Download patches","description":""}]}]}})");
    ASSERT_EQ(screen_.row_count(), 2);
    step(nav(Direction::right));
    step(nav(Direction::down));
    step(press(Action::confirm));
    ASSERT_EQ(context_.engine.asks.size(), 2u);
    EXPECT_EQ(context_.engine.asks[0],
              R"({"cmd":"patch","game":"4D5307D5","id":"patch:60 FPS","choice":1})");
    EXPECT_EQ(context_.engine.asks[1], R"({"cmd":"download","game":"4D5307D5"})");
}

TEST_F(EngineScreenTest, DlcAndUpdatesInstallFromTheGamesPage)
{
    context_.engine.open_game = "4D5307D5";
    context_.engine.open_kind = "content";
    step(InputFrame{});
    ASSERT_EQ(context_.engine.asks.size(), 1u);
    EXPECT_EQ(context_.engine.asks[0], R"({"cmd":"content","game":"4D5307D5"})");
    context_.engine.asks.clear();
    const char *page =
        R"({"view":{"title":"T","game":"4D5307D5","kind":"content","categories":[{"name":"DLC and updates",)"
        R"("description":"","rows":[{"id":"pkg.0","label":"Map Pack","description":"DLC, 3 MB","choices":["Install"],"choice":0}]}]}})";
    answer(page);
    ASSERT_EQ(screen_.row_count(), 1);
    EXPECT_EQ(screen_.row_text(0), "Install");
    step(press(Action::confirm));
    ASSERT_EQ(context_.engine.asks.size(), 1u);
    EXPECT_EQ(context_.engine.asks[0], R"({"cmd":"pkg.0","game":"4D5307D5"})");
    answer(R"({"progress":"40%"})");
    EXPECT_EQ(screen_.row_label(0), "Installing");
    EXPECT_EQ(screen_.row_text(0), "40%");
}

TEST_F(EngineScreenTest, AchievementsAndFactsAreAskedForAndOnlyRead)
{
    for (const char *kind : {"achievements", "about"})
    {
        context_.engine.open_game = "4D5307D5";
        context_.engine.open_kind = kind;
        context_.engine.asks.clear();
        screen_.open(context_, looks::Role::xenia, feedback_);
        ASSERT_EQ(context_.engine.asks.size(), 1u);
        EXPECT_EQ(context_.engine.asks[0],
                  std::string(R"({"cmd":")") + kind + R"(","game":"4D5307D5"})");
        context_.engine.asks.clear();
        const std::string page =
            std::string(R"({"view":{"title":"T","game":"4D5307D5","kind":")") + kind +
            R"(","categories":[{"name":"N","description":"","rows":[)"
            R"({"id":"about:1","label":"First Step","description":"25 G","choices":["Unlocked"],"choice":0}]}]}})";
        answer(page.c_str());
        ASSERT_EQ(screen_.row_count(), 1);
        EXPECT_EQ(screen_.row_text(0), "Unlocked");
        step(press(Action::confirm));
        EXPECT_TRUE(context_.engine.asks.empty()) << kind;
        screen_.close_quietly(context_);
    }
}

TEST_F(EngineScreenTest, AFailureIsSaid)
{
    screen_.open(context_, looks::Role::xenia, feedback_);
    answer(R"({"error":"No Xenia is set up yet."})");
    ASSERT_EQ(screen_.row_count(), 3);
    EXPECT_EQ(screen_.row_description(2), "No Xenia is set up yet.");
}

// The folder of the builds is picked by the window too, not typed.
TEST_F(EngineScreenTest, MovingXeniaAsksTheWindowForAFolder)
{
    context_.engine.open_kind = "versions";
    screen_.open(context_, looks::Role::xenia, feedback_);
    answer(R"({"view":{"title":"","game":"","kind":"versions","categories":[{"name":"Version and updates",)"
           R"("description":"","rows":[{"id":"movexenia","label":"Where Xenia is installed",)"
           R"("description":"","text":"/games/xenia"}]}]}})");
    ASSERT_EQ(screen_.row_count(), 1);
    context_.engine.asks.clear();
    step(press(Action::confirm));
    EXPECT_EQ(context_.request.kind, app::HostRequest::add_folder);
    EXPECT_EQ(context_.request.id, "movexenia");
    EXPECT_TRUE(context_.engine.asks.empty());
}

TEST_F(EngineScreenTest, GameFoldersIsAPageAndAddingAsksTheWindow)
{
    opened();
    step(nav(Direction::down));
    step(press(Action::confirm));
    ASSERT_EQ(context_.engine.asks.size(), 1u);
    EXPECT_EQ(context_.engine.asks[0], R"({"cmd":"folders","game":""})");
    context_.engine.asks.clear();
    answer(R"({"view":{"title":"","game":"","kind":"folders","categories":[{"name":"Game folders",)"
           R"("description":"","rows":[{"id":"addfolder","label":"Add folder","description":""},)"
           R"({"id":"rescan","label":"Look for new games","description":""}]}]}})");
    ASSERT_EQ(screen_.row_count(), 2);
    step(press(Action::confirm));
    EXPECT_EQ(context_.request.kind, app::HostRequest::add_folder);
    EXPECT_TRUE(context_.engine.asks.empty()); // the window picks the folder first
    step(nav(Direction::down));
    step(press(Action::confirm));
    ASSERT_EQ(context_.engine.asks.size(), 1u);
    EXPECT_EQ(context_.engine.asks[0], R"({"cmd":"rescan","game":""})");
    step(press(Action::back));
    EXPECT_EQ(context_.engine.asks.back(), R"({"cmd":"open","game":""})");
}

TEST_F(EngineScreenTest, TheHelperSaysWhenTheGamesChanged)
{
    EXPECT_FALSE(context_.engine.reload);
    context_.engine.answer(R"({"reload":true,"view":{"kind":"folders","categories":[]}})");
    EXPECT_TRUE(context_.engine.reload);
}

} // namespace
} // namespace hui

namespace hui
{
namespace
{

// A PC game just added: whichever dashboard is up asks its name.
TEST_F(EngineScreenTest, EveryDashboardAsksANewGamesName)
{
    library::Title title;
    title.id = "pc42";
    title.name = "Super Kart";
    title.pc = true;
    library_.titles = {title};
    for (const auto make :
         {concepts::make_blades, concepts::make_nxe, concepts::make_kinect, concepts::make_metro})
    {
        const auto design = make(context_);
        design->enter();
        context_.ask_name = "pc42";
        design->update(InputFrame{}, 1.0f / 60.0f, feedback_);
        EXPECT_TRUE(context_.ask_name.empty()) << design->info().name;
    }
}

// More, on each dashboard, reaches a game's own settings and its patches.
TEST_F(EngineScreenTest, EveryDashboardOpensAGamesSettingsAndPatches)
{
    library::Title title;
    title.id = "4D5307D5";
    title.name = "Tin Orchard";
    library_.state_dir = ::testing::TempDir() + "xd2-engine-looks";
    library_.titles = {title};
    // Rows as (rights, downs): Right changes More's tab (in Metro, walks its
    // columns of three first), Down walks the rows.
    std::vector<std::pair<int, int>> rows;
    for (int right = 0; right < 6; ++right)
        for (int down = 0; down < 5; ++down)
            rows.emplace_back(right, down);
    for (const auto make :
         {concepts::make_blades, concepts::make_nxe, concepts::make_kinect, concepts::make_metro})
    {
        for (const std::string wanted :
             {"open", "patches", "optimized", "content", "achievements", "about"})
        {
            bool asked = false;
            // Walked by hand: to the game, its More and a row of one of its tabs.
            for (int way = 0; way < 25 && !asked; ++way)
            {
                for (std::size_t first = 0; first < rows.size() && !asked; ++first)
                {
                        // A wrong row on the way (Hide, Favorites) must not move the game.
                        for (const char *file : {"/library.json", "/favourites.json"})
                            std::remove((library_.state_dir + file).c_str());
                        // Each try starts on the first tab, with nothing left over.
                        context_.place_kind = -1;
                        context_.place_title.clear();
                        context_.request = {};
                        context_.engine.open_kind.clear();
                        const auto design = make(context_);
                        design->enter();
                        context_.engine.asks.clear();
                        const auto send = [&](const InputFrame &input, int frames)
                        {
                            feedback_.clear();
                            design->update(input, 1.0f / 60.0f, feedback_);
                            for (int i = 0; i < frames; ++i)
                                design->update(InputFrame{}, 1.0f / 60.0f, feedback_);
                        };
                        const auto pick = [&](const std::pair<int, int> &row)
                        {
                            for (int i = 0; i < row.first; ++i)
                                send(nav(Direction::right), 6);
                            for (int i = 0; i < row.second; ++i)
                                send(nav(Direction::down), 6);
                            send(press(Action::confirm), 30);
                        };
                        for (int i = 0; i < way / 5; ++i)
                            send(nav(Direction::right), 20);
                        for (int i = 0; i < way % 5; ++i)
                            send(nav(Direction::down), 20);
                        send(press(Action::menu), 20);
                        pick(rows[first]);
                        for (const std::string &line : context_.engine.asks)
                            asked = asked || line == "{\"cmd\":\"" + wanted +
                                                         "\",\"game\":\"4D5307D5\"}";
                }
            }
            EXPECT_TRUE(asked) << make(context_)->info().name << " " << wanted;
        }
    }
}

} // namespace
} // namespace hui

namespace hui
{
namespace
{

const char *const kVersions =
    R"({"view":{"title":"","game":"","kind":"versions","categories":[{"name":"Version and updates","description":"","rows":[)"
    R"({"id":"xenia:channel","label":"Channel","description":"","choices":["Xenia Edge","Xenia Canary"],"choice":0},)"
    R"({"id":"install","label":"Download and install","description":""}]}]}})";

TEST_F(EngineScreenTest, VersionAndUpdatesIsInXeniaSettingsEvenWithNoXeniaYet)
{
    screen_.open(context_, looks::Role::xenia, feedback_);
    answer(R"({"error":"No Xenia is set up yet."})");
    ASSERT_EQ(screen_.row_count(), 3);
    EXPECT_EQ(screen_.row_label(0), "Version and updates");
    EXPECT_EQ(screen_.row_label(1), "Game folders"); // a new install has neither
    context_.engine.asks.clear();
    step(press(Action::confirm));
    ASSERT_EQ(context_.engine.asks.size(), 1u);
    EXPECT_EQ(context_.engine.asks[0], R"({"cmd":"versions","game":""})");
    context_.engine.asks.clear();
    answer(kVersions);
    ASSERT_EQ(screen_.row_count(), 2);
    step(nav(Direction::right));
    step(nav(Direction::down));
    step(press(Action::confirm));
    ASSERT_EQ(context_.engine.asks.size(), 2u);
    EXPECT_EQ(context_.engine.asks[0],
              R"({"cmd":"set","game":"","id":"xenia:channel","choice":1})");
    EXPECT_EQ(context_.engine.asks[1], R"({"cmd":"install","game":""})");
    // While it downloads, how far it is.
    answer(R"({"progress":"40%"})");
    EXPECT_EQ(screen_.row_label(0), "Downloading");
    EXPECT_EQ(screen_.row_text(0), "40%");
    EXPECT_TRUE(context_.engine.waiting);
    answer(kVersions);
    EXPECT_EQ(screen_.row_label(0), "Channel");
    // Back goes to Xenia's settings, asked for again.
    context_.engine.asks.clear();
    step(press(Action::back));
    EXPECT_TRUE(screen_.is_open());
    ASSERT_EQ(context_.engine.asks.size(), 1u);
    EXPECT_EQ(context_.engine.asks[0], R"({"cmd":"open","game":""})");
}

// Left and come back while Xenia downloads: still how far it is, not "Reading".
TEST_F(EngineScreenTest, ComingBackDuringADownloadShowsHowFarItIs)
{
    screen_.open(context_, looks::Role::xenia, feedback_);
    answer(R"({"error":"No Xenia is set up yet."})");
    step(press(Action::confirm)); // Version and updates: nothing read yet
    answer(R"({"progress":"40%"})");
    bool said = false;
    for (int i = 0; i < screen_.row_count(); ++i)
        said = said || (screen_.row_label(i) == "Downloading" && screen_.row_text(i) == "40%");
    EXPECT_TRUE(said);
}

TEST_F(EngineScreenTest, ANoticeLeavesThePageAsItWas)
{
    opened();
    context_.engine.answer(R"({"notice":{"text":"Xenia was updated to {0}","args":["bbb2222"]}})");
    EXPECT_EQ(context_.engine.notice, "Xenia was updated to bbb2222");
    EXPECT_EQ(context_.engine.view.categories.size(), 2u);
    context_.engine.answer("{}");
    EXPECT_EQ(context_.engine.view.categories.size(), 2u);
    EXPECT_TRUE(context_.engine.error.empty());
}

} // namespace
} // namespace hui

namespace hui
{
namespace
{

TEST_F(EngineScreenTest, FactsAreNotChangedAndLongPathsKeepTheirName)
{
    screen_.open(context_, looks::Role::xenia, feedback_);
    step(press(Action::back));
    context_.engine.open_kind = "versions";
    step(InputFrame{});
    context_.engine.asks.clear();
    answer(R"({"view":{"title":"","game":"","kind":"versions","categories":[{"name":"V","description":"","rows":[)"
           R"({"id":"xenia:installed","label":"Installed version","description":"","choices":["aaa"],"choice":0},)"
           R"({"id":"xenia:own","label":"Use my own Xenia","description":"","text":"/home/someone/a/very/long/folder/xenia_edge.AppImage"},)"
           R"({"id":"rollback","label":"Go back","description":"","choices":["bbb"],"choice":0}]}]}})");
    ASSERT_EQ(screen_.row_count(), 3);
    EXPECT_EQ(screen_.row_text(0), "aaa");
    EXPECT_EQ(screen_.row_text(1), "\xE2\x80\xA6/xenia_edge.AppImage");
    step(press(Action::confirm)); // a fact: nothing to ask
    EXPECT_TRUE(context_.engine.asks.empty());
    step(nav(Direction::down));
    step(nav(Direction::down));
    step(press(Action::confirm));
    ASSERT_EQ(context_.engine.asks.size(), 1u);
    EXPECT_EQ(context_.engine.asks[0], R"({"cmd":"rollback","game":""})");
    // A new row above: the focus stays on the one it was on.
    answer(R"({"view":{"title":"","game":"","kind":"versions","categories":[{"name":"V","description":"","rows":[)"
           R"({"id":"xenia:latest","label":"Latest","description":"","choices":["ccc"],"choice":0},)"
           R"({"id":"xenia:installed","label":"Installed version","description":"","choices":["aaa"],"choice":0},)"
           R"({"id":"xenia:own","label":"Use my own Xenia","description":"","text":"/x"},)"
           R"({"id":"rollback","label":"Go back","description":"","choices":["bbb"],"choice":0}]}]}})");
    EXPECT_EQ(screen_.row_label(screen_.focus()), "Go back");
}

} // namespace
} // namespace hui
