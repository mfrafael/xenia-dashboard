// ORION Media Center - Frame composition: the lists a frame is drawn from.
// Copyright (C) 2026 BlackBearReloaded
// Copyright (C) 2026 mfrafael
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "gfx/draw_list.hpp"
#include "gfx/gl_batch.hpp"

#include <cstddef>
#include <vector>

namespace hui::gfx
{

// Composes one frame from a short queue of DrawLists (shapes, text and
// images), drawn back to front.
class Renderer
{
  public:
    Renderer() = default;
    Renderer(const Renderer &) = delete;
    Renderer &operator=(const Renderer &) = delete;
    ~Renderer();

    bool init();
    void release();

    GlBatch &batch()
    {
        return batch_;
    }

    // ---- queue a frame ----
    void begin();
    void draw(const DrawList &list);

    // Draws the queued lists into framebuffer (0 is the display). The
    // virtual size is the coordinate space of the lists.
    void present(GLuint framebuffer, int width, int height, float virtual_width = kVirtualWidth,
                 float virtual_height = kVirtualHeight);

    std::size_t last_draw_calls() const
    {
        return draw_calls_;
    }
    std::size_t last_instances() const
    {
        return instances_;
    }

  private:
    GlBatch batch_;
    std::vector<const DrawList *> lists_;
    std::size_t draw_calls_ = 0;
    std::size_t instances_ = 0;
};

} // namespace hui::gfx
