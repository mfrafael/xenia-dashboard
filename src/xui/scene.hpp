// Dashboard looks - The dashboard's main scene, placed on screen at a given frame.
// Copyright (C) 2026 mfrafael
// SPDX-License-Identifier: GPL-3.0-or-later
//
// The main scene (dashmain.xur) lays out controls that name a "visual": the
// drawing of a blade, a wing, a background colour, kept in the skin
// (skin.xur, the dashboard's default theme: silver blades over the swirl;
// the blade skins of the other themes are not read). A
// visual is drawn at the control's size: its children anchored to the right
// or bottom move with the control's extra size, those anchored to both sides
// stretch (anchor bits: 1 left, 2 top, 4 right, 8 bottom). Timelines (on a
// parent, for its children) set properties at each frame: the value of the
// last key at or before the frame, interpolated linearly towards the next
// unless the key holds. The scene's play at the frame asked for; a visual's
// play at a clock of their own, each looping, unless the visual has named
// frames (states the program picks: then it stays in its default one).

#pragma once

#include "xui/xur.hpp"

#include <array>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace hui::xui
{

// x' = a x + c y + tx, y' = b x + d y + ty.
struct Transform2D
{
    float a = 1.0f, b = 0.0f, c = 0.0f, d = 1.0f, tx = 0.0f, ty = 0.0f;

    // This transform first, then next.
    Transform2D then(const Transform2D &next) const;
    std::array<float, 2> apply(float x, float y) const;
};

struct Placed
{
    const Element *element = nullptr;
    Props props; // the element's, after timelines and anchors
    Transform2D to_screen;
    float opacity = 1.0f;
    int blend = 0;                  // BlendMode; 0 and 1 inherit the parent's
    const Figure *figure = nullptr; // the outline of an XuiFigure
    // An edge shared with a neighbour, as a y of the visual; 0 for none. The
    // outline's points near it go onto it (Scene::flatten_visual).
    float join = 0.0f;

    // A point of the figure on screen.
    std::array<float, 2> point(float x, float y) const;
};

// What the dashboard's own program changed at run time, which the files
// cannot say: the visual a control shows (the open blade's colour), and
// visuals swapped for others (Blades recolours two blades).
struct Overrides
{
    std::vector<std::pair<std::string, std::string>> visual_of; // control Id, visual
    std::vector<std::pair<std::string, std::string>> rename;    // visual, visual drawn instead
    std::vector<std::string> hidden; // Ids left out, with everything they hold
    // Ids drawn at this much of their opacity: calibrations against the
    // reference video where the console blends differently.
    std::vector<std::pair<std::string, float>> fade;
};

class Scene
{
  public:
    // Reads dashmain.xur and skin.xur from dir.
    bool load(const std::string &dir, std::string *error);
    // A skin alone, with no scene: only these of its visuals are kept.
    bool load_skin(const std::string &file, const std::vector<std::string_view> &keep,
                   std::string *error);
    bool loaded() const
    {
        return loaded_;
    }
    // The frame a named frame starts at, or -1.
    int frame_of(std::string_view named) const;
    // Every shown element in drawing order (parents before children).
    // visual_frame is the clock of the visuals' own timelines (the swirl
    // behind the blades): each loops at its last key. -1 draws visuals in
    // their default state.
    std::vector<Placed> flatten(int frame, const Overrides &overrides = {},
                                int visual_frame = -1) const;
    // One of the skin's controls alone (a list's row, the tray), laid out at
    // width x height from 0, 0, in the state its timelines have at frame
    // (frame_in finds a named state's). Empty for a visual the skin lacks.
    std::vector<Placed> flatten_visual(std::string_view visual, float width, float height,
                                       int frame, const Overrides &overrides = {}) const;
    int frame_in(std::string_view visual, std::string_view named) const;
    // How much a part of the main scene shows at frame: its opacity there, 0
    // while hidden (the pages, Tab1 to Tab5, fade in as their blade lands).
    float shown(std::string_view id, int frame) const;
    // The files the scene's sounds (XuiSoundXAudio) are set to play at
    // frames from <= f < to, in frame order: each move keys its own.
    std::vector<std::string> sounds_between(int from, int to) const;

  private:
    void collect_visuals();
    struct Visual
    {
        const Element *element;
        const Document *document;
    };

    void place(const Element &e, const Document &doc, Props props, const Transform2D &parent,
               float opacity, int blend, int frame, int visual_frame, bool loop,
               const Overrides &overrides, std::vector<Placed> *out) const;

    // What a visual holds, laid out at a control's size.
    void hold(const Visual &visual, float width, float height, const Transform2D &to_screen,
              float opacity, int blend, int clock, bool loop, const Overrides &overrides,
              std::vector<Placed> *out) const;

    bool loaded_ = false;
    Document main_;
    Document skin_;
    std::unordered_map<std::string, Visual> visuals_;
};

// Local transform of an element: translate(Position) then about Pivot the
// rotation (its angle about z) and Scale.
Transform2D local_transform(const Props &props);

// Sets a dotted path ("Fill.Gradient.StopColor[2]") inside props, copying
// the nested objects it changes.
void set_path(Props &props, std::string_view path, const Value &value);

// The value between two keys' values at t in [0, 1]: numbers, vectors,
// quaternions and colours interpolate, anything else keeps a.
Value interpolate(const Value &a, const Value &b, float t);

} // namespace hui::xui
