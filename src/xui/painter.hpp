// Dashboard looks - Draws the dashboard's scene: figures as gradient meshes.
// Copyright (C) 2026 mfrafael
// SPDX-License-Identifier: GPL-3.0-or-later
//
// A figure is a closed run of cubic curves in its own box; drawn at the
// element's Width x Height, flattened (16 steps a curve) and triangulated
// once per size, then filled by the kit's gradient mesh. A fill's gradient
// lives in the figure's box: centred, stretched by Scale, turned by
// Rotation (degrees) and moved by Translation (in box units). Pictures are not drawn yet; texts()
// says where the scene's texts go.

#pragma once

#include "gfx/draw_list.hpp"
#include "xui/scene.hpp"

#include <cstdint>
#include <map>
#include <string>
#include <string_view>
#include <tuple>
#include <vector>

namespace hui::xui
{

struct Mesh
{
    std::vector<float> xy;
    std::vector<std::uint32_t> indices;
};

// A figure's Fill as the kit's gradient, in the figure's own box
// (0..width, 0..height). False when there is nothing to draw: no fill, or
// a picture fill (FillType 4, not drawn yet).
bool gradient_of(const Props &fill, float width, float height, gfx::Gradient *out);

// XUI's BlendMode number as the kit's blend.
gfx::Blend blend_of(int mode);

// The figure's outline scaled from its box to width x height, as triangles.
Mesh tessellate(const Figure &figure, float width, float height, bool closed);

// Moves the outline xy (x, y pairs around a figure, either way round) out by
// this much on every side.
void grow(std::vector<float> &xy, float by);

// A line of text in the scene, placed on the canvas. Drawing it is the
// caller's: the dashboard's own font is not ours to ship.
struct TextBox
{
    std::string id;
    std::string text;
    float x = 0, y = 0;   // where the line starts, at its middle
    float dx = 1, dy = 0; // the direction it reads in (unit length)
    float size = 0;       // the font size in canvas pixels
    gfx::Color colour;    // TextColor, with the element's opacity
    gfx::Color shadow;    // DropShadowColor (alpha 0: none)
};

class Painter
{
  public:
    explicit Painter(const Scene &scene) : scene_(scene)
    {
    }

    // The scene at frame, scene units times scale_x, scale_y to the canvas;
    // the visuals at visual_frame (Scene::flatten).
    void draw(gfx::DrawList &list, int frame, const Overrides &overrides, float scale_x,
              float scale_y, int visual_frame = -1) const;

    // One of the skin's controls (Scene::flatten_visual) with its corner at
    // x, y in scene units. Its texts and pictures are the caller's to draw.
    void draw_visual(gfx::DrawList &list, std::string_view visual, float x, float y, float width,
                     float height, int frame, float scale_x, float scale_y,
                     const Overrides &overrides = {}) const;

    // Every XuiText shown at frame, in the order the scene draws them.
    std::vector<TextBox> texts(int frame, const Overrides &overrides, float scale_x,
                               float scale_y) const;

    // How many figure outlines are tessellated and kept.
    std::size_t outlines_kept() const
    {
        return meshes_.size();
    }

  private:
    void draw_placed(gfx::DrawList &list, const std::vector<Placed> &placed,
                     const Transform2D &canvas) const;
    const Mesh &mesh(const Figure &figure, bool closed) const;

    const Scene &scene_;
    // Tessellated once per figure at its own box size (an outline scales
    // linearly with the element's size, so drawing sizes it); draw() is
    // const and may run twice a frame.
    mutable std::map<std::pair<const Figure *, bool>, Mesh> meshes_;
    mutable std::vector<float> scratch_;
};

// The dashboard's scene for the app, read once at start from
// <assets>/looks/blades. Unloaded (and Blades draws its fallback)
// when the files are missing.
bool load_dashboard(const std::string &assets);
const Scene &dashboard();

} // namespace hui::xui
