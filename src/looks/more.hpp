// Dashboard looks - A title's More menu (Options), its favourite (Square) and its channel.
// Copyright (C) 2026 mfrafael
// SPDX-License-Identifier: GPL-3.0-or-later
//
// As in ORION's library, in every look: Options on a title opens More over
// the look, and Square adds it to the player's favourites or takes it out
// (More has that too). Favourites are kept in <state_dir>/favourites.json,
// as ORION keeps them (library/favourites.hpp), and the looks show them in a
// Favorites channel, first, while there are any; a favourite stays in its
// own channel as well.
//
// More offers, as ORION's does: Launch; Details (orion/title_details.hpp);
// Open case, the launch scene's case opened and nothing started; the
// favourite; Play with, for a game more than one emulator or core plays;
// Hide this title, which takes it out of every channel into Hidden, last,
// where Show this title puts it back; Rename, on the on-screen keyboard
// (empty gives it its own name back). Hidden titles and names are
// ORION's own prefs.json (orion/prefs.hpp), so ORION's library agrees.
//
// Then where it is shown: Move to Game Library, Emulators or Apps, the
// channels it is not in. That choice is kept in <state_dir>/channels.txt
// ("<ID>\t<games|retro|apps>" a line); a title moved back to the channel it
// would be in anyway leaves the file.

#pragma once

#include "app/concept.hpp"
#include "core/input.hpp"
#include "gfx/draw_list.hpp"
#include "looks/cover_grid.hpp"
#include "looks/content.hpp"
#include "orion/title_details.hpp"
#include "looks/typing.hpp"

#include <functional>
#include <string>
#include <utility>
#include <vector>

namespace hui::library
{
struct Library;
struct Title;
} // namespace hui::library

namespace hui::looks
{

// Reads <state_dir>/channels.txt, favourites.json and prefs.json's hidden
// titles into Library::channels, ::favourites and ::hidden (none when absent).
void load_choices(library::Library &library);
bool is_favourite(const library::Library &library, const std::string &id);
bool is_hidden(const library::Library &library, const std::string &id);
// Writes prefs.json with a title hidden or shown again.
std::string set_hidden(const library::Library &library, const std::string &id, bool on);
// Writes favourites.json with a title added or taken out (as move_to does).
std::string set_favourite(const library::Library &library, const std::string &id, bool on);

// The entry focused in a look that keeps a place in each of its channels;
// none when the open channel is empty.
const Entry *focused_entry(const std::vector<Section> &all, const std::vector<int> &index,
                           int active);

// The input a look acts on this frame: nothing while More took it; else
// L2 and R2 as a step to the next and previous channel, along next (the
// direction that goes on to the next channel in that look). With
// Direction::none the look reads L2 and R2 itself.
InputFrame look_input(bool taken, const InputFrame &raw, Direction next);

class Launcher;


// More as a look that draws its own gets it (MoreMenu::set_panel): the
// title it is for and its rows.
struct MorePanel
{
    struct Row
    {
        std::string label;
        std::string hint;
        int tab = 0; // of MorePanel::tabs
    };
    std::string heading; // "More", "Play with", "Choose a disc"
    std::string name;
    const Entry *entry = nullptr;
    std::vector<Row> rows;
    int choice = 0;
    // The tabs More is split in (none: one list), the one open, and the slide
    // to it: where from, how far (0..1) and where between them it is now.
    std::vector<std::string> tabs;
    int tab = 0;
    int tab_from = 0;
    float tab_for = 1.0f;
    float tab_at = 0.0f;
    bool favourite = false; // Square works on it (More itself)
    float shown = 0.0f;     // 0..1, coming in or going
    // MoreMenu::set_page: the details, how far what is on the panel came in
    // once it was there, and the turn to their page (0 More, 1 the details).
    const orion::TitleDetails *details = nullptr;
    float behind = 0.0f;
    float front = 0.0f;
};

// A cover the player chose, kept as the title's own (the large one, or the
// secondary one of Blades' card and list); empty when written, else why.
std::string keep_cover(const std::string &state_dir, const std::string &id,
                       const std::string &bytes, bool square);

// The panel with only the open tab's rows, for a look that shows one at a time.
MorePanel tab_page(const MorePanel &panel);

// How many presses of Down (Up below zero) from the details' focus to a row.
int steps_to(const orion::TitleDetails &details, int row);

class MoreMenu
{
  public:
    MoreMenu();
    // A cover's source calls the game something else: which name to keep.
    void offer_name(app::Context &context, const std::string &official, app::Feedback &feedback);

    // Blades: Choose main cover (the large picture) and Choose secondary
    // cover (its card and list) in place of Choose picture.
    void set_square_choice(bool on)
    {
        square_choice_ = on;
    }

    // A look's own More in place of the panel the looks share: drawn by
    // draw, and this many seconds coming in.
    void set_panel(std::function<void(gfx::DrawList &, const MorePanel &)> draw, float seconds)
    {
        panel_ = std::move(draw);
        fade_for_ = seconds;
    }

    // And its own details page, in the same time.
    using DetailsPanel =
        std::function<void(gfx::DrawList &, const orion::TitleDetails &, float shown)>;
    void set_details_panel(DetailsPanel draw)
    {
        details_panel_ = std::move(draw);
    }

    // With set_panel: the same drawing shows the details as a page of their
    // own (MorePanel.front says how far the page turned). Only their row
    // opens them, and Circle comes back to More.
    void set_page()
    {
        page_ = true;
    }
    // With set_panel: the rows are tiles, this many to a column, filled
    // column by column; Left and Right walk the columns. 0: a list.
    void set_columns(int high)
    {
        high_ = high;
    }
    // 0..1, the menu coming in or going.
    float shown() const
    {
        return shown_;
    }

    // Options on a title opens More; Square adds it to the favourites or
    // takes it out, menu or not. While More, or what it opened (the
    // details, the keyboard, the open case), is up it takes the input and
    // this returns true: up and down choose, Cross does it, Circle goes
    // back, Options closes. Launch and Open case go through launcher, which
    // has it ask for the disc of a game on several.
    bool update(app::Context &context, const InputFrame &input, const Entry *focused, float dt,
                app::Feedback &feedback, Launcher &launcher);
    // Over everything the look drew, under the launch scene.
    void draw(gfx::DrawList &list, const app::Context &context) const;

    bool is_open() const
    {
        return mode_ != Mode::closed;
    }

  private:
    enum class Mode
    {
        closed,
        list,     // More
        discs,    // which disc of a game on several to start
        update_ask, // install the waiting update before starting?
        name_ask,   // the name a cover's source has, or the one there
        updating,   // installing it, then starting
        typing,   // Rename, on the keyboard
        details,  // the title's page
        pictures, // Choose picture: every source's covers
        looking,  // Open case: the launch scene's case, open
    };
    enum class Do
    {
        launch,
        details,
        open_case,
        favourite,
        hide,
        rename,
        picture,
        square_picture,
        file_picture, // a computer: a picture chosen in the file window
        remove, // desktop: a PC game off the list
        engine,  // desktop: the emulator's settings for this game
        patches, // and its patches
        content, // its DLC and title updates
        achievements, // each player's
        about,        // who made it, what it is, what Xenia holds of it
        update,       // the title update waiting for it
        runner,  // a PC game's Proton or Wine
        optimized, // and the settings the community suggests
        disc,
        update_first, // update_ask: yes
        play_as_is,   // and no
        name_keep,    // name_ask: the name there
        name_take,    // and the source's
        stop, // give up waiting
    };
    struct Item
    {
        Do what = Do::launch;
        Kind kind = Kind::games; // move: where to
        int player = -1;         // disc: of Title::discs
    };
    void open_list(const app::Context &context);
    void ask_update(const app::Context &context);
    orion::TitleFacts facts_of(const app::Context &context) const;
    void open_details(const app::Context &context, app::Feedback &feedback);
    void move_page(float dt);
    int row_after(Direction way) const;
    static int tab_of(Do what);   // 0 Play, 1 Information, 2 Xenia
    void arrange_tabs();          // items_ by tab, and which tabs there are
    int tab_index(int row) const; // that row's place in tabs_
    float tab_at() const;         // between two tabs while they slide
    void move_to_row(int row);    // the choice, sliding to its tab
    void act(app::Context &context, const Item &item, app::Feedback &feedback, Launcher &launcher);
    void favourite(app::Context &context, int title_at, app::Feedback &feedback);
    // The title's name from now on, kept in the choices.
    void rename(app::Context &context, std::string name, app::Feedback &feedback);
    void take_picture(app::Context &context, app::Feedback &feedback);
    void automatic_picture(app::Context &context, app::Feedback &feedback);
    std::string label_of(const app::Context &context, const Item &item) const;
    std::string hint_of(const app::Context &context, const Item &item) const;
    void draw_list(gfx::DrawList &list, const app::Context &context, float a) const;
    void say(std::string note);

    std::function<void(gfx::DrawList &, const MorePanel &)> panel_;
    DetailsPanel details_panel_;
    float details_shown_ = 0.0f; // 0..1, with details_panel_
    float fade_for_ = 0.15f;
    bool page_ = false;      // set_page
    std::vector<int> tabs_;  // those of the list open (tab_of), if More's own
    int tab_from_ = 0;       // the slide's start, a place in tabs_
    float tab_start_ = 0.0f; // and where it was then
    float tab_for_ = 1.0f;   // 0..1
    int high_ = 0;           // set_columns
    float behind_ = 0.0f;    // 0..1, the details out from under More
    float front_ = 0.0f;     // 0 More in front, 1 the details
    Mode mode_ = Mode::closed;
    // Where Back from a screen More opened lands: the row that opened it.
    Do left_at_ = Do::launch;
    bool case_back_ = false;  // Back shut the case More opened
    bool naming_new_ = false; // the keyboard is up for a game just added
    void come_back(const app::Context &context, app::Feedback &feedback);
    Mode listed_ = Mode::closed; // the list shown, also while it goes
    int title_at_ = -1;
    std::string title_id_; // the title there as it opened
    Entry entry_;
    std::string official_;  // name_ask: the source's name
    int update_disc_ = -1;  // update_ask: the disc it was pressed with
    std::vector<Item> items_;
    int choice_ = 0;
    float shown_ = 0.0f; // 0..1, the menu fading in and out
    std::string note_;   // what was done, for a moment after
    float note_for_ = 0.0f;
    Typing typing_; // Rename
    CoverGrid covers_;
    std::string picture_sources_; // Choose picture's hint: its sources
    bool square_choice_ = false;
    bool sure_ = false;           // Remove game was pressed once
    bool picking_square_ = false; // the picker shows Square pictures
    bool showing_ = false;        // context.backdrop_path is the cover viewed
    orion::TitleDetails details_;
};

} // namespace hui::looks
