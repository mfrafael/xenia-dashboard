// ORION Media Center - The opening: the Xbox 360 boot video while the library loads.
// Copyright (C) 2026 BlackBearReloaded
// Copyright (C) 2026 mfrafael
// SPDX-License-Identifier: GPL-3.0-or-later

#include "looks/boot_screen.hpp"

#include "audio/wav.hpp"
#include "core/save_file.hpp"
#include "gfx/gl_batch.hpp"
#include "gfx/gl_program.hpp"
#include "third_party/stb/image.h"

#include <algorithm>
#include <chrono>
#include <cstring>
#include <string_view>
#include <utility>

#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>

namespace hui::looks
{

namespace
{

constexpr std::size_t kWavBytes = 8u << 20;
constexpr std::uint32_t kMostFrames = 3600;

std::uint32_t read_u32(std::string_view bytes, std::size_t at)
{
    std::uint32_t value = 0;
    for (int i = 3; i >= 0; --i)
        value = (value << 8) | static_cast<unsigned char>(bytes[at + static_cast<std::size_t>(i)]);
    return value;
}

// The copy: one triangle over the target, each pixel fetched from the
// buffer by its place (row 0 of the buffer is row 0 of the texture, as
// glTexSubImage2D would have put it).
const char *const kCopyVertex = R"(
void main()
{
    vec2 corner = vec2(float((gl_VertexID << 1) & 2), float(gl_VertexID & 2));
    gl_Position = vec4(corner * 2.0 - 1.0, 0.0, 1.0);
}
)";
const char *const kCopyFragment = R"(
layout(std430, binding = 0) readonly buffer Frame
{
    uint pixels[];
};
uniform int frame_width;
out vec4 colour;
void main()
{
    ivec2 at = ivec2(gl_FragCoord.xy);
    // R, G, B, A bytes: the lowest byte of the little-endian word is R.
    colour = unpackUnorm4x8(pixels[at.y * frame_width + at.x]);
}
)";

} // namespace

BootScreen::BootScreen(bool reduced_motion, const std::string &dir)
    : reduced_motion_(reduced_motion)
{
    if (reduced_motion_)
        return;
    // A pack that is not whole is no pack: the opening is then skipped.
    // Only its table is read here; each worker reads the frame it decodes
    // (a hundred kilobytes or so). Reading or mapping the whole pack first
    // held the opening back by a second and a half.
    file_ = ::open((dir + "/boot.frames").c_str(), O_RDONLY);
    struct stat info = {};
    if (file_ < 0 || ::fstat(file_, &info) != 0)
    {
        drop_pack();
        return;
    }
    const auto file_size = static_cast<std::size_t>(info.st_size);
    std::string head(20, '\0');
    if (::pread(file_, head.data(), head.size(), 0) == 20 &&
        std::memcmp(head.data(), "HUIV", 4) == 0)
    {
        const std::uint32_t fps = read_u32(head, 4);
        const std::uint32_t count = read_u32(head, 8);
        const std::size_t table = 20 + 4 * (static_cast<std::size_t>(count) + 1);
        std::string entries(table - 20, '\0');
        if (fps >= 1 && fps <= 120 && count >= 1 && count <= kMostFrames && file_size >= table &&
            ::pread(file_, entries.data(), entries.size(), 20) ==
                static_cast<ssize_t>(entries.size()))
        {
            fps_ = static_cast<int>(fps);
            width_ = static_cast<int>(read_u32(head, 12));
            height_ = static_cast<int>(read_u32(head, 16));
            offsets_.resize(static_cast<std::size_t>(count) + 1);
            bool sound = true;
            for (std::size_t i = 0; i < offsets_.size(); ++i)
            {
                offsets_[i] = read_u32(entries, 4 * i);
                sound = sound && offsets_[i] >= table && offsets_[i] <= file_size &&
                        (i == 0 || offsets_[i] >= offsets_[i - 1]);
            }
            if (!sound)
                offsets_.clear();
        }
    }
    if (offsets_.empty())
    {
        drop_pack();
        return;
    }
    frame_count_ = static_cast<int>(offsets_.size()) - 1;
    length_ = static_cast<float>(frame_count_) / static_cast<float>(fps_);
    std::string wav;
    if (save::read_file(dir + "/boot.wav", &wav, kWavBytes))
    {
        audio::DecodedWav decoded = audio::decode_wav(wav);
        if (decoded.ok())
        {
            samples_ = std::move(decoded.samples);
            clip_.samples = samples_.data();
            clip_.frames = decoded.frames;
        }
    }
}

BootScreen::~BootScreen()
{
    stop_workers();
    drop_pack();
}

void BootScreen::drop_pack()
{
    if (file_ >= 0)
        ::close(file_);
    file_ = -1;
}

#if defined(__EMSCRIPTEN__)
// WebGL has no storage buffers: frames go by texture uploads.
bool BootScreen::set_up_stream(gfx::GlBatch &)
{
    stream_failure_ = "no storage buffers";
    return false;
}

void BootScreen::stream(const unsigned char *)
{
}
#else
bool BootScreen::set_up_stream(gfx::GlBatch &batch)
{
    // An error left over from before would read as this one's.
    while (glGetError() != GL_NO_ERROR)
    {
    }
    // A storage buffer, not a texture buffer: those may be held to 65536
    // texels, far short of a frame.
    const GLsizeiptr size = static_cast<GLsizeiptr>(width_) * height_ * 4;
    GLint64 most = 0;
    glGetInteger64v(GL_MAX_SHADER_STORAGE_BLOCK_SIZE, &most);
    if (most < size)
    {
        stream_failure_ = "frame larger than a storage block";
        return false;
    }
    program_ = gfx::build_program("boot video copy", kCopyVertex, kCopyFragment);
    if (program_ == 0)
    {
        stream_failure_ = "copy program not built";
        return false;
    }
    width_uniform_ = glGetUniformLocation(program_, "frame_width");
    GLuint name = 0;
    glGenVertexArrays(1, &name);
    vao_ = name;
    glGenBuffers(1, &name);
    buffer_ = name;
    glBindBuffer(GL_SHADER_STORAGE_BUFFER, buffer_);
    const GLbitfield flags = GL_MAP_WRITE_BIT | GL_MAP_PERSISTENT_BIT | GL_MAP_COHERENT_BIT;
    glBufferStorage(GL_SHADER_STORAGE_BUFFER, size, nullptr, flags);
    mapped_ = glMapBufferRange(GL_SHADER_STORAGE_BUFFER, 0, size, flags);
    glBindBuffer(GL_SHADER_STORAGE_BUFFER, 0);
    if (mapped_ == nullptr)
    {
        stream_failure_ = "buffer not mapped";
        return false;
    }
    texture_ = batch.create_texture(width_, height_, nullptr);
    glGenFramebuffers(1, &name);
    target_ = name;
    GLint bound = 0;
    glGetIntegerv(GL_FRAMEBUFFER_BINDING, &bound);
    glBindFramebuffer(GL_FRAMEBUFFER, target_);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, texture_, 0);
    const bool complete = glCheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE;
    glBindFramebuffer(GL_FRAMEBUFFER, static_cast<GLuint>(bound));
    if (!complete)
    {
        stream_failure_ = "framebuffer incomplete";
        return false;
    }
    if (glGetError() != GL_NO_ERROR)
    {
        stream_failure_ = "GL error in setup";
        return false;
    }
    return true;
}

void BootScreen::stream(const unsigned char *pixels)
{
    if (fence_ != nullptr)
    {
        GLsync last = static_cast<GLsync>(fence_);
        glClientWaitSync(last, GL_SYNC_FLUSH_COMMANDS_BIT, 100000000); // 100 ms at most
        glDeleteSync(last);
        fence_ = nullptr;
    }
    std::memcpy(mapped_, pixels, static_cast<std::size_t>(width_) * height_ * 4);
    GLint bound = 0;
    GLint viewport[4] = {};
    glGetIntegerv(GL_FRAMEBUFFER_BINDING, &bound);
    glGetIntegerv(GL_VIEWPORT, viewport);
    glBindFramebuffer(GL_FRAMEBUFFER, target_);
    glViewport(0, 0, width_, height_);
    glDisable(GL_BLEND);
    glDisable(GL_SCISSOR_TEST);
    glUseProgram(program_);
    glUniform1i(width_uniform_, width_);
    glBindBufferBase(GL_SHADER_STORAGE_BUFFER, 0, buffer_);
    glBindVertexArray(vao_);
    glDrawArrays(GL_TRIANGLES, 0, 3);
    glBindVertexArray(0);
    glBindBufferBase(GL_SHADER_STORAGE_BUFFER, 0, 0);
    glUseProgram(0);
    glBindFramebuffer(GL_FRAMEBUFFER, static_cast<GLuint>(bound));
    glViewport(viewport[0], viewport[1], viewport[2], viewport[3]);
    fence_ = glFenceSync(GL_SYNC_GPU_COMMANDS_COMPLETE, 0);
}
#endif

void BootScreen::decode_frames()
{
    const int last = static_cast<int>(offsets_.size()) - 2;
    std::string bytes; // this worker's frame as read
    std::unique_lock<std::mutex> lock(mutex_);
    for (;;)
    {
        wake_.wait(lock, [&] { return stop_ || (next_ <= last && next_ < floor_ + kAhead); });
        if (stop_)
            return;
        const int index = std::max(next_, floor_);
        next_ = index + 1;
        lock.unlock();
        const std::uint32_t from = offsets_[static_cast<std::size_t>(index)];
        const std::uint32_t to = offsets_[static_cast<std::size_t>(index) + 1];
        int w = 0;
        int h = 0;
        int channels = 0;
        bytes.resize(to - from);
        stbi_uc *pixels = nullptr;
        if (::pread(file_, bytes.data(), bytes.size(), from) == static_cast<ssize_t>(bytes.size()))
            pixels = stbi_load_from_memory(reinterpret_cast<const stbi_uc *>(bytes.data()),
                                           static_cast<int>(bytes.size()), &w, &h, &channels, 4);
        lock.lock();
        if (pixels == nullptr)
            continue; // a broken frame: the one before stays up
        if (index < floor_)
        {
            stbi_image_free(pixels); // too late to be shown
            continue;
        }
        // The slot's frame, if any, is kAhead behind: already too late.
        Slot &slot = slots_[static_cast<std::size_t>(index % kAhead)];
        if (slot.pixels != nullptr)
            stbi_image_free(slot.pixels);
        slot = Slot{index, pixels, w, h};
    }
}

void BootScreen::stop()
{
    {
        const std::lock_guard<std::mutex> lock(mutex_);
        stop_ = true;
    }
    wake_.notify_all();
}

void BootScreen::stop_workers()
{
    stop();
    for (StackThread &worker : workers_)
        worker.join();
    for (Slot &slot : slots_)
    {
        if (slot.pixels != nullptr)
            stbi_image_free(slot.pixels);
        slot = Slot{};
    }
}

void BootScreen::update(float dt, gfx::GlBatch &batch)
{
    // The clock runs on after the last frame (the pack is then closed):
    // settled() waits for the sound too, which can outlast the pictures.
    age_ += std::max(dt, 0.0f);
    if (offsets_.empty())
        return;
    if (!started_)
    {
        started_ = true;
        for (StackThread &worker : workers_)
            worker.start([this] { decode_frames(); }, 1u << 20);
    }
    const int last = static_cast<int>(offsets_.size()) - 2;
    // The last frame is up (or its time long gone): the threads stop and
    // the pack is closed.
    if (age_ >= length_ && (shown_ == last || age_ >= length_ + 0.5f))
    {
        stop_workers();
        drop_pack();
        std::vector<std::uint32_t>().swap(offsets_);
        return;
    }
    // One video frame for each frame drawn while the two keep step: the
    // clock alone, read against a vsync that jitters, now and then lands two
    // frames on, and a frame is skipped that was ready. The clock (the
    // sound's) still rules: behind it by more than a frame and a half, the
    // video jumps to it; ahead of it, it waits.
    const float clock = age_ * static_cast<float>(fps_);
    int due = static_cast<int>(clock);
    if (shown_ >= 0)
    {
        const float drift = clock - static_cast<float>(shown_ + 1);
        due = drift < -0.5f ? shown_ : drift > 1.5f ? static_cast<int>(clock) : shown_ + 1;
    }
    due = std::min(due, last);
    due_ = due;
    if (due == shown_)
        return;
    Slot ready;
    {
        const std::lock_guard<std::mutex> lock(mutex_);
        floor_ = due;
        Slot &slot = slots_[static_cast<std::size_t>(due % kAhead)];
        if (slot.index == due)
            ready = std::exchange(slot, Slot{});
    }
    wake_.notify_all();
    if (ready.pixels == nullptr)
    {
        ++late_; // not decoded yet: the frame before stays up
        return;
    }
    const auto upload_from = std::chrono::steady_clock::now();
    if (stream_state_ == 0)
    {
        width_ = ready.width;
        height_ = ready.height;
        stream_state_ = set_up_stream(batch) ? 1 : -1;
        if (stream_state_ < 0)
            release(batch); // what was set up; uploads from here on
    }
    if (stream_state_ > 0 && ready.width == width_ && ready.height == height_)
        stream(ready.pixels);
    else
    {
        if (texture_ != 0 &&
            (ready.width != width_ || ready.height != height_ || stream_state_ > 0))
        {
            release(batch);
            stream_state_ = -1;
        }
        width_ = ready.width;
        height_ = ready.height;
        if (texture_ == 0)
            texture_ = batch.create_texture(width_, height_, ready.pixels);
        else
            batch.update_texture(texture_, width_, height_, ready.pixels);
    }
    const std::int64_t took = std::chrono::duration_cast<std::chrono::microseconds>(
                                  std::chrono::steady_clock::now() - upload_from)
                                  .count();
    upload_us_ += took;
    upload_worst_us_ = std::max(upload_worst_us_, took);
    stbi_image_free(ready.pixels);
    shown_ = due;
    ++frames_shown_;
}

void BootScreen::draw(gfx::DrawList &list, float opacity) const
{
    const gfx::Rect screen{0.0f, 0.0f, gfx::kVirtualWidth, gfx::kVirtualHeight};
    list.rounded_rect(screen, 0.0f, gfx::Color::rgb(0x000000, opacity));
    if (texture_ != 0)
        list.image(texture_, screen, gfx::kFullUv, gfx::Color::rgb(0xffffff, opacity));
}

void BootScreen::release(gfx::GlBatch &batch)
{
    if (fence_ != nullptr)
    {
        glDeleteSync(static_cast<GLsync>(fence_));
        fence_ = nullptr;
    }
    if (target_ != 0)
    {
        const GLuint name = target_;
        glDeleteFramebuffers(1, &name);
    }
    if (buffer_ != 0)
    {
        const GLuint name = buffer_;
#if !defined(__EMSCRIPTEN__)
        if (mapped_ != nullptr)
        {
            glBindBuffer(GL_SHADER_STORAGE_BUFFER, name);
            glUnmapBuffer(GL_SHADER_STORAGE_BUFFER);
            glBindBuffer(GL_SHADER_STORAGE_BUFFER, 0);
        }
#endif
        glDeleteBuffers(1, &name);
    }
    if (vao_ != 0)
    {
        const GLuint name = vao_;
        glDeleteVertexArrays(1, &name);
    }
    if (program_ != 0)
        glDeleteProgram(program_);
    target_ = buffer_ = vao_ = program_ = 0;
    mapped_ = nullptr;
    batch.delete_texture(texture_);
    texture_ = 0;
    shown_ = -1;
}

bool BootScreen::streaming() const
{
    return stream_state_ > 0;
}

bool BootScreen::settled() const
{
    const float sound = static_cast<float>(clip_.frames) / 48000.0f;
    return age_ >= std::max(length_, sound);
}

} // namespace hui::looks
