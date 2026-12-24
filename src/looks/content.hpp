// Dashboard looks - What the looks show: the console's titles, in channels.
// Copyright (C) 2026 mfrafael
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Every look shows the same channels, so the looks can be compared on the
// same material: the console's own titles (Context::library), its games, the
// games of its emulators, its apps. A channel with nothing in it is left out.
// Settings' tiles open the Settings screen (looks/settings_screen.hpp).
//
// Pictures keep their shape. A channel's frames take the shape most of its
// pictures have (square for the console's titles, portrait for box art); a
// picture of another shape is shown whole inside its frame, never cropped.

#pragma once

#include "app/concept.hpp"
#include "gfx/draw_list.hpp"

#include <cstdint>
#include <string>
#include <vector>

namespace hui::looks
{

// What a tile stands for; each look picks its own pictogram for it.
enum class Role
{
    game,
    metadata, // Settings' tiles (looks/settings_screen.hpp)
    sound,
    system,
    dashboard,
    add_game, // the games' picture, on the row that adds one
    xenia, // the emulator's own settings (desktop)
};

// What a channel holds; the looks colour and word it by this.
enum class Kind
{
    favourites, // the player's favourite titles (looks/more.hpp, Square)
    games,      // the console's games, or the invented ones
    retro,      // games for its emulators
    apps,       // homebrew and media apps
    hidden,     // titles the player hid (More, Hide this title), last
    settings,
};

// A row that is not a title, and what a press on it asks for.
enum class EntryAction
{
    none,
    add_game, // choose a PC game's file
};

struct Entry
{
    EntryAction action = EntryAction::none;
    std::string title;
    Role role = Role::game;
    int title_at = -1;  // index in Library::titles, for the console's own
    std::string detail; // a line about a tile, for the looks that show one
    // For a title: its ID ("PPSA01234"), or for an emulated game, which has
    // none, its system ("PS1"); and a line of what is known about it
    // ("PlayStation 5 · 2020 · Team Asobi": the year and maker from
    // LaunchBox, looks/cover_fetcher.hpp). Empty for tiles.
    std::string code;
    std::string facts;
    std::string platform; // the first of them alone, "PlayStation 5"
};

// The role whose picture a tile takes: a row that asks something (Add game,
// PC games) takes the games' one.
inline Role art_role(const Entry &entry)
{
    return entry.action == EntryAction::none ? entry.role : Role::add_game;
}

struct Section
{
    std::string label;
    Kind kind = Kind::games;
    bool pictures = false; // its entries are pictures (games, apps) rather than tiles
    float aspect = 1.0f;   // the shape of its frames: width / height
    std::vector<Entry> entries;
    // Emulators: the systems it has games of, in order (by libretro
    // database name; "" for the console's titles moved there), and the one
    // shown, which names the channel (looks/systems.hpp).
    std::vector<std::string> systems;
    int system_at = 0;
};

// What a picture tile draws: the texture (0 while it is not loaded), the part
// of it to show and its shape.
struct Art
{
    std::uint32_t texture = 0;
    gfx::Rect uv = gfx::kFullUv;
    float aspect = 1.0f;
    std::uint32_t blur = 0; // its soft copy (library::blurred_thumbnail); 0 for none
};

// The desktop: the tab that holds the PC games, where one more can be added.
bool adds_games(const app::Context &context, const Section &section);
// And the legends' button for it (L3), pressed on that tab: asks the window.
bool add_game_pressed(app::Context &context, const InputFrame &input, const Section &section,
                      app::Feedback &feedback);

std::vector<Section> sections(const app::Context &context);

// The player chose square tiles for the system the Emulators channel shows,
// or for PS5 or PS4 games in the Game Library (Settings, Metadata): the
// looks with tiles of a fixed portrait shape (Blades, Kinect) make that
// channel's square. Every other channel keeps the look's own shape.
bool square_tiles(const Section &section);

// The shape of a channel's covers, for a look whose tiles take it (Metro):
// square when the channel is shown Square, else the middle shape of its
// loaded covers (a system's boxes share one; a stray picture does not move
// it), else the channel's own (`aspect`) until one is loaded. Kept between
// a half and 1.6, so a strip of a picture cannot make a strip of a tile.
float cover_shape(const app::Context &context, const Section &section);

// What a title's cover shape is chosen by (Settings, Metadata, Cover shape
// by system): its system's shelf for an emulator game, "PS5" or "PS4" for a
// console game, "" for anything else.
std::string shape_system(const library::Title &title);
// Its name in that list: "PlayStation 5", or the system's (system_label).
std::string shape_label(const std::string &system);

// A system's maker and console, from its libretro name ("Sega - Dreamcast"):
// Blades shows the maker above and the console on the card, the other looks
// the two together ("Sega Dreamcast"; "Nintendo DS", not "Nintendo Nintendo
// DS"). Arcade sets are "Arcade"'s; "" is "Console" with no maker.
std::string system_maker(const std::string &system);
std::string system_console(const std::string &system);
std::string system_label(const std::string &system);

// Keeps a look's channels in step with the library: titles join after the
// look is built (the installed ones a few seconds after start-up), and
// Library::generation counts each change. When it moved, the channels are
// made again and the focus stays on the same channel (by kind) and place.
// Returns true when they changed.
// With to_place (the look was just switched to), the focus goes to the
// player's place in the look before it (note_place), where this one has it.
bool refresh(const app::Context &context, int &generation, std::vector<Section> &all,
             std::vector<int> &index, int &active, bool to_place = false);
// Keeps the player's place (channel and focused title) in the context, for
// the next look; each look notes it every frame.
void note_place(app::Context &context, const std::vector<Section> &all,
                const std::vector<int> &index, int active);

// Its picture as of now: the console's pictures arrive after the design is
// built, so ask every frame.
Art art_of(const app::Context &context, const Entry &entry);

// The part of a frame its picture fills: the whole frame when the shapes
// match, else the picture whole and centred inside it.
gfx::Rect fit(const gfx::Rect &frame, float aspect);

// A picture in a frame of another shape, whole, over a soft enlarged copy of
// itself that fills the rest (cropped to the frame, smeared and darkened):
// a portrait box in a square tile keeps its own shape and leaves no empty
// ground. A picture of the frame's shape just fills it.
void draw_framed(gfx::DrawList &list, const Art &art, const gfx::Rect &frame);
// Only the ground: the frame filled with the picture's soft copy, blurred
// and darkened, for a look that draws the picture over it itself.
void draw_backing(gfx::DrawList &list, const Art &art, const gfx::Rect &frame);

// Emulator games get their pictures uploaded only when about to be seen
// (library/icon.hpp): asks for those of entries [first, last), each once.
// `round`: places past an end are those from the other (looks/endless.hpp);
// so for the two below.
void want_icons(app::Context &context, const Section &section, int first, int last,
                bool round = false);

// The titles of entries [first, last) are shown large: their pictures come
// from sharp copies (library::kSharpSize, 1024 px a side) while they are, and
// only theirs, as ORION's cases do. The others are drawn from the small copy
// every title keeps (library::kIconSize, 256 px), which a large tile on a
// 4K screen shows soft. A section of tiles asks for none. They are read from
// the focus outward, and one read ahead is sharp when the focus comes to it.
void want_sharp(app::Context &context, const Section &section, int first, int last, int focus,
                library::SharpSize size = {}, bool round = false);
// What a small square shows for a title (Blades' card and list), always
// square: its usual picture when that is square, else its square picture
// (Title::square_texture), else its usual picture as Context::square_fallback
// says: whole (blur), its middle (crop) or made square (stretch).
Art square_art_of(const app::Context &context, const Entry &entry);

// "UPDATE AVAILABLE" across the foot of the cover drawn at `at`, for a title
// with a title update it does not have yet; nothing for any other.
void draw_update_band(gfx::DrawList &list, const app::Context &context, const Entry &entry,
                      const gfx::Rect &at);
// The entries first..last whose square pictures are to be kept loaded
// (Context::square_icons): the ones that have one. Each call replaces what
// the one before asked for: everything on screen goes in one.
void want_square(app::Context &context, const Section &section, int first, int last,
                 bool round = false);

} // namespace hui::looks
