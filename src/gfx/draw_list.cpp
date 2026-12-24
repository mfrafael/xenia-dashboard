// ORION Media Center - 2D draw list: instanced shapes, glyphs and images.
// Copyright (C) 2026 BlackBearReloaded
// Copyright (C) 2026 mfrafael
// SPDX-License-Identifier: GPL-3.0-or-later

#include "gfx/draw_list.hpp"

#include "gfx/triangulate.hpp"

#include <algorithm>
#include <cmath>

namespace hui::gfx
{

namespace
{

Rect intersect(const Rect &a, const Rect &b)
{
    const float x0 = std::max(a.x, b.x);
    const float y0 = std::max(a.y, b.y);
    const float x1 = std::min(a.x + a.w, b.x + b.w);
    const float y1 = std::min(a.y + a.h, b.y + b.h);
    return {x0, y0, std::max(0.0f, x1 - x0), std::max(0.0f, y1 - y0)};
}

bool same_clip(const Run &run, bool clipped, const Rect &clip)
{
    if (run.clipped != clipped)
        return false;
    return !clipped || (run.clip.x == clip.x && run.clip.y == clip.y && run.clip.w == clip.w &&
                        run.clip.h == clip.h);
}

void set4(float *out, float a, float b, float c, float d)
{
    out[0] = a;
    out[1] = b;
    out[2] = c;
    out[3] = d;
}

} // namespace

void DrawList::clear()
{
    instances_.clear();
    mesh_.clear();
    gradients_.clear();
    runs_.clear();
    clips_.clear();
    transforms_.clear();
    opacities_.clear();
    transform_ = Transform{};
    opacity_ = 1.0f;
}

Instance &DrawList::append(std::uint32_t texture)
{
    const bool clipped = !clips_.empty();
    const Rect clip = clipped ? clips_.back() : Rect{};
    if (runs_.empty() || runs_.back().mesh ||
        (runs_.back().texture != texture && texture != 0 && runs_.back().texture != 0) ||
        !same_clip(runs_.back(), clipped, clip))
    {
        Run run;
        run.first = static_cast<std::uint32_t>(instances_.size());
        run.texture = texture;
        run.clipped = clipped;
        run.clip = clip;
        runs_.push_back(run);
    }
    Run &run = runs_.back();
    if (texture != 0)
        run.texture = texture; // untextured instances can share a textured run
    ++run.count;
    instances_.push_back(Instance{});
    return instances_.back();
}

void DrawList::polygon(const float *xy, int count, Color fill)
{
    index_scratch_.clear();
    triangulate(xy, count, index_scratch_);
    if (index_scratch_.empty())
        return;
    const bool clipped = !clips_.empty();
    const Rect clip = clipped ? clips_.back() : Rect{};
    if (runs_.empty() || !runs_.back().mesh || runs_.back().gradient != kNoGradient ||
        !same_clip(runs_.back(), clipped, clip))
    {
        Run run;
        run.first = static_cast<std::uint32_t>(mesh_.size());
        run.mesh = true;
        run.clipped = clipped;
        run.clip = clip;
        runs_.push_back(run);
    }
    for (std::uint32_t index : index_scratch_)
        mesh_.push_back({apply_x(xy[2 * index]), apply_y(xy[2 * index + 1]), fill.r, fill.g, fill.b,
                         fill.a * opacity_});
    runs_.back().count += static_cast<std::uint32_t>(index_scratch_.size());
}

namespace
{

bool same_gradient(const Gradient &a, const Gradient &b)
{
    if (a.radial != b.radial || a.stops != b.stops)
        return false;
    for (int i = 0; i < 6; ++i)
    {
        if (a.to_gradient[i] != b.to_gradient[i])
            return false;
    }
    for (int i = 0; i < a.stops && i < kGradientStops; ++i)
    {
        const Color &x = a.color[i];
        const Color &y = b.color[i];
        if (a.position[i] != b.position[i] || x.r != y.r || x.g != y.g || x.b != y.b || x.a != y.a)
            return false;
    }
    return true;
}

} // namespace

void DrawList::gradient_mesh(const float *xy, const std::uint32_t *indices, int index_count,
                             int vertex_count, const Gradient &gradient, Blend blend)
{
    if (index_count < 3 || vertex_count < 3 || gradient.stops < 1)
        return;
    const bool clipped = !clips_.empty();
    const Rect clip = clipped ? clips_.back() : Rect{};
    const bool reuse = !runs_.empty() && runs_.back().mesh && runs_.back().blend == blend &&
                       runs_.back().gradient != kNoGradient &&
                       same_clip(runs_.back(), clipped, clip) &&
                       same_gradient(gradients_[runs_.back().gradient], gradient);
    if (!reuse)
    {
        if (gradients_.size() >= kNoGradient)
            return;
        gradients_.push_back(gradient);
        gradients_.back().stops = std::min(gradient.stops, kGradientStops);
        Run run;
        run.first = static_cast<std::uint32_t>(mesh_.size());
        run.mesh = true;
        run.clipped = clipped;
        run.clip = clip;
        run.gradient = static_cast<std::uint16_t>(gradients_.size() - 1);
        run.blend = blend;
        runs_.push_back(run);
    }
    const float *m = gradient.to_gradient;
    std::uint32_t added = 0;
    for (int i = 0; i + 2 < index_count; i += 3)
    {
        if (indices[i] >= static_cast<std::uint32_t>(vertex_count) ||
            indices[i + 1] >= static_cast<std::uint32_t>(vertex_count) ||
            indices[i + 2] >= static_cast<std::uint32_t>(vertex_count))
            continue;
        for (int k = 0; k < 3; ++k)
        {
            const std::uint32_t index = indices[i + k];
            const float x = xy[2 * index];
            const float y = xy[2 * index + 1];
            mesh_.push_back({apply_x(x), apply_y(y), m[0] * x + m[2] * y + m[4],
                             m[1] * x + m[3] * y + m[5], 0.0f, opacity_});
        }
        added += 3;
    }
    runs_.back().count += added;
}

Rect DrawList::apply(const Rect &r) const
{
    return {apply_x(r.x), apply_y(r.y), r.w * transform_.scale, r.h * transform_.scale};
}

void DrawList::set_color(float *out, Color c) const
{
    set4(out, c.r, c.g, c.b, c.a * opacity_);
}

void DrawList::rounded_rect(const Rect &r, float radius, Color fill)
{
    gradient_rect(r, radius, fill, fill);
}

void DrawList::gradient_rect(const Rect &r, float radius, Color top, Color bottom)
{
    Instance &i = append(0);
    const Rect t = apply(r);
    set4(i.rect, t.x, t.y, t.w, t.h);
    set_color(i.color_top, top);
    set_color(i.color_bottom, bottom);
    set4(i.params, radius * transform_.scale, 0.0f, 0.0f, static_cast<float>(Shape::rounded_rect));
}

void DrawList::gradient_rect_h(const Rect &r, float radius, Color left, Color right)
{
    gradient_rect(r, radius, left, right);
    instances_.back().extra[1] = 1.0f; // the shader blends along x instead of y
}

void DrawList::slice(const Rect &r, Color fill)
{
    rounded_rect(r, 0.0f, fill);
    instances_.back().params[1] = -1.0f; // no border: a slice (the shader)
}

void DrawList::slice_h(const Rect &r, Color left, Color right)
{
    gradient_rect_h(r, 0.0f, left, right);
    instances_.back().params[1] = -1.0f;
}

void DrawList::chamfer_rect(const Rect &r, float cut, Color fill, float border, Color border_color)
{
    Instance &i = append(0);
    const Rect t = apply(r);
    set4(i.rect, t.x, t.y, t.w, t.h);
    set_color(i.color_top, fill);
    set_color(i.color_bottom, fill);
    set_color(i.border_color, border_color);
    set4(i.params, cut * transform_.scale, border * transform_.scale, 0.0f,
         static_cast<float>(Shape::chamfer));
}

void DrawList::glow(const Rect &r, float radius, float spread, Color color)
{
    shadow(r, radius, spread, color);
}

void DrawList::arc(float cx, float cy, float radius, float thickness, float start, float sweep,
                   Color color, bool round_caps)
{
    if (sweep <= 0.0f || thickness <= 0.0f)
        return;
    Instance &i = append(0);
    const Rect t = apply({cx - radius, cy - radius, radius * 2.0f, radius * 2.0f});
    set4(i.rect, t.x, t.y, t.w, t.h);
    set_color(i.color_top, color);
    set_color(i.color_bottom, color);
    set4(i.params, start, thickness * transform_.scale, 0.0f, static_cast<float>(Shape::arc));
    set4(i.extra, std::min(sweep, 6.2831853f), round_caps ? 0.0f : 1.0f, 0.0f, 0.0f);
}

void DrawList::bordered_rect(const Rect &r, float radius, Color fill, float border,
                             Color border_color)
{
    Instance &i = append(0);
    const Rect t = apply(r);
    set4(i.rect, t.x, t.y, t.w, t.h);
    set_color(i.color_top, fill);
    set_color(i.color_bottom, fill);
    set_color(i.border_color, border_color);
    set4(i.params, radius * transform_.scale, border * transform_.scale, 0.0f,
         static_cast<float>(Shape::rounded_rect));
}

void DrawList::shadow(const Rect &r, float radius, float softness, Color color)
{
    Instance &i = append(0);
    const Rect t = apply(r);
    set4(i.rect, t.x, t.y, t.w, t.h);
    set_color(i.color_top, color);
    set_color(i.color_bottom, color);
    set4(i.params, radius * transform_.scale, 0.0f, std::max(0.5f, softness * transform_.scale),
         static_cast<float>(Shape::shadow));
}

void DrawList::circle(float cx, float cy, float radius, Color fill)
{
    rounded_rect({cx - radius, cy - radius, radius * 2.0f, radius * 2.0f}, radius, fill);
}

void DrawList::ring(float cx, float cy, float radius, float thickness, Color color)
{
    bordered_rect({cx - radius, cy - radius, radius * 2.0f, radius * 2.0f}, radius,
                  Color{color.r, color.g, color.b, 0.0f}, thickness, color);
}

void DrawList::line(float x1, float y1, float x2, float y2, float thickness, Color color)
{
    Instance &i = append(0);
    const float half = thickness * 0.5f;
    const Rect bounds{std::min(x1, x2) - half, std::min(y1, y2) - half,
                      std::fabs(x2 - x1) + thickness, std::fabs(y2 - y1) + thickness};
    const Rect t = apply(bounds);
    set4(i.rect, t.x, t.y, t.w, t.h);
    set_color(i.color_top, color);
    set_color(i.color_bottom, color);
    set4(i.params, 0.0f, thickness * transform_.scale, 0.0f, static_cast<float>(Shape::capsule));
    set4(i.extra, apply_x(x1), apply_y(y1), apply_x(x2), apply_y(y2));
}

void DrawList::triangle(const Rect &r, Color fill, float outline, float angle)
{
    Instance &i = append(0);
    const Rect t = apply(r);
    set4(i.rect, t.x, t.y, t.w, t.h);
    set_color(i.color_top, fill);
    set_color(i.color_bottom, fill);
    set4(i.params, 0.0f, outline * transform_.scale, 0.0f, static_cast<float>(Shape::triangle));
    i.extra[0] = angle;
}

void DrawList::image_gradient(std::uint32_t texture, const Rect &r, const Rect &uv, Color top,
                              Color bottom, float radius)
{
    image(texture, r, uv, top, radius);
    set_color(instances_.back().color_bottom, bottom);
}

void DrawList::star(float cx, float cy, float radius, Color fill, float outline)
{
    Instance &i = append(0);
    const Rect t = apply({cx - radius, cy - radius, radius * 2.0f, radius * 2.0f});
    set4(i.rect, t.x, t.y, t.w, t.h);
    set_color(i.color_top, fill);
    set_color(i.color_bottom, fill);
    set4(i.params, 0.0f, outline * transform_.scale, 0.0f, static_cast<float>(Shape::star));
}

void DrawList::image(std::uint32_t texture, const Rect &r, const Rect &uv, Color tint, float radius)
{
    Instance &i = append(texture);
    const Rect t = apply(r);
    set4(i.rect, t.x, t.y, t.w, t.h);
    set_color(i.color_top, tint);
    set_color(i.color_bottom, tint);
    set4(i.params, radius * transform_.scale, 0.0f, 0.0f, static_cast<float>(Shape::image));
    set4(i.extra, uv.x, uv.y, uv.x + uv.w, uv.y + uv.h);
}

void DrawList::quad(std::uint32_t texture, const Point (&corners)[4], const Rect &uv, Color top,
                    Color bottom, Point round)
{
    Instance &i = append(texture);
    // The corners ride in the rectangle and border slots, which a quad has
    // no other use for; the shader finds each corner's depth from them.
    set4(i.rect, apply_x(corners[0].x), apply_y(corners[0].y), apply_x(corners[1].x),
         apply_y(corners[1].y));
    set4(i.border_color, apply_x(corners[2].x), apply_y(corners[2].y), apply_x(corners[3].x),
         apply_y(corners[3].y));
    set_color(i.color_top, top);
    set_color(i.color_bottom, bottom);
    set4(i.params, texture != 0 ? 1.0f : 0.0f, std::clamp(round.x, 0.0f, 0.5f),
         std::clamp(round.y, 0.0f, 0.5f), static_cast<float>(Shape::quad));
    set4(i.extra, uv.x, uv.y, uv.x + uv.w, uv.y + uv.h);
}

float DrawList::text(const Font &font, std::uint32_t font_texture, std::string_view text, float x,
                     float baseline, float size, Color color, Align align, float tracking)
{
    glyph_scratch_.clear();
    const float width = font.layout(text, x, baseline, size, align, glyph_scratch_, tracking);
    // A font handle names a slot the shader samples by itself: such glyphs
    // join the current run. Any other texture is bound per run, as images are.
    // A glyph from a fallback face brings that face's atlas and spread.
    for (const GlyphQuad &q : glyph_scratch_)
    {
        const std::uint32_t texture = q.texture != 0 ? q.texture : font_texture;
        const bool slotted = is_font_handle(texture);
        const float slot = slotted ? static_cast<float>(texture & 0xfu) : 0.0f;
        Instance &i = append(slotted ? 0u : texture);
        const Rect t = apply({q.x0, q.y0, q.x1 - q.x0, q.y1 - q.y0});
        set4(i.rect, t.x, t.y, t.w, t.h);
        set_color(i.color_top, color);
        set_color(i.color_bottom, color);
        set4(i.params, q.range * transform_.scale, 0.0f, slot, static_cast<float>(Shape::glyph));
        set4(i.extra, q.u0, q.v0, q.u1, q.v1);
    }
    return width;
}

float DrawList::text_down(const Font &font, std::uint32_t font_texture, std::string_view text,
                          float x, float y, float size, Color color)
{
    const std::size_t first = instances_.size();
    const float length = this->text(font, font_texture, text, 0.0f, 0.0f, size, color);
    for (std::size_t i = 0; i < glyph_scratch_.size(); ++i)
    {
        const GlyphQuad &q = glyph_scratch_[i];
        Instance &glyph = instances_[first + i];
        const Rect r = apply({x - q.y1, y + q.x0, q.y1 - q.y0, q.x1 - q.x0});
        set4(glyph.rect, r.x, r.y, r.w, r.h);
        glyph.params[1] = 1.0f;
    }
    return length;
}

void DrawList::push_clip(const Rect &r)
{
    const Rect transformed = apply(r);
    clips_.push_back(clips_.empty() ? transformed : intersect(clips_.back(), transformed));
}

void DrawList::pop_clip()
{
    if (!clips_.empty())
        clips_.pop_back();
}

void DrawList::push_transform(float scale, float origin_x, float origin_y, float dx, float dy)
{
    transforms_.push_back(transform_);
    // New local mapping: p -> origin + (p - origin) * scale + d, then the parent.
    const float local_dx = origin_x - origin_x * scale + dx;
    const float local_dy = origin_y - origin_y * scale + dy;
    Transform next;
    next.scale = transform_.scale * scale;
    next.dx = transform_.dx + transform_.scale * local_dx;
    next.dy = transform_.dy + transform_.scale * local_dy;
    transform_ = next;
}

void DrawList::pop_transform()
{
    if (!transforms_.empty())
    {
        transform_ = transforms_.back();
        transforms_.pop_back();
    }
}

void DrawList::push_opacity(float opacity)
{
    opacities_.push_back(opacity_);
    opacity_ *= std::clamp(opacity, 0.0f, 1.0f);
}

void DrawList::pop_opacity()
{
    if (!opacities_.empty())
    {
        opacity_ = opacities_.back();
        opacities_.pop_back();
    }
}

Viewport fit_viewport(int surface_width, int surface_height, float virtual_width,
                      float virtual_height)
{
    Viewport viewport;
    const float sx = static_cast<float>(surface_width) / virtual_width;
    const float sy = static_cast<float>(surface_height) / virtual_height;
    viewport.scale = std::min(sx, sy);
    viewport.offset_x = (static_cast<float>(surface_width) - virtual_width * viewport.scale) * 0.5f;
    viewport.offset_y =
        (static_cast<float>(surface_height) - virtual_height * viewport.scale) * 0.5f;
    return viewport;
}

} // namespace hui::gfx
