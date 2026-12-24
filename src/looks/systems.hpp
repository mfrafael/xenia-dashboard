// Dashboard looks - L1 and R1: the system the Emulators channel shows.
// Copyright (C) 2026 mfrafael
// SPDX-License-Identifier: GPL-3.0-or-later
//
// As ORION's Emulators tab: Emulators shows the games of one system at a
// time, named in the channel's place (looks::sections, Section::systems),
// and on it L1 and R1 go to the system before and after, in the order of
// their names. A pill at the top names the new one for a moment. The choice
// is the app's (app::Context::retro_system), the same in every look. Each
// look's row of button hints adds LB RB "Change System" there (switches_systems,
// draw_bumpers), as the 360 drew its bumpers: L1 and R1 are LB and RB on
// its pad; the channels took L2 and R2 (the owner's choice). (Called "Retro" inside, in files too:
// a retro game recompiled for the console goes to the Game Library, so the channel is named for
// what plays its games.)

#pragma once

#include "app/concept.hpp"
#include "core/input.hpp"
#include "gfx/draw_list.hpp"
#include "looks/buttons.hpp"

#include <string>

namespace hui::looks
{

struct Section;

// The open channel changes system with L1 and R1: Emulators with more than one.
bool switches_systems(const Section *open);
// LB and RB, two trigger caps side by side with their left edge at x,
// centred on cy, height tall; returns their width. In the dashboard's
// colours (white lettering on dark grey) as the looks' other button hints.
// One key as a pill (Start, Options): its name on a dark cap, at least as
// wide as a bumper's. Returns its width.
float draw_key(gfx::DrawList &list, const app::Context &context, Pad key, float x, float cy,
               float height);
// What it returns, without drawing: for a line of hints set in the middle.
float key_width(const app::Context &context, Pad key, float height);
// The same for two keys side by side (draw_bumpers, draw_triggers).
float pair_width(const app::Context &context, Pad first, Pad second, float height);
float draw_bumpers(gfx::DrawList &list, const app::Context &context, float x, float cy,
                   float height);
// The triggers (LT and RT) the same way.
float draw_triggers(gfx::DrawList &list, const app::Context &context, float x, float cy,
                    float height);

class SystemSwitch
{
  public:
    // True when L1 or R1 changed the system on the open channel (Retro
    // Games with more than one): the look makes its channels again and
    // goes to the first game of the new one.
    bool update(app::Context &context, const InputFrame &input, const Section *open, float dt,
                app::Feedback &feedback);
    // The pill, on the 1920 x 1080 canvas every look draws on.
    void draw(gfx::DrawList &list, const app::Context &context) const;

  private:
    float shown_ = 0.0f; // seconds left on screen
    std::string label_;  // "Dreamcast  3 / 7"
};

} // namespace hui::looks
