// ORION Media Center - Tests for the looks' LaunchBox index and the titles it covers.
// Copyright (C) 2026 BlackBearReloaded
// Copyright (C) 2026 mfrafael
// SPDX-License-Identifier: GPL-3.0-or-later

#include "core/save_file.hpp"
#include "library/library.hpp"
#include "looks/launchbox.hpp"

#include <cstdio>
#include <gtest/gtest.h>

namespace hui
{
namespace
{

namespace lb = looks::launchbox;

// The database's shape, one tag per line, invented games: every <Game>
// before the names and pictures that point at it.
constexpr const char *kXml = R"(<?xml version="1.0" standalone="yes"?>
<LaunchBox>
  <Game>
    <Name>Moon Garden &amp; Friends</Name>
    <DatabaseID>11</DatabaseID>
    <Platform>Sony Playstation 2</Platform>
    <ReleaseDate>2004-03-02T00:00:00-03:00</ReleaseDate>
    <Developer>Lantern	Works</Developer>
    <Overview>Long text &lt;b&gt;here&lt;/b&gt;</Overview>
  </Game>
  <Game>
    <Name>Quiet Bay</Name>
    <DatabaseID>12</DatabaseID>
    <Platform>Sony Playstation 5</Platform>
  </Game>
  <Game>
    <Name>Moon Garden &amp; Friends</Name>
    <DatabaseID>13</DatabaseID>
    <Platform>Sega Saturn</Platform>
  </Game>
  <Game>
    <Name>No Picture</Name>
    <DatabaseID>14</DatabaseID>
    <Platform>Sony Playstation 2</Platform>
    <Empty />
  </Game>
  <GameAlternateName>
    <AlternateName>Tsuki no Niwa</AlternateName>
    <DatabaseID>11</DatabaseID>
    <Region>Japan</Region>
  </GameAlternateName>
  <GameImage>
    <DatabaseID>11</DatabaseID>
    <FileName>fan-art.jpg</FileName>
    <Type>Fanart - Box - Front</Type>
    <Region>North America</Region>
  </GameImage>
  <GameImage>
    <DatabaseID>11</DatabaseID>
    <FileName>europe-box.jpg</FileName>
    <Type>Box - Front</Type>
    <Region>Europe</Region>
  </GameImage>
  <GameImage>
    <DatabaseID>11</DatabaseID>
    <FileName>usa-box.png</FileName>
    <Type>Box - Front</Type>
    <Region>North America</Region>
  </GameImage>
  <GameImage>
    <DatabaseID>11</DatabaseID>
    <FileName>usa-back.jpg</FileName>
    <Type>Box - Back</Type>
    <Region>North America</Region>
  </GameImage>
  <GameImage>
    <DatabaseID>12</DatabaseID>
    <FileName>../escape.jpg</FileName>
    <Type>Box - Front</Type>
  </GameImage>
  <GameImage>
    <DatabaseID>13</DatabaseID>
    <FileName>saturn-box.jpg</FileName>
    <Type>Box - Front</Type>
  </GameImage>
  <GameImage>
    <DatabaseID>11</DatabaseID>
    <FileName>europe-disc.png</FileName>
    <Type>Disc</Type>
    <Region>Europe</Region>
  </GameImage>
  <GameImage>
    <DatabaseID>11</DatabaseID>
    <FileName>usa-disc.png</FileName>
    <Type>Disc</Type>
    <Region>North America</Region>
  </GameImage>
  <GameImage>
    <DatabaseID>11</DatabaseID>
    <FileName>cart.png</FileName>
    <Type>Cart - Front</Type>
  </GameImage>
  <GameImage>
    <DatabaseID>11</DatabaseID>
    <FileName>square.png</FileName>
    <Type>Square</Type>
  </GameImage>
</LaunchBox>
)";

lb::Index build(std::size_t piece)
{
    lb::IndexBuilder builder({"Sony Playstation 2", "Sony Playstation 5"});
    const std::string_view xml = kXml;
    for (std::size_t at = 0; at < xml.size(); at += piece)
        builder.feed(xml.substr(at, piece));
    lb::Index index;
    index.load(builder.finish());
    return index;
}

lb::Want want(const char *name, std::vector<std::string> platforms)
{
    lb::Want out;
    out.id = "rom-0000000000aa";
    out.names = {name};
    out.platforms = std::move(platforms);
    return out;
}

TEST(LaunchBox, AsksForEveryGameAndAPcOneAsWindowsFirst)
{
    library::Library shelf;
    shelf.titles.resize(2);
    shelf.titles[0].id = "4D5307E6";
    shelf.titles[0].name = "Quiet Bay";
    shelf.titles[1].id = "pc-0000000000aa";
    shelf.titles[1].name = "Paper Kites";
    shelf.titles[1].pc = true;

    const std::vector<lb::Want> all = lb::wants(shelf);
    ASSERT_EQ(all.size(), 2u);
    EXPECT_EQ(all[0].platforms, (std::vector<std::string>{"Microsoft Xbox 360"}));
    EXPECT_EQ(all[1].platforms, (std::vector<std::string>{"Windows", "Microsoft Xbox 360"}));
}

TEST(LaunchBox, KeepsOneFrontCoverPerGameOfTheLibrarysPlatforms)
{
    // The XML arrives in pieces of any size, a tag cut anywhere.
    for (const std::size_t piece : {1u, 7u, 64u, 100000u})
    {
        const lb::Index index = build(piece);
        // The front of the box, North American first; never the back.
        EXPECT_EQ(index.find(want("Moon Garden & Friends", {"Sony Playstation 2"})), "usa-box.png");
        // A ROM's name, tags and all, and another name of the game.
        EXPECT_EQ(index.find(want("Moon Garden & Friends (USA) (Rev 1)", {"Sony Playstation 2"})),
                  "usa-box.png");
        EXPECT_EQ(index.find(want("Tsuki no Niwa", {"Sony Playstation 2"})), "usa-box.png");
        // A possessive one side has and the other not.
        EXPECT_EQ(index.find(want("Moon's Garden & Friends", {"Sony Playstation 2"})),
                  "usa-box.png");
        // A platform the library does not have is left out; so is a game
        // with no cover, and a picture whose name is not a plain file.
        EXPECT_EQ(index.find(want("Moon Garden & Friends", {"Sega Saturn"})), "");
        EXPECT_EQ(index.find(want("No Picture", {"Sony Playstation 2"})), "");
        EXPECT_EQ(index.find(want("Quiet Bay", {"Sony Playstation 5"})), "");
        EXPECT_TRUE(index.covers({"Sony Playstation 2", "Sony Playstation 5"}));
        EXPECT_FALSE(index.covers({"Sony Playstation 2", "Sega Saturn"}));
    }
}

TEST(LaunchBox, KnowsAGamesYearAndMaker)
{
    const lb::Match match = build(33).match(want("Moon Garden & Friends", {"Sony Playstation 2"}));
    EXPECT_EQ(match.year, "2004");
    EXPECT_EQ(match.released, "2004-03-02");
    EXPECT_EQ(match.developer, "Lantern Works"); // a tab in it would break the index
    // An index of an old format is built again.
    lb::Index old;
    old.load("#\tSony Playstation 2\nSony Playstation 2\tmoon\ta.jpg\n");
    EXPECT_FALSE(old.covers({"Sony Playstation 2"}));
    EXPECT_EQ(old.find(want("moon", {"Sony Playstation 2"})), "a.jpg");
}

TEST(LaunchBox, KeepsTheNextCoversForWhenTheBestCannotBeUsed)
{
    const lb::Index index = build(4096);
    EXPECT_EQ(index.pictures(want("Moon Garden & Friends", {"Sony Playstation 2"})),
              (std::vector<std::string>{"usa-box.png", "europe-box.jpg", "fan-art.jpg"}));
}

TEST(LaunchBox, FindsMameGamesByTheirSetsNames)
{
    // Metadata.xml, then Mame.xml through the same builder, as the zip gives them.
    constexpr const char *kGames = R"(<LaunchBox>
  <Game>
    <Name>Cobalt Brawlers II Turbo</Name>
    <DatabaseID>31</DatabaseID>
    <Platform>Arcade</Platform>
  </Game>
  <Game>
    <Name>Brawl</Name>
    <DatabaseID>32</DatabaseID>
    <Platform>Arcade</Platform>
  </Game>
  <GameImage>
    <DatabaseID>31</DatabaseID>
    <FileName>cobalt.png</FileName>
    <Type>Box - Front</Type>
  </GameImage>
  <GameImage>
    <DatabaseID>32</DatabaseID>
    <FileName>brawl.png</FileName>
    <Type>Box - Front</Type>
  </GameImage>
</LaunchBox>
)";
    constexpr const char *kSets = R"(<?xml version="1.0" standalone="yes"?>
<LaunchBox>
  <MameFile>
    <FileName>brawl</FileName>
    <Name>Cobalt Brawlers II Turbo</Name>
    <IsCasino>false</IsCasino>
  </MameFile>
  <MameFile>
    <FileName>slots</FileName>
    <Name>Brawl</Name>
    <IsCasino>true</IsCasino>
  </MameFile>
</LaunchBox>
)";
    lb::IndexBuilder builder({"Arcade"});
    builder.feed(kGames);
    builder.feed(kSets);
    lb::Index index;
    index.load(builder.finish());
    // The set's game, not the other game that goes by the set's name.
    EXPECT_EQ(index.find(want("brawl", {"Arcade"})), "cobalt.png");
    EXPECT_EQ(index.match(want("brawl", {"Arcade"})).name, "Cobalt Brawlers II Turbo");
    EXPECT_EQ(index.match(want("Brawl", {"Arcade"})).name, ""); // not a set
    // A casino set is left out; its name is looked up as it is.
    EXPECT_EQ(index.find(want("slots", {"Arcade"})), "");

    // Without Arcade, no sets are kept.
    lb::IndexBuilder other({"Sony Playstation 2"});
    other.feed(kSets);
    EXPECT_EQ(other.finish().find("@\t"), std::string::npos);
}

TEST(LaunchBox, FindsASequelWithItsNumberWrittenTheOtherWay)
{
    const std::string text = "Sony Playstation 2\tlanternheroiiiup\taa.jpg\t2004\tMaker\t\n"
                             "Sony Playstation 2\tlanternhero2\tbb.jpg\t2004\tMaker\t\n"
                             "Sony Playstation 2\tlanternheroii\tcc.jpg\t2004\tMaker\t\n";
    const std::vector<lb::Want> wants = {want("Lantern Hero 3 - Up", {"Sony Playstation 2"}),
                                         want("Lantern Hero II", {"Sony Playstation 2"})};
    lb::Index index;
    index.load(text, wants);
    EXPECT_EQ(index.match(wants[0]).pictures, std::vector<std::string>{"aa.jpg"});
    // The name as it is comes first.
    EXPECT_EQ(index.match(wants[1]).pictures, std::vector<std::string>{"cc.jpg"});
}

TEST(LaunchBox, KeepsADozenFrontsForChoosePicture)
{
    std::string xml = "<LaunchBox>\n  <Game>\n    <Name>Quiet Bay</Name>\n"
                      "    <DatabaseID>12</DatabaseID>\n"
                      "    <Platform>Sony Playstation 5</Platform>\n  </Game>\n";
    for (int i = 0; i < 15; ++i)
        xml += "  <GameImage>\n    <DatabaseID>12</DatabaseID>\n    <FileName>front-" +
               std::to_string(i) +
               ".jpg</FileName>\n    <Type>Box - Front</Type>\n"
               "    <Region>Europe</Region>\n  </GameImage>\n";
    xml += "</LaunchBox>\n";
    lb::IndexBuilder builder({"Sony Playstation 5"});
    builder.feed(xml);
    lb::Index index;
    index.load(builder.finish());
    const std::vector<std::string> pictures =
        index.pictures(want("Quiet Bay", {"Sony Playstation 5"}));
    ASSERT_EQ(pictures.size(), static_cast<std::size_t>(lb::kPicturesKept));
    EXPECT_EQ(pictures.front(), "front-0.jpg");
    // An index of the format before (three fronts a game) is built again.
    lb::Index before;
    before.load("#2\tSony Playstation 5\n");
    EXPECT_FALSE(before.covers({"Sony Playstation 5"}));
}

TEST(LaunchBox, SavesCoversAsPngsTheLibraryReads)
{
    library::Image image;
    image.width = 300; // more than one stored block of rows
    image.height = 250;
    image.rgba.resize(static_cast<std::size_t>(image.width) * image.height * 4);
    for (std::size_t i = 0; i < image.rgba.size(); ++i)
        image.rgba[i] = static_cast<std::uint8_t>(i * 7);
    library::Image back;
    ASSERT_TRUE(library::decode_png(lb::encode_png(image), 1024, &back));
    EXPECT_EQ(back.width, image.width);
    EXPECT_EQ(back.height, image.height);
    EXPECT_EQ(back.rgba, image.rgba);
}

// Four copies of a picture at once, beside the index, filled the console's
// heap: the file is made in one string of its own size.
TEST(LaunchBox, ACoversFileIsMadeInOnePiece)
{
    library::Image image;
    image.width = 600;
    image.height = 900;
    image.rgba.assign(static_cast<std::size_t>(image.width) * image.height * 4, 9);
    const std::string file = lb::encode_png(image);
    EXPECT_GT(file.size(), image.rgba.size());
    EXPECT_LE(file.capacity(), file.size() + 64u); // the allocator's rounding
    library::Image back;
    ASSERT_TRUE(library::decode_png(file, 1024, &back));
    EXPECT_EQ(back.rgba, image.rgba);
}

// The whole index is forty megabytes of a heap of 128: only what is asked
// for stays in memory, and it answers as the whole one does.
TEST(LaunchBox, AnIndexReadForSomeTitlesKeepsOnlyTheirs)
{
    const std::string text = "#6\tArcade\tSony Playstation 2\n"
                             "Arcade\tcobaltbrawlers\tfront.png\t1994\tLantern\t\t\t\n"
                             "Arcade\tother\tother.png\t1990\tLantern\t\t\t\n"
                             "Sony Playstation 2\tcobaltbrawlers\tps2.png\t2004\tLantern\t\t\t\n"
                             "Sony Playstation 2\tmoon\tmoon.png\t2005\tLantern\t\t\t\n"
                             "@\tcbrawl\tCobalt Brawlers\n"
                             "@\tother\tOther\n";
    const lb::Want set = want("cbrawl", {"Arcade"});
    const lb::Want moon = want("Moon", {"Sony Playstation 2"});
    lb::Index some;
    some.load(text, {set, moon});
    lb::Index whole;
    whole.load(text);
    EXPECT_EQ(whole.kept(), 4u);
    EXPECT_EQ(some.kept(), 2u);
    EXPECT_EQ(some.size(), whole.size()); // what the file lists, not what is kept
    EXPECT_TRUE(some.covers({"Arcade", "Sony Playstation 2"}));
    for (const lb::Want &one : {set, moon})
    {
        EXPECT_FALSE(whole.find(one).empty());
        EXPECT_EQ(some.find(one), whole.find(one));
        EXPECT_EQ(some.match(one).name, whole.match(one).name);
    }
    EXPECT_EQ(some.find(want("Other", {"Arcade"})), "");
    // Nothing asked for is found: the index was read all the same.
    lb::Index none;
    none.load(text, {want("Nowhere", {"Arcade"})});
    EXPECT_EQ(none.kept(), 0u);
    EXPECT_EQ(none.size(), 4u);
}

TEST(LaunchBox, AReleaseDateReadsAsADate)
{
    EXPECT_EQ(lb::release_text("2004-03-02"), "Mar 2, 2004");
    EXPECT_EQ(lb::release_text("1994-12-25"), "Dec 25, 1994");
    EXPECT_EQ(lb::release_text("2004"), "2004");
    for (const char *not_one : {"", "2004-13-02", "2004-00-02", "2004-03-00", "2004-03-32", "soon"})
        EXPECT_EQ(lb::release_text(not_one), "") << not_one;
}

TEST(LaunchBox, RefusesPictureNamesThatAreNotPlainFiles)
{
    EXPECT_TRUE(lb::safe_picture_name("1a2b-3c4d_5e.jpg"));
    EXPECT_TRUE(lb::safe_picture_name("cover.png"));
    EXPECT_FALSE(lb::safe_picture_name("../cover.jpg"));
    EXPECT_FALSE(lb::safe_picture_name("a b.jpg"));
    EXPECT_FALSE(lb::safe_picture_name("cover.gif"));
    EXPECT_FALSE(lb::safe_picture_name(".jpg"));
}

TEST(LaunchBox, AMameGameShowsItsGamesNameUnlessThePlayerRenamedIt)
{
    library::Library shelf;
    shelf.state_dir = ::testing::TempDir() + "looks-known-names";
    ASSERT_TRUE(save::ensure_directory(shelf.state_dir));
    ASSERT_TRUE(save::ensure_directory(shelf.state_dir + "/launchbox-art"));
    lb::Match match;
    match.year = "1994";
    match.released = "1994-05-09";
    match.developer = "Lantern Works";
    match.name = "Cobalt Brawlers II Turbo";
    for (const char *id : {"rom-0000000000b1", "rom-0000000000b2"})
        ASSERT_TRUE(save::write_atomic(shelf.state_dir + "/launchbox-art/" + id + ".txt",
                                       lb::known_line(match))
                        .empty());
    match.name.clear();
    ASSERT_TRUE(save::write_atomic(shelf.state_dir + "/launchbox-art/rom-0000000000b3.txt",
                                   lb::known_line(match))
                    .empty());
    shelf.titles.resize(3);
    for (int i = 0; i < 3; ++i)
    {
        shelf.titles[i].id = "rom-0000000000b" + std::to_string(i + 1);
        shelf.titles[i].system = "MAME";
        shelf.titles[i].rom = "/data/roms/mame/brawl.zip";
        shelf.titles[i].name = "brawl";
    }
    // The second was renamed by the player.
    library::apply_names(shelf, {{"rom-0000000000b2", "My Brawler"}});

    EXPECT_EQ(lb::apply_known(shelf, false), 0); // the set names kept
    EXPECT_EQ(shelf.titles[0].name, "brawl");
    EXPECT_EQ(lb::apply_known(shelf), 2);
    EXPECT_EQ(shelf.titles[2].year, "1994");
    EXPECT_EQ(shelf.titles[2].maker, "Lantern Works");
    EXPECT_EQ(shelf.titles[2].released, "1994-05-09");
    EXPECT_EQ(shelf.titles[0].name, "Cobalt Brawlers II Turbo");
    EXPECT_EQ(shelf.titles[1].name, "My Brawler");
    EXPECT_EQ(shelf.titles[2].name, "brawl"); // no name kept: as it was
    EXPECT_EQ(lb::apply_known(shelf), 0);
    // The player's name taken away gives the game's.
    library::apply_names(shelf, {{"rom-0000000000b2", ""}});
    EXPECT_EQ(shelf.titles[1].name, "Cobalt Brawlers II Turbo");
    // The year and maker still read as before.
    const lb::Known known = lb::read_known(shelf.state_dir, "rom-0000000000b3");
    EXPECT_EQ(known.year, "1994");
    EXPECT_EQ(known.developer, "Lantern Works");
    EXPECT_EQ(known.name, "");
}

TEST(LaunchBox, ThePlayersOwnPictureWinsOverADownloadedOne)
{
    const std::string own = ::testing::TempDir() + "looks-own-art";
    const std::string downloaded = ::testing::TempDir() + "looks-launchbox-art";
    ASSERT_TRUE(save::ensure_directory(own));
    ASSERT_TRUE(save::ensure_directory(downloaded));
    std::remove((own + "/PPSA90180.png").c_str());
    ASSERT_TRUE(save::write_atomic(own + "/PPSA90180.png", "png").empty());
    ASSERT_TRUE(save::write_atomic(downloaded + "/PPSA90180.jpg", "jpg").empty());
    ASSERT_TRUE(save::write_atomic(downloaded + "/PPSA90181.jpg", "jpg").empty());

    library::Library shelf;
    shelf.titles.resize(2);
    shelf.titles[0].id = "PPSA90180";
    shelf.titles[1].id = "PPSA90181";
    library::apply_custom_art(shelf, std::vector<std::string>{own, downloaded});
    EXPECT_EQ(shelf.titles[0].icon, own + "/PPSA90180.png");
    EXPECT_EQ(shelf.titles[1].icon, downloaded + "/PPSA90181.jpg");

    // The player's picture gone, the downloaded one shows.
    std::remove((own + "/PPSA90180.png").c_str());
    library::apply_custom_art(shelf, std::vector<std::string>{own, downloaded});
    EXPECT_EQ(shelf.titles[0].icon, downloaded + "/PPSA90180.jpg");
}

TEST(LaunchBox, IndexKeepsDiscsCartsAndSquares)
{
    for (const std::size_t piece : {5u, 100000u})
    {
        const lb::Match match =
            build(piece).match(want("Moon Garden & Friends", {"Sony Playstation 2"}));
        EXPECT_EQ(match.pictures.front(), "usa-box.png"); // the cover is still the front
        EXPECT_EQ(match.discs, (std::vector<std::string>{"usa-disc.png", "europe-disc.png"}));
        EXPECT_EQ(match.carts, (std::vector<std::string>{"cart.png"}));
        EXPECT_EQ(match.squares, (std::vector<std::string>{"square.png"}));
    }
}

TEST(LaunchBox, FormatFourIndexIsBuiltAgain)
{
    lb::Index old;
    old.load("#4\tSony Playstation 2\nSony Playstation 2\tmoon\ta.jpg\t2004\tLantern\n");
    EXPECT_FALSE(old.covers({"Sony Playstation 2"}));
}

// A title is done when it has what the player asked for: its cover and what
// is known about it, and a disc only once discs are wanted.
TEST(LaunchBox, CompleteAsksOnlyForChosenKinds)
{
    const std::string art = ::testing::TempDir() + "lb-complete";
    ASSERT_TRUE(save::ensure_directory(art));
    ASSERT_TRUE(save::ensure_directory(art + "/disc"));
    std::remove((art + "/disc/rom-0000000000aa.png").c_str());
    ASSERT_EQ(save::write_atomic(art + "/rom-0000000000aa.png", "png"), "");
    ASSERT_EQ(save::write_atomic(art + "/rom-0000000000aa.txt", "2004\tLantern\t\n"), "");
    lb::FetchChoices choices;
    // Kept before release dates were: asked again.
    EXPECT_FALSE(lb::complete(art, "rom-0000000000aa", choices));
    ASSERT_EQ(save::write_atomic(art + "/rom-0000000000aa.txt", "2004\tLantern\t\t2004-03-02\n"),
              "");
    EXPECT_TRUE(lb::complete(art, "rom-0000000000aa", choices));
    choices.discs = true;
    EXPECT_FALSE(lb::complete(art, "rom-0000000000aa", choices));
    ASSERT_EQ(save::write_atomic(art + "/disc/rom-0000000000aa.png", "png"), "");
    EXPECT_TRUE(lb::complete(art, "rom-0000000000aa", choices));
}

// A title of a system the player shows square takes its Square picture
// first; the others keep their covers.
TEST(LaunchBox, SquareSystemsTakeTheirSquarePicture)
{
    const std::string art = ::testing::TempDir() + "looks-square-art";
    const std::string square = art + "/square";
    ASSERT_TRUE(save::ensure_directory(art));
    ASSERT_TRUE(save::ensure_directory(square));
    ASSERT_TRUE(save::write_atomic(art + "/rom-00000000aaaa.png", "png").empty());
    ASSERT_TRUE(save::write_atomic(art + "/rom-00000000bbbb.png", "png").empty());
    ASSERT_TRUE(save::write_atomic(square + "/rom-00000000aaaa.png", "png").empty());
    ASSERT_TRUE(save::write_atomic(square + "/rom-00000000bbbb.png", "png").empty());

    library::Library shelf;
    shelf.titles.resize(2);
    shelf.titles[0].id = "rom-00000000aaaa";
    shelf.titles[1].id = "rom-00000000bbbb";
    library::apply_custom_art(shelf,
                              [&](const library::Title &title)
                              {
                                  if (title.id == "rom-00000000aaaa")
                                      return std::vector<std::string>{square, art};
                                  return std::vector<std::string>{art};
                              });
    EXPECT_EQ(shelf.titles[0].icon, square + "/rom-00000000aaaa.png");
    EXPECT_EQ(shelf.titles[1].icon, art + "/rom-00000000bbbb.png");
}

// The console's heap is fixed (128 MiB, the app's own half of it already
// taken): the index's text is written into a string of its size, not one
// grown by doubling, whose last copy once cost the room the app crashed for.
TEST(LaunchBox, FinishedIndexHasNoSpareRoom)
{
    lb::IndexBuilder builder({"Sony Playstation 2"});
    std::string xml = "<LaunchBox>\n";
    for (int i = 1; i <= 3000; ++i)
    {
        const std::string id = std::to_string(i);
        xml += "<Game><Name>Lantern Tale " + id + "</Name><DatabaseID>" + id +
               "</DatabaseID><Platform>Sony Playstation 2</Platform></Game>\n"
               "<GameImage><DatabaseID>" +
               id + "</DatabaseID><FileName>front-" + id +
               ".png</FileName><Type>Box - Front</Type></GameImage>\n";
    }
    builder.feed(xml + "</LaunchBox>\n");
    const std::string text = builder.finish();
    EXPECT_GT(text.size(), 100'000u);
    EXPECT_LE(text.capacity(), text.size() + 64u); // the allocator's rounding
}
} // namespace
} // namespace hui
