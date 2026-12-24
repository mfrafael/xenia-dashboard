// Xenia Dashboard - Tests for what the looks ask of the window (app::HostRequest).
// Copyright (C) 2026 mfrafael
// SPDX-License-Identifier: GPL-3.0-or-later

#include "concept_fixture.hpp"

#include "app/shell.hpp"
#include "concepts/concepts.hpp"

#include "looks/gallery.hpp"
#include "looks/launch.hpp"
#include "looks/launchbox.hpp"
#include "looks/more.hpp"

#include <gtest/gtest.h>

namespace hui
{
namespace
{

class DesktopLaunchTest : public testing::ConceptFixture
{
  protected:
    void SetUp() override
    {
        library::Title title;
        title.id = "pc1";
        title.name = "Port Game";
        title.pc = true;
        library_.titles.push_back(title);
    }
    looks::Launcher launcher_;
    app::Feedback feedback_;
};

TEST_F(DesktopLaunchTest, APressOnAGameAsksForIt)
{
    looks::Entry entry;
    entry.title_at = 0;
    launcher_.press(context_, entry, feedback_);
    EXPECT_EQ(context_.request.kind, app::HostRequest::launch);
    EXPECT_EQ(context_.request.id, "pc1");
}

// With the disc animation off the game is asked for at once.
TEST_F(DesktopLaunchTest, WithoutTheAnimationAGameStartsAtOnce)
{
    looks::Entry entry;
    entry.title_at = 0;
    context_.settings.disc_animation = false;
    launcher_.press(context_, entry, feedback_);
    EXPECT_EQ(context_.request.kind, app::HostRequest::launch);
    EXPECT_FLOAT_EQ(context_.request.after, 0.0f);
}

// A game on several discs asks which first; the file chosen goes to the window.
TEST_F(DesktopLaunchTest, AGameOnSeveralDiscsAsksWhichOne)
{
    library_.titles[0].discs = {{"Disc 1", "", "/roms/one.iso"}, {"Disc 2", "", "/roms/two.iso"}};
    looks::Entry entry;
    entry.title_at = 0;
    launcher_.press(context_, entry, feedback_);
    EXPECT_EQ(context_.request.kind, app::HostRequest::none);
    launcher_.press(context_, entry, feedback_, 1);
    EXPECT_EQ(context_.request.kind, app::HostRequest::launch);
    EXPECT_EQ(context_.request.file, "/roms/two.iso");
}

TEST_F(DesktopLaunchTest, TheAddRowAsksForAFile)
{
    looks::Entry entry;
    entry.action = looks::EntryAction::add_game;
    launcher_.press(context_, entry, feedback_);
    EXPECT_EQ(context_.request.kind, app::HostRequest::add_game);
}

// A computer's games have ids of their own: an Xbox 360 title's, the 1.x
// list's and the ones added here. What is chosen for them has to stay.
TEST_F(DesktopLaunchTest, FavouritesAreKeptForTheDesktopsGames)
{
    library_.state_dir = ::testing::TempDir() + "xd2-favourites";
    for (const char *id : {"4D5307D5", "5de1130b6dfacdb7e5ab", "pc12345678901234567"})
    {
        ASSERT_EQ(looks::set_favourite(library_, id, true), "");
        looks::load_choices(library_);
        EXPECT_TRUE(looks::is_favourite(library_, id)) << id;
    }
    EXPECT_EQ(library_.favourites.size(), 3u);
    EXPECT_FALSE(library::is_item_id("../escape"));
    EXPECT_FALSE(library::is_item_id("pc"));
}

// More takes a PC game off the list, asking twice.
TEST_F(DesktopLaunchTest, APcGameCanBeRemoved)
{
    library_.state_dir = ::testing::TempDir() + "xd2-remove";
    looks::MoreMenu menu;
    looks::Entry entry;
    entry.title_at = 0;
    entry.title = "Port Game";
    const auto send = [&](const InputFrame &input)
    { menu.update(context_, input, &entry, 0.016f, feedback_, launcher_); };
    send(press(Action::menu));
    ASSERT_TRUE(menu.is_open());
    looks::MorePanel seen;
    menu.set_panel([&](gfx::DrawList &, const looks::MorePanel &panel) { seen = panel; }, 0.1f);
    const auto focused = [&]
    {
        send(idle());
        gfx::DrawList list;
        menu.draw(list, context_);
        return seen.rows.at(static_cast<std::size_t>(seen.choice)).label;
    };
    for (int i = 0; i < 12 && focused() != "Remove game"; ++i)
        send(nav(Direction::down));
    ASSERT_EQ(focused(), "Remove game");
    send(press(Action::confirm));
    EXPECT_EQ(context_.request.kind, app::HostRequest::none);
    EXPECT_EQ(focused(), "Press again to remove");
    send(press(Action::confirm));
    EXPECT_EQ(context_.request.kind, app::HostRequest::remove_game);
    EXPECT_EQ(context_.request.id, "pc1");
    EXPECT_FALSE(menu.is_open());
}

// A Windows game chooses its Proton or Wine; nothing else has that to choose.
TEST_F(DesktopLaunchTest, RunWithIsOfferedForAPcExeOnly)
{
    library_.state_dir = ::testing::TempDir() + "xd2-run-with";
    context_.engine.present = true;
    const auto offered = [&](const char *path)
    {
        library_.titles[0].path = path;
        looks::MoreMenu menu;
        looks::Entry entry;
        entry.title_at = 0;
        entry.title = "Port Game";
        const auto send = [&](const InputFrame &input)
        { menu.update(context_, input, &entry, 0.016f, feedback_, launcher_); };
        send(press(Action::menu));
        looks::MorePanel seen;
        menu.set_panel([&](gfx::DrawList &, const looks::MorePanel &panel) { seen = panel; }, 0.1f);
        for (int i = 0; i < 12; ++i)
        {
            send(idle());
            gfx::DrawList list;
            menu.draw(list, context_);
            if (seen.rows.at(static_cast<std::size_t>(seen.choice)).label == "Run with…")
            {
                send(press(Action::confirm));
                return true;
            }
            send(nav(Direction::down));
        }
        return false;
    };
    EXPECT_FALSE(offered("/nowhere/port.AppImage"));
    EXPECT_TRUE(offered("/nowhere/Port.EXE"));
    EXPECT_EQ(context_.engine.open_game, "pc1");
    EXPECT_EQ(context_.engine.open_kind, "runner");
}

// An Xbox 360 game opens from its green case, the shape of its cover: nothing
// of the cover is cut off.
TEST_F(DesktopLaunchTest, AnXbox360GameOpensFromAGreenCaseShapedAsItsCover)
{
    library::Title &title = library_.titles[0];
    title.pc = false;
    title.texture = 1;
    title.icon_width = 219;
    title.icon_height = 300;
    looks::store_picture("launch/xbox360", {7, 343, 1274});
    looks::store_picture("launch/xbox360-open", {8, 343, 1274});
    looks::Entry entry;
    entry.title_at = 0;
    const orion::LaunchGame game = looks::scene_game(context_, entry, title);
    EXPECT_EQ(game.machine_art, 7u); // the disc goes into the console's picture
    EXPECT_EQ(game.machine_open, 8u); // its tray open
    EXPECT_EQ(game.plastic.r, gfx::Color::rgb(0xb4d60a).r);
    EXPECT_EQ(game.plastic.g, gfx::Color::rgb(0xb4d60a).g);
    EXPECT_EQ(game.plastic.b, gfx::Color::rgb(0xb4d60a).b);
    EXPECT_TRUE(game.translucent); // lime plastic, light inside as out
    EXPECT_FLOAT_EQ(game.aspect, 219.0f / 300.0f);
    EXPECT_FLOAT_EQ(game.cover_uv.w, 1.0f);
    EXPECT_FLOAT_EQ(game.cover_uv.h, 1.0f);
}

// A PC game has no console's case: a plain dark one, its cover whole too.
TEST_F(DesktopLaunchTest, APcGameOpensFromAPlainCase)
{
    library::Title &title = library_.titles[0];
    title.texture = 1;
    title.icon_width = 600;
    title.icon_height = 900;
    looks::Entry entry;
    entry.title_at = 0;
    const orion::LaunchGame game = looks::scene_game(context_, entry, title);
    EXPECT_EQ(game.plastic.g, gfx::Color::rgb(0x111214).g);
    EXPECT_FLOAT_EQ(game.aspect, 600.0f / 900.0f);
    EXPECT_FALSE(game.translucent);
    EXPECT_EQ(game.machine_art, 0u);
    EXPECT_FLOAT_EQ(game.cover_uv.h, 1.0f);
}

TEST_F(DesktopLaunchTest, ANoticeStaysForAWhileAndGoes)
{
    app::Shell shell(fonts_, library_, ::testing::TempDir(), app::concept_registry().first(1));
    shell.notify("Could not start Port Game");
    shell.update(InputFrame{}, 1.0f);
    EXPECT_EQ(shell.notice(), "Could not start Port Game");
    shell.update(InputFrame{}, 30.0f);
    EXPECT_EQ(shell.notice(), "");
}

TEST_F(DesktopLaunchTest, CoversAreSearchedWhereTheGameWouldBe)
{
    library::Title disc;
    disc.id = "4D5307D5";
    disc.name = "Disc Game";
    library_.titles.push_back(disc);
    const auto wants = looks::launchbox::wants(library_);
    ASSERT_EQ(wants.size(), 2u);
    for (const auto &want : wants)
        EXPECT_EQ(want.platforms.front(), want.id == "pc1" ? "Windows" : "Microsoft Xbox 360");
}

} // namespace
} // namespace hui
