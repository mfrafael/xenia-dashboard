// ORION Media Center - A title's details page: its cover, its facts, Play and Favourite.
// Copyright (C) 2026 BlackBearReloaded
// Copyright (C) 2026 mfrafael
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "core/input.hpp"
#include "ui/feedback.hpp"

#include <atomic>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace hui::orion
{

// What the details show, worked out by the library (it knows the players,
// the play records and the drives). Empty fields leave their row out.
struct TitleFacts
{
    std::string name;
    std::string id;          // a console title's ID ("PPSA01234")
    std::string file;        // a game for an emulator: its file's name
    std::string version;     // "01.000.010"
    std::string released;    // "Mar 2, 2004"
    std::string kind;        // "Game", "Homebrew", "Media", or the system ("GBA")
    std::string plays_with;  // "PS5", or the emulator ("RetroArch, mGBA")
    std::string kept_as;     // "Folder", "Image", "Installed"
    std::string drive;       // "USB drive 2"
    std::string path;        // the folder, image or game file
    std::string play_time;   // "12 h 4 m"; empty: not played yet
    std::string last_played; // "yesterday"
    std::string added;       // "3 weeks ago"
    std::uint64_t bytes = 0; // its size, for one whose file is not on the console
    bool favourite = false;
    bool folder = false;       // path is a folder: its size is added up when the details open
    std::uint32_t texture = 0; // the cover
    float aspect = 1.0f;       // its width over its height
};

// One line of the details: an action, a section's title, or a fact.
struct DetailRow
{
    std::string label;
    std::string value;
    bool header = false;    // a section title: only `label` is shown
    bool focusable = false; // takes the focus; confirm chooses it
    int tag = 0;
};

// The rows, in order: Play and the favourite switch first (both focusable),
// then what the title is and where it lives. size is shown as given ("…"
// while a folder is being added up). Tags: kDetailsPlay, kDetailsFavourite.
inline constexpr int kDetailsPlay = 1;
inline constexpr int kDetailsFavourite = 2;
inline constexpr int kDetailsSize = 3;
std::vector<DetailRow> title_detail_rows(const TitleFacts &facts, const std::string &size);

// The bytes under a folder, its folders included, at most max_entries files
// looked at (a huge folder stops there; *complete says whether it did not).
std::uint64_t folder_bytes(const std::string &path, int max_entries, bool *complete);

// The details' state and sounds; each look draws the page its own way. Cross
// on Play starts the title, on Favourite stars it; Circle closes.
//
//   switch (details.handle(input, feedback)) { case TitleDetails::Choice::play: ... }
//   details.update();
class TitleDetails
{
  public:
    enum class Choice : std::uint8_t
    {
        none,
        play,
        favourite,
        closed,
    };

    void open(TitleFacts facts, ui::Feedback &feedback);
    // What open() would show, for a screen that draws the page before it is
    // open: a folder's size is "…", added up only once it opens.
    void preview(TitleFacts facts);
    void close(ui::Feedback &feedback);
    bool is_open() const
    {
        return open_;
    }
    const TitleFacts &facts() const
    {
        return facts_;
    }
    const std::vector<DetailRow> &rows() const
    {
        return rows_;
    }
    int focus() const
    {
        return focus_;
    }
    // The favourite row follows the title's star after a change.
    void set_favourite(bool favourite);

    Choice handle(const InputFrame &input, ui::Feedback &feedback);
    // Shows a folder's size once it is added up.
    void update();

  private:
    // A folder's size, added up on a thread of its own; the page may close
    // (or open on another title) first, so the result is shared.
    struct Count
    {
        std::atomic<bool> done{false};
        std::atomic<std::uint64_t> bytes{0};
        std::atomic<bool> complete{true};
    };

    DetailRow *tagged(int tag);

    bool open_ = false;
    std::vector<DetailRow> rows_;
    int focus_ = 0; // Play, the first
    TitleFacts facts_;
    std::shared_ptr<Count> count_; // until its size is shown
};

} // namespace hui::orion
