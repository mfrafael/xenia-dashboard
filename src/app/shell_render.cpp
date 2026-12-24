// ORION Media Center - The shell's frame composition (the part that needs the renderer).
// Copyright (C) 2026 BlackBearReloaded
// Copyright (C) 2026 mfrafael
// SPDX-License-Identifier: GPL-3.0-or-later

#include "app/shell.hpp"

#include "gfx/renderer.hpp"
#include "ui/fonts.hpp"
#include "ui/toast.hpp"

#include <algorithm>

namespace hui::app
{

namespace
{
using gfx::Color;

// How far a design slides while it is switched in or out.
constexpr float kSlide = 90.0f;
} // namespace

void Shell::upload_picture(PictureLoad &load, gfx::Renderer &renderer, std::uint32_t *texture,
                           float *aspect)
{
    if (load.retired != 0)
        renderer.batch().delete_texture(std::exchange(load.retired, 0u));
    const std::lock_guard<std::mutex> lock(load.mutex);
    if (!std::exchange(load.ready, false))
        return;
    load.retired = std::exchange(*texture, 0u);
    if (!load.image.rgba.empty())
    {
        *texture = renderer.batch().create_texture(load.image.width, load.image.height,
                                                   load.image.rgba.data());
        *aspect = static_cast<float>(load.image.width) / static_cast<float>(load.image.height);
    }
    load.shown = load.made;
    load.image = library::Image();
}

void Shell::upload_backdrop(gfx::Renderer &renderer)
{
    // A picture stays up until another replaces it.
    upload_picture(backdrop_, renderer, &context_.backdrop_texture, &context_.backdrop_aspect);
    context_.backdrop_shown = backdrop_.shown;
}

void Shell::compose(gfx::Renderer &renderer)
{
    upload_backdrop(renderer);
    renderer.begin();
    if (concepts_.empty())
        return;
    ground_.clear();
    // A little past the edges, so that they stay out of sight.
    const auto ground = [&](Color color)
    {
        ground_.rounded_rect(
            {-8.0f, -8.0f, gfx::kVirtualWidth + 16.0f, gfx::kVirtualHeight + 16.0f}, 0.0f, color);
    };
    Frame &now = frames_[0];
    if (transition_.running)
    {
        // The old design fades and slides away while the new one arrives
        // from the other side; the colours behind them cross-fade.
        const float t = transition_.progress();
        const float out = 1.0f - tween::smoothstep(t * 1.7f);
        const float in = tween::smoothstep((t - 0.2f) / 0.8f);
        const float slide = settings_.reduced_motion ? 0.0f : kSlide;
        const float move = tween::quint_out(t);
        const float direction = static_cast<float>(direction_);
        Frame &old = frames_[1];
        record(old, *concepts_[previous_], out, -direction * slide * move,
               settings_.reduced_motion ? 1.0f : 1.0f - 0.03f * move);
        record(now, *concepts_[current_], in, direction * slide * (1.0f - move),
               settings_.reduced_motion ? 1.0f : 0.97f + 0.03f * move);
        ground(old.ground);
        ground(now.ground.with_alpha(tween::smoothstep(t)));
        renderer.draw(ground_);
        renderer.draw(old.scene);
        renderer.draw(old.overlay);
        renderer.draw(now.scene);
        renderer.draw(now.overlay);
    }
    else
    {
        record(now, *concepts_[current_], 1.0f, 0.0f, 1.0f);
        ground(now.ground);
        renderer.draw(ground_);
        renderer.draw(now.scene);
        renderer.draw(now.overlay);
    }

    chrome_.clear();
    draw_chrome();
    if (!notice_.empty() && fonts_.semibold.font != nullptr)
        ui::draw_toast(chrome_, fonts_, notice_title_, notice_, notice_age_, notice_left_,
                       settings_.reduced_motion);
    renderer.draw(chrome_);
}

} // namespace hui::app
