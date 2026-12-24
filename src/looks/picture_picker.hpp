// Dashboard looks - Choose picture over every source: LaunchBox's and SteamGridDB's, in order.
// Copyright (C) 2026 mfrafael
// SPDX-License-Identifier: GPL-3.0-or-later
//
// One list for More's Choose picture, the sources in the player's order
// (Settings, Metadata). A source's pictures are listed only once every
// source before it knows how many it has, so the picture at an index never
// changes under the player. SteamGridDB joins only when it is on with a
// key; on without one, note() says so.
//
//   PicturePicker picker(http_get_with);
//   picker.start(state_dir, prefs, key, want, square);
//   ...every frame:
//   if (picker.state(n) == ArtPicker::State::ready) show picker.file(n);

#pragma once

#include "looks/art_picker.hpp"
#include "looks/grid_art_picker.hpp"
#include "orion/prefs.hpp"

#include <string>
#include <vector>

namespace hui::looks
{

// The sources Choose picture looks in, in the player's order, for More's
// hint: "LaunchBox · SteamGridDB" (SteamGridDB when it is on with a key).
std::string picture_sources(const orion::LibraryPrefs &prefs, bool grid_key);

class PicturePicker
{
  public:
    explicit PicturePicker(orion::HttpGetWith get);
    PicturePicker(const PicturePicker &) = delete;
    PicturePicker &operator=(const PicturePicker &) = delete;

    // system_square: the title's system is shown square (SteamGridDB's
    // covers then start square too); square_list: the Square pictures
    // first (Blades' Choose secondary cover). Every shape is listed: the
    // first of every source, then the other.
    void start(const std::string &state_dir, const orion::LibraryPrefs &prefs, std::string key,
               launchbox::Want want, bool system_square, bool square_list = false);
    void stop();
    // Waits for SteamGridDB's thread (tests).
    void wait();

    // How many pictures are listed: -1 while none is and a source is
    // still looking.
    int found() const;
    ArtPicker::State state(int n) const;
    std::string file(int n) const;
    // The source of picture n: "LaunchBox", "SteamGridDB".
    std::string source(int n) const;
    // What picture n's source calls the game; empty for LaunchBox's, found
    // by the game's own name.
    std::string name(int n) const;
    // "SteamGridDB: no key" when it is on without one; else empty.
    std::string note() const;
    // LaunchBox's index is not fetched yet.
    bool index_missing() const;

  private:
    enum class Source
    {
        launchbox,
        grid,
        xenia,
    };
    int count(Source source) const;
    int first_shape(Source source) const;
    // Which source picture n is, and its index there. False past the list.
    bool locate(int n, Source *source, int *at) const;

    ArtPicker launchbox_;
    GridArtPicker grid_;
    GridArtPicker xenia_;
    std::vector<Source> order_;
    std::string note_;
};

} // namespace hui::looks
