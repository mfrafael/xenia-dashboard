// ORION Media Center - Frame composition: the lists a frame is drawn from.
// Copyright (C) 2026 BlackBearReloaded
// Copyright (C) 2026 mfrafael
// SPDX-License-Identifier: GPL-3.0-or-later

#include "gfx/renderer.hpp"

namespace hui::gfx
{

Renderer::~Renderer()
{
    release();
}

bool Renderer::init()
{
    return batch_.init();
}

void Renderer::release()
{
    batch_.release();
}

void Renderer::begin()
{
    lists_.clear();
}

void Renderer::draw(const DrawList &list)
{
    if (!list.empty())
        lists_.push_back(&list);
}

void Renderer::present(GLuint framebuffer, int width, int height, float virtual_width,
                       float virtual_height)
{
    draw_calls_ = 0;
    instances_ = 0;
    glBindFramebuffer(GL_FRAMEBUFFER, framebuffer);
    glViewport(0, 0, width, height);
    for (const DrawList *list : lists_)
    {
        instances_ += list->instances().size();
        batch_.draw(*list, fit_viewport(width, height, virtual_width, virtual_height), width,
                    height);
        draw_calls_ += batch_.last_draw_calls();
    }
}

} // namespace hui::gfx
