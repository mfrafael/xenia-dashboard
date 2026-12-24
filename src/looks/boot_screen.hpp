// ORION Media Center - The opening: the Xbox 360 boot video while the library loads.
// Copyright (C) 2026 BlackBearReloaded
// Copyright (C) 2026 mfrafael
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "audio/mixer.hpp"
#include "core/stack_thread.hpp"
#include "gfx/draw_list.hpp"

#include <array>
#include <condition_variable>
#include <cstdint>
#include <mutex>
#include <string>
#include <vector>

namespace hui::gfx
{
class GlBatch;
}

namespace hui::looks
{

// The kit has no video decoder, so the video comes as a pack of JPEG frames
// (assets/boot/boot.frames, made by tools/pack-boot-video.py) and its sound
// as a WAV. Frames are decoded a few ahead of the one on screen and go
// through one texture rewritten in place: 531 frames of 2560 x 1440 held as
// pixels would be eight gigabytes. One 1080p JPEG takes a console core about
// 40 ms (1440p nearly twice that), several frames at 60 a second, so
// kWorkers threads decode in turn while the drawing thread only hands the
// frame to the GPU.
//
// Not with glTexSubImage2D: on the console it lays every pixel out on the
// calling thread, about 14 ns a pixel whatever the format (30 ms for 1080p,
// measured), so 60 frames a second never fit. A buffer is plain memory (the
// same 8 MB copy in under a millisecond): the frame is copied into one kept
// mapped (a storage buffer), and a draw into the texture has the GPU read
// it from there. The
// clock is real time, uncapped: the picture keeps up with the sound by
// skipping a frame not ready in time.
class BootScreen
{
  public:
    BootScreen(bool reduced_motion, const std::string &dir);
    BootScreen(const BootScreen &) = delete;
    BootScreen &operator=(const BootScreen &) = delete;
    // Stops the decoding threads. The texture stays (no GL context is sure
    // to be current here); call release() while it is.
    ~BootScreen();

    // Advances the clock and uploads the frame due (needs the GL context).
    void update(float dt, gfx::GlBatch &batch);
    // The frame due, filling the screen over black; opacity below 1: fading
    // out over the library as it gives way.
    void draw(gfx::DrawList &list, float opacity = 1.0f) const;
    void release(gfx::GlBatch &batch);
    // Tells the decoding threads to end, without waiting for them.
    void stop();
    std::uint32_t texture() const
    {
        return texture_;
    }

    // The video has played to its end (at once when there is none, or under
    // "Reduce motion").
    bool settled() const;
    const audio::Clip *sound() const
    {
        return clip_.frames != 0 ? &clip_ : nullptr;
    }
    // The frame due is the one up (the PC preview waits for it).
    bool caught_up() const
    {
        return offsets_.empty() || shown_ == due_;
    }
    // Video frames put on screen so far, and the video's length in frames.
    int frames_shown() const
    {
        return frames_shown_;
    }
    int frame_count() const
    {
        return frame_count_;
    }
    // Times a frame was due and not decoded yet, and what uploading the
    // frames shown took the drawing thread: in all, and the slowest.
    // The frames go through the buffer (not texture uploads).
    bool streaming() const;
    const char *stream_failure() const
    {
        return stream_failure_;
    }
    int late() const
    {
        return late_;
    }
    std::int64_t upload_us() const
    {
        return upload_us_;
    }
    std::int64_t upload_worst_us() const
    {
        return upload_worst_us_;
    }

  private:
    static constexpr int kWorkers = 8;
    static constexpr int kAhead = 12; // frames decoded and waiting, at most

    // A decoded frame waiting for its turn (stb_image's pixels).
    struct Slot
    {
        int index = -1;
        unsigned char *pixels = nullptr;
        int width = 0;
        int height = 0;
    };

    void decode_frames();
    void stop_workers();
    void drop_pack(); // closes the file, after the workers have stopped
    // The buffer, its view and the copy's program and target, at the
    // frame size; false (and texture uploads instead) where it cannot be.
    bool set_up_stream(gfx::GlBatch &batch);
    void stream(const unsigned char *pixels);

    bool reduced_motion_ = false;
    float age_ = 0.0f;
    float length_ = 0.0f; // seconds of video, 0 for none
    int fps_ = 30;
    int width_ = 0;
    int height_ = 0;
    int file_ = -1;                      // boot.frames, read a frame at a time
    std::vector<std::uint32_t> offsets_; // frame i: bytes offsets_[i] to offsets_[i + 1]
    std::vector<float> samples_;
    audio::Clip clip_;
    std::mutex mutex_;
    std::condition_variable wake_;
    std::array<Slot, kAhead> slots_{};
    int next_ = 0;  // the next frame a worker takes
    int floor_ = 0; // frames before this one are too late to show
    bool stop_ = false;
    bool started_ = false; // the workers, on the first update
    int due_ = -1;
    int frames_shown_ = 0;
    int frame_count_ = 0;
    int late_ = 0;
    std::int64_t upload_us_ = 0;
    std::int64_t upload_worst_us_ = 0;
    std::array<StackThread, kWorkers> workers_;
    std::uint32_t texture_ = 0;
    int stream_state_ = 0; // 0 not tried, 1 streaming, -1 texture uploads
    std::uint32_t program_ = 0;
    std::uint32_t vao_ = 0;
    std::uint32_t buffer_ = 0;
    std::uint32_t target_ = 0; // framebuffer over texture_
    int width_uniform_ = -1;
    void *mapped_ = nullptr;
    const char *stream_failure_ = ""; // why the buffer is not used, for the log
    void *fence_ = nullptr;           // the last copy, done before the buffer is rewritten
    int shown_ = -1;                  // the frame in the texture
};

} // namespace hui::looks
