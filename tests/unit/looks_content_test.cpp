// Dashboard looks - Tests for what the looks show (looks/content.hpp).
// Copyright (C) 2026 mfrafael
// SPDX-License-Identifier: GPL-3.0-or-later

#include "concept_fixture.hpp"

#include "concepts/concepts.hpp"
#include "looks/content.hpp"

#include <gtest/gtest.h>

#include <cmath>
#include <memory>
#include <string>
#include <unordered_set>

namespace hui
{
namespace
{

class LooksContentTest : public testing::ConceptFixture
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
};

TEST_F(LooksContentTest, AnEmptyLibraryShowsOnlyTheSettings)
{
    const auto all = looks::sections(context_);
    ASSERT_EQ(all.size(), 2u); // PC, with the row that adds a game, and Settings
    EXPECT_EQ(all[1].kind, looks::Kind::settings);
}

// The year and the maker come on the title: no file is read to make the lists.
TEST_F(LooksContentTest, ATitlesLineSaysItsConsoleYearAndMaker)
{
    library::Title &game = add("PPSA00001", "Retail Game");
    game.year = "2021";
    game.maker = "Lantern Works";
    const auto all = looks::sections(context_);
    EXPECT_EQ(all[0].entries[0].facts, "Xbox 360 \xC2\xB7 2021 \xC2\xB7 Lantern Works");
}

// A 1024-pixel picture drawn at thirty would come out jagged.
TEST_F(LooksContentTest, ASmallSquareShowsTheSmallCopy)
{
    library::Title &game = add("PPSA00001", "Retail Game");
    game.texture = 7;
    game.icon_width = game.icon_height = 256;
    game.sharp_texture = 8;
    game.sharp_width = game.sharp_height = 1024;
    const auto all = looks::sections(context_);
    EXPECT_EQ(looks::art_of(context_, all[0].entries[0]).texture, 8u);
    EXPECT_EQ(looks::square_art_of(context_, all[0].entries[0]).texture, 7u);
}

// The one in focus is decoded first, then those beside it, the next before
// the one passed: it is sharp already when the focus comes to it.
TEST_F(LooksContentTest, SharpPicturesComeFromTheFocusOutward)
{
    for (const char *id : {"PPSA00001", "PPSA00002", "PPSA00003", "PPSA00004", "PPSA00005"})
        add(id, id);
    const auto all = looks::sections(context_);
    looks::want_sharp(context_, all[0], 0, 9, 2);
    EXPECT_EQ(context_.sharp_icons, (std::vector<std::string>{"PPSA00003", "PPSA00004", "PPSA00002",
                                                              "PPSA00005", "PPSA00001"}));
    looks::want_sharp(context_, all[0], -3, 2, 0);
    EXPECT_EQ(context_.sharp_icons, (std::vector<std::string>{"PPSA00001", "PPSA00002"}));
}

// A cover wider than tall fills Kinect's open tile, and closes with it: no
// jump in size on the frame the focus leaves.
TEST_F(LooksContentTest, KinectsWideCoverFillsItsTileAndClosesWithIt)
{
    for (int i = 0; i < 3; ++i)
    {
        library::Title &game =
            add(("PPSA0000" + std::to_string(i)).c_str(), ("Game " + std::to_string(i)).c_str());
        game.texture = 101u + static_cast<unsigned>(i);
        game.icon_width = 256;
        game.icon_height = 187;
    }
    const std::unique_ptr<app::Concept> kinect = concepts::make_kinect(context_);
    kinect->enter();
    send(*kinect, idle(), 1.5f);
    const auto cover_of = [&](std::uint32_t texture)
    {
        app::Frame frame;
        kinect->draw(frame);
        gfx::Rect found{};
        for (const gfx::Run &run : frame.scene.runs())
        {
            if (run.texture != texture || run.mesh)
                continue;
            // Its shadow and the tile's shapes may share the run: the cover is
            // the last of its own shape.
            for (std::uint32_t i = run.first; i < run.first + run.count; ++i)
            {
                const float *rect = frame.scene.instances()[i].rect;
                if (std::abs(rect[2] / rect[3] - 256.0f / 187.0f) < 0.01f)
                    found = {rect[0], rect[1], rect[2], rect[3]};
            }
        }
        return found;
    };
    const gfx::Rect open = cover_of(101);
    EXPECT_GT(open.w, 576.0f * 0.75f);
    EXPECT_LT(open.w, 576.0f * 0.9f);
    EXPECT_NEAR(open.w / open.h, 256.0f / 187.0f, 0.01f);

    InputFrame right = idle();
    right.nav = Direction::right;
    gfx::Rect before = open;
    gfx::Rect opening = cover_of(102);
    for (int i = 0; i < 60; ++i)
    {
        send(*kinect, i == 0 ? right : idle(), 0.016f);
        const gfx::Rect now = cover_of(101);
        EXPECT_LE(now.w, before.w + 0.5f) << i; // only ever smaller
        EXPECT_LT(before.w - now.w, 60.0f) << i;
        before = now;
        const gfx::Rect next = cover_of(102);
        EXPECT_GE(next.w, opening.w - 0.5f) << i; // and the next only larger
        EXPECT_LT(next.w - opening.w, 60.0f) << i;
        opening = next;
    }
}

// Metro shows its covers some two dozen at a time, all alike: every one of
// them sharp, at the size of its tiles, and the two columns about to come.
TEST_F(LooksContentTest, MetroAsksForEveryCoverOnTheScreen)
{
    for (int i = 0; i < 80; ++i)
    {
        library::Title &game = add(("PPSA0" + std::to_string(1000 + i)).c_str(), "Game");
        game.icon = "/art/game.png";
    }
    const std::unique_ptr<app::Concept> metro = concepts::make_metro(context_);
    metro->enter();
    send(*metro, idle(), 0.5f);
    for (int i = 0; i < 12; ++i)
    {
        InputFrame right = idle();
        right.nav = Direction::right;
        send(*metro, right, 0.016f);
        send(*metro, idle(), 0.3f);
    }
    app::Frame frame;
    metro->draw(frame);
    // A cover without a texture is its tile alone: two rows of them.
    int shown = 0;
    for (const gfx::Instance &shape : frame.scene.instances())
    {
        if (std::abs(shape.rect[3] - 0.2083f * 1080.0f) < 0.5f && shape.rect[0] < 1920.0f &&
            shape.rect[0] + shape.rect[2] > 0.0f)
            ++shown;
    }
    EXPECT_GE(shown, 16);
    EXPECT_GE(static_cast<int>(context_.sharp_icons.size()), shown + 4);
    EXPECT_LE(context_.sharp_icons.size(), 40u);
    EXPECT_EQ(context_.sharp_size.others, 512);
}

TEST_F(LooksContentTest, APictureKeepsItsShape)
{
    library::Title &game = add("PPSA00001", "Retail Game");
    game.texture = 7;
    game.icon_width = 512;
    game.icon_height = 512;
    const auto all = looks::sections(context_);
    const looks::Art art = looks::art_of(context_, all[0].entries[0]);
    EXPECT_EQ(art.texture, 7u);
    EXPECT_FLOAT_EQ(art.aspect, 1.0f);

    // A square picture in a portrait frame: whole, centred, not stretched.
    const gfx::Rect shown = looks::fit({0.0f, 0.0f, 72.0f, 100.0f}, 1.0f);
    EXPECT_FLOAT_EQ(shown.w, 72.0f);
    EXPECT_FLOAT_EQ(shown.h, 72.0f);
    EXPECT_FLOAT_EQ(shown.y, 14.0f);
    // The same shape fills the frame.
    const gfx::Rect same = looks::fit({0.0f, 0.0f, 100.0f, 100.0f}, 1.0f);
    EXPECT_FLOAT_EQ(same.h, 100.0f);
}

TEST_F(LooksContentTest, SquareArtFallsBackToTheMainPicture)
{
    library::Title &game = add("PPSA00001", "Retail Game");
    game.texture = 7;
    game.icon_width = 300;
    game.icon_height = 450;
    const auto all = looks::sections(context_);
    const looks::Art art = looks::square_art_of(context_, all[0].entries[0]);
    EXPECT_EQ(art.texture, 7u);
    EXPECT_FLOAT_EQ(art.aspect, 300.0f / 450.0f);
}

TEST_F(LooksContentTest, SquareArtUsesTheSquareTexture)
{
    library::Title &game = add("PPSA00001", "Retail Game");
    game.texture = 7;
    game.blur_texture = 8;
    game.icon_width = 300;
    game.icon_height = 450;
    game.square_icon = "/s/steamgriddb-art/square/PPSA00001.png";
    game.square_texture = 9;
    game.square_width = 512;
    game.square_height = 512;
    const auto all = looks::sections(context_);
    const looks::Art art = looks::square_art_of(context_, all[0].entries[0]);
    EXPECT_EQ(art.texture, 9u);
    EXPECT_FLOAT_EQ(art.aspect, 1.0f);
    // Only the titles shown in the card and the list are asked for.
    looks::want_square(context_, all[0], 0, 5);
    EXPECT_EQ(context_.square_icons, (std::vector<std::string>{"PPSA00001"}));
}

TEST_F(LooksContentTest, SquareArtWithNoSquareFollowsThePlayersChoice)
{
    library::Title &game = add("PPSA00001", "Retail Game");
    game.texture = 7;
    game.icon_width = 300;
    game.icon_height = 600;
    const auto all = looks::sections(context_);
    // Blur (the default): the cover whole, its shape kept, on its blur.
    looks::Art art = looks::square_art_of(context_, all[0].entries[0]);
    EXPECT_FLOAT_EQ(art.aspect, 0.5f);
    EXPECT_FLOAT_EQ(art.uv.h, 1.0f);
    // Crop: the middle square of the cover.
    context_.square_fallback = "crop";
    art = looks::square_art_of(context_, all[0].entries[0]);
    EXPECT_FLOAT_EQ(art.aspect, 1.0f);
    EXPECT_FLOAT_EQ(art.uv.y, 0.25f);
    EXPECT_FLOAT_EQ(art.uv.h, 0.5f);
    // Stretch: the whole cover, made square.
    context_.square_fallback = "stretch";
    art = looks::square_art_of(context_, all[0].entries[0]);
    EXPECT_FLOAT_EQ(art.aspect, 1.0f);
    EXPECT_FLOAT_EQ(art.uv.h, 1.0f);
}

TEST_F(LooksContentTest, SquareArtKeepsASquareMainPicture)
{
    library::Title &game = add("PPSA00001", "Retail Game");
    game.texture = 7;
    game.icon_width = 512;
    game.icon_height = 512;
    game.square_texture = 9;
    game.square_width = 512;
    game.square_height = 512;
    const auto all = looks::sections(context_);
    EXPECT_EQ(looks::square_art_of(context_, all[0].entries[0]).texture, 7u);
}

TEST_F(LooksContentTest, EmulatorPicturesAreAskedForUntilTheyAreThere)
{
    library::Title &rom = add("ROM1", "Cartridge Game");
    rom.system = "Nintendo - Game Boy Advance";
    rom.icon = "/data/roms/gba/art.png";
    const auto all = looks::sections(context_);
    looks::want_icons(context_, all[0], 0, 10);
    EXPECT_EQ(context_.wanted_icons, std::vector<std::string>{"ROM1"});
    EXPECT_EQ(context_.shown_icons, std::vector<int>{0});
    // There: shown, with nothing to ask for.
    context_.wanted_icons.clear();
    rom.texture = 7;
    looks::want_icons(context_, all[0], 0, 10);
    EXPECT_TRUE(context_.wanted_icons.empty());
    EXPECT_EQ(context_.shown_icons.size(), 2u);
    // Let go since (library::icons_to_release): asked for again.
    rom.texture = 0;
    looks::want_icons(context_, all[0], 0, 10);
    EXPECT_EQ(context_.wanted_icons.size(), 1u);
    // A file that could not be read is not, until it is another file.
    context_.wanted_icons.clear();
    rom.unread_icon = rom.icon;
    looks::want_icons(context_, all[0], 0, 10);
    EXPECT_TRUE(context_.wanted_icons.empty());
    rom.icon = "/data/roms/gba/other.png";
    looks::want_icons(context_, all[0], 0, 10);
    EXPECT_EQ(context_.wanted_icons.size(), 1u);
}

TEST_F(LooksContentTest, AnotherLookOpensWhereThePlayerWas)
{
    add("PPSA00001", "Retail Game");
    add("PPSA00002", "Homebrew App").pc = true;
    add("PPSA00003", "Second App").pc = true;
    // The look the player is in: PC, on Second App.
    auto here = looks::sections(context_);
    std::vector<int> here_index(here.size(), 0);
    int here_active = -1;
    for (std::size_t i = 0; i < here.size(); ++i)
    {
        if (here[i].kind == looks::Kind::retro)
            here_active = static_cast<int>(i);
    }
    ASSERT_GE(here_active, 0);
    here_index[static_cast<std::size_t>(here_active)] = 1;
    looks::note_place(context_, here, here_index, here_active);
    EXPECT_EQ(context_.place_title, "PPSA00003");

    // The next look, last seen on its first channel, opens there too.
    int generation = -1;
    std::vector<looks::Section> there;
    std::vector<int> there_index;
    int there_active = 0;
    ASSERT_TRUE(looks::refresh(context_, generation, there, there_index, there_active, true));
    EXPECT_EQ(there[static_cast<std::size_t>(there_active)].kind, looks::Kind::retro);
    EXPECT_EQ(there_index[static_cast<std::size_t>(there_active)], 1);

    // Without to_place a refresh keeps its own place.
    generation = -1;
    ASSERT_TRUE(looks::refresh(context_, generation, there, there_index, there_active));
    EXPECT_EQ(there[static_cast<std::size_t>(there_active)].kind, looks::Kind::retro);
}

TEST_F(LooksContentTest, InstalledTitlesJoinAndTheFocusStays)
{
    add("PPSA00002", "Homebrew App").pc = true;
    add("PPSA00003", "Second App").pc = true;
    int generation = library_.generation;
    auto all = looks::sections(context_);
    std::vector<int> index(all.size(), 0);
    int active = 0; // PC
    index[0] = 1;   // Second App
    EXPECT_FALSE(looks::refresh(context_, generation, all, index, active));

    // A 360 game arrives: its channel comes first, PC stays open.
    add("PPSA00001", "Retail Game");
    ++library_.generation;
    ASSERT_TRUE(looks::refresh(context_, generation, all, index, active));
    ASSERT_EQ(all[0].kind, looks::Kind::games);
    EXPECT_EQ(all[static_cast<std::size_t>(active)].kind, looks::Kind::retro);
    EXPECT_EQ(index[static_cast<std::size_t>(active)], 1);
}

TEST_F(LooksContentTest, SettingsChannelHasItsSixTiles)
{
    const std::vector<looks::Section> all = looks::sections(context_);
    const looks::Section &settings = all.back();
    EXPECT_EQ(settings.label, "Settings");
    EXPECT_EQ(settings.kind, looks::Kind::settings);
    ASSERT_EQ(settings.entries.size(), 4u);
    EXPECT_EQ(settings.entries[0].title, "Dashboard");
    EXPECT_EQ(settings.entries[0].role, looks::Role::dashboard);
    EXPECT_EQ(settings.entries[1].title, "Metadata");
    EXPECT_EQ(settings.entries[1].role, looks::Role::metadata);
    EXPECT_EQ(settings.entries[2].title, "Sound");
    EXPECT_EQ(settings.entries[2].role, looks::Role::sound);
    EXPECT_EQ(settings.entries[3].title, "System");
    EXPECT_EQ(settings.entries[3].role, looks::Role::system);
}

// A channel's covers have one shape between them (a system's boxes): the
// middle one of those loaded, so a stray picture does not change it; the
// channel's own shape until any is loaded, and square when shown Square.
TEST_F(LooksContentTest, CoverShapeIsTheMiddleOfItsCovers)
{
    looks::Section section;
    section.pictures = true;
    section.aspect = 0.72f;
    EXPECT_FLOAT_EQ(looks::cover_shape(context_, section), 0.72f);
    const int sizes[][2] = {{400, 560}, {300, 400}, {390, 280}, {0, 0}, {400, 560}};
    for (const auto &size : sizes)
    {
        library::Title &game = add("rom-00000000aaaa", "Tin Orchard");
        game.system = "Sony - PlayStation 2";
        game.texture = size[0] > 0 ? 7u : 0u;
        game.icon_width = size[0];
        game.icon_height = size[1];
        looks::Entry entry;
        entry.title_at = static_cast<int>(library_.titles.size()) - 1;
        section.entries.push_back(entry);
    }
    // 0.714, 0.714, 0.75 and 1.39 loaded: the middle two are 0.714 and 0.75.
    EXPECT_NEAR(looks::cover_shape(context_, section), 0.732f, 0.002f);
    section.aspect = 1.0f; // shown Square
    EXPECT_FLOAT_EQ(looks::cover_shape(context_, section), 1.0f);
}
TEST_F(LooksContentTest, TheFocusStaysOnItsTitleWhenGamesJoin)
{
    add("PPSA00002", "Beta");
    add("PPSA00003", "Gamma");
    std::vector<looks::Section> all = looks::sections(context_);
    std::vector<int> index(all.size(), 0);
    index[0] = 1;
    int active = 0;
    int generation = library_.generation;
    looks::note_place(context_, all, index, active);
    add("PPSA00001", "Alpha");
    ++library_.generation;
    ASSERT_TRUE(looks::refresh(context_, generation, all, index, active));
    EXPECT_EQ(all[0].entries[static_cast<std::size_t>(index[0])].title, "Gamma");
    // Another order starts over: the look set the index and asks with -1.
    index[0] = 0;
    generation = -1;
    ASSERT_TRUE(looks::refresh(context_, generation, all, index, active));
    EXPECT_EQ(index[0], 0);
}

} // namespace
} // namespace hui
