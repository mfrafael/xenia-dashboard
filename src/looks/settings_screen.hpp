// Dashboard looks - The Settings screen: one page per tile of the Settings channel.
// Copyright (C) 2026 mfrafael
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Every look opens the same screen, the way More is the same in all of them:
// the rows of the tile's page (ui::Form), which the look draws itself. Sound
// and System edit app::Context::settings, which the app applies and saves
// (Context::settings_changed). Metadata lists where pictures come from
// (looks/metadata_sources.hpp), each source with a page of its own, and the
// shape of each system's tiles; it edits the library's prefs, saved once
// the player rests or leaves (Context::metadata_changed). Emulators lists the
// emulated systems, each with a page: whether it shows and what its games
// start in (looks/emulator_settings.hpp); it edits the same prefs.
//
//   looks::SettingsScreen settings_;
//   ...update: Cross on a Settings tile opens its page; while open it takes
//   the input (true). Circle goes back a page, then closes.
//   const bool taken = settings_.update(context_, raw, focused, dt, feedback);
//   ...draw, after everything the look drew:
//   settings_.draw(list, context_);

#pragma once

#include "looks/about_page.hpp"
#include "app/concept.hpp"
#include "core/settings.hpp"
#include "looks/art_cleanup.hpp"
#include "looks/content.hpp"
#include "looks/typing.hpp"
#include "orion/prefs.hpp"
#include "ui/form.hpp"

#include <functional>
#include <map>
#include <string>
#include <utility>
#include <vector>

namespace hui::looks
{

// Where the chosen opening's frames and sound are (Settings, System, Boot
// video): assets/boot for the classic one, assets/boot-kinect for the
// Kinect update's; tools/pack-boot-video.py makes both.
std::string boot_folder(const std::string &assets, const Settings &settings);

// The screen as a look that draws its own gets it (SettingsScreen::set_panel).
struct SettingsPanel
{
    struct Row
    {
        std::string label;
        std::string value;     // what it is set to; empty for one that only acts
        bool sideways = false; // Left and Right change it
        bool dim = false;
        bool fixed = false; // only tells something: the focus passes it by
        bool pictured = false;     // has a picture of its own, at its left
        std::uint32_t picture = 0; // its texture; 0 while it is read
        bool faded = false;
    };
    Role page = Role::sound;
    std::string name;  // the page's, or the one opened in it
    std::string above; // the page the latter is in; else empty
    std::vector<Row> rows;
    int focus = -1;
    std::string description; // the focused row's
    float shown = 0.0f;      // 0..1, coming in or going
    // Triangle shows the boot video chosen: offered on its row.
    bool previews = false;
    bool previewing = false;
    float preview = 0.0f; // 0..1, its picture coming in or going
    // A still picture to show in the video's place (the dashboard in focus).
    std::uint32_t picture = 0;
};

// How many presses of Down (Up below zero) from the focused row to this one.
int steps_to(const SettingsPanel &panel, int row);

// The boot video's picture (Context::boot_preview_texture; black until it
// has one) at a place on the screen, over a soft shadow.
void draw_preview(gfx::DrawList &list, std::uint32_t texture, const gfx::Rect &at);

// A row's picture, `side` high at (x, y): a dim square until it is read.
void draw_row_picture(gfx::DrawList &list, const SettingsPanel::Row &row, float x, float y,
                      float side);

class SettingsScreen
{
  public:
    // A look's own panel in place of the one the looks share, and the
    // seconds it takes coming in.
    void set_panel(std::function<void(gfx::DrawList &, const SettingsPanel &)> draw, float seconds)
    {
        panel_ = std::move(draw);
        fade_for_ = seconds;
    }

    // A look's frame for "About this game"; it returns how far the page's
    // description scrolls (draw_about_body).
    void set_about(std::function<int(gfx::DrawList &, const AboutPage &)> draw)
    {
        about_panel_ = std::move(draw);
    }

    void open(app::Context &context, Role page, app::Feedback &feedback);
    // A look that is left (a swipe to another) closes it without a sound,
    // what Metadata changed saved first.
    void close_quietly(app::Context &context);
    // Cross on a Settings tile (focused) opens its page. While the screen is
    // open it takes the input and this returns true.
    bool update(app::Context &context, const InputFrame &input, const Entry *focused, float dt,
                app::Feedback &feedback);
    void draw(gfx::DrawList &list, const app::Context &context) const;
    bool previewing() const
    {
        return previewing_;
    }

    bool is_open() const
    {
        return open_;
    }
    // 0..1, coming in or going.
    float shown() const
    {
        return shown_;
    }
    // The rows shown now (for tests and the tour).
    int row_count() const
    {
        return form_.row_count();
    }
    const std::string &row_label(int index) const
    {
        return form_.row_at(index).label;
    }
    const std::string &row_text(int index) const
    {
        return form_.row_at(index).text;
    }
    const std::string &row_description(int index) const
    {
        return form_.row_at(index).description;
    }
    int focus() const
    {
        return form_.focus();
    }
    const std::string &row_choice(int index) const
    {
        return form_.choice_text(form_.row_at(index).id);
    }
    // The keyboard, when it is up.
    const Typing &typing() const
    {
        return typing_;
    }
    const std::string &row_value(int index) const
    {
        return form_.value_text(form_.row_at(index).id);
    }

  private:
    // Metadata's pages: its list, a source's page, the cleaning up.
    enum class Sub
    {
        top,
        source,
        cleanup,
        advanced, // Xenia Settings: its sections, then one category's rows
        category,
        setup, // the install wizard's card
    };
    // What the keyboard is up for.
    enum class Field
    {
        xenia,    // a setting of the emulator's that is typed
        grid_key, // SteamGridDB's key
    };
    void build(const app::Context &context);
    void build_engine(const app::Context &context);
    void apply_engine(app::Context &context, int id, ui::Event event, app::Feedback &feedback);
    void follow_engine(const app::Context &context);
    bool back_engine(app::Context &context);
    void turn_engine(app::Context &context, const std::string &kind);
    // The view answered for this page, else none (still being asked).
    const EngineView *engine_view(const app::Context &context) const;
    const EngineCategory *engine_category(const app::Context &context) const;
    // The install wizard (looks/setup_settings.cpp).
    void want_setup(app::Context &context);
    void show_setup(app::Context &context, app::Feedback &feedback);
    void build_setup(const app::Context &context);
    void focus_setup(const app::Context &context);
    void apply_setup(app::Context &context, int id, app::Feedback &feedback);
    void advance_setup(app::Context &context);
    void back_setup(app::Context &context, app::Feedback &feedback);
    void follow_setup(const app::Context &context);
    void end_setup(app::Context &context);
    std::string covers_status(const app::Context &context) const;
    void typed(app::Context &context, app::Feedback &feedback);
    std::string sub_name() const;
    std::string cleaning_text() const;
    void follow_cleaning(const app::Context &context, app::Feedback &feedback);
    SettingsPanel panel(const app::Context &context) const;
    void apply(app::Context &context, int id, ui::Event event, app::Feedback &feedback);
    void save(app::Context &context);
    bool can_preview() const;

    std::function<int(gfx::DrawList &, const AboutPage &)> about_panel_;
    orion::TitleDetails about_file_; // the facts of the page's file
    std::string about_released_;
    int about_scroll_ = 0;
    mutable int about_last_ = 0; // as last drawn
    bool about() const;

    std::function<void(gfx::DrawList &, const SettingsPanel &)> panel_;
    float fade_for_ = 0.15f;
    bool open_ = false;
    Role page_ = Role::sound;
    Sub sub_ = Sub::top;
    int source_ = 0; // Sub::source: which, in ordered_sources' order
    orion::LibraryPrefs prefs_;
    bool dirty_ = false;                   // prefs_ changed since they were saved
    float rest_ = 0.0f;                    // seconds since the last change
    bool sure_ = false;                    // Remove was pressed once
    Typing typing_;
    std::string game_;               // Xenia Settings: whose; empty for the system
    std::string kind_ = "settings"; // or "patches"
    std::string setting_;            // the one being typed
    int category_ = 0;               // Sub::category: which
    int seen_ = 0;                   // the answer the rows were made from
    std::string category_name_;
    std::vector<std::string> shown_ids_; // the rows shown, by the helper's ids
    // Their pictures, by form row: the file, and whether it is dimmed.
    std::map<int, std::pair<std::string, bool>> pictures_;
    Field field_ = Field::xenia;
    Leftovers leftovers_;        // Sub::cleanup: what would go
    Cleaner cleaner_;
    bool cleaning_ = false; // cleaner_ started, its end not shown yet
    float shown_ = 0.0f;    // 0..1, fading in and out
    bool previewing_ = false;
    float preview_ = 0.0f; // 0..1, the boot video sliding in and out
    ui::Form form_;
};

} // namespace hui::looks
