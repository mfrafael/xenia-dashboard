// Dashboard looks - Starting the title a tile stands for.
// Copyright (C) 2026 mfrafael
// SPDX-License-Identifier: GPL-3.0-or-later
//
// A press asks the window to start the game (app::HostRequest::launch).
//
// A game is not left at once: ORION's launch scene plays first
// (orion/launch_scene.hpp), the case standing up and opening, its disc or
// cartridge going into its machine, and the game starts as the screen goes
// dark. Its pictures are the tile's: the cover on the case, a square of it
// printed on the disc, a strip of it on a cartridge's label. With reduced
// motion it starts at once.

#pragma once

#include "app/concept.hpp"
#include "looks/content.hpp"
#include "orion/launch_scene.hpp"

#include <string>

namespace hui::looks
{

// LaunchBox's picture of a title's disc, or of its cartridge's front, when
// the player asked for them (Settings, Metadata) and one was saved
// (<state>/launchbox-art/disc or cart); "" otherwise.
std::string disc_picture(const app::Context &context, const library::Title &title);
std::string cart_picture(const app::Context &context, const library::Title &title);
// The middle of a picture of that size, of a cartridge label's shape.
// What the launch scene shows of a title: its case, cover and machine. On a
// computer the case is an Xbox 360's (a plain one for a PC game), shaped as the
// cover so none of it is cut.
orion::LaunchGame scene_game(const app::Context &context, const Entry &entry,
                             const library::Title &title);
gfx::Rect label_uv(int width, int height);

class Launcher
{
  public:
    // Confirm on a tile. Plays the cue; says on the system's pop-up why a
    // title did not start. Nothing for a tile that is not a title, or while
    // a start is under way.
    // A game on several discs is not started yet: More asks which
    // (take_question) and presses again with it, a place in Title::discs.
    void press(app::Context &context, const Entry &entry, app::Feedback &feedback, int disc = -1);

    // True once after a press on a computer's game with a title update
    // waiting, and the disc pressed with: More asks whether to install it
    // first, and starts it with press_as_is either way.
    bool take_update_question(Entry *entry, int *disc);
    void press_as_is(app::Context &context, const Entry &entry, app::Feedback &feedback, int disc)
    {
        as_is_ = true;
        press(context, entry, feedback, disc);
        as_is_ = false;
    }

    // True once after such a press: the tile whose disc is to be chosen.
    bool take_question(Entry *entry);


    // More, Open case: the launch scene's case opens and stays open, its
    // disc or cartridge in it, until close_look(); nothing starts. False
    // (and nothing shown) for a title that has no case, or with reduced
    // motion.
    bool look(app::Context &context, const Entry &entry, app::Feedback &feedback);
    void close_look()
    {
        scene_.close();
    }

    // Moves the launch scene on.
    void update(app::Context &context, float dt);

    // The launch scene, over everything the look drew; nothing when none.
    void draw(gfx::DrawList &list) const;

    // The launch scene is playing.
    bool playing() const
    {
        return scene_.running();
    }

  private:
    // The scene's title has a disc or cartridge picture of its own: the app
    // loads it (Context::disc_wanted) and the scene takes it when it is up.
    void want_picture(const app::Context &context, const library::Title &title);

    bool asking_ = false;
    bool updating_ = false; // take_update_question, with asked_ and this disc
    bool as_is_ = false;    // press_as_is
    int update_disc_ = -1;
    Entry asked_;
    orion::LaunchScene scene_;
    std::string picture_; // the file wanted; "" for none
    bool cartridge_ = false;
};

} // namespace hui::looks
