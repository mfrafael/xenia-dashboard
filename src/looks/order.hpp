// Dashboard looks - The order the looks show titles in, and R3, which changes it.
// Copyright (C) 2026 mfrafael
// SPDX-License-Identifier: GPL-3.0-or-later
//
// One order for every look, kept with the settings (Settings::title_order).
// R3 steps through them; a pill at the top of the screen names the new one
// for a moment. Each channel is sorted on its own: the installed games, the
// games for emulators and the apps.
//
// What the orders need beyond the name comes from the system's database,
// read by payload/playtime (sent as the app starts, src/main.cpp) into the
// app's folder: when each title was installed, how large it is and when it
// was last played, for every title and not only those started from here.
// Games for emulators take their file's date and size.

#pragma once

#include "app/concept.hpp"
#include "core/input.hpp"
#include "gfx/draw_list.hpp"

#include <cstdint>
#include <string_view>
#include <vector>

namespace hui::library
{
struct Library;
}

namespace hui::looks
{

struct Entry;

enum class Order : std::uint8_t
{
    name,          // A to Z
    name_reversed, // Z to A
    installed,     // the latest installed first
    played,        // the latest played first; never played last
    largest,       // the largest first; unknown sizes last
    system,        // PS5 before PS4; games for emulators by system
    most,          // the longest played first; never played last
    count,
};

// The saved setting as an order (anything out of range reads as by name).
Order order_of(int setting);
// Its name, in English (i18n::tr translates it): "Name A–Z".
const char *order_name(Order order);

// What the legends say beside R3: "Sort: Name A–Z".
std::string order_legend(const Settings &settings);

// Sorts a channel's entries; ties stay by name. A leading "The" does not
// count: "The Last Guardian" sorts with the Ls.
void sort_entries(const library::Library &library, Order order, std::vector<Entry> &entries);

// The facts payload/playtime left in <state_dir> (installed.txt, sizes.txt,
// system-playtime.txt) and the app's play log (/app0/play-log.txt)
// put on the titles: Title::added, bytes, last_played and played_seconds. Games for
// emulators take their file's. Reads files: call it between frames.
void apply_system_facts(library::Library &library);

// Why a title is where the order puts it ("Last played yesterday"), for a
// card that shows one; empty when the order is by name or system, or the
// system does not know.
std::string order_reason(Order order, const library::Title &title, std::int64_t now);

// R3 and the pill that names the order.
class OrderSwitch
{
  public:
    // True when R3 changed the order this frame: the look makes its channels
    // again (looks::sections sorts them) and goes back to their first titles.
    bool update(app::Context &context, const InputFrame &input, float dt, app::Feedback &feedback);
    // The pill, on the 1920 x 1080 canvas every look draws on.
    void draw(gfx::DrawList &list, const app::Context &context) const;

  private:
    float shown_ = 0.0f; // seconds left on screen
};

} // namespace hui::looks
