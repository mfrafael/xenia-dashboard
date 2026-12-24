// Dashboard looks - Where pictures and facts come from: the sources of Settings, Metadata.
// Copyright (C) 2026 mfrafael
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Each source is one entry of metadata_sources(): its name and its page's
// rows. The Settings screen lists them in the player's order
// (LibraryPrefs::source_order) and opens a source's page from there, so a
// new source is one more entry here and nothing else in
// the screen.

#pragma once

#include "app/concept.hpp"
#include "library/library.hpp"
#include "orion/prefs.hpp"
#include "ui/form.hpp"

#include <string>
#include <string_view>
#include <vector>

namespace hui::looks
{

struct MetadataSource
{
    const char *id;   // "launchbox", as LibraryPrefs::source_order names it
    const char *name; // "LaunchBox"
    // Where its pictures are kept in the state folder ("launchbox-art"), the
    // Square ones in its "square" folder.
    const char *art;
    // Its page's rows, as the prefs are (the context for what the app knows:
    // the library's folder, the key page's address). Built on open and after
    // a change, never while drawing.
    void (*rows)(ui::Form &form, const orion::LibraryPrefs &prefs, const app::Context &context);
    // A row changed or was pressed: into the prefs (or the context, for an
    // action such as "Update now").
    void (*act)(const ui::Form &form, int id, orion::LibraryPrefs &prefs, app::Context &context);
};

inline constexpr const char *kXeniaManager = "xenia-manager";

const std::vector<MetadataSource> &metadata_sources();

// SteamGridDB's key row: on a computer the screen types it (the console has
// a page for a phone, or keys.txt).
inline constexpr int kGridKeyRow = 2;

// The sources in the player's order: those source_order names first, then
// any it does not (a source new since the prefs were written).
std::vector<const MetadataSource *> ordered_sources(const orion::LibraryPrefs &prefs);

// The folders a title's picture is looked for in, the first that has one
// winning: the player's own, then each source's in the player's order, its
// Square pictures first for a system shown square. A console game (not
// `rom`) shown square stops at the Square pictures: its own icon is square.
std::vector<std::string> art_folders(const std::string &state_dir, const orion::LibraryPrefs &prefs,
                                     bool square, bool rom);

// Whether a folder `folders` puts before `own` has a picture of this title
// already: then `own`'s source is not asked for it.
bool picture_above(const std::vector<std::string> &folders, const std::string &own,
                   const std::string &id);

// Each title's square picture (Title::square_icon), for Blades' card and
// list: the first in the sources' Square folders, in the player's order,
// whatever picture shows large; else the installed game's own icon (kept in
// Title::own_icon by apply_custom_art, which has to have run); else none.
void attach_square_pictures(library::Library &library, const orion::LibraryPrefs &prefs);

// Moves a source `by` places (-1: up, first wins) and writes the whole order
// to source_order. False at either end, with nothing changed.
bool move_source(orion::LibraryPrefs &prefs, std::string_view id, int by);

// The pictures and names found on a copy of the library (`read`, the same
// titles in the same order), on the library itself. True when a name changed:
// the lists are made again for that, and not for a picture alone.
bool take_pictures(library::Library &library, library::Library &&read);

} // namespace hui::looks
