// Dashboard looks - The boot video shown small in Settings, before it is chosen.
// Copyright (C) 2026 mfrafael
// SPDX-License-Identifier: GPL-3.0-or-later

#include "looks/boot_preview.hpp"

#include "audio/mixer.hpp"
#include "gfx/gl_batch.hpp"
#include "platform/system.hpp"

#include <cstdio>

namespace hui::looks
{

void BootPreview::update(const std::string &folder, float dt, gfx::GlBatch &batch,
                         audio::Mixer *mixer)
{
    // Longer than a frame takes to decode, than the sound already handed to
    // the console, and than its picture takes to slide away.
    constexpr float kLetGo = 0.4f;
    if (folder != folder_)
    {
        folder_ = folder;
        ended_ = false;
        if (playing())
        {
            video_->stop();
            if (heard_ && mixer != nullptr)
                mixer->stop_all();
            leaving_ = kLetGo;
        }
    }
    if (leaving_ > 0.0f)
    {
        leaving_ -= dt;
        if (leaving_ > 0.0f)
            return;
        sys::log("[LOOKS] boot preview: %d frames shown, %d late, slowest upload %lld us",
                 video_->frames_shown(), video_->late(),
                 static_cast<long long>(video_->upload_worst_us()));
        release(batch);
    }
    if (folder_.empty() || ended_)
        return;
    if (video_ == nullptr)
    {
        // Asked for by hand, so it moves under "Reduce motion" too.
        video_ = std::make_unique<BootScreen>(false, folder_);
        heard_ = false;
        video_->update(0.0f, batch);
        return;
    }
    // The clock starts with the first picture, the sound with it.
    const bool ready = video_->frames_shown() > 0 || video_->frame_count() == 0;
    video_->update(ready ? dt : 0.0f, batch);
    if (!heard_ && video_->frames_shown() > 0)
    {
        heard_ = true;
        if (mixer != nullptr && video_->sound() != nullptr)
            mixer->play_clip(video_->sound(), audio::PlayParams{});
    }
    if (video_->settled())
    {
        ended_ = true;
        leaving_ = kLetGo;
    }
}

void BootPreview::release(gfx::GlBatch &batch)
{
    if (video_ != nullptr)
        video_->release(batch);
    video_.reset();
    leaving_ = 0.0f;
}

} // namespace hui::looks
