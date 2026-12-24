// Dashboard looks - The boot video shown small in Settings, before it is chosen.
// Copyright (C) 2026 mfrafael
// SPDX-License-Identifier: GPL-3.0-or-later
//
// The Settings screen asks for a video each frame (Context::boot_preview);
// the app plays it with this beside the dashboard, and gives its texture
// back (Context::boot_preview_texture). One plays at a time: the next waits
// for the last one's threads and sound to be done with its memory, so that
// nothing stops the drawing thread.

#pragma once

#include "looks/boot_screen.hpp"

#include <memory>
#include <string>

namespace hui::audio
{
class Mixer;
}

namespace hui::looks
{

class BootPreview
{
  public:
    // folder: the video wanted now (looks::boot_folder); empty for none.
    // mixer plays its sound (null: silent). Needs the GL context.
    void update(const std::string &folder, float dt, gfx::GlBatch &batch, audio::Mixer *mixer);
    void release(gfx::GlBatch &batch);

    std::uint32_t texture() const
    {
        return video_ ? video_->texture() : 0;
    }
    // Being played (its sound takes the music's place).
    bool playing() const
    {
        return video_ != nullptr && leaving_ <= 0.0f;
    }
    // Played to its end, until another (or none) is asked for.
    bool ended() const
    {
        return ended_;
    }
    bool caught_up() const
    {
        return !playing() || video_->caught_up();
    }

  private:
    std::unique_ptr<BootScreen> video_;
    std::string folder_;
    bool ended_ = false;
    bool heard_ = false;   // its sound has started
    float leaving_ = 0.0f; // seconds until a stopped one is let go
};

} // namespace hui::looks
