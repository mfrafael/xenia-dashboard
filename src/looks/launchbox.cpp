// ORION Media Center - Box art from the LaunchBox Games Database: its index and the titles it
// covers. Copyright (C) 2026 BlackBearReloaded SPDX-License-Identifier: GPL-3.0-or-later

#include "looks/launchbox.hpp"

#include "core/i18n.hpp"
#include "core/save_file.hpp"
#include "library/art_match.hpp"
#include "library/icon.hpp"
#include "third_party/stb/image.h"

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <initializer_list>
#include <set>

#include <sys/stat.h>
#include <unordered_set>

namespace hui::looks::launchbox
{
namespace
{

struct SystemPlatforms
{
    const char *system; // the library's (libretro's database names)
    std::vector<const char *> platforms;
};

// LaunchBox's names for the systems the library knows, most likely first.
const std::vector<SystemPlatforms> &system_table()
{
    static const std::vector<SystemPlatforms> table = {
        {"Nintendo - Game Boy Advance", {"Nintendo Game Boy Advance"}},
        {"Nintendo - Game Boy Color", {"Nintendo Game Boy Color", "Nintendo Game Boy"}},
        {"Nintendo - Game Boy", {"Nintendo Game Boy", "Nintendo Game Boy Color"}},
        {"Nintendo - Nintendo DS", {"Nintendo DS"}},
        {"Nintendo - Nintendo 3DS", {"Nintendo 3DS"}},
        {"Nintendo - Nintendo 64", {"Nintendo 64"}},
        {"Nintendo - Nintendo Entertainment System", {"Nintendo Entertainment System"}},
        {"Nintendo - Family Computer Disk System", {"Nintendo Famicom Disk System"}},
        {"Nintendo - Super Nintendo Entertainment System", {"Super Nintendo Entertainment System"}},
        {"Nintendo - GameCube", {"Nintendo GameCube"}},
        {"Nintendo - Wii", {"Nintendo Wii"}},
        {"Nintendo - Wii U", {"Nintendo Wii U"}},
        {"Nintendo - Switch", {"Nintendo Switch"}},
        {"Nintendo - Virtual Boy", {"Nintendo Virtual Boy"}},
        {"Nintendo - Pokemon Mini", {"Nintendo Pokemon Mini"}},
        {"Sony - PlayStation", {"Sony Playstation"}},
        {"Sony - PlayStation 2", {"Sony Playstation 2"}},
        {"Sony - PlayStation Portable", {"Sony PSP"}},
        {"Sony - PlayStation 3", {"Sony Playstation 3"}},
        {"Sony - PlayStation Vita", {"Sony Playstation Vita"}},
        {"Microsoft - Xbox", {"Microsoft Xbox"}},
        {"Microsoft - Xbox 360", {"Microsoft Xbox 360"}},
        {"Sega - Mega Drive - Genesis", {"Sega Genesis"}},
        {"Sega - Master System - Mark III", {"Sega Master System"}},
        {"Sega - Mega-CD - Sega CD", {"Sega CD"}},
        {"Sega - Dreamcast", {"Sega Dreamcast"}},
        {"Sega - Game Gear", {"Sega Game Gear"}},
        {"Sega - Saturn", {"Sega Saturn"}},
        {"Sega - 32X", {"Sega 32X"}},
        {"Sega - Naomi", {"Sega Naomi", "Arcade"}},
        {"Sega - SG-1000", {"Sega SG-1000"}},
        {"NEC - PC Engine - TurboGrafx 16", {"NEC TurboGrafx-16"}},
        {"NEC - PC Engine SuperGrafx", {"PC Engine SuperGrafx"}},
        {"NEC - PC-FX", {"NEC PC-FX"}},
        {"SNK - Neo Geo Pocket Color", {"SNK Neo Geo Pocket Color"}},
        {"SNK - Neo Geo Pocket", {"SNK Neo Geo Pocket"}},
        {"SNK - Neo Geo CD", {"SNK Neo Geo CD"}},
        {"FBNeo - Arcade Games", {"Arcade", "SNK Neo Geo MVS"}},
        {"MAME", {"Arcade"}},
        {"Sega - Naomi 2", {"Sega Naomi 2", "Arcade"}},
        {"Atomiswave", {"Sammy Atomiswave", "Arcade"}},
        {"Atari - 2600", {"Atari 2600"}},
        {"Atari - 5200", {"Atari 5200"}},
        {"Atari - 7800", {"Atari 7800"}},
        {"Atari - Jaguar", {"Atari Jaguar"}},
        {"Atari - Lynx", {"Atari Lynx"}},
        {"DOS", {"MS-DOS"}},
        {"ScummVM", {"ScummVM"}},
        {"Sega - PICO", {"Sega Pico"}},
        {"NEC - PC Engine CD - TurboGrafx-CD", {"NEC TurboGrafx-CD"}},
        {"Commodore - CD32", {"Commodore Amiga CD32"}},
        {"Commodore - CDTV", {"Commodore CDTV"}},
        {"Nintendo - Satellaview", {"Nintendo Satellaview"}},
        {"Nintendo - Wii (Digital)", {"Nintendo Wii"}},
        {"Nintendo - Nintendo DS (Download Play)", {"Nintendo DS"}},
        {"The 3DO Company - 3DO", {"3DO Interactive Multiplayer"}},
        {"Bandai - WonderSwan Color", {"WonderSwan Color"}},
        {"Bandai - WonderSwan", {"WonderSwan"}},
        {"Commodore - 64", {"Commodore 64"}},
        {"Commodore - Amiga", {"Commodore Amiga"}},
    };
    return table;
}

// The picture kinds that are a game's front cover, best first.
int type_rank(const std::string &type)
{
    if (type == "Box - Front")
        return 0;
    if (type == "Box - Front - Reconstructed")
        return 1;
    if (type == "Fanart - Box - Front")
        return 2;
    return -1;
}

// The other kinds of picture a game may have, each ranked like the fronts.
enum class Other
{
    none,
    disc,
    cart,
    square,
};
Other other_kind(const std::string &type, int *rank)
{
    *rank = 0;
    if (type == "Disc")
        return Other::disc;
    if (type == "Cart - Front")
        return Other::cart;
    if (type == "Square")
        return Other::square;
    *rank = 1;
    if (type == "Fanart - Disc")
        return Other::disc;
    if (type == "Fanart - Cart - Front")
        return Other::cart;
    return Other::none;
}

void keep_best(std::vector<std::pair<int, std::string>> &pictures, int rank, std::string file,
               int most)
{
    pictures.emplace_back(rank, std::move(file));
    std::stable_sort(pictures.begin(), pictures.end(),
                     [](const auto &a, const auto &b) { return a.first < b.first; });
    if (pictures.size() > static_cast<std::size_t>(most))
        pictures.pop_back();
}

std::string joined(const std::vector<std::pair<int, std::string>> &pictures)
{
    std::string files;
    for (const auto &picture : pictures)
        files += (files.empty() ? "" : ",") + picture.second;
    return files;
}

std::vector<std::string> split_files(const std::string &all)
{
    std::vector<std::string> out;
    std::size_t start = 0;
    while (start <= all.size())
    {
        std::size_t end = all.find(',', start);
        if (end == std::string::npos)
            end = all.size();
        std::string file = all.substr(start, end - start);
        if (safe_picture_name(file))
            out.push_back(std::move(file));
        start = end + 1;
    }
    return out;
}

// North America's box first (the owner's 360 dashboard showed those), then
// the ones with no region or the world's, then the rest.
int region_rank(const std::string &region)
{
    static const char *const order[] = {
        "North America", "United States", "World",  "",
        "Canada",        "Brazil",        "Europe", "United Kingdom"};
    int rank = 0;
    for (const char *name : order)
    {
        if (region == name)
            return rank;
        ++rank;
    }
    return rank + (region == "Japan" ? 1 : 0);
}

void append_utf8(std::string &out, unsigned code)
{
    if (code < 0x80)
        out += static_cast<char>(code);
    else if (code < 0x800)
    {
        out += static_cast<char>(0xC0 | (code >> 6));
        out += static_cast<char>(0x80 | (code & 0x3F));
    }
    else if (code < 0x10000)
    {
        out += static_cast<char>(0xE0 | (code >> 12));
        out += static_cast<char>(0x80 | ((code >> 6) & 0x3F));
        out += static_cast<char>(0x80 | (code & 0x3F));
    }
    else if (code < 0x110000)
    {
        out += static_cast<char>(0xF0 | (code >> 18));
        out += static_cast<char>(0x80 | ((code >> 12) & 0x3F));
        out += static_cast<char>(0x80 | ((code >> 6) & 0x3F));
        out += static_cast<char>(0x80 | (code & 0x3F));
    }
}

std::string decode(const std::string &text)
{
    std::string out;
    out.reserve(text.size());
    for (std::size_t i = 0; i < text.size(); ++i)
    {
        const std::size_t end = text[i] == '&' ? text.find(';', i) : std::string::npos;
        if (end == std::string::npos || end - i > 10)
        {
            out += text[i];
            continue;
        }
        const std::string entity = text.substr(i + 1, end - i - 1);
        if (entity == "amp")
            out += '&';
        else if (entity == "lt")
            out += '<';
        else if (entity == "gt")
            out += '>';
        else if (entity == "quot")
            out += '"';
        else if (entity == "apos")
            out += '\'';
        else if (entity.size() > 1 && entity[0] == '#')
        {
            const bool hex = entity[1] == 'x' || entity[1] == 'X';
            append_utf8(out, static_cast<unsigned>(std::strtoul(entity.c_str() + (hex ? 2 : 1),
                                                                nullptr, hex ? 16 : 10)));
        }
        else
            out += text.substr(i, end - i + 1);
        i = end;
    }
    return out;
}

void add_name(std::vector<std::string> &names, const std::string &name)
{
    if (!name.empty() && std::find(names.begin(), names.end(), name) == names.end())
        names.push_back(name);
}

// A field kept to one line of at most `limit` bytes (the index is
// tab-separated, one game a line).
std::string one_line(const std::string &text, std::size_t limit)
{
    std::string out;
    for (const char c : text)
    {
        if (out.size() >= limit)
            break;
        out += (c == '\t' || c == '\n' || c == '\r') ? ' ' : c;
    }
    return out;
}

// A name's keys for matching: its art_key, and the same without a
// possessive's "'s" (the home screen's "Marvel's Spider-Man 2" is "Marvel
// Spider-Man 2" on LaunchBox, and the other way round elsewhere).
std::vector<std::string> keys_of(const std::string &name)
{
    std::vector<std::string> keys;
    const std::string key = library::art_key(name);
    if (key.empty())
        return keys;
    keys.push_back(key);
    std::string plain = name;
    for (const std::string_view mark : {std::string_view("'s"), std::string_view("\xE2\x80\x99s")})
    {
        for (std::size_t at = plain.find(mark); at != std::string::npos; at = plain.find(mark, at))
        {
            const std::size_t end = at + mark.size();
            if (end < plain.size() && std::isalnum(static_cast<unsigned char>(plain[end])) != 0)
            {
                at = end;
                continue;
            }
            plain.erase(at, mark.size());
        }
    }
    const std::string other = library::art_key(plain);
    if (!other.empty() && other != key)
        keys.push_back(other);
    return keys;
}

} // namespace

std::vector<std::string> platforms_of_system(std::string_view system)
{
    for (const SystemPlatforms &entry : system_table())
    {
        if (system == entry.system)
            return {entry.platforms.begin(), entry.platforms.end()};
    }
    return {};
}

std::vector<Want> wants(const library::Library &library)
{
    std::vector<Want> out;
    for (const library::Title &title : library.titles)
    {
        Want want;
        want.id = title.id;
        want.platforms = {"Microsoft Xbox 360"};
        if (title.pc) // it may be a recompiled Xbox 360 one
            want.platforms.insert(want.platforms.begin(), "Windows");
        if (!safe_picture_name(title.id + ".png"))
            continue;
        add_name(want.names, title.name);
        add_name(want.names, title.own_name);
        out.push_back(std::move(want));
    }
    return out;
}

std::vector<std::string> platforms_of(const std::vector<Want> &wants)
{
    std::set<std::string> all;
    for (const Want &want : wants)
        all.insert(want.platforms.begin(), want.platforms.end());
    return {all.begin(), all.end()};
}

IndexBuilder::IndexBuilder(std::vector<std::string> platforms) : platforms_(std::move(platforms))
{
}

void IndexBuilder::feed(std::string_view chunk)
{
    for (const char c : chunk)
    {
        if (in_tag_)
        {
            if (c != '>')
            {
                if (tag_.size() < 256)
                    tag_ += c;
                continue;
            }
            in_tag_ = false;
            if (tag_.empty() || tag_[0] == '?' || tag_[0] == '!')
            {
                tag_.clear();
                continue;
            }
            const bool closing = tag_[0] == '/';
            const bool empty = tag_.back() == '/';
            std::string name = tag_.substr(closing ? 1 : 0);
            if (empty)
                name.pop_back();
            name = name.substr(0, name.find_first_of(" \t\r\n"));
            tag_.clear();
            if (closing)
            {
                if (depth_ == 3)
                    fields_[name] = decode(text_);
                else if (depth_ == 2)
                    record(record_);
                --depth_;
                continue;
            }
            ++depth_;
            text_.clear();
            if (depth_ == 2)
            {
                record_ = name;
                fields_.clear();
            }
            if (empty)
            {
                if (depth_ == 2)
                    record(record_);
                --depth_;
            }
        }
        else if (c == '<')
            in_tag_ = true;
        else if (depth_ == 3 && text_.size() < 4096)
            text_ += c;
    }
}

void IndexBuilder::record(const std::string &name)
{
    const auto field = [this](const char *key) -> const std::string &
    {
        static const std::string none;
        const auto found = fields_.find(key);
        return found == fields_.end() ? none : found->second;
    };
    if (name == "Game")
    {
        const auto platform = std::find(platforms_.begin(), platforms_.end(), field("Platform"));
        if (platform == platforms_.end() || field("DatabaseID").empty() || field("Name").empty())
            return;
        Game &game = games_[field("DatabaseID")];
        game.platform = static_cast<int>(platform - platforms_.begin());
        add_name(game.names, field("Name"));
        // "2004-03-02T00:00:00-03:00": its day; else the year alone.
        game.released = field("ReleaseDate").substr(0, 10);
        if (release_text(game.released).empty())
            game.released = field("ReleaseDate").substr(0, 4);
        if (release_text(game.released).empty())
            game.released = field("ReleaseYear");
        if (release_text(game.released).empty())
            game.released.clear();
        game.developer = one_line(field("Developer"), 60);
    }
    else if (name == "MameFile")
    {
        const auto is = [&field](const char *key) { return field(key) == "true"; };
        if (is("IsCasino") || is("IsFruit") || is("IsMahjong") || is("IsMechanical") ||
            is("IsNonArcade") || field("FileName").empty() || field("Name").empty() ||
            std::find(platforms_.begin(), platforms_.end(), kArcadePlatform) == platforms_.end())
            return;
        sets_.emplace(one_line(field("FileName"), 60), one_line(field("Name"), 200));
    }
    else if (name == "GameAlternateName")
    {
        const auto game = games_.find(field("DatabaseID"));
        if (game != games_.end())
            add_name(game->second.names, field("AlternateName"));
    }
    else if (name == "GameImage")
    {
        const auto game = games_.find(field("DatabaseID"));
        if (game == games_.end() || !safe_picture_name(field("FileName")))
            return;
        const int type = type_rank(field("Type"));
        if (type >= 0)
        {
            keep_best(game->second.pictures, type * 100 + region_rank(field("Region")),
                      field("FileName"), kPicturesKept);
            return;
        }
        int other_rank = 0;
        const Other other = other_kind(field("Type"), &other_rank);
        if (other == Other::none)
            return;
        auto &pictures = other == Other::disc   ? game->second.discs
                         : other == Other::cart ? game->second.carts
                                                : game->second.squares;
        keep_best(pictures, other_rank * 100 + region_rank(field("Region")), field("FileName"),
                  kOthersKept);
    }
}

std::string IndexBuilder::finish() const
{
    // Written twice: once counting, once into a string of that size. A
    // string grown by doubling holds up to twice the index and, while it
    // grows, a copy too; the console's heap is fixed, and that copy was the
    // room the app crashed for.
    std::string out;
    std::size_t size = 0;
    const auto put = [&out, &size](bool counting, std::initializer_list<std::string_view> parts)
    {
        for (const std::string_view part : parts)
        {
            if (counting)
                size += part.size();
            else
                out += part;
        }
    };
    for (const bool counting : {true, false})
    {
        if (!counting)
            out.reserve(size);
        put(counting, {kIndexFormat});
        for (const std::string &platform : platforms_)
            put(counting, {"\t", platform});
        put(counting, {"\n"});
        // Every game's own name first: a name another game also goes by (an
        // alternate title) must not take that game's picture.
        for (int pass = 0; pass < 2; ++pass)
        {
            for (const auto &[id, game] : games_)
            {
                if (game.pictures.empty())
                    continue;
                const std::string files = joined(game.pictures);
                const std::string others =
                    joined(game.discs) + "\t" + joined(game.carts) + "\t" + joined(game.squares);
                const std::size_t first = pass == 0 ? 0 : 1;
                const std::size_t last =
                    pass == 0 ? std::min<std::size_t>(1, game.names.size()) : game.names.size();
                for (std::size_t i = first; i < last; ++i)
                {
                    for (const std::string &key : keys_of(game.names[i]))
                        put(counting,
                            {platforms_[static_cast<std::size_t>(game.platform)], "\t", key, "\t",
                             files, "\t", game.released, "\t", game.developer, "\t", others, "\n"});
                }
            }
        }
        for (const auto &[set, game] : sets_)
            put(counting, {"@\t", set, "\t", game, "\n"});
    }
    return out;
}

void Index::load(std::string_view text)
{
    read(text, nullptr);
}

void Index::load(std::string_view text, const std::vector<Want> &wants)
{
    read(text, &wants);
}

void Index::read(std::string_view text, const std::vector<Want> *wants)
{
    current_ = false;
    listed_ = 0;
    platforms_.clear();
    pictures_.clear();
    sets_.clear();
    const auto each_line = [text](const auto &take)
    {
        std::size_t start = 0;
        while (start < text.size())
        {
            const std::size_t end = std::min(text.find('\n', start), text.size());
            take(text.substr(start, end - start));
            start = end + 1;
        }
    };
    // MAME's sets first, though they are written last: a wanted set is
    // looked up by its game's name, which says which lines to keep.
    std::unordered_set<std::string_view> asked;
    if (wants != nullptr)
    {
        for (const Want &want : *wants)
            asked.insert(want.names.begin(), want.names.end());
    }
    each_line(
        [&](std::string_view line)
        {
            if (line.substr(0, 2) != "@\t")
                return;
            const std::string_view rest = line.substr(2);
            const std::size_t tab = rest.find('\t');
            if (tab == std::string_view::npos || tab == 0)
                return;
            const std::string_view set = rest.substr(0, tab);
            const std::string_view name = rest.substr(tab + 1);
            if (wants == nullptr || asked.count(set) != 0)
                sets_.emplace(set, name.substr(0, name.find('\t')));
        });
    std::unordered_set<std::string> keys; // "<platform>\t<key>" of every want
    if (wants != nullptr)
    {
        for (const Want &want : *wants)
        {
            for (const std::string &name : names_of(want, nullptr))
            {
                for (const std::string &key : keys_of(name))
                {
                    for (const std::string &platform : want.platforms)
                        keys.insert(platform + "\t" + key);
                }
            }
        }
    }
    std::string wanted; // one line's key, its room used again
    each_line(
        [&](std::string_view line)
        {
            if (line.empty() || line.substr(0, 2) == "@\t")
                return;
            const std::size_t tab = line.find('\t');
            const std::size_t second =
                tab == std::string_view::npos ? tab : line.find('\t', tab + 1);
            if (line[0] != '#')
            {
                if (second == std::string_view::npos || tab == 0 || second == tab + 1)
                    return;
                ++listed_;
                wanted.assign(line.substr(0, second));
                if (wants != nullptr && keys.count(wanted) == 0)
                    return;
            }
            std::vector<std::string> parts;
            std::size_t at = 0;
            while (at <= line.size())
            {
                const std::size_t next = std::min(line.find('\t', at), line.size());
                parts.emplace_back(line.substr(at, next - at));
                at = next + 1;
            }
            if (line[0] == '#')
            {
                current_ = parts[0] == kIndexFormat;
                platforms_.assign(parts.begin() + 1, parts.end());
                return;
            }
            Line entry;
            entry.pictures = parts[2];
            if (parts.size() >= 5)
            {
                entry.released = parts[3];
                entry.developer = parts[4];
            }
            if (parts.size() >= 8)
            {
                entry.discs = parts[5];
                entry.carts = parts[6];
                entry.squares = parts[7];
            }
            // The first line for a name wins (the game's own name).
            pictures_.emplace(wanted, std::move(entry));
        });
}

bool Index::covers(const std::vector<std::string> &platforms) const
{
    return current_ && std::all_of(platforms.begin(), platforms.end(),
                                   [this](const std::string &platform)
                                   {
                                       return std::find(platforms_.begin(), platforms_.end(),
                                                        platform) != platforms_.end();
                                   });
}

std::string Index::find(const Want &want) const
{
    const std::vector<std::string> all = pictures(want);
    return all.empty() ? std::string() : all.front();
}

std::vector<std::string> Index::pictures(const Want &want) const
{
    return match(want).pictures;
}

std::mutex &index_lock()
{
    static std::mutex lock;
    return lock;
}

std::vector<std::string> Index::names_of(const Want &want, std::string *set_game) const
{
    // A MAME set name ("ssf2t") is looked up by its game's name first: a set
    // name may also be another game's ("punisher").
    std::vector<std::string> names;
    for (const std::string &name : want.names)
    {
        if (const auto set = sets_.find(name); set != sets_.end())
        {
            add_name(names, set->second);
            if (set_game != nullptr && set_game->empty())
                *set_game = set->second;
        }
    }
    for (const std::string &name : want.names)
        add_name(names, name);
    // Then with a sequel's number the other way: "Hero 3" is their "Hero III".
    for (const std::string &name : want.names)
        add_name(names, library::other_numerals(name));
    return names;
}

Match Index::match(const Want &want) const
{
    std::string set_game;
    const std::vector<std::string> names = names_of(want, &set_game);
    for (const std::string &platform : want.platforms)
    {
        for (const std::string &name : names)
        {
            for (const std::string &key : keys_of(name))
            {
                const auto found = pictures_.find(platform + "\t" + key);
                if (found == pictures_.end())
                    continue;
                Match out;
                out.released = found->second.released;
                out.year = out.released.substr(0, 4);
                out.developer = found->second.developer;
                out.name = set_game;
                out.pictures = split_files(found->second.pictures);
                out.discs = split_files(found->second.discs);
                out.carts = split_files(found->second.carts);
                out.squares = split_files(found->second.squares);
                return out;
            }
        }
    }
    return {};
}

bool complete(const std::string &art, const std::string &id, const FetchChoices &choices)
{
    const auto exists = [](const std::string &path)
    {
        struct stat info{};
        return ::stat(path.c_str(), &info) == 0;
    };
    // A note written before release dates (three fields) is matched again.
    std::string known;
    if (!exists(art + "/" + id + ".png") ||
        !save::read_file(art + "/" + id + ".txt", &known, 1024) ||
        std::count(known.begin(), known.end(), '\t') < 3)
        return false;
    const auto has = [&](bool wanted, const char *folder)
    { return !wanted || exists(art + "/" + folder + "/" + id + ".png"); };
    return has(choices.discs, kDiscFolder) && has(choices.carts, kCartFolder) &&
           has(choices.square, kSquareFolder);
}

bool safe_picture_name(std::string_view name)
{
    const std::size_t dot = name.rfind('.');
    if (dot == std::string_view::npos || dot == 0 || dot > 80)
        return false;
    const std::string_view extension = name.substr(dot + 1);
    if (extension != "jpg" && extension != "png")
        return false;
    return std::all_of(name.begin(), name.begin() + static_cast<std::ptrdiff_t>(dot),
                       [](char c)
                       {
                           return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
                                  (c >= '0' && c <= '9') || c == '-' || c == '_';
                       });
}

std::string encode_png(const library::Image &image)
{
    const auto put32 = [](std::string &out, std::uint32_t value)
    {
        for (int shift = 24; shift >= 0; shift -= 8)
            out += static_cast<char>((value >> shift) & 0xFF);
    };
    // Made in place, in one string of the file's size: on the console
    // several threads save covers on a heap of a fixed size.
    constexpr std::size_t kBlock = 65535; // the most a stored block holds
    const std::size_t row = static_cast<std::size_t>(image.width) * 4;
    const std::size_t raw = (row + 1) * static_cast<std::size_t>(image.height);
    const std::size_t blocks = std::max<std::size_t>(1, (raw + kBlock - 1) / kBlock);
    const std::size_t data = 2 + blocks * 5 + raw + 4; // zlib's header, blocks, Adler-32
    std::string out;
    out.reserve(8 + (12 + 13) + (12 + data) + 12);
    out.append("\x89PNG\r\n\x1a\n", 8);
    std::size_t body = 0; // where the chunk's type starts: its CRC's first byte
    const auto open = [&](const char *type, std::size_t size)
    {
        put32(out, static_cast<std::uint32_t>(size));
        body = out.size();
        out.append(type, 4);
    };
    const auto close = [&] { put32(out, save::crc32(std::string_view(out).substr(body))); };

    open("IHDR", 13);
    put32(out, static_cast<std::uint32_t>(image.width));
    put32(out, static_cast<std::uint32_t>(image.height));
    out.append("\x08\x06\x00\x00\x00", 5); // 8-bit RGBA, no interlace
    close();

    // The rows, each after its filter byte (none), in stored blocks of at
    // most 65535 bytes, then zlib's Adler-32 of them.
    open("IDAT", data);
    out.append("\x78\x01", 2);
    std::uint32_t a = 1;
    std::uint32_t b = 0;
    std::size_t left = raw; // bytes no block has announced yet
    std::size_t room = 0;   // bytes the open block still takes
    const auto block = [&]
    {
        room = std::min(kBlock, left);
        left -= room;
        out += static_cast<char>(left == 0 ? 1 : 0);
        out += static_cast<char>(room & 0xFF);
        out += static_cast<char>(room >> 8);
        out += static_cast<char>(~room & 0xFF);
        out += static_cast<char>((~room >> 8) & 0xFF);
    };
    const auto put = [&](const char *bytes, std::size_t size)
    {
        for (std::size_t i = 0; i < size; ++i)
        {
            a = (a + static_cast<unsigned char>(bytes[i])) % 65521;
            b = (b + a) % 65521;
        }
        while (size > 0)
        {
            if (room == 0)
                block();
            const std::size_t now = std::min(room, size);
            out.append(bytes, now);
            bytes += now;
            size -= now;
            room -= now;
        }
    };
    if (raw == 0)
        block();
    for (int y = 0; y < image.height; ++y)
    {
        put("\0", 1);
        put(reinterpret_cast<const char *>(image.rgba.data()) + row * static_cast<std::size_t>(y),
            row);
    }
    put32(out, (b << 16) | a);
    close();
    open("IEND", 0);
    close();
    return out;
}

// A downloaded picture larger than this is not read.
constexpr std::size_t kMaxSavedPicture = 32u << 20;

bool save_cover(const std::string &download, const std::string &cover, std::string *why)
{
    // One picture at a time, whoever asks: the covers' runs and Choose
    // picture's two sources work side by side, and a large scan decoded is
    // tens of megabytes of a heap that holds about a hundred.
    static std::mutex one;
    const std::lock_guard<std::mutex> lock(one);
    std::string bytes;
    if (!save::read_file(download, &bytes, kMaxSavedPicture))
    {
        *why = "unreadable download";
        return false;
    }
    int width = 0;
    int height = 0;
    int channels = 0;
    if (stbi_info_from_memory(reinterpret_cast<const stbi_uc *>(bytes.data()),
                              static_cast<int>(bytes.size()), &width, &height, &channels) == 0)
    {
        *why = "not a picture";
        return false;
    }
    if (static_cast<long>(width) * height > launchbox::kMostPixels)
    {
        *why = "too large: " + std::to_string(width) + "x" + std::to_string(height);
        return false;
    }
    library::Image image;
    if (!library::decode_png(bytes, launchbox::kCoverSize, &image))
    {
        *why = std::string("undecodable: ") + library::png_failure();
        return false;
    }
    bytes.clear();
    bytes.shrink_to_fit();
    const std::string written = save::write_atomic(cover, launchbox::encode_png(image));
    if (!written.empty())
        *why = written;
    return written.empty();
}

std::string known_line(const Match &match)
{
    return match.year + "\t" + match.developer + "\t" + one_line(match.name, 200) + "\t" +
           match.released + "\n";
}

Known read_known(const std::string &state_dir, const std::string &id)
{
    Known known;
    std::string text;
    if (state_dir.empty() ||
        !save::read_file(state_dir + "/launchbox-art/" + id + ".txt", &text, 1024))
        return known;
    while (!text.empty() && (text.back() == '\n' || text.back() == '\r'))
        text.pop_back();
    std::string *field[] = {&known.year, &known.developer, &known.name, &known.released};
    std::size_t start = 0;
    for (std::string *part : field)
    {
        const std::size_t tab = text.find('\t', start);
        *part = text.substr(start, tab == std::string::npos ? std::string::npos : tab - start);
        if (tab == std::string::npos)
            break;
        start = tab + 1;
    }
    return known;
}

std::string release_text(const std::string &released)
{
    const bool whole = released.size() == 10;
    if (!whole && released.size() != 4)
        return {};
    for (std::size_t i = 0; i < released.size(); ++i)
    {
        const bool dash = i == 4 || i == 7;
        if (dash ? released[i] != '-' : released[i] < '0' || released[i] > '9')
            return {};
    }
    if (!whole)
        return released;
    const int month = (released[5] - '0') * 10 + released[6] - '0';
    const int day = (released[8] - '0') * 10 + released[9] - '0';
    if (month < 1 || month > 12 || day < 1 || day > 31)
        return {};
    return i18n::date_text(std::atoi(released.substr(0, 4).c_str()), month, day);
}

int apply_known(library::Library &library, bool names)
{
    int changed = 0;
    for (library::Title &title : library.titles)
    {
        Known known = read_known(library.state_dir, title.id);
        title.year = std::move(known.year);
        title.maker = std::move(known.developer);
        title.released = std::move(known.released);
        if (!names || !title.is_rom() || known.name.empty())
            continue;
        std::string &came_with = title.own_name.empty() ? title.name : title.own_name;
        if (came_with != known.name)
        {
            came_with = known.name;
            ++changed;
        }
    }
    return changed;
}

} // namespace hui::looks::launchbox
