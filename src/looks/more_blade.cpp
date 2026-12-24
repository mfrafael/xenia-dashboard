// Dashboard looks - Blades's More: the grey blade that slid over the original dashboard.
// Copyright (C) 2026 mfrafael
// SPDX-License-Identifier: GPL-3.0-or-later

#include "looks/more_blade.hpp"

#include "xui/scene.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <initializer_list>
#include <string_view>
#include <utility>

namespace hui::looks::more_blade
{
namespace
{

constexpr const char *kBlade = "blade_grey_rt";
// The size the skin draws a blade at, and where this one's goes: its tab
// begins at 125 down the screen, and the panel ends at 745 at mid height.
constexpr float kBladeW = 200.0f;
constexpr float kBladeH = 770.0f;
constexpr float kScaleX = 2.1f;
constexpr float kScaleY = 2.16f;
constexpr float kAtX = 638.0f;
constexpr float kAtY = -246.0f;
constexpr float kScreen = 1920.0f;
constexpr float kStep = 4.0f;
constexpr float kBelow = 1084.0f;

// The leftmost x of a part of the blade at each height of `down`.
std::vector<float> left_side(const xui::Placed &part, const std::vector<float> &down)
{
    const auto size = [&part](const char *name)
    {
        const xui::Value *v = part.props.find(name);
        return v != nullptr && v->floating() != nullptr ? *v->floating() : 0.0f;
    };
    const xui::Mesh mesh = xui::tessellate(*part.figure, size("Width"), size("Height"), true);
    std::vector<float> out(down.size(), 1e9f);
    const std::size_t n = mesh.xy.size() / 2;
    for (std::size_t i = 0; i < n; ++i)
    {
        const std::size_t j = (i + 1) % n;
        auto a = part.to_screen.apply(mesh.xy[2 * i], mesh.xy[2 * i + 1]);
        auto b = part.to_screen.apply(mesh.xy[2 * j], mesh.xy[2 * j + 1]);
        if (a[1] > b[1])
            std::swap(a, b);
        for (std::size_t k = 0; k < down.size(); ++k)
        {
            const float y = (down[k] - kAtY) / kScaleY;
            if (y < a[1] || y >= b[1])
                continue;
            const float x = a[0] + (b[0] - a[0]) * (y - a[1]) / (b[1] - a[1]);
            out[k] = std::min(out[k], kAtX + x * kScaleX);
        }
    }
    return out;
}

// The same side of a part as one line, from its bottom up, between a little
// under the screen and a little over it.
std::vector<RimPoint> left_line(const xui::Placed &part)
{
    const auto size = [&part](const char *name)
    {
        const xui::Value *v = part.props.find(name);
        return v != nullptr && v->floating() != nullptr ? *v->floating() : 0.0f;
    };
    const xui::Mesh mesh = xui::tessellate(*part.figure, size("Width"), size("Height"), true);
    const std::size_t n = mesh.xy.size() / 2;
    if (n < 4)
        return {};
    std::vector<RimPoint> all;
    std::size_t top = 0;
    std::size_t bottom = 0;
    for (std::size_t i = 0; i < n; ++i)
    {
        const auto at = part.to_screen.apply(mesh.xy[2 * i], mesh.xy[2 * i + 1]);
        all.push_back({kAtX + at[0] * kScaleX, kAtY + at[1] * kScaleY});
        const auto further = [&](std::size_t than, float way)
        {
            const float by = (all[i].y - all[than].y) * way;
            return by > 0.5f || (by > -0.5f && all[i].x < all[than].x);
        };
        if (further(top, -1.0f))
            top = i;
        if (further(bottom, 1.0f))
            bottom = i;
    }
    // Of the two ways round from its bottom to its top, the one more left.
    std::vector<RimPoint> best;
    float best_x = 1e9f;
    for (const std::size_t step : {std::size_t{1}, n - 1})
    {
        std::vector<RimPoint> way;
        float sum = 0.0f;
        for (std::size_t i = bottom;; i = (i + step) % n)
        {
            way.push_back(all[i]);
            sum += all[i].x;
            if (i == top)
                break;
        }
        if (const float mean = sum / static_cast<float>(way.size()); mean < best_x)
        {
            best_x = mean;
            best = std::move(way);
        }
    }
    constexpr float kOver = 60.0f;
    constexpr float kNear = 1.5f; // closer points only bend the line
    std::vector<RimPoint> line;
    for (const RimPoint &point : best)
    {
        if (point.y < -kOver || point.y > kBelow + kOver)
            continue;
        if (line.empty() || std::hypot(point.x - line.back().x, point.y - line.back().y) >= kNear)
            line.push_back(point);
    }
    for (std::size_t i = 0; i < line.size(); ++i)
    {
        const RimPoint &from = line[i > 0 ? i - 1 : 0];
        const RimPoint &to = line[std::min(i + 1, line.size() - 1)];
        const float length = std::max(0.001f, std::hypot(to.x - from.x, to.y - from.y));
        line[i].out_x = -(to.y - from.y) / length;
        line[i].out_y = (to.x - from.x) / length;
    }
    return line;
}

struct Stop
{
    float at;
    std::uint32_t colour;
    float alpha = 1.0f;
};

// What lies between two lines that go down the screen, filled from its
// first height (0) to its last (1), or across from x0 to x1.
void fill(gfx::DrawList &list, Side from, const std::vector<Edge> &sides,
          std::initializer_list<Stop> stops)
{
    if (sides.size() < 2)
        return;
    std::vector<float> xy;
    std::vector<std::uint32_t> indices;
    for (const Edge &side : sides)
    {
        const auto at = static_cast<std::uint32_t>(xy.size() / 2);
        if (from == Side::left)
            xy.insert(xy.end(), {side.left, side.y, side.right, side.y});
        else
            xy.insert(xy.end(), {kScreen - side.right, side.y, kScreen - side.left, side.y});
        if (at > 0)
            indices.insert(indices.end(), {at - 2, at - 1, at, at - 1, at + 1, at});
    }
    gfx::Gradient gradient;
    for (const Stop &stop : stops)
    {
        gradient.position[gradient.stops] = stop.at;
        gradient.color[gradient.stops++] = gfx::Color::rgb(stop.colour, stop.alpha);
    }
    const float top = sides.front().y;
    const float tall = std::max(1.0f, sides.back().y - top);
    const float down[6] = {0.0f, 0.0f, 1.0f / tall, 0.0f, -top / tall, 0.0f};
    std::copy(down, down + 6, gradient.to_gradient);
    list.gradient_mesh(xy.data(), indices.data(), static_cast<int>(indices.size()),
                       static_cast<int>(xy.size() / 2), gradient, gfx::Blend::normal);
}

// The bright edge of the tab. The skin makes it of eleven short lines, whose
// ends showed at this size (owner, 2026-12-18): here it is one, in narrow
// bands side by side, its greys those lines had.
void draw_rim(gfx::DrawList &list, Side from, const std::vector<RimPoint> &rim)
{
    struct Tone
    {
        float out;
        float grey;
        float alpha;
    };
    static constexpr Tone kTones[] = {
        {-4.5f, 0.60f, 0.0f}, {-1.5f, 0.56f, 1.0f}, {3.0f, 0.99f, 1.0f}, {5.5f, 0.99f, 0.0f}};
    constexpr float kBand = 0.5f;
    constexpr int kBands = 20;
    std::vector<std::uint32_t> indices;
    for (std::uint32_t at = 2; at < 2 * rim.size(); at += 2)
        indices.insert(indices.end(), {at - 2, at - 1, at, at - 1, at + 1, at});
    std::vector<float> xy;
    for (int band = 0; band < kBands; ++band)
    {
        const float inner = kTones[0].out + kBand * static_cast<float>(band);
        const float middle = inner + kBand / 2.0f;
        const Tone *to = kTones + 1;
        while (to->out < middle)
            ++to;
        const Tone &past = to[-1];
        const float part = (middle - past.out) / (to->out - past.out);
        const float grey = past.grey + (to->grey - past.grey) * part;
        gfx::Gradient tone;
        tone.stops = 1;
        tone.color[0] = {grey, grey, grey, past.alpha + (to->alpha - past.alpha) * part};
        xy.clear();
        for (const RimPoint &point : rim)
        {
            for (const float out : {inner, inner + kBand})
            {
                const float x = point.x + point.out_x * out;
                xy.push_back(from == Side::left ? x : kScreen - x);
                xy.push_back(point.y + point.out_y * out);
            }
        }
        list.gradient_mesh(xy.data(), indices.data(), static_cast<int>(indices.size()),
                           static_cast<int>(xy.size() / 2), tone, gfx::Blend::normal);
    }
}

// The dark bar at the top, or the bottom: its inner corner is round.
std::vector<Edge> bar(const std::vector<Edge> &edges, bool top, float wider)
{
    constexpr float kRoundX = 74.0f;
    constexpr float kRoundY = 52.0f;
    const float flat_ends = 704.0f + wider;
    const float inner = top ? kHeaderEnd : kFooterTop;
    std::vector<Edge> out;
    const auto add = [&](float y, float panel)
    {
        const float into = kRoundY - std::abs(inner - y); // into the corner
        float right = panel + 4.0f;
        if (into > 0.0f)
        {
            const float part = into / kRoundY;
            right = std::min(right, flat_ends + kRoundX * std::sqrt(1.0f - part * part));
        }
        out.push_back({y, -40.0f, right});
    };
    if (!top)
        add(inner, flat_ends);
    for (const Edge &edge : edges)
    {
        if (top ? edge.y < inner : edge.y > inner)
            add(edge.y, edge.left);
    }
    if (top)
        add(inner, flat_ends);
    return out;
}

} // namespace

Shape shape(const xui::Scene &scene, float wider)
{
    Shape shape;
    shape.wider = wider;
    std::vector<float> down;
    for (float y = -kStep; y <= kBelow; y += kStep)
        down.push_back(y);
    std::vector<float> left(down.size(), 1e9f);
    std::vector<float> right(down.size(), 1e9f);
    for (const xui::Placed &part : scene.flatten_visual(kBlade, kBladeW, kBladeH, 0))
    {
        if (part.figure == nullptr)
            continue;
        if (part.element->id() == "back2")
            left = left_side(part, down);
        else if (part.element->id() == "blade face")
        {
            right = left_side(part, down);
            shape.rim = left_line(part);
        }
    }
    for (std::size_t i = 0; i < down.size(); ++i)
    {
        const bool known = left[i] < 1e8f && right[i] < 1e8f;
        shape.edges.push_back({down[i], known ? left[i] : 760.0f, known ? right[i] : 830.0f});
    }
    if (shape.rim.size() < 2)
        shape.rim = {{830.0f, kBelow, 1.0f, 0.0f}, {830.0f, -kStep, 1.0f, 0.0f}};
    for (Edge &edge : shape.edges)
    {
        edge.left += wider;
        edge.right += wider;
    }
    for (RimPoint &point : shape.rim)
        point.x += wider;
    return shape;
}

void draw(gfx::DrawList &list, const xui::Painter &painter, const Shape &shape, Side side)
{
    const std::vector<Edge> &edges = shape.edges;
    // Its shadow on the dashboard, then the brushed panel, a little under
    // the blade.
    std::vector<Edge> panel;
    constexpr int kShades = 14;
    for (int i = 0; i < kShades; ++i)
    {
        constexpr float kWide = 2.0f;
        const float left = 1.0f - static_cast<float>(i) / static_cast<float>(kShades);
        panel = edges;
        for (Edge &edge : panel)
        {
            edge.left = edge.right + kWide * static_cast<float>(i);
            edge.right = edge.left + kWide;
        }
        fill(list, side, panel, {{0.0f, 0x000000, 0.42f * left * left}});
    }
    panel = edges;
    for (Edge &edge : panel)
    {
        edge.right = edge.left + 4.0f;
        edge.left = -40.0f;
    }
    fill(list, side, panel,
         {{0.0f, 0xb4b5b4},
          {0.18f, 0xc3c4c3},
          {0.45f, 0xcfd0cf},
          {0.8f, 0xbebfbe},
          {1.0f, 0xb0b1b0}});
    // Brushed across: faint lines, lighter and darker, always the same.
    std::uint32_t noise = 360u;
    for (float y = kHeaderEnd; y < kFooterTop; y += 3.0f)
    {
        noise = noise * 1664525u + 1013904223u;
        const float shade = static_cast<float>(noise >> 24) / 255.0f - 0.5f;
        const float start = static_cast<float>((noise >> 8) & 0xff) * 1.6f - 40.0f;
        const auto row = static_cast<std::size_t>((y + kStep) / kStep);
        const float end = row < edges.size() ? edges[row].left : 740.0f;
        const gfx::Color ink =
            gfx::Color::rgb(shade > 0.0f ? 0xffffff : 0x000000, std::abs(shade) * 0.11f);
        gfx::Color gone = ink;
        gone.a = 0.0f;
        const float half = (end - start) * 0.5f;
        const float x = side == Side::left ? start : kScreen - end;
        list.gradient_rect_h({x, y, half, 2.0f}, 0.0f, gone, ink);
        list.gradient_rect_h({x + half, y, half, 2.0f}, 0.0f, ink, gone);
    }
    const std::vector<Edge> top = bar(edges, true, shape.wider);
    const std::vector<Edge> bottom = bar(edges, false, shape.wider);
    // A light line where each bar meets the panel, then the bar.
    const auto lit = [&list, side](std::vector<Edge> sides, float by)
    {
        for (Edge &edge : sides)
        {
            edge.y += by;
            edge.right += 1.5f;
        }
        fill(list, side, sides, {{0.0f, 0xffffff, 0.75f}});
    };
    lit(top, 2.5f);
    fill(list, side, top,
         {{0.0f, 0x4d504b}, {0.45f, 0x8d908c}, {0.75f, 0x7b7e7a}, {1.0f, 0x656865}});
    lit(bottom, -2.5f);
    fill(list, side, bottom,
         {{0.0f, 0x6c706c}, {0.35f, 0x7f837f}, {0.8f, 0x8f928f}, {1.0f, 0x7d807d}});
    // The blade's tab, in its own greys, under its rim.
    fill(list, side, edges,
         {{0.0f, 0xd9dbdc},
          {0.12f, 0xc2c4c6},
          {0.45f, 0xe4e4e4},
          {0.8f, 0xc9cbcd},
          {1.0f, 0xd6d8da}});
    static const xui::Overrides kNoFace = []
    {
        xui::Overrides o;
        o.hidden = {"back2", "blade face", "inner1", "inner2", "reveal2"};
        return o;
    }();
    const float across = side == Side::left ? kScaleX : -kScaleX;
    const float at = (side == Side::left ? kAtX : kAtX - kScreen) + shape.wider;
    painter.draw_visual(list, kBlade, at / kScaleX, kAtY / kScaleY, kBladeW, kBladeH, 0, across,
                        kScaleY, kNoFace);
    draw_rim(list, side, shape.rim);
}

} // namespace hui::looks::more_blade
