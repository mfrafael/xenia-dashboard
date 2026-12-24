// ORION Media Center - The console's own library: what ShadowMountPlus can mount.
// Copyright (C) 2026 BlackBearReloaded
// Copyright (C) 2026 mfrafael
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include <cstdint>
#include <functional>
#include <span>
#include <map>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace hui::library
{

// Which home-screen area the title declares (param.json applicationCategoryType,
// or the PS4 param.sfo CATEGORY).
enum class Category : std::uint8_t
{
    game,
    media,
    app, // anything else a title may declare
};

enum class Platform : std::uint8_t
{
    ps5,     // PPSA..., and anything with a param.json
    ps4,     // CUSA... with a param.sfo
    unknown, // an image whose ID prefix says nothing
};

// How the title reaches the console: an unpacked folder or a disk image that
// ShadowMountPlus mounts on demand.
enum class Source : std::uint8_t
{
    folder,
    image,
    installed, // registered with the system, nowhere Xiboca looks (see merge_registered)
    payload,   // an ELF for the console's ELF loader, from a payloads folder (scan_payloads)
};

// One disc of a game on several (Title::discs).
struct GameDisc
{
    std::string label; // "Disc 1", "Disc 2 (Soviet)"
    std::string rom;   // Title::rom and path, this disc's
    std::string path;
    std::string remote = {}; // Title::remote, this disc's
    std::uint64_t remote_bytes = 0;
};

// How large the sharp copies of the pictures shown now are, in pixels a side:
// the one in focus and the others (icon.hpp, ask_sharp_icons).
struct SharpSize
{
    int focus = 1024;
    int others = 1024;
};

struct Title
{
    std::string id;       // "PPSA01234"
    std::string name;     // as the home screen shows it, or as the player renamed it
    std::string own_name; // the name it came with, once renamed (apply_names); else empty
    std::string version;  // "01.000.010"; empty when unknown
    std::string year;     // when it came out and who made it, as the cover fetcher
    std::string maker;    // keeps them (looks::launchbox::apply_known)
    std::string released; // the whole date, "2004-03-02"; only "2004" when no more is known
    Category category = Category::game;
    Platform platform = Platform::unknown;
    Source source = Source::folder;
    // Homebrew is what declares no DRM ("applicationDrmType": "free");
    // retail titles say "standard" or "upgradable", and images are dumps.
    bool homebrew = false;
    std::string path; // the folder or image file it was found at
    std::string icon; // a PNG to show for it; empty when there is none
    // The picture it came with while one of the player's shows instead
    // (apply_custom_art); else empty.
    std::string own_icon;
    // When the folder or image last changed (seconds since 1970): the best
    // "recently added" the file system offers. 0 when unknown.
    std::int64_t added = 0;
    // How much room it takes (bytes) and when it was last played (seconds
    // since 1970), as the system and the app's play log know them
    // (looks/order.hpp, apply_system_facts); 0 when unknown.
    std::uint64_t bytes = 0;
    std::int64_t last_played = 0;
    // How long it was played in all (seconds), from the same records.
    std::int64_t played_seconds = 0;
    // The icon's texture, once something has uploaded it (0 until then), and
    // its size: box art is seldom square.
    std::uint32_t texture = 0;
    int icon_width = 0;
    int icon_height = 0;
    // When a look last had it in view (note_shown; 0 for never), and the file
    // its icon could not be read from, which is not tried again.
    std::uint64_t seen = 0;
    std::string unread_icon;
    // Its soft copy (blurred_thumbnail), uploaded and released with it: what
    // shows around the picture when it does not fill its frame.
    std::uint32_t blur_texture = 0;
    // The colour along the icon's left edge (edge_colour, 0xRRGGBB), known
    // once the icon was decoded: what a case's spine is printed in.
    std::uint32_t edge_colour = 0;
    bool edge_known = false;
    bool pc = false; // desktop: a game that runs without Xenia
    bool update_pending = false; // desktop: a title update it does not have yet
    // The same picture kept sharp (up to sharp_size) while a design shows it
    // large, then released (load_sharp_icons). sharp_width < 0: it could not
    // be read; not tried again.
    std::uint32_t sharp_texture = 0;
    // Its square picture from the sources (looks::attach_square_pictures),
    // for Blades' card and list; empty for none, or when the player chose
    // one. Its texture is kept only while a look shows it
    // (ask_square_icons). square_width < 0: it could not be read.
    std::string square_icon;
    std::uint32_t square_texture = 0;
    int square_width = 0;
    int square_height = 0;
    int sharp_width = 0;
    int sharp_height = 0;
    int sharp_size = 0; // the most pixels a side sharp_texture was read at
    // A game for an emulator: the system it is for
    // ("Nintendo - Game Boy Advance"), the file as the emulator sees it, and
    // the app that plays it. Empty for the console's own titles.
    std::string system;
    std::string rom;
    std::string launcher;
    // A game on several discs is one title, its first disc's, and these are
    // all of them, in order. Empty for a game on one.
    std::vector<GameDisc> discs;
    // GameTDB's ID for it, where its emulator keeps one ("ALZE01"): its box
    // art is fetched by it (orion/art_fetcher.hpp).
    std::string serial;
    // A game kept on a network drive (orion/shares.hpp) or a server (RomM):
    // where its file comes from, copied to `path` the first time it is
    // played. Empty for a file on the console.
    std::string remote;
    // Its size there: what is shown until the file is on the console.
    std::uint64_t remote_bytes = 0;
    // Its cover on the server, for the box art downloader to try first when
    // no emulator has art for it. Empty for a file on the console.
    std::string remote_cover;
    bool is_rom() const
    {
        return !system.empty();
    }
};

// What the designs receive: the titles found at start-up.
struct Library
{
    std::vector<Title> titles;
    // True once a scan ran (an empty list then means "nothing installed").
    bool scanned = false;
    // Where Xiboca keeps what the player chooses (favourites, ...); empty
    // keeps nothing. /data/xiboca on the console, so it survives a reinstall.
    std::string state_dir;
    // Xiboca's own folder as the launch helper sees it ("/data/homebrew/PPSA99062"):
    // where its play log and backdrops go. Xiboca is not in titles itself.
    std::string self_path;
    // Xiboca's own title ID: never listed (merge_registered skips it).
    std::string self_id;
    // Xiboca shows its first-run setup until it is finished (orion/setup_panel.hpp).
    // The app sets this; tests and the PC tour leave it off unless asked.
    bool offer_setup = false;
    // Grows each time the library is scanned again while Xiboca runs: a design
    // that keeps indices into titles rebuilds when it changes.
    int generation = 0;
    // The picture of the disc of the game being started (app::Context's
    // disc_wanted), for the launch scene: its file and its texture, 0 while
    // there is none. The app loads it (library::load_disc).
    std::string disc_file;
    std::uint32_t disc_texture = 0;
    int disc_width = 0; // its size, for a cartridge front cropped to its label
    int disc_height = 0;
    // Small copies of picture files a design shows now (app::Context's
    // thumbs: the covers to choose from), by path. The app keeps them
    // (library::ask_thumbs); texture 0 while one is read, width < 0 when it
    // could not be.
    struct Thumb
    {
        std::uint32_t texture = 0;
        int width = 0;
        int height = 0;
    };
    std::map<std::string, Thumb> thumbs;
    std::uint64_t seen_clock = 0; // the last note_shown (Title::seen)
    // Titles the player showed in another channel of the dashboard looks:
    // (looks/more.hpp).
    // The player's favourite titles, by ID, from <state_dir>/favourites.json
    // (looks/more.hpp): the dashboard looks' Favorites channel.
    std::vector<std::string> favourites;
    // Titles the player hid, by ID, from Xiboca's prefs.json (hidden_titles,
    // looks/more.hpp): the dashboard looks show them only in Hidden.
    std::vector<std::string> hidden;
    // The emulated systems the player turned off (Settings, Emulators): the
    // looks show none of their games.
    std::vector<std::string> hidden_systems;
};

// The player's names for titles (id, name); an empty name gives a title the
// name it came with back. Returns how many titles changed.
int apply_names(Library &library, const std::vector<std::pair<std::string, std::string>> &names);
// The player's own pictures, in <folder> (/data/xiboca/custom-art): a PNG or
// JPEG named after a title's ID, its name, or a game's file shows instead of
// the title's picture; names match as box art does (art_key), so case and
// punctuation do not matter. A title whose file is gone gets its own picture
// back. Returns the IDs whose picture changed (their textures are stale).
std::vector<std::string> apply_custom_art(Library &library, const std::string &folder);
// The same with several folders, the first that has a picture for a title
// winning: the player's own, then downloaded ones (the looks' LaunchBox
// covers in <state>/launchbox-art).
std::vector<std::string> apply_custom_art(Library &library,
                                          const std::vector<std::string> &folders);
// The same with folders of each title's own (a Square system's titles look
// in the Square pictures first); a folder is read once however many titles
// name it.
std::vector<std::string>
apply_custom_art(Library &library,
                 const std::function<std::vector<std::string>(const Title &)> &folders_of);
// "PPSA01234" style: four capital letters and five digits.
bool is_title_id(std::string_view text);
// A title ID, an emulated game's ID ("rom-" and twelve hex digits) or an
// ELF program's ("elf-" and twelve): what favourites and placements may name.
bool is_item_id(std::string_view text);

const char *platform_name(Platform platform);

} // namespace hui::library
