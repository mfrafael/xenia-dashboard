// Dashboard - The library: ids, the player's names and pictures for its titles.
// Copyright (C) 2026 BlackBearReloaded
// Copyright (C) 2026 mfrafael
// SPDX-License-Identifier: GPL-3.0-or-later

#include "library/library.hpp"

#include "core/save_file.hpp"
#include "library/art_match.hpp"

#include <algorithm>
#include <cctype>
#include <cstring>
#include <map>
#include <sys/stat.h>
#include <unordered_map>

namespace hui::library
{

bool is_title_id(std::string_view text)
{
    if (text.size() != 9)
        return false;
    for (std::size_t i = 0; i < 4; ++i)
    {
        if (text[i] < 'A' || text[i] > 'Z')
            return false;
    }
    for (std::size_t i = 4; i < 9; ++i)
    {
        if (text[i] < '0' || text[i] > '9')
            return false;
    }
    return true;
}

bool is_item_id(std::string_view text)
{
    if (is_title_id(text))
        return true;
    // A computer's: an Xbox 360 title id, the 1.x list's, or a game added here.
    const auto digits = [](std::string_view part, std::string_view allowed)
    { return !part.empty() && part.find_first_not_of(allowed) == std::string_view::npos; };
    if ((text.size() == 8 && digits(text, "0123456789ABCDEF")) ||
        (text.size() == 20 && digits(text, "0123456789abcdef")) ||
        (text.size() <= 24 && text.substr(0, 2) == "pc" && digits(text.substr(2), "0123456789")))
        return true;
    if (text.size() != 16 || (text.substr(0, 4) != "rom-" && text.substr(0, 4) != "elf-"))
        return false;
    return std::all_of(text.begin() + 4, text.end(),
                       [](char c) { return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f'); });
}

int apply_names(Library &library, const std::vector<std::pair<std::string, std::string>> &names)
{
    int changed = 0;
    for (const auto &[id, name] : names)
    {
        for (Title &title : library.titles)
        {
            if (title.id != id)
                continue;
            if (title.own_name.empty())
                title.own_name = title.name;
            const std::string &wanted = name.empty() ? title.own_name : name;
            if (title.name != wanted)
            {
                title.name = wanted;
                ++changed;
            }
        }
    }
    return changed;
}

namespace
{

// The player's pictures in a folder, found for a title by its ID, its name,
// the name it came with, or its game's file; case and punctuation aside
// (art_key). The folder is read once.
class PictureFolder
{
  public:
    explicit PictureFolder(const std::string &folder)
    {
        for (const save::DirectoryEntry &entry : save::list_directory(folder))
        {
            const std::size_t dot = entry.name.rfind('.');
            if (entry.directory || dot == std::string::npos || dot == 0)
                continue;
            std::string extension = entry.name.substr(dot + 1);
            for (char &c : extension)
                c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
            if (extension != "png" && extension != "jpg" && extension != "jpeg")
                continue;
            const std::string stem = entry.name.substr(0, dot);
            const std::string path = folder + "/" + entry.name;
            exact_.emplace(stem, path);
            const std::string key = art_key(stem);
            if (!key.empty())
                folded_.emplace(key, path);
        }
    }

    std::string find(const Title &title) const
    {
        if (const auto found = exact_.find(title.id); found != exact_.end())
            return found->second;
        std::string picture = by_key(title.name);
        if (picture.empty())
            picture = by_key(title.own_name);
        if (picture.empty() && !title.rom.empty())
        {
            const std::size_t slash = title.rom.rfind('/');
            const std::string file = title.rom.substr(slash == std::string::npos ? 0 : slash + 1);
            picture = by_key(file.substr(0, file.rfind('.')));
        }
        return picture;
    }

  private:
    std::string by_key(const std::string &name) const
    {
        const auto found = folded_.find(art_key(name));
        return name.empty() || found == folded_.end() ? std::string() : found->second;
    }

    std::unordered_map<std::string, std::string> exact_;
    std::unordered_map<std::string, std::string> folded_;
};

} // namespace

std::vector<std::string> apply_custom_art(Library &library, const std::string &folder)
{
    return apply_custom_art(library, std::vector<std::string>{folder});
}

std::vector<std::string> apply_custom_art(Library &library, const std::vector<std::string> &folders)
{
    return apply_custom_art(library, [&folders](const Title &) { return folders; });
}

std::vector<std::string>
apply_custom_art(Library &library,
                 const std::function<std::vector<std::string>(const Title &)> &folders_of)
{
    std::map<std::string, PictureFolder> read;
    std::vector<std::string> changed;
    for (Title &title : library.titles)
    {
        std::string picture;
        for (const std::string &folder : folders_of(title))
        {
            auto pictures = read.find(folder);
            if (pictures == read.end())
                pictures = read.emplace(folder, PictureFolder(folder)).first;
            picture = pictures->second.find(title);
            if (!picture.empty())
                break;
        }
        if (!picture.empty() && title.icon != picture)
        {
            if (title.own_icon.empty())
                title.own_icon = title.icon.empty() ? std::string("-") : title.icon;
            title.icon = picture;
            changed.push_back(title.id);
        }
        else if (picture.empty() && !title.own_icon.empty())
        {
            // "-": it had no picture before the player's.
            title.icon = title.own_icon == "-" ? std::string() : title.own_icon;
            title.own_icon.clear();
            changed.push_back(title.id);
        }
    }
    return changed;
}

const char *platform_name(Platform platform)
{
    switch (platform)
    {
    case Platform::ps5:
        return "PS5";
    case Platform::ps4:
        return "PS4";
    case Platform::unknown:
        return "";
    }
    return "";
}

} // namespace hui::library
