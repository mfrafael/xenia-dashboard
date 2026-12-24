// Dashboard - The names of game systems.
// Copyright (C) 2026 BlackBearReloaded
// Copyright (C) 2026 mfrafael
// SPDX-License-Identifier: GPL-3.0-or-later

#include "library/system_names.hpp"

namespace hui::library
{
namespace
{

struct ShortName
{
    const char *database;
    const char *name;
};
constexpr ShortName kShortNames[] = {
    {"Nintendo - Game Boy Advance", "GBA"},
    {"Nintendo - Game Boy Color", "GBC"},
    {"Nintendo - Game Boy", "Game Boy"},
    {"Nintendo - Nintendo DS", "DS"},
    {"Nintendo - Nintendo 3DS", "3DS"},
    {"Nintendo - Nintendo 64", "N64"},
    {"Nintendo - Nintendo Entertainment System", "NES"},
    {"Nintendo - Family Computer Disk System", "FDS"},
    {"Nintendo - Super Nintendo Entertainment System", "SNES"},
    {"Nintendo - GameCube", "NGC"},
    {"Nintendo - Wii", "Wii"},
    {"Nintendo - Wii U", "Wii U"},
    {"Nintendo - Switch", "Switch"},
    {"Nintendo - Virtual Boy", "Virtual Boy"},
    {"Nintendo - Pokemon Mini", "Pokemon Mini"},
    {"Sony - PlayStation", "PS1"},
    {"Sony - PlayStation 2", "PS2"},
    {"Sony - PlayStation Portable", "PSP"},
    {"Sony - PlayStation 3", "PS3"},
    {"Sony - PlayStation Vita", "PS Vita"},
    {"Microsoft - Xbox", "Xbox"},
    {"Microsoft - Xbox 360", "Xbox 360"},
    {"Sega - Mega Drive - Genesis", "Genesis"},
    {"Sega - Master System - Mark III", "Master System"},
    {"Sega - Mega-CD - Sega CD", "Sega CD"},
    {"Sega - Dreamcast", "Dreamcast"},
    {"Sega - Game Gear", "Game Gear"},
    {"Sega - Saturn", "Saturn"},
    {"Sega - 32X", "32X"},
    {"Sega - Naomi", "Naomi"},
    {"Sega - SG-1000", "SG-1000"},
    {"NEC - PC Engine - TurboGrafx 16", "PC Engine"},
    {"NEC - PC Engine SuperGrafx", "SuperGrafx"},
    {"NEC - PC-FX", "PC-FX"},
    {"SNK - Neo Geo Pocket Color", "NGPC"},
    {"SNK - Neo Geo Pocket", "NGP"},
    {"SNK - Neo Geo CD", "Neo Geo CD"},
    {"FBNeo - Arcade Games", "Arcade"},
    {"The 3DO Company - 3DO", "3DO"},
    {"Bandai - WonderSwan Color", "WonderSwan C"},
    {"Bandai - WonderSwan", "WonderSwan"},
    {"Commodore - 64", "C64"},
    {"Commodore - Amiga", "Amiga"},
    {"Atari - 2600", "Atari 2600"},
    {"Atari - 5200", "Atari 5200"},
    {"Atari - 7800", "Atari 7800"},
    {"Atari - Jaguar", "Jaguar"},
    {"Atari - Lynx", "Lynx"},
    {"MAME", "MAME"},
    {"Sega - Naomi 2", "Naomi 2"},
    {"Atomiswave", "Atomiswave"},
    {"DOS", "DOS"},
    {"ScummVM", "ScummVM"},
    {"NEC - PC Engine CD - TurboGrafx-CD", "PC Engine CD"},
    {"Sega - PICO", "Pico"},
};

} // namespace

std::string short_system_name(std::string_view database)
{
    for (const ShortName &entry : kShortNames)
    {
        if (database == entry.database)
            return entry.name;
    }
    const std::size_t dash = database.find(" - ");
    return std::string(dash == std::string_view::npos ? database : database.substr(dash + 3));
}

const std::string &shelf_of(const std::string &system)
{
    static const std::string color = "Nintendo - Game Boy Color";
    return system == "Nintendo - Game Boy" ? color : system;
}

std::string shelf_system(std::string_view system)
{
    if (system == "Nintendo - Game Boy")
        return "Nintendo - Game Boy Color";
    return std::string(system);
}

} // namespace hui::library
