// Dashboard looks - The pictures the looks draw with, uploaded once.
// Copyright (C) 2026 mfrafael
// SPDX-License-Identifier: GPL-3.0-or-later
//
// The looks are replicas: they draw each dashboard's own pictures (prepared
// into assets/looks/<look>/ by tools/looks/prepare-assets.py), not shapes. The
// app uploads every PNG there after the GL context exists; a design asks for
// one by "<look>/<name>" when it is built and keeps the result. With no GL
// (the unit tests) nothing is loaded and every picture is empty (texture 0):
// the designs then draw flat colours in their place.

#pragma once

#include <cstdint>
#include <string>
#include <string_view>

namespace hui::gfx
{
class GlBatch;
}

namespace hui::looks
{

struct Picture
{
    std::uint32_t texture = 0;
    int width = 0;
    int height = 0;

    float aspect() const
    {
        return height > 0 ? static_cast<float>(width) / static_cast<float>(height) : 1.0f;
    }
};

// Uploads every PNG under <assets>/looks/*/. Returns how many failed (0: all).
int load_gallery(gfx::GlBatch &batch, const std::string &assets);

// "<look>/<name>" (the file name without .png); an empty picture when absent.
Picture picture(std::string_view key);
void store_picture(const std::string &key, const Picture &value);

} // namespace hui::looks
