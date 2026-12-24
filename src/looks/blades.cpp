// Dashboard looks - Blades's five blades: which channel, which colour, which frame.
// Copyright (C) 2026 mfrafael
// SPDX-License-Identifier: GPL-3.0-or-later

#include "looks/blades.hpp"

#include "core/i18n.hpp"
#include "library/system_names.hpp"
#include "library/library.hpp"
#include "looks/launchbox.hpp"
#include "orion/drives.hpp"
#include "orion/playtime.hpp"

#include <algorithm>
#include <string>

namespace hui::looks::blades
{

namespace
{

// The colour number of each place in the original: marketplace orange,
// xbox live gold, games green, media teal, system purple.
constexpr int kOriginalColour[5] = {5, 1, 2, 3, 4};

int clamp_slot(int slot)
{
    return slot < 0 ? 0 : slot > 4 ? 4 : slot;
}

} // namespace

std::vector<Kind> slots(bool pc_together)
{
    if (pc_together)
        return {Kind::favourites, Kind::games, Kind::settings};
    return {Kind::favourites, Kind::games, Kind::retro, Kind::settings};
}

void set_slots(bool pc_together)
{
    kSlots = slots(pc_together);
}

int original_place(int slot)
{
    const Kind kind = slot >= 0 && slot < static_cast<int>(kSlots.size())
                          ? kSlots[static_cast<std::size_t>(slot)]
                          : Kind::settings;
    // The skin's places, as it was drawn: its five names in their order.
    const std::vector<Kind> all = {Kind::favourites, Kind::games, Kind::retro, Kind::apps,
                                   Kind::settings};
    return static_cast<int>(std::find(all.begin(), all.end(), kind) - all.begin());
}

int start_slot(const std::vector<Section> &sections)
{
    for (const Section &s : sections)
    {
        if (s.kind == Kind::favourites && !s.entries.empty())
            return 0;
    }
    return 1;
}

int colour_of(int slot)
{
    static constexpr int kOurs[5] = {5, 2, 1, 3, 4};
    return kOurs[original_place(slot)];
}

const char *rest_frame(int slot)
{
    // The end of the move that opens each place: the first place is
    // reached from the second, the others from their left neighbour.
    static constexpr const char *kFrames[5] = {"2To1End", "1To2End", "2To3End", "3To4End",
                                               "4To5End"};
    return kFrames[clamp_slot(slot)];
}

bool has_page(const Section &section)
{
    return section.kind != Kind::settings && static_cast<int>(section.entries.size()) > kRows;
}

Section blade_list(const Section &section)
{
    Section list = section;
    if (has_page(section))
    {
        list.entries.resize(static_cast<std::size_t>(kRows - 1));
        // "Add game" stays on the blade, however many games there are.
        if (section.entries.back().action == EntryAction::add_game)
            list.entries.back() = section.entries.back();
    }
    return list;
}

std::vector<std::string> platforms(const Section &section)
{
    if (section.kind == Kind::games) // Xbox 360 on a computer
        return {!section.entries.empty() && section.entries.front().platform == "Xbox 360"
                    ? "Xbox 360"
                    : "PS5"};
    std::vector<std::string> out;
    if (section.kind == Kind::retro)
    {
        for (const std::string &system : section.systems)
            out.push_back(system.empty() ? system_console(system)
                                         : library::short_system_name(system));
    }
    return out;
}

BoxFacts box_facts(const Section &section, const Entry &entry, const library::Title &title,
                   std::int64_t now)
{
    BoxFacts facts;
    const bool mixed = section.kind == Kind::favourites || section.kind == Kind::hidden;
    const bool named = !mixed && (section.kind == Kind::retro || entry.platform == "PlayStation 5" ||
                                   entry.platform == "Xbox 360");
    facts.released = launchbox::release_text(title.released);
    if (!named && !entry.platform.empty())
        facts.released =
            entry.platform + (facts.released.empty() ? "" : " \xC2\xB7 " + facts.released);
    facts.maker = title.maker;
    facts.played = title.last_played > 0
                       ? i18n::trf("Played {0}", {orion::ago_text(title.last_played, now)})
                       : i18n::tr("Never played");
    if (title.bytes > 0)
        facts.size = orion::format_bytes(title.bytes);
    return facts;
}

void CoverEntrance::update(const std::string &place, bool sharp, float dt)
{
    constexpr float kPatience = 0.5f;
    constexpr float kComesIn = 0.12f;
    if (place != place_)
    {
        place_ = place;
        waited_ = 0.0f;
        shown_ = sharp ? 1.0f : 0.0f;
        return;
    }
    waited_ += dt;
    if (shown_ > 0.0f || sharp || waited_ > kPatience)
        shown_ = std::min(1.0f, shown_ + dt / kComesIn);
}

int next_channel(const std::vector<Section> &sections, int slot, bool right)
{
    const int step = right ? 1 : -1;
    for (int to = slot + step; to >= 0 && to < static_cast<int>(kSlots.size()) - 1; to += step)
    {
        for (const Section &section : sections)
        {
            if (section.kind == kSlots[static_cast<std::size_t>(to)] && !section.entries.empty())
                return to;
        }
    }
    return -1;
}

std::pair<int, int> names_shown(const std::vector<float> &widths, float gap, int at, float room)
{
    const int count = static_cast<int>(widths.size());
    if (at < 0 || at >= count)
        return {0, 0};
    int first = at;
    int end = at + 1;
    float left = room - widths[static_cast<std::size_t>(at)];
    for (bool more = true; more;)
    {
        more = false;
        if (end < count && left >= gap + widths[static_cast<std::size_t>(end)])
        {
            left -= gap + widths[static_cast<std::size_t>(end++)];
            more = true;
        }
        if (first > 0 && left >= gap + widths[static_cast<std::size_t>(first - 1)])
        {
            left -= gap + widths[static_cast<std::size_t>(--first)];
            more = true;
        }
    }
    return {first, end};
}

int first_shown(int at, int count, bool round)
{
    if (round && count > kPageRows)
        return at - kPageRows / 2 + 1;
    return std::clamp(at - kPageRows / 2 + 1, 0, std::max(0, count - kPageRows));
}

Corner corner_of(int slot)
{
    static constexpr Corner kCorners[5] = {{144.0f, 135.0f, 152.0f, 129.0f},
                                           {191.0f, 182.0f, 152.0f, 176.0f},
                                           {226.0f, 221.0f, 151.0f, 216.0f},
                                           {264.0f, 258.0f, 151.0f, 257.0f},
                                           {304.0f, 289.0f, 151.0f, 292.0f}};
    return kCorners[clamp_slot(slot)];
}

const char *content_of(int slot)
{
    static constexpr const char *kTabs[5] = {"Tab1", "Tab2", "Tab3", "Tab4", "Tab5"};
    return kTabs[clamp_slot(slot)];
}

const char *panel_of(bool card)
{
    return card ? "metaScene_1line_GamesMid" : "metaScene_1line_MediaTop";
}

std::string panel_frame(int from, int row, bool card)
{
    const int first = card ? 2 : 1;
    const int place = row + first;
    if (from >= 0 && (from == row - 1 || from == row + 1))
        return std::to_string(from + first) + "To" + std::to_string(place);
    if (place == 1)
        return "Default";
    return std::to_string(place - 1) + "To" + std::to_string(place) + "End";
}

bool cue_for(std::string_view file, SoundCue *out)
{
    using audio::Cue;
    struct Entry
    {
        std::string_view file;
        Cue cue;
        int variation;
    };
    static constexpr Entry kSounds[] = {
        {"dash_BladeSwitch_1.xma", Cue::tab, 0}, {"dash_BladeSwitch_2.xma", Cue::tab, 1},
        {"dash_BladeSwitch_3.xma", Cue::tab, 2}, {"dash_BladeSwitch_4.xma", Cue::tab, 3},
        {"dash_2ndLevelOpen.xma", Cue::open, 0}, {"dash_2ndLevelClose.xma", Cue::modal_close, 0},
        {"dash_Blink.xma", Cue::reveal, 0},      {"dash_BladeLand.xma", Cue::place, 0},
    };
    for (const Entry &e : kSounds)
    {
        if (e.file == file)
        {
            *out = {e.cue, e.variation};
            return true;
        }
    }
    return false;
}

xui::Overrides overrides_for(int slot)
{
    xui::Overrides o;
    // The scene's blades we do not have stay out.
    for (int place = static_cast<int>(kSlots.size()); place < 5; ++place)
    {
        o.hidden.emplace_back("blade_" + std::to_string(place - 1) + "_grey_rt");
        o.hidden.emplace_back("blade_" + std::to_string(place) + "_txt");
    }
    const std::string n = std::to_string(kOriginalColour[original_place(slot)]);
    for (const char *control : {"blade_top_jewel", "blade1_top_jewel", "blade2_top_jewel",
                                 "blade3_top_jewel", "blade4_top_jewel"})
        o.visual_of.emplace_back(control, "blade_" + n + "_jewel");
    for (const char *control : {"BG_color_1", "BG_color_2"})
        o.visual_of.emplace_back(control, "blade_" + n + "_bgcolor");
    for (const char *control : {"color_highlight_left", "color_highlight_rt"})
        o.visual_of.emplace_back(control, "blade_" + n + "_highlight");
    for (const char *part : {"bgcolor", "highlight", "jewel", "txt_color"})
    {
        const std::string one = std::string("blade_1_") + part;
        const std::string two = std::string("blade_2_") + part;
        o.rename.emplace_back(one, two);
        o.rename.emplace_back(two, one);
    }
    // The original's channel pages (Xbox LIVE's, the System menu...) are
    // not ours; Xiboca's content takes their place in milestone 3.
    for (const char *tab : {"Tab1", "Tab2", "Tab3", "Tab4", "Tab5", "Tab6"})
        o.hidden.emplace_back(tab);
    // The original's rings are 3D planes seen through a camera we do not
    // have (drawn flat they come out off-centre); the first Blades look's swirl is
    // drawn in their place, under the scene's colour layers.
    o.hidden.emplace_back("Background");
    o.hidden.emplace_back("BackgroundMarketplace");
    // The open tab's green glass lets the silver blade through on the
    // console: measured on the reference video (its colour about 0.54 over
    // the silver, the skin's 0.75 gives 0.85).
    o.fade.emplace_back("jewel1", 0.72f);
    return o;
}

const char *label_of(int slot)
{
    static constexpr std::array<const char *, 5> kLabels = {"favorites", "games", "emulators",
                                                            "apps", "system"};
    return slot >= 0 && slot < static_cast<int>(kSlots.size())
               ? kLabels[static_cast<std::size_t>(original_place(slot))]
               : nullptr;
}

int place_of_text(std::string_view id)
{
    constexpr std::string_view kStart = "blade_";
    constexpr std::string_view kEnd = "_txt";
    if (id.size() != kStart.size() + 1 + kEnd.size() || !id.starts_with(kStart) ||
        !id.ends_with(kEnd))
        return -1;
    const int place = id[kStart.size()] - '0';
    return place >= 0 && place < 5 ? place : -1;
}

int swirl_frame(double seconds, bool reduced_motion)
{
    constexpr int kFrames = 61;
    constexpr double kStep = 0.07;
    return reduced_motion ? 0 : static_cast<int>(seconds / kStep) % kFrames;
}

const char *move_frame(int from, int to)
{
    // dashmain names its places 1 to 5 and only moves between neighbours.
    static constexpr const char *kRight[4] = {"1To2", "2To3", "3To4", "4To5"};
    static constexpr const char *kLeft[4] = {"2To1", "3To2", "4To3", "5To4"};
    if (from < 0 || from > 4 || to < 0 || to > 4)
        return nullptr;
    if (to == from + 1)
        return kRight[from];
    if (to == from - 1)
        return kLeft[to];
    return nullptr;
}

const char *open_frame(int slot)
{
    static constexpr const char *kFrames[5] = {"1Open", "2Open", "3Open", "4Open", "5Open"};
    return kFrames[clamp_slot(slot)];
}

const char *close_frame(int slot)
{
    static constexpr const char *kFrames[5] = {"1Close", "2Close", "3Close", "4Close", "5Close"};
    return kFrames[clamp_slot(slot)];
}

int scene_frame(int start, int end, double seconds, bool reduced_motion)
{
    constexpr double kFramesPerSecond = 60.0;
    if (reduced_motion)
        return end;
    const int at = start + static_cast<int>(seconds * kFramesPerSecond);
    return at < end ? at : end;
}

int visual_frame(double seconds, bool reduced_motion)
{
    constexpr double kFramesPerSecond = 60.0;
    return reduced_motion ? -1 : static_cast<int>(seconds * kFramesPerSecond);
}

Fit fit(float width, float height)
{
    constexpr float kSceneW = 1120.0f;
    constexpr float kSceneH = 770.0f;
    Fit out;
    out.scale = width / kSceneW;
    out.top = (height - kSceneH * out.scale) / 2.0f;
    return out;
}

xui::Overrides overrides_moving(int slot)
{
    xui::Overrides o = overrides_for(slot);
    o.visual_of.clear();
    return o;
}

} // namespace hui::looks::blades
