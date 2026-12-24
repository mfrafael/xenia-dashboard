// ORION Media Center - The contract between the shell and one UI design.
// Copyright (C) 2026 BlackBearReloaded
// Copyright (C) 2026 mfrafael
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "looks/engine.hpp"
#include "audio/cues.hpp"
#include "looks/languages.hpp"
#include "looks/setup.hpp"
#include "core/input.hpp"
#include "core/settings.hpp"
#include "gfx/draw_list.hpp"
#include "library/library.hpp"
#include "ui/feedback.hpp"
#include "ui/fonts.hpp"

#include <utility>
#include <string>
#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>
#include <vector>

namespace hui::looks
{
struct HelpPanel; // looks/help.hpp
} // namespace hui::looks

namespace hui::app
{

// What a design asks the platform to do this frame besides drawing: sounds
// and controller rumble. The shell plays the cues with the design's sound set.
// It lives in the kit (ui/feedback.hpp) so components can ask for both too.
using Feedback = ui::Feedback;

// Live numbers about the app itself, for designs that show real data.
struct Telemetry
{
    static constexpr std::size_t kHistory = 240;
    std::array<float, kHistory> frame_ms{}; // ring buffer, newest at head - 1
    std::size_t head = 0;
    float fps = 0.0f;
    float average_ms = 0.0f;
    std::size_t draw_calls = 0;
    std::size_t instances = 0;
    int voices = 0;      // sounds playing now
    double uptime = 0.0; // seconds since the app opened

    void push(float ms)
    {
        frame_ms[head] = ms;
        head = (head + 1) % kHistory;
    }
    // age 0 is the newest frame.
    float sample(std::size_t age) const
    {
        return frame_ms[(head + kHistory - 1 - age % kHistory) % kHistory];
    }
};

// A design as Settings offers it: its name and the year it is from.
struct LookName
{
    std::string name;
    std::string year;
};

// What only the window can do for a look (desktop).
struct HostRequest
{
    enum Kind
    {
        none,
        add_game,    // ask for a PC game's file
        add_folder,  // ask for a folder of Xbox 360 games
        quit,        // close the dashboard
        toggle_pc,   // the setting changed: list the games again
        remove_game, // take the PC game `id` off the list
        pick_picture, // ask for a picture file for the title `id`
        launch,      // start the title `id`, `after` seconds from now
        update_app,  // look for a newer dashboard and install it
    };
    Kind kind = none;
    std::string id;
    float after = 0.0f;
    std::string file = {}; // launch: the disc chosen, of a game on several
};

// Long-lived services a design receives when it is created.
struct Context
{
    const ui::Fonts &fonts;
    // The titles installed on the console (library/library.hpp).
    const library::Library &library;
    const Telemetry &telemetry;
    // Live settings. A design that edits them sets settings_changed; the app
    // applies the change (volumes, button swap, ...) and saves it.
    Settings &settings;
    bool settings_changed = false;
    // A design that needs the app gone (to hand the console to another
    // title) sets this; the app closes itself cleanly on the next frame.
    bool exit_requested = false;
    HostRequest request = {};
    // Pictures a design found while running (title id, PNG path): the app
    // loads them as it loaded the scan's icons (see Shell::take_new_icons).
    std::vector<std::pair<std::string, std::string>> new_icons = {};
    // Titles whose icon a design is about to show (ids): games for an
    // emulator get their picture uploaded only then (library/icon.hpp).
    std::vector<std::string> wanted_icons = {};
    // The games in view this frame (places in library.titles): their pictures
    // are the last to be let go (library::release_icons).
    std::vector<int> shown_icons = {};
    // Titles a design shows large right now (ids): the app keeps sharp
    // copies of their pictures, and only theirs (library::load_sharp_icons).
    // The first of them, the one in focus, at most sharp_size.focus pixels a
    // side, the others sharp_size.others: a grid of small tiles needs less.
    std::vector<std::string> sharp_icons = {};
    library::SharpSize sharp_size = {};
    // The covers Search shows while it is up; they take the place of those
    // above, which it hides.
    std::vector<std::string> search_sharp = {};
    // Titles whose square picture a look shows now (Blades' card and list):
    // the app keeps their square textures, and only theirs
    // (library::ask_square_icons).
    std::vector<std::string> square_icons = {};
    // Titles whose square cover the player chose again (More, Blades): their
    // square textures are loaded again.
    std::vector<std::string> new_squares = {};
    // When no picture is square (LibraryPrefs::square_fallback): "blur",
    // "crop" or "stretch".
    std::string square_fallback = "blur";
    // The picture of a disc a design shows now (a file; empty for none): the
    // app keeps its texture in library.disc_texture (library::load_disc).
    std::string disc_wanted = {};
    // This app's version (param.json's contentVersion, "01.000.010"); empty
    // when unknown (a PC).
    std::string version = {};
    // A design that wants the emulators and their games found again (Settings,
    // Scan for emulators) sets this; the app scans between frames and bumps
    // library.generation.
    bool rescan_requested = false;
    // That scan runs now; the app says so.
    bool scanning = false;
    // A design that changed the player's own pictures (<state>/custom-art)
    // sets this; the app applies them between frames (library::apply_custom_art).
    bool custom_art_changed = false;
    // A design that changed the Metadata prefs (Settings, Metadata) and saved
    // them sets metadata_changed: the app reads what to fetch again;
    // metadata_refresh ("Update now") makes it fetch LaunchBox's database
    // anew and ask again for every title it had nothing for.
    bool metadata_changed = false;
    bool metadata_refresh = false;
    // "Fetch now" on SteamGridDB's page: its next run asks again for what it
    // did not find before.
    bool grid_refresh = false;
    // The same on Xenia Manager's page.
    bool xenia_refresh = false;
    // "Download all covers again": every source, over what it has.
    bool covers_again = false;
    // The systems whose tiles are square (Settings, Metadata; libretro
    // database names), as the app read them from the prefs.
    std::vector<std::string> square_systems = {};
    // The music of the focused title, a file to play over the playlist
    // (audio/title_music.hpp), or empty for none. A design sets it each frame.
    std::string title_music = {};
    // Picture files a design shows small now, the first needed first: the
    // app keeps their textures in library.thumbs, and only theirs
    // (library::ask_thumbs). Asked for anew every frame.
    std::vector<std::string> thumbs = {};
    // The boot video Settings shows small now: 1 + Settings::boot_intro, 0
    // for none. Asked for anew every frame; the app plays it
    // (looks/boot_preview.hpp), its picture in boot_preview_texture (it stays
    // a moment longer) and boot_preview_ended once it is over.
    int boot_preview = 0;
    std::uint32_t boot_preview_texture = 0;
    bool boot_preview_ended = false;
    // Titles the player renamed (id, name; empty: its own again): the app
    // applies them between frames and bumps library.generation.
    std::vector<std::pair<std::string, std::string>> new_names = {};
    // A game just added, by id: the look asks its name (looks/more.hpp).
    std::string ask_name = {};
    // A dashboard look moved a title to another channel or changed the
    // favourites, and wrote <state>/channels.txt or favourites.json
    // (looks/more.hpp): the app reads them between frames and bumps
    // library.generation.
    bool choices_changed = false;
    // The system the dashboard looks' Retro channel shows, by its libretro
    // database name; L2 and R2 change it (looks/systems.hpp). Empty or gone:
    // the first.
    std::string retro_system = {};
    // Where the player is in the dashboard looks, so that a swipe to another
    // look opens on the same channel and title (looks/content.hpp, refresh):
    // the channel's looks::Kind (-1 for none yet) and the focused title's ID
    // (an invented game's name).
    int place_kind = -1;
    // The designs there are, in the swipe's order, and which one is shown.
    // One sets look_wanted to have the shell change to that one.
    std::vector<LookName> looks = {};
    // A picture of each, in the same order, where the app has them.
    std::vector<std::uint32_t> look_pictures = {};
    int look = 0;
    int look_wanted = -1;
    // The languages Settings offers (looks/languages.hpp), English first, as
    // the app found them. One chosen there sets language_changed: the app
    // has the looks make their lists again in it.
    std::vector<looks::Language> languages = {};
    bool language_changed = false;
    // Set to open the help a click on the touchpad opens.
    bool help_wanted = false;
    // Settings' "Test notification".
    bool test_notice = false;
    looks::SetupState setup = {};
    // Pictures being fetched: whether any are, and how far LaunchBox's run is.
    bool covers_busy = false;
    int covers_done = 0;
    int covers_total = 0;
    std::string place_title = {};
    // A large picture a design wants behind it (a PNG path; empty for none).
    // The shell decodes it off the main thread and uploads it; backdrop_shown
    // says which picture backdrop_texture holds (it lags behind a change).
    std::string backdrop_path = {};
    std::string backdrop_shown = {};
    std::uint32_t backdrop_texture = 0;
    float backdrop_aspect = 16.0f / 9.0f;
    // Desktop: the emulator's own settings (looks/engine.hpp).
    looks::EngineLink engine = {};
};

// One frame of a design, back to front: the flat colour behind everything,
// the screen, and what opens over it.
struct Frame
{
    gfx::Color ground;
    gfx::DrawList scene;
    gfx::DrawList overlay; // dialogs and drawers

    void reset()
    {
        ground = {};
        scene.clear();
        overlay.clear();
    }
};

// One scripted input for the automated tour (host snapshots and the console
// validation run): wait, optionally save a picture, then send the input.
struct TourStep
{
    float wait = 0.5f;       // seconds before the step acts
    std::uint32_t press = 0; // action bits pressed for one frame
    Direction nav = Direction::none;
    const char *capture = nullptr; // picture name suffix, taken after the wait
    float stick_x = 0.0f;          // left stick held during the wait
    float stick_y = 0.0f;
    std::uint32_t hold = 0; // action bits held during the wait
    float trigger_l = 0.0f; // analog triggers held during the wait
    float trigger_r = 0.0f;
    float stick2_x = 0.0f; // right stick across, held during the wait
};

struct ConceptInfo
{
    const char *id;      // short, lowercase: file names and logs
    const char *name;    // shown in the switcher
    const char *tagline; // one line: what the design is for
    audio::SoundSet sounds = audio::SoundSet::shared;
    gfx::Color accent;                  // light bar and shell chrome
    ui::Face face = ui::Face::standard; // Context::fonts in it
};

// A complete, self-contained UI design. The shell owns the switch between
// them and the help; every other input reaches the active design.
class Concept
{
  public:
    virtual ~Concept() = default;
    virtual const ConceptInfo &info() const = 0;
    // The design became the active one: restart its entrance animation.
    virtual void enter()
    {
    }
    // Another design is about to become the active one: write down what
    // waits to be written (it gets no update() while it is not shown).
    virtual void leave()
    {
    }
    virtual void update(const InputFrame &input, float dt, Feedback &feedback) = 0;
    // Must not change state: the shell may draw a design more than once per
    // frame (transitions).
    virtual void draw(Frame &frame) const = 0;
    // The help a click on the touchpad opens, over what draw() drew, on a
    // panel of the design's own.
    virtual void draw_help(gfx::DrawList &list, const looks::HelpPanel &help) const = 0;
    // Inputs that show the design off; empty means "just look at it".
    virtual std::span<const TourStep> tour() const
    {
        return {};
    }
};

using ConceptFactory = std::unique_ptr<Concept> (*)(Context &context);

// The looks, in switcher order: Blades, NXE, Kinect, Metro
// (src/concepts/registry.cpp).
std::span<const ConceptFactory> concept_registry();

} // namespace hui::app
