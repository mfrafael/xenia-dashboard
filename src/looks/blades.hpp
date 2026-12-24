// Dashboard looks - Blades's five blades: which channel, which colour, which frame.
// Copyright (C) 2026 mfrafael
// SPDX-License-Identifier: GPL-3.0-or-later
//
// The original dashboard has five fixed blades, left to right marketplace,
// xbox live, games, media and system, and numbers their colours 1 gold
// (xbox live), 2 green (games), 3 teal (media), 4 purple (system), 5 orange
// (marketplace). Blades keeps the five places and gives them the
// owner's channels: Favorites (orange), Games (green), Emulators (gold),
// Apps (teal), System (purple) — Emulators gold and right after Games
// (owner, 2026-12-14). So the second and third places swap colours: the
// dashboard's visuals numbered 1 and 2 are drawn the other way round.

#pragma once

#include "audio/cues.hpp"
#include "core/input.hpp"
#include "looks/content.hpp"
#include "xui/scene.hpp"

#include <array>
#include <cstdint>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace hui::looks::blades
{

// The blades and their channels: Xiboca's five, or on a computer Favorites,
// Xbox 360, PC (unless it is in Games) and System.
std::vector<Kind> slots(bool pc_together);
// The ones on screen.
inline std::vector<Kind> kSlots = {Kind::favourites, Kind::games, Kind::retro, Kind::apps,
                                   Kind::settings};
void set_slots(bool pc_together);
// The place a blade's channel had among Xiboca's five: its colour and name.
int original_place(int slot);

// Favorites when it has titles, else Games (owner, 2026-12-14).
int start_slot(const std::vector<Section> &sections);

// The dashboard's colour number (1 gold ... 5 orange) a slot is drawn in.
int colour_of(int slot);

// The named frame of the main scene where the blade at slot rests open.
const char *rest_frame(int slot);

// The name down the blade at slot (the label picture blades/label-<name>),
// or null past the fifth.
const char *label_of(int slot);

// The place (0..4) whose name the scene's text blade_<place>_txt holds, or
// -1 for any other text.
int place_of_text(std::string_view id);

// The dashboard's scene (1120 x 770) on a screen: one scale for both
// axes, set by the width, and centred top to bottom, so the scene runs past
// the top and bottom edges as on the console (measured on the reference
// video: its blades' tabs, names and the open blade's bands line up).
struct Fit
{
    float scale = 1.0f;
    float top = 0.0f; // where the scene's top lands (negative: cut)
};
Fit fit(float width, float height);

// The named frame of the move from one slot to its neighbour ("2To3"), or
// null when they are not neighbours.
const char *move_frame(int from, int to);

// The named frames of the blade at slot opening to its full page and closing
// back ("3Open", "3Close").
const char *open_frame(int slot);
const char *close_frame(int slot);

// The scene's frame seconds into a move from start to end (XUI plays 60
// frames a second), held at end; at once with reduced motion.
int scene_frame(int start, int end, double seconds, bool reduced_motion);

// The frame the scene's visuals (the swirl behind the blades, the jewels)
// are at after seconds: XUI counts 60 frames a second. -1 with reduced
// motion: they hold their default state.
int visual_frame(double seconds, bool reduced_motion);

// The frame of the first Blades look's swirl atlas (blades/swirl: 61 frames, 8 x 8,
// one every 70 ms) after seconds; the first one with reduced motion.
int swirl_frame(double seconds, bool reduced_motion);

// What a blade lists of its channel (owner, 2026-12-18), in the order R3
// chose: all of it when it is kRows titles or fewer (or Settings' tiles);
// else the first kRows - 1, and the last row opens the whole channel on the
// blade's page (has_page).
inline constexpr int kRows = 5;
bool has_page(const Section &section);
Section blade_list(const Section &section);

// The platforms of a channel (owner, 2026-12-18), named along the top of its
// page, where L1 and R1 step through them: "PS5" for Games, each system in
// Section::systems for Emulators; none for the others.
std::vector<std::string> platforms(const Section &section);
// The two lines under the cover beside the page's list (owner, 2026-12-19):
// when it came out and who made it, then when it was played and its size. No
// name, which the list says, and the console only where the page's heading and
// tabs do not: in Favorites and the hidden titles, and for a PS4 game in Games.
struct BoxFacts
{
    std::string released, maker; // "Mar 9, 2004", "Silicon Knights"
    std::string played, size;    // "Never played", "3 GB"
};
BoxFacts box_facts(const Section &section, const Entry &entry, const library::Title &title,
                   std::int64_t now);
// A list's first cover comes in once it is sharp (or after half a second),
// not small first and sharp a moment later. Those after it were read ahead
// (want_sharp) and simply show.
class CoverEntrance
{
  public:
    // `place` names the list shown; `sharp`, whether the cover in focus is.
    void update(const std::string &place, bool sharp, float dt);
    float shown() const // 0 to 1, its opacity
    {
        return shown_;
    }

  private:
    std::string place_;
    float waited_ = 0.0f;
    float shown_ = 0.0f;
};
// The channel L2 and R2 go to on the page: the place of the next one with
// titles that way from slot, before System; -1 when there is none.
int next_channel(const std::vector<Section> &sections, int slot, bool right);
// Which of a line of names to draw, [first, end): the one at `at` and as many
// as fit in room on both sides of it, gap apart.
std::pair<int, int> names_shown(const std::vector<float> &widths, float gap, int at, float room);

// The page's list: kPageRows in view, and the first of them with the focus
// at `at` of count: near the middle, until the list's ends. A list longer
// than the page that goes round has none (looks/endless.hpp): its rows are
// counted on past them.
inline constexpr int kPageRows = 8;
int first_shown(int at, int count, bool round = false);

// Where a slot's content starts, in the scene's units: the original's
// header and the corner its list, card and tray are measured from
// (dashmain, Tab1 to Tab5: txt_Header, scContainer and legend_x; Tab1
// rests 85 to the left of its place in the file).
struct Corner
{
    float header_x = 0.0f;
    float x = 0.0f;
    float y = 0.0f;
    float legend_x = 0.0f; // the button legends' left end
};
Corner corner_of(int slot);

// The scene's name for a slot's content ("Tab1"): its timelines fade it.
const char *content_of(int slot);

// The skin's panel behind a blade's list (what gamesbla's metaPanelScene
// wears, or its like for a list with no card over it), and its named frame with the
// focus at row: the stretch that moves it there from a row next to it, or
// where it rests (from -1). Its places count the card as the first.
inline constexpr float kPanelX = 353.0f; // its left edge, right of the rows'
const char *panel_of(bool card);
std::string panel_frame(int from, int row, bool card);

// The recording of the Blades sound set a file named by the scene's
// sounds becomes (tools/looks/prepare-blades.py names them): the four
// blade gaps' switches are the four recordings of tab.
struct SoundCue
{
    audio::Cue cue = audio::Cue::tab;
    int variation = 0;
};
bool cue_for(std::string_view file, SoundCue *out);

// What the dashboard's program set for an open blade (its colour behind the
// content, its highlight), the colour swap above, and the original's
// channel pages left out.
xui::Overrides overrides_for(int slot);

// The same while a move plays: the scene's timelines set the blades'
// colours themselves then (the program's choice holds only at rest).
xui::Overrides overrides_moving(int slot);

} // namespace hui::looks::blades
