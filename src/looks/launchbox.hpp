// ORION Media Center - Box art from the LaunchBox Games Database: its index and the titles it
// covers. Copyright (C) 2026 BlackBearReloaded SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "library/icon.hpp"
#include "library/library.hpp"

#include <cstdint>
#include <mutex>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace hui::looks::launchbox
{

// LaunchBox has no API: the whole database is one download (Metadata.zip,
// about 110 MB, mostly one XML file written one tag per line). The looks
// read it once a month into a small index of the platforms the library
// holds ("<platform>\t<art_key of a name>\t<picture file>" lines), then
// fetch each game's front cover from LaunchBox's image host. The original
// box, its console's band included, is what the owner wants on a game:
// pictures of other shapes (PS1 squarish, SNES wide) keep their shape.
inline constexpr const char *kMetadataUrl = "https://gamesdb.launchbox-app.com/Metadata.zip";
inline constexpr const char *kImageBase = "https://images.launchbox-app.com/";
inline constexpr const char *kMetadataEntry = "Metadata.xml";
// MAME's games go by their set names ("ssf2t.zip"); the zip's Mame.xml gives
// each set its game's name ("Super Street Fighter II Turbo"), which is what
// LaunchBox's Arcade platform lists.
inline constexpr const char *kMameEntry = "Mame.xml";
inline constexpr const char *kArcadePlatform = "Arcade";
inline constexpr const char *kPs5Platform = "Sony Playstation 5";
inline constexpr const char *kPs4Platform = "Sony Playstation 4";
// The index's format: #3 keeps a dozen fronts a game, for More's Choose
// picture (looks/art_picker.hpp); #4 adds MAME's set names; #5 discs,
// cartridge fronts and Square pictures (Settings, Metadata); #6 whole release dates. An index of an
// older format is built again; the covers already saved stay.
inline constexpr const char *kIndexFormat = "#6";
inline constexpr int kPicturesKept = 12;
// Of each other kind, the best few: the next is tried when one cannot be used.
inline constexpr int kOthersKept = 3;

// What the player asked LaunchBox for (Settings, Metadata): the fronts, and
// the other pictures, each saved in a folder of its own beside the covers
// (<state>/launchbox-art/disc, cart, square).
struct FetchChoices
{
    // Downloaded pictures are fetched again, over the ones kept.
    bool again = false;
    bool covers = true;
    bool discs = false;
    bool carts = false;
    bool square = false;
    bool operator==(const FetchChoices &) const = default;
};
inline constexpr const char *kDiscFolder = "disc";
inline constexpr const char *kCartFolder = "cart";
inline constexpr const char *kSquareFolder = "square";

// A title the looks want a cover for, as the worker thread needs it (a
// copy: the library changes on the main thread).
struct Want
{
    std::string id;                     // the title's ID: the picture's file name
    std::vector<std::string> names;     // its names, most likely first
    std::vector<std::string> platforms; // LaunchBox's platforms for it, in order
    bool keep_cover = false;            // it has one: only the other pictures
};

// LaunchBox's platforms for a library system ("Sony - PlayStation 2" gives
// "Sony Playstation 2"); empty for a system it is not mapped to.
std::vector<std::string> platforms_of_system(std::string_view system);

// The titles that get LaunchBox covers: retail PS5 and PS4 games, emulated
// games and homebrew the player moved to the games (a recomp, a port). Apps,
// other homebrew and payloads keep their own pictures.
std::vector<Want> wants(const library::Library &library);

// The platforms a set of wants needs, each once, sorted.
std::vector<std::string> platforms_of(const std::vector<Want> &wants);

// Builds the index from the XML as it arrives, in pieces of any size. It
// keeps only the games of `platforms`, their other names and one picture
// each (the front of the box, North American first), so memory follows the
// library rather than the database. LaunchBox writes every <Game> before
// the alternate names and pictures that point at it.
class IndexBuilder
{
  public:
    explicit IndexBuilder(std::vector<std::string> platforms);
    void feed(std::string_view chunk);
    // The index: a first line "#6\t<platform>\t<platform>..." naming its
    // format and what it covers, then "<platform>\t<key>\t<pictures,...>\t
    // <release date>\t<developer>" lines, every game's own name before the others,
    // then "@\t<MAME set>\t<its game's name>" lines when Arcade is covered.
    std::string finish() const;
    int games() const
    {
        return static_cast<int>(games_.size());
    }

  private:
    struct Game
    {
        int platform = 0;
        std::vector<std::string> names;
        // The best kPicturesKept front covers, best first (rank, file): when one is
        // too large to use, the next is tried.
        std::vector<std::pair<int, std::string>> pictures;
        // The best discs, cartridge fronts and Square pictures, the same way.
        std::vector<std::pair<int, std::string>> discs, carts, squares;
        std::string released;  // "2020-11-12", or "2020"
        std::string developer; // "Team Asobi"
    };
    void record(const std::string &name);

    std::vector<std::string> platforms_;
    std::unordered_map<std::string, Game> games_;
    // MAME's set names and their games' names, read from kMameEntry (fed
    // after kMetadataEntry) only when Arcade is wanted. Casino, fruit,
    // mahjong, mechanical and non-arcade sets are left out: about 21,000 sets.
    std::unordered_map<std::string, std::string> sets_;
    // The streaming parser's state: records two levels down, fields three.
    int depth_ = 0;
    bool in_tag_ = false;
    std::string tag_, text_, record_;
    std::unordered_map<std::string, std::string> fields_;
};

// What the index knows of a title.
struct Match
{
    std::vector<std::string> pictures; // best first
    std::vector<std::string> discs, carts, squares;
    std::string year;
    std::string released; // the whole date, where LaunchBox has it
    std::string developer;
    std::string name; // a MAME set's game ("ssf2t" is "Super Street Fighter II Turbo"); else empty
};

// What the cover fetcher keeps beside a cover (<state>/launchbox-art/<ID>.txt):
// "<year>\t<developer>\t<name>\t<release date>", the name only for a MAME set.
struct Known
{
    std::string year, developer, name, released;
};
Known read_known(const std::string &state_dir, const std::string &id);
std::string known_line(const Match &match);

// Emulated games named by a MAME set ("ssf2t") take their game's name from
// what the fetcher kept. A name the player gave stays: it is the name the
// game came with (own_name) that changes, so taking the player's name away
// gives the game's. With names off only the year and the maker are put on the
// titles, so that the looks read no files to make their lists. The titles
// whose name changed.
int apply_known(library::Library &library, bool names = true);

// "2004-03-02" as "Mar 2, 2004"; a year alone as it is; "" for anything else.
std::string release_text(const std::string &released);

// Held while an index is in memory: one is tens of megabytes on a heap
// that holds about a hundred, so two at once (Choose picture opened twice
// quickly, or beside the covers' run) ran the app out of memory.
std::mutex &index_lock();

// An index read back for lookups.
class Index
{
  public:
    // The first of its names that a platform of its knows; empty when none.
    Match match(const Want &want) const;
    void load(std::string_view text);
    // The same, keeping only what `wants` can ask for: the whole index is
    // some forty megabytes, a title's lines a few hundred bytes.
    void load(std::string_view text, const std::vector<Want> &wants);
    // True when it is of the current format and covers every one of
    // `platforms`.
    bool covers(const std::vector<std::string> &platforms) const;
    // The picture files for a title, best first (the first of its names
    // that a platform of its knows); empty when it has none.
    std::vector<std::string> pictures(const Want &want) const;
    // The best of them, or empty.
    std::string find(const Want &want) const;
    // The names the index lists, kept or not: 0 when none was read.
    std::size_t size() const
    {
        return listed_;
    }
    // The names in memory.
    std::size_t kept() const
    {
        return pictures_.size();
    }

  private:
    void read(std::string_view text, const std::vector<Want> *wants);
    std::vector<std::string> names_of(const Want &want, std::string *set_game) const;

    struct Line
    {
        std::string pictures, released, developer, discs, carts, squares;
    };
    bool current_ = false;
    std::size_t listed_ = 0;
    std::vector<std::string> platforms_;
    std::unordered_map<std::string, Line> pictures_;    // "<platform>\t<key>"
    std::unordered_map<std::string, std::string> sets_; // MAME set -> name
};

// True when a title has what was asked for in <art> (launchbox-art): its
// cover and what is known about it (four fields, known_line), and a disc,
// a cartridge front and a Square picture only when those are wanted.
bool complete(const std::string &art, const std::string &id, const FetchChoices &choices);

// A picture's file name as LaunchBox gives it ("1a2b-....jpg"): letters,
// digits, '-' and '_', then .jpg or .png. Anything else is refused, so an
// address is always the image host plus a plain file name.
bool safe_picture_name(std::string_view name);

// The longest side a saved cover keeps: LaunchBox's scans run to several
// thousand pixels and ten megabytes, more than the looks ever show (a big
// cover is about 600 pixels tall on a 1080p screen) and more than the
// library reads (8 MB).
inline constexpr int kCoverSize = 1024;
// Pictures with more pixels than this are passed over for the next one.
inline constexpr long kMostPixels = 25'000'000;

// An image as a PNG with stored (uncompressed) deflate blocks: RGBA, every
// decoder reads it, and a 1024-pixel cover stays under 5 MB.
std::string encode_png(const library::Image &image);

// A downloaded picture as a cover: at most kCoverSize pixels on a side, as a
// PNG the library reads. False (and why) for a picture too large or
// unreadable.
bool save_cover(const std::string &download, const std::string &cover, std::string *why);

} // namespace hui::looks::launchbox
