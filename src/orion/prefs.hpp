// ORION Media Center - The library's preferences: folders, systems, names, pictures.
// Copyright (C) 2026 BlackBearReloaded
// Copyright (C) 2026 mfrafael
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include <string>
#include <utility>
#include <vector>

namespace hui::orion
{

// The longest name a title can be given, in bytes.
inline constexpr std::size_t kMaxTitleName = 64;

// What the library remembers between launches, kept in
// <state_dir>/library.json. Unknown keys are ignored and a value out of range
// is left at its default, so the file can be edited by hand.
struct LibraryPrefs
{
    bool setup_done = false; // the install wizard was seen
    // New games get box art from the internet on start.
    bool auto_art = true;
    // The dashboard looks' Metadata (looks/settings_screen.hpp). auto_art is
    // "Use LaunchBox"; these say which of its other pictures are fetched
    // beside the covers (off until the player asks: they are downloads), and
    // whether MAME's set names give way to their games' names.
    bool art_discs = false;
    bool art_carts = false;
    bool art_square = false;
    bool mame_names = true;
    // The systems whose tiles are square, by libretro database name ("" for
    // the console's own titles); every other system is portrait.
    std::vector<std::string> square_systems;
    bool square_system(const std::string &system) const;
    void set_square_system(const std::string &system, bool square);
    // Where pictures come from, first first (looks/metadata_sources.hpp ids).
    std::vector<std::string> source_order = {"launchbox"};
    // SteamGridDB, the second source: off until the player brings a key and
    // turns it on; then the covers others lacked, and Square pictures only
    // when asked (they are downloads).
    bool grid_on = false;
    bool grid_covers = true;
    bool grid_square = false;
    // Xenia Manager's catalogue (looks/xenia_manager.hpp): its box art when
    // turned on; its names for Xbox 360 games unless turned off.
    bool xenia_on = false;
    bool xenia_names = true;
    // Blades' card and list when no picture is square: "blur" (the cover
    // whole on its blur), "crop" (its middle) or "stretch".
    std::string square_fallback = "blur";

    // Titles (and games for an emulator) the player hid, by item id
    // (library::is_item_id).
    std::vector<std::string> hidden_titles;
    bool title_hidden(const std::string &id) const;
    // False for an id that is not an item id, or when too many are hidden.
    bool set_title_hidden(const std::string &id, bool hidden);
    // The player's own names for titles, by item id (Options, Rename).
    std::vector<std::pair<std::string, std::string>> title_names;
    std::string title_name(const std::string &id) const;
    // An empty name gives the title its own back.
    void set_title_name(const std::string &id, const std::string &name);
};

// The folder box art goes in.
std::string art_folder(const std::string &state_dir);

LibraryPrefs load_prefs(const std::string &state_dir);
// Atomic; false when state_dir is empty or unwritable.
bool save_prefs(const std::string &state_dir, const LibraryPrefs &prefs);

} // namespace hui::orion
