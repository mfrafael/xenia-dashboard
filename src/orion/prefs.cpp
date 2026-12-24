// ORION Media Center - The library's preferences: folders, systems, names, pictures.
// Copyright (C) 2026 BlackBearReloaded
// Copyright (C) 2026 mfrafael
// SPDX-License-Identifier: GPL-3.0-or-later

#include "orion/prefs.hpp"

#include "core/save_file.hpp"
#include "library/json.hpp"
#include "library/library.hpp"

#include <algorithm>
#include <utility>

namespace hui::orion
{

namespace
{

constexpr std::size_t kMaxTitles = 4000; // hidden or named

// The on and off choices, as library.json names them.
struct Switch
{
    const char *key;
    bool LibraryPrefs::*value;
};
constexpr Switch kSwitches[] = {
    {"setup_done", &LibraryPrefs::setup_done},
    {"auto_art", &LibraryPrefs::auto_art},       {"art_discs", &LibraryPrefs::art_discs},
    {"art_carts", &LibraryPrefs::art_carts},     {"art_square", &LibraryPrefs::art_square},
    {"mame_names", &LibraryPrefs::mame_names},   {"grid_on", &LibraryPrefs::grid_on},
    {"grid_covers", &LibraryPrefs::grid_covers}, {"grid_square", &LibraryPrefs::grid_square},
    {"xenia_on", &LibraryPrefs::xenia_on},       {"xenia_names", &LibraryPrefs::xenia_names},
};

std::string file_of(const std::string &state_dir)
{
    return state_dir + "/library.json";
}

std::string list_text(const std::vector<std::string> &values)
{
    std::string text = "[";
    for (std::size_t i = 0; i < values.size(); ++i)
        text += (i == 0 ? "" : ", ") + json::quote(values[i]);
    return text + "]";
}

std::string pairs_text(const std::vector<std::pair<std::string, std::string>> &values)
{
    std::string text = "{";
    for (std::size_t i = 0; i < values.size(); ++i)
        text += std::string(i == 0 ? "\n" : ",\n") + "    " + json::quote(values[i].first) + ": " +
                json::quote(values[i].second);
    return text + (values.empty() ? "}" : "\n  }");
}

} // namespace

std::string LibraryPrefs::title_name(const std::string &id) const
{
    for (const auto &[title, name] : title_names)
    {
        if (title == id)
            return name;
    }
    return "";
}

void LibraryPrefs::set_title_name(const std::string &id, const std::string &name)
{
    std::erase_if(title_names, [&](const auto &entry) { return entry.first == id; });
    if (!name.empty() && name.size() <= kMaxTitleName && library::is_item_id(id) &&
        title_names.size() < kMaxTitles)
        title_names.emplace_back(id, name);
}

bool LibraryPrefs::square_system(const std::string &system) const
{
    return std::find(square_systems.begin(), square_systems.end(), system) != square_systems.end();
}

void LibraryPrefs::set_square_system(const std::string &system, bool square)
{
    std::erase(square_systems, system);
    if (square && system.size() <= 96 && square_systems.size() < 256)
        square_systems.push_back(system);
}

bool LibraryPrefs::title_hidden(const std::string &id) const
{
    return std::find(hidden_titles.begin(), hidden_titles.end(), id) != hidden_titles.end();
}

bool LibraryPrefs::set_title_hidden(const std::string &id, bool hidden)
{
    if (!library::is_item_id(id))
        return false;
    std::erase(hidden_titles, id);
    if (!hidden)
        return true;
    if (hidden_titles.size() >= kMaxTitles)
        return false;
    hidden_titles.push_back(id);
    return true;
}

std::string art_folder(const std::string &state_dir)
{
    return state_dir + "/art";
}

LibraryPrefs load_prefs(const std::string &state_dir)
{
    LibraryPrefs prefs;
    std::string text;
    json::Value root;
    if (state_dir.empty() || !save::read_file(file_of(state_dir), &text, 1u << 20) ||
        !json::parse(text, &root) || !root.is_object())
        return prefs;

    for (const Switch &one : kSwitches)
        prefs.*one.value = root[one.key].bool_or(prefs.*one.value);
    for (const json::Value &value : root["hidden_titles"].elements())
        prefs.set_title_hidden(value.string_or(""), true);
    for (const auto &member : root["title_names"].members())
        prefs.set_title_name(member.first, member.second.string_or(""));
    if (const std::string fallback = root["square_fallback"].string_or("");
        fallback == "blur" || fallback == "crop" || fallback == "stretch")
        prefs.square_fallback = fallback;
    for (const json::Value &value : root["square_systems"].elements())
        prefs.set_square_system(value.string_or(""), true);
    if (root["source_order"].elements().size() > 0)
    {
        prefs.source_order.clear();
        for (const json::Value &value : root["source_order"].elements())
        {
            const std::string id = value.string_or("");
            if (!id.empty() && id.size() <= 32 && prefs.source_order.size() < 16 &&
                std::find(prefs.source_order.begin(), prefs.source_order.end(), id) ==
                    prefs.source_order.end())
                prefs.source_order.push_back(id);
        }
        if (prefs.source_order.empty())
            prefs.source_order = {"launchbox"};
    }
    return prefs;
}

bool save_prefs(const std::string &state_dir, const LibraryPrefs &prefs)
{
    if (state_dir.empty() || !save::ensure_directory(state_dir))
        return false;
    std::string text = "{\n";
    for (const Switch &one : kSwitches)
        text += "  " + json::quote(one.key) + ": " + (prefs.*one.value ? "true" : "false") + ",\n";
    text += "  \"square_fallback\": " + json::quote(prefs.square_fallback) + ",\n";
    text += "  \"square_systems\": " + list_text(prefs.square_systems) + ",\n";
    text += "  \"source_order\": " + list_text(prefs.source_order) + ",\n";
    text += "  \"hidden_titles\": " + list_text(prefs.hidden_titles) + ",\n";
    text += "  \"title_names\": " + pairs_text(prefs.title_names) + "\n}\n";
    return save::write_atomic(file_of(state_dir), text).empty();
}

} // namespace hui::orion
