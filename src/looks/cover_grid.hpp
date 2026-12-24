// Dashboard looks - More's choose a cover: every source's covers as tiles, one opened to confirm.
// Copyright (C) 2026 mfrafael
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Six across and three rows on screen (owner, 2026-12-18), drawn from small
// copies the app keeps while they are asked for (Context::thumbs): the rows
// on screen and one to each side. Cross opens a cover over the screen, and
// takes it there; Circle goes back to the tiles. Square gives the title its
// automatic cover back when the player had chosen one.

#pragma once

#include "app/concept.hpp"
#include "core/input.hpp"
#include "gfx/draw_list.hpp"
#include "looks/picture_picker.hpp"

#include <string>

namespace hui::looks
{

class CoverGrid
{
  public:
    static constexpr int kAcross = 6;
    static constexpr int kRows = 3;

    enum class Done
    {
        no,
        taken,     // file() is the cover the player confirmed
        automatic, // the chosen cover is to go
        back,      // to More
        closed,
    };

    explicit CoverGrid(orion::HttpGetWith get) : picker_(std::move(get))
    {
    }

    // The sources of a title's covers. in_use: the file it shows now, which
    // gets a mark among them; chosen: the player chose it, so Square can
    // undo that; name and heading: what is said above.
    void open(const std::string &state_dir, const orion::LibraryPrefs &prefs, std::string key,
              launchbox::Want want, bool system_square, bool square_list, std::string in_use,
              bool chosen, std::string name, std::string heading);
    void close();
    Done update(app::Context &context, const InputFrame &input, float dt, app::Feedback &feedback);
    void draw(gfx::DrawList &list, const app::Context &context) const;

    std::string file() const
    {
        return picker_.file(pick_);
    }
    // What the focused cover's source calls the game; empty when unsaid.
    std::string found_name() const
    {
        return picker_.name(pick_);
    }
    int focused() const
    {
        return pick_;
    }
    bool viewing() const
    {
        return viewing_;
    }
    // Which cover is the one the title shows now; -1 while none is known to.
    int in_use() const
    {
        return in_use_at_;
    }

  private:
    void move(Direction way, app::Feedback &feedback);
    void find_in_use();
    void draw_tiles(gfx::DrawList &list, const app::Context &context) const;
    void draw_one(gfx::DrawList &list, const app::Context &context) const;
    void draw_hints(gfx::DrawList &list, const app::Context &context) const;

    PicturePicker picker_;
    std::string in_use_;
    std::string name_;
    std::string heading_;
    bool chosen_ = false;
    bool viewing_ = false; // one cover over the screen, to confirm
    int pick_ = 0;
    int top_ = 0;         // the first row on screen
    float scroll_ = 0.0f; // the same, moving
    int compared_ = 0;    // covers before this one were compared with in_use_
    int in_use_at_ = -1;
};

} // namespace hui::looks
