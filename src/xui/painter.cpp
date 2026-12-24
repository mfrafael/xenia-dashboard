// Dashboard looks - Draws the dashboard's scene: figures as gradient meshes.
// Copyright (C) 2026 mfrafael
// SPDX-License-Identifier: GPL-3.0-or-later

#include "xui/painter.hpp"

#include "gfx/draw_list.hpp"
#include "gfx/triangulate.hpp"

#include <algorithm>
#include <cmath>
#include <utility>

namespace hui::xui
{

namespace
{

constexpr int kCurveSteps = 16;
constexpr float kPi = 3.14159265358979f;

Transform2D make(float a, float b, float c, float d, float tx, float ty)
{
    Transform2D t;
    t.a = a;
    t.b = b;
    t.c = c;
    t.d = d;
    t.tx = tx;
    t.ty = ty;
    return t;
}

bool invert(const Transform2D &m, Transform2D *out)
{
    const float det = m.a * m.d - m.b * m.c;
    if (std::fabs(det) < 1e-12f)
        return false;
    const float a = m.d / det;
    const float b = -m.b / det;
    const float c = -m.c / det;
    const float d = m.a / det;
    *out = make(a, b, c, d, -(a * m.tx + c * m.ty), -(b * m.tx + d * m.ty));
    return true;
}

float num(const Props &p, const char *name, float fallback)
{
    const Value *v = p.find(name);
    return v && v->floating() ? *v->floating() : fallback;
}

gfx::Color colour(const Argb &c)
{
    return {static_cast<float>(c.r) / 255.0f, static_cast<float>(c.g) / 255.0f,
            static_cast<float>(c.b) / 255.0f, static_cast<float>(c.a) / 255.0f};
}

} // namespace

// XUI's blend modes, read from how the dashboard uses them: 2 lays the
// open blade's colour over the grey swirl (multiply: the coloured swirl of
// the original), 3 adds the swirl's white rings, 4 takes its dark ones
// away, 5 lays the white veils on (added: drawn plain or not at all, the
// blade colour comes out far darker than in the video). 0 inherits, 1 is
// plain.
gfx::Blend blend_of(int mode)
{
    switch (mode)
    {
    case 2:
        return gfx::Blend::multiply;
    case 3:
        return gfx::Blend::additive;
    case 4:
        return gfx::Blend::subtract;
    case 5:
        return gfx::Blend::additive;
    default:
        return gfx::Blend::normal;
    }
}

// From the figure's own coordinates (0..width, 0..height) to the
// gradient's: centred on the box (-0.5..0.5), then stretched by Scale,
// turned by Rotation (degrees) and moved by Translation, in that order.
// A linear gradient's t is the first coordinate + 0.5 (the box's left edge
// at 0 before turning); a radial one's is the distance from the centre
// times kRadial (the box's half-width at 1). Read from the dashboard:
// this way its colour bands and blade shading run along their shapes.
constexpr float kRadial = 2.0f;

namespace
{

Transform2D box_to_gradient(const Props &fill, float width, float height, bool radial)
{
    std::array<float, 3> move{0, 0, 0};
    std::array<float, 3> stretch{1, 1, 1};
    if (const Value *v = fill.find("Translation"); v && v->vector())
        move = *v->vector();
    if (const Value *v = fill.find("Scale"); v && v->vector())
        stretch = *v->vector();
    const float angle = num(fill, "Rotation", 0.0f) * kPi / 180.0f;
    const Transform2D centre =
        make(1.0f / std::max(width, 1e-6f), 0, 0, 1.0f / std::max(height, 1e-6f), -0.5f, -0.5f);
    const Transform2D grow = make(stretch[0], 0, 0, stretch[1], 0, 0);
    const Transform2D turn =
        make(std::cos(angle), std::sin(angle), -std::sin(angle), std::cos(angle), 0, 0);
    const Transform2D shift = make(1, 0, 0, 1, move[0], move[1]);
    const Transform2D unit =
        radial ? make(kRadial, 0, 0, kRadial, 0, 0) : make(1, 0, 0, 1, 0.5f, 0);
    return centre.then(grow).then(turn).then(shift).then(unit);
}

bool stops_of(const Props &fill, gfx::Gradient *out)
{
    const Value *type = fill.find("FillType");
    const std::uint32_t kind = type && type->unsigned_() ? *type->unsigned_() : 1;
    // 0 none; 4 a picture (TextureFileName, from shrdres.xzp: not drawn yet).
    if (kind == 0 || kind > 3)
        return false;
    const Value *g = fill.find("Gradient");
    const Props *gradient = g ? g->object() : nullptr;
    if (kind == 1 || !gradient)
    {
        const Value *c = fill.find("FillColor");
        out->stops = 1;
        out->position[0] = 0.0f;
        out->color[0] = c && c->color() ? colour(*c->color()) : gfx::Color{1, 1, 1, 1};
        return true;
    }
    const Value *radial = gradient->find("Radial");
    out->radial = kind == 3 || (radial && radial->boolean() && *radial->boolean());
    const Value *pos = gradient->find("StopPos");
    const Value *col = gradient->find("StopColor");
    const List *positions = pos ? pos->list() : nullptr;
    const List *colours = col ? col->list() : nullptr;
    if (!positions || !colours)
        return false;
    const int n = static_cast<int>(std::min(
        {positions->size(), colours->size(), static_cast<std::size_t>(gfx::kGradientStops)}));
    if (n < 1)
        return false;
    out->stops = n;
    for (int i = 0; i < n; ++i)
    {
        const Value &p = (*positions)[static_cast<std::size_t>(i)];
        const Value &c = (*colours)[static_cast<std::size_t>(i)];
        out->position[i] = p.floating() ? *p.floating() : 0.0f;
        out->color[i] = c.color() ? colour(*c.color()) : gfx::Color{};
    }
    return true;
}

} // namespace

bool gradient_of(const Props &fill, float width, float height, gfx::Gradient *out)
{
    if (!stops_of(fill, out))
        return false;
    const Transform2D g = box_to_gradient(fill, width, height, out->radial);
    out->to_gradient[0] = g.a;
    out->to_gradient[1] = g.b;
    out->to_gradient[2] = g.c;
    out->to_gradient[3] = g.d;
    out->to_gradient[4] = g.tx;
    out->to_gradient[5] = g.ty;
    return true;
}

Mesh tessellate(const Figure &figure, float width, float height, bool closed)
{
    Mesh mesh;
    const std::size_t n = figure.points.size();
    if (n < 3 || figure.box_w <= 0.0f || figure.box_h <= 0.0f)
        return mesh;
    const float kx = width / figure.box_w;
    const float ky = height / figure.box_h;
    std::vector<float> &xy = mesh.xy;
    xy.push_back(figure.points[0][0] * kx);
    xy.push_back(figure.points[0][1] * ky);
    const std::size_t segments = closed ? n : n - 1;
    for (std::size_t i = 0; i < segments; ++i)
    {
        const auto &a = figure.points[i];
        const auto &b = figure.points[(i + 1) % n];
        for (int step = 1; step <= kCurveSteps; ++step)
        {
            if (closed && i + 1 == segments && step == kCurveSteps)
                break; // back at the first point
            const float t = static_cast<float>(step) / kCurveSteps;
            const float u = 1.0f - t;
            const float w0 = u * u * u, w1 = 3 * u * u * t, w2 = 3 * u * t * t, w3 = t * t * t;
            xy.push_back((w0 * a[0] + w1 * a[2] + w2 * a[4] + w3 * b[0]) * kx);
            xy.push_back((w0 * a[1] + w1 * a[3] + w2 * a[5] + w3 * b[1]) * ky);
        }
    }
    gfx::triangulate(xy.data(), static_cast<int>(xy.size() / 2), mesh.indices);
    return mesh;
}

void grow(std::vector<float> &xy, float by)
{
    const std::size_t n = xy.size() / 2;
    if (n < 3)
        return;
    float area = 0.0f;
    for (std::size_t i = 0, j = n - 1; i < n; j = i++)
        area += xy[2 * j] * xy[2 * i + 1] - xy[2 * i] * xy[2 * j + 1];
    const float out = area < 0.0f ? -by : by;
    const float first[2] = {xy[0], xy[1]};
    float before[2] = {xy[2 * n - 2], xy[2 * n - 1]};
    for (std::size_t i = 0; i < n; ++i)
    {
        const float here[2] = {xy[2 * i], xy[2 * i + 1]};
        const float *after = i + 1 < n ? &xy[2 * i + 2] : first;
        const float dx = after[0] - before[0];
        const float dy = after[1] - before[1];
        const float length = std::hypot(dx, dy);
        if (length > 0.0f)
        {
            xy[2 * i] += dy / length * out;
            xy[2 * i + 1] -= dx / length * out;
        }
        before[0] = here[0];
        before[1] = here[1];
    }
}

const Mesh &Painter::mesh(const Figure &figure, bool closed) const
{
    const auto key = std::make_pair(&figure, closed);
    auto it = meshes_.find(key);
    if (it == meshes_.end())
        it = meshes_.emplace(key, tessellate(figure, figure.box_w, figure.box_h, closed)).first;
    return it->second;
}

std::vector<TextBox> Painter::texts(int frame, const Overrides &overrides, float scale_x,
                                    float scale_y) const
{
    const Transform2D canvas = make(scale_x, 0, 0, scale_y, 0, 0);
    std::vector<TextBox> out;
    for (const Placed &p : scene_.flatten(frame, overrides))
    {
        if (p.element->cls != "XuiText" || p.opacity <= 0.0f)
            continue;
        const Value *text = p.props.find("Text");
        if (!text || !text->string() || text->string()->empty())
            continue;
        const Transform2D to_canvas = p.to_screen.then(canvas);
        // XUI sizes text in points (4/3 of a pixel) and sets a line at the
        // top of its box: the line's middle is half a line (0.65 of the
        // size) down. Both measured against the reference video's names.
        const float pixels = num(p.props, "PointSize", 14.0f) * 4.0f / 3.0f;
        const float middle = pixels * 0.65f;
        TextBox box;
        box.id = std::string(p.element->id());
        box.text = *text->string();
        const auto start = to_canvas.apply(0.0f, middle);
        const auto along = to_canvas.apply(1.0f, middle);
        const auto up = to_canvas.apply(0.0f, middle + 1.0f);
        box.x = start[0];
        box.y = start[1];
        const float run = std::hypot(along[0] - start[0], along[1] - start[1]);
        box.dx = run > 0.0f ? (along[0] - start[0]) / run : 1.0f;
        box.dy = run > 0.0f ? (along[1] - start[1]) / run : 0.0f;
        box.size = pixels * std::hypot(up[0] - start[0], up[1] - start[1]);
        const Value *c = p.props.find("TextColor");
        box.colour = c && c->color() ? colour(*c->color()) : gfx::Color{1, 1, 1, 1};
        box.colour.a *= p.opacity;
        const Value *s = p.props.find("DropShadowColor");
        box.shadow = s && s->color() ? colour(*s->color()) : gfx::Color{0, 0, 0, 0};
        box.shadow.a *= p.opacity;
        out.push_back(std::move(box));
    }
    return out;
}

void Painter::draw(gfx::DrawList &list, int frame, const Overrides &overrides, float scale_x,
                   float scale_y, int visual_frame) const
{
    draw_placed(list, scene_.flatten(frame, overrides, visual_frame),
                make(scale_x, 0, 0, scale_y, 0, 0));
}

void Painter::draw_visual(gfx::DrawList &list, std::string_view visual, float x, float y,
                          float width, float height, int frame, float scale_x, float scale_y,
                          const Overrides &overrides) const
{
    draw_placed(list, scene_.flatten_visual(visual, width, height, frame, overrides),
                make(scale_x, 0, 0, scale_y, x * scale_x, y * scale_y));
}

namespace
{

// The scene's shapes meet edge to edge, some a fraction of a pixel short: a
// blade's colour passed the face that covers it and showed as a dashed line.
// What hides all under it is drawn this much larger, in canvas pixels.
constexpr float kOverlap = 0.3f;

bool covers(const gfx::Gradient &gradient, const Placed &p)
{
    return p.opacity >= 1.0f && blend_of(p.blend) == gfx::Blend::normal &&
           std::all_of(gradient.color, gradient.color + gradient.stops,
                       [](const gfx::Color &c) { return c.a >= 1.0f; });
}

} // namespace

void Painter::draw_placed(gfx::DrawList &list, const std::vector<Placed> &placed,
                          const Transform2D &canvas) const
{
    for (const Placed &p : placed)
    {
        if (!p.figure || p.opacity <= 0.0f)
            continue;
        const Value *fill_value = p.props.find("Fill");
        const Props *fill = fill_value ? fill_value->object() : nullptr;
        if (!fill)
            continue;
        const float width = num(p.props, "Width", 60.0f);
        const float height = num(p.props, "Height", 30.0f);
        const Value *closed_value = p.props.find("Closed");
        const bool closed = !closed_value || !closed_value->boolean() || *closed_value->boolean();
        gfx::Gradient gradient;
        if (!gradient_of(*fill, width, height, &gradient))
            continue;
        const Mesh &m = mesh(*p.figure, closed);
        if (m.indices.empty())
            continue;
        const float kx = width / p.figure->box_w;
        const float ky = height / p.figure->box_h;
        const Transform2D to_canvas = p.to_screen.then(canvas);
        Transform2D back;
        if (!invert(to_canvas, &back))
            continue;
        const float *box = gradient.to_gradient;
        const Transform2D g = back.then(make(box[0], box[1], box[2], box[3], box[4], box[5]));
        gradient.to_gradient[0] = g.a;
        gradient.to_gradient[1] = g.b;
        gradient.to_gradient[2] = g.c;
        gradient.to_gradient[3] = g.d;
        gradient.to_gradient[4] = g.tx;
        gradient.to_gradient[5] = g.ty;
        scratch_.resize(m.xy.size());
        for (std::size_t i = 0; i + 1 < m.xy.size(); i += 2)
        {
            const auto on = p.point(m.xy[i] * kx, m.xy[i + 1] * ky);
            const auto at = canvas.apply(on[0], on[1]);
            scratch_[i] = at[0];
            scratch_[i + 1] = at[1];
        }
        if (covers(gradient, p))
            grow(scratch_, kOverlap);
        const bool fade = p.opacity < 1.0f;
        if (fade)
            list.push_opacity(p.opacity);
        list.gradient_mesh(scratch_.data(), m.indices.data(), static_cast<int>(m.indices.size()),
                           static_cast<int>(scratch_.size() / 2), gradient, blend_of(p.blend));
        if (fade)
            list.pop_opacity();
    }
}

namespace
{
Scene &dashboard_scene()
{
    static Scene scene;
    return scene;
}
} // namespace

bool load_dashboard(const std::string &assets)
{
    std::string error;
    return dashboard_scene().load(assets + "/looks/blades", &error);
}

const Scene &dashboard()
{
    return dashboard_scene();
}

} // namespace hui::xui
