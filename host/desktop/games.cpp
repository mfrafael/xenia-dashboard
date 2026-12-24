// Xenia Dashboard - The games the window shows, and why one did not start.
// Copyright (C) 2026 mfrafael
// SPDX-License-Identifier: GPL-3.0-or-later

#include "games.hpp"

#include "core/i18n.hpp"
#include "core/save_file.hpp"
#include "looks/launchbox.hpp"

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <functional>
#include <sstream>

namespace hui::desktop
{
namespace
{

// Shorter than this and ending in an error, a game did not really start.
constexpr float kPlayed = 15.0f;

std::uint64_t size_of(const std::string &path)
{
    std::error_code failed;
    if (!std::filesystem::is_regular_file(path, failed))
        return 0;
    const auto bytes = std::filesystem::file_size(path, failed);
    return failed ? 0 : bytes;
}

} // namespace

bool reduces_motion(const std::string &config)
{
    // The line `key=value` of an ini file, under `group`.
    const auto said = [&](const char *file, const std::string &group, const std::string &key)
    {
        std::ifstream in(config + "/" + file);
        std::string line;
        std::string under;
        while (std::getline(in, line))
        {
            std::erase_if(line, [](char c) { return c == ' ' || c == '\r'; });
            if (!line.empty() && line.front() == '[')
                under = line;
            else if (under == group && line.rfind(key + "=", 0) == 0)
                return line.substr(key.size() + 1);
        }
        return std::string();
    };
    const std::string speed = said("kdeglobals", "[KDE]", "AnimationDurationFactor");
    if (!speed.empty() && speed.find_first_not_of("0.") == std::string::npos)
        return true;
    for (const char *file : {"gtk-4.0/settings.ini", "gtk-3.0/settings.ini"})
    {
        const std::string on = said(file, "[Settings]", "gtk-enable-animations");
        if (on == "false" || on == "0")
            return true;
    }
    return false;
}

std::string plain_path(std::string path)
{
#ifdef _WIN32
    std::replace(path.begin(), path.end(), '\\', '/');
#endif
    return path;
}

bool read_games(const std::string &path, library::Library &titles)
{
    std::ifstream file(path);
    bool any = false;
    for (std::string line; std::getline(file, line);)
    {
        std::stringstream parts(line);
        library::Title title;
        std::string game, kind, disc;
        std::getline(parts, title.id, '\t');
        std::getline(parts, title.name, '\t');
        std::getline(parts, title.icon, '\t');
        std::getline(parts, game, '\t');
        std::getline(parts, kind, '\t');
        for (std::stringstream discs(parts.eof() ? "" : parts.str().substr(parts.tellg()));
             std::getline(discs, disc, '\x1f');)
            title.discs.push_back(
                {i18n::trf("Disc {0}", {std::to_string(title.discs.size() + 1)}), "",
                 plain_path(disc)});
        if (title.id.empty() || title.name.empty())
            continue;
        title.pc = kind == "native";
        title.source = library::Source::image;
        title.path = plain_path(game);
        title.icon = plain_path(title.icon);
        title.bytes = size_of(game);
        titles.titles.push_back(std::move(title));
        any = true;
    }
    return any;
}

namespace
{

// A file's name as a game's: words apart, as 1.x made it.
std::string readable(const std::string &stem)
{
    std::string out;
    char before = 0;
    for (char c : stem)
    {
        const bool upper = c >= 'A' && c <= 'Z';
        if (upper && before >= 'a' && before <= 'z')
            out += ' ';
        before = c;
        if (c == '_' || c == '.' || c == '-')
            c = ' ';
        if (c != ' ' || (!out.empty() && out.back() != ' '))
            out += c;
    }
    while (!out.empty() && out.back() == ' ')
        out.pop_back();
    return out.empty() ? stem : out;
}

} // namespace

library::Title pc_title(const std::string &file)
{
    const std::filesystem::path path(file);
    library::Title title;
    title.id = "pc" + std::to_string(std::hash<std::string>{}(file));
    title.name = readable(path.stem().string());
    title.pc = true;
    title.source = library::Source::image;
    title.path = file;
    title.bytes = size_of(file);
    for (const char *extension : {".png", ".jpg", ".jpeg"})
    {
        std::filesystem::path cover = path;
        cover.replace_extension(extension);
        std::error_code failed;
        if (std::filesystem::is_regular_file(cover, failed))
        {
            title.icon = cover.string();
            break;
        }
    }
    return title;
}

bool load_titles(const std::string &list, const std::string &data, library::Library &titles)
{
    titles.titles.clear();
    const bool listed = read_games(list, titles);
    std::ifstream added(data + "/pc-games.txt");
    for (std::string line; std::getline(added, line);)
        if (!line.empty())
            titles.titles.push_back(pc_title(line));
    drop_removed(data, titles);
    return listed;
}

void forget_game(const std::string &data, const library::Title &title)
{
    if (title.id.rfind("pc", 0) != 0 || title.id != pc_title(title.path).id)
    {
        std::ofstream(data + "/pc-removed.txt", std::ios::app) << title.id << "\n";
        return;
    }
    std::string kept;
    {
        std::ifstream added(data + "/pc-games.txt");
        for (std::string line; std::getline(added, line);)
            if (!line.empty() && line != title.path)
                kept += line + "\n";
    }
    std::ofstream(data + "/pc-games.txt") << kept;
}

void drop_removed(const std::string &data, library::Library &titles)
{
    std::ifstream removed(data + "/pc-removed.txt");
    for (std::string id; std::getline(removed, id);)
        std::erase_if(titles.titles,
                      [&](const library::Title &one) { return one.pc && one.id == id; });
}

std::string use_picture(const std::string &state_dir, const std::string &id,
                        const std::string &file)
{
    const std::string folder = state_dir + "/custom-art";
    save::ensure_directory(state_dir);
    save::ensure_directory(folder);
    std::string why;
    if (!looks::launchbox::save_cover(file, folder + "/" + id + ".png", &why))
        return why;
    std::error_code failed;
    for (const char *old : {".jpg", ".jpeg"})
        std::filesystem::remove(folder + "/" + id + old, failed);
    return {};
}

std::string why_cannot_start(const library::Title &title)
{
    std::error_code failed;
    if (std::filesystem::exists(title.path, failed))
        return {};
    return i18n::trf("Could not start {0}: {1}",
                     {title.name, i18n::tr("its file was moved or deleted")});
}

std::string failure_notice(const std::string &name, int code, float seconds)
{
    if (code == 0 || seconds >= kPlayed)
        return {};
    return i18n::trf("Could not start {0}: {1}",
                     {name, i18n::trf("it closed with error {0}", {std::to_string(code)})});
}

void record_play(const std::string &data, const std::string &id, std::int64_t start,
                 std::int64_t end)
{
    if (end < start)
        return;
    std::ofstream(data + "/play-log.txt", std::ios::app)
        << start << ' ' << end << ' ' << id << '\n';
}

} // namespace hui::desktop
