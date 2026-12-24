// Dashboard looks - Figures turned into gradient meshes.
// Copyright (C) 2026 mfrafael
// SPDX-License-Identifier: GPL-3.0-or-later

#include "xui/painter.hpp"

#include "gfx/draw_list.hpp"
#include "looks/blades.hpp"

#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <array>
#include <memory>
#include <string>

#ifndef HUI_SOURCE_DIR
#define HUI_SOURCE_DIR "."
#endif

namespace
{

using hui::xui::Figure;
using hui::xui::tessellate;

Figure square()
{
    Figure f;
    f.box_w = 10;
    f.box_h = 10;
    // Straight edges: each control point on its own point.
    for (auto [x, y] : {std::pair{0.f, 0.f}, {10.f, 0.f}, {10.f, 10.f}, {0.f, 10.f}})
        f.points.push_back({x, y, x, y, x, y});
    return f;
}

TEST(XuiPainter, TessellatesASquareFigure)
{
    const auto mesh = tessellate(square(), 20, 20, true);
    ASSERT_FALSE(mesh.xy.empty());
    float lo = 1e9f;
    float hi = -1e9f;
    for (float v : mesh.xy)
    {
        lo = std::min(lo, v);
        hi = std::max(hi, v);
    }
    EXPECT_NEAR(lo, 0.0f, 1e-4f);
    EXPECT_NEAR(hi, 20.0f, 1e-4f);
    EXPECT_GE(mesh.indices.size(), 6u);
    EXPECT_EQ(mesh.indices.size() % 3, 0u);
}

TEST(XuiPainter, AnOutlineGrowsOnEverySideWhicheverWayItRuns)
{
    // Edges with a point in their middle, which moves straight out.
    std::vector<float> xy = {0, 0, 5, 0, 10, 0, 10, 5, 10, 10, 5, 10, 0, 10, 0, 5};
    std::vector<float> turned;
    for (std::size_t i = xy.size(); i > 0; i -= 2)
        turned.insert(turned.end(), {xy[i - 2], xy[i - 1]});
    for (std::vector<float> *outline : {&xy, &turned})
    {
        hui::xui::grow(*outline, 0.5f);
        const auto [lo, hi] = std::minmax_element(outline->begin(), outline->end());
        EXPECT_FLOAT_EQ(*lo, -0.5f);
        EXPECT_FLOAT_EQ(*hi, 10.5f);
    }
}

// On Apps the blade's colour passed the edge of the face over it by a sixth
// of a pixel: a dashed blue line along Emulators' blade (owner, 2026-12-18).
TEST(XuiPainter, ABladesFaceCoversTheColourUnderIt)
{
    ASSERT_TRUE(hui::xui::load_dashboard(HUI_SOURCE_DIR "/assets"));
    const hui::xui::Scene &scene = hui::xui::dashboard();
    const hui::xui::Painter painter(scene);
    constexpr float kScale = 1920.0f / 1120.0f;
    hui::gfx::DrawList list;
    painter.draw(list, scene.frame_of(hui::looks::blades::rest_frame(3)),
                 hui::looks::blades::overrides_for(3), kScale, kScale);
    const auto &mesh = list.mesh_vertices();
    const float x = 330.25f;
    const float y = 480.25f;
    bool tinted = false; // the colour, drawn over half of what is under it
    bool covered = false;
    for (const hui::gfx::Run &run : list.runs())
    {
        if (!run.mesh || run.gradient == hui::gfx::kNoGradient)
            continue;
        const hui::gfx::Gradient &g = list.gradients()[run.gradient];
        bool solid = run.blend == hui::gfx::Blend::normal;
        for (int i = 0; i < g.stops; ++i)
            solid = solid && g.color[i].a >= 1.0f;
        for (std::uint32_t i = run.first; i + 2 < run.first + run.count; i += 3)
        {
            const auto side = [&](std::uint32_t p, std::uint32_t q)
            {
                return (mesh[q].x - mesh[p].x) * (y - mesh[p].y) -
                       (mesh[q].y - mesh[p].y) * (x - mesh[p].x);
            };
            const float a = side(i, i + 1);
            const float b = side(i + 1, i + 2);
            const float c = side(i + 2, i);
            if (!((a > 0 && b > 0 && c > 0) || (a < 0 && b < 0 && c < 0)) || !solid)
                continue;
            covered = mesh[i].a >= 1.0f;
            tinted = tinted || !covered;
        }
    }
    EXPECT_TRUE(tinted);
    EXPECT_TRUE(covered);
}

TEST(XuiPainter, CurvesLeaveEachPointByItsOwnTwoControls)
{
    // A point is its anchor, then the two controls of the curve that leaves
    // it: here the first edge bows out to y = -7.5 (three quarters of its
    // controls' -10) and comes back; the next point's controls play no part.
    Figure f;
    f.box_w = 10;
    f.box_h = 10;
    f.points.push_back({0, 0, 0, -10, 10, -10});
    f.points.push_back({10, 0, 10, 0, 10, 10});
    f.points.push_back({10, 10, 10, 10, 0, 10});
    f.points.push_back({0, 10, 0, 10, 0, 0});
    const auto mesh = tessellate(f, 10, 10, true);
    float lowest = 0.0f;
    for (std::size_t i = 1; i < mesh.xy.size(); i += 2)
        lowest = std::min(lowest, mesh.xy[i]);
    EXPECT_NEAR(lowest, -7.5f, 0.1f);
}

TEST(XuiPainter, DegenerateFigureDrawsNothing)
{
    Figure f;
    f.box_w = 10;
    f.box_h = 10;
    f.points.push_back({0, 0, 0, 0, 0, 0});
    f.points.push_back({5, 5, 5, 5, 5, 5});
    EXPECT_TRUE(tessellate(f, 10, 10, true).indices.empty());
    EXPECT_TRUE(tessellate(Figure{}, 10, 10, true).indices.empty());
}

TEST(XuiPainter, DrawsTheBladesScene)
{
    hui::xui::Scene scene;
    std::string error;
    ASSERT_TRUE(scene.load(std::string(HUI_SOURCE_DIR) + "/assets/looks/blades", &error)) << error;
    const hui::xui::Painter painter(scene);
    hui::gfx::DrawList list;
    painter.draw(list, 21, {}, 1920.0f / 1120.0f, 1080.0f / 770.0f);
    int gradient_runs = 0;
    for (const auto &run : list.runs())
        gradient_runs += run.gradient != hui::gfx::kNoGradient;
    EXPECT_GT(gradient_runs, 10);
    for (const auto &v : list.mesh_vertices())
        ASSERT_TRUE(std::isfinite(v.x) && std::isfinite(v.y) && std::isfinite(v.r));
}

TEST(XuiPainter, KeepsOneOutlinePerFigureWhileTheSwirlMoves)
{
    // The swirl's thing3 changes size every frame; its outline is kept once
    // and sized when drawn, or the cache would grow by a mesh a frame.
    hui::xui::Scene scene;
    std::string error;
    ASSERT_TRUE(scene.load(std::string(HUI_SOURCE_DIR) + "/assets/looks/blades", &error)) << error;
    const hui::xui::Painter painter(scene);
    hui::gfx::DrawList list;
    painter.draw(list, 21, {}, 1.0f, 1.0f, 0);
    const std::size_t first = painter.outlines_kept();
    for (int frame = 1; frame < 60; ++frame)
    {
        list.clear();
        painter.draw(list, 21, {}, 1.0f, 1.0f, frame * 5);
    }
    EXPECT_EQ(painter.outlines_kept(), first);
}

} // namespace

namespace fills
{

using hui::xui::Props;
using hui::xui::Value;

Value number(float f)
{
    Value v;
    v.v = f;
    return v;
}

Value whole(std::uint32_t n)
{
    Value v;
    v.v = n;
    return v;
}

Value triple(float x, float y)
{
    Value v;
    v.v = std::array<float, 3>{x, y, 1.0f};
    return v;
}

// A two-stop fill of the given type, turned by rotation degrees.
Props fill(std::uint32_t type, float rotation)
{
    auto stops = std::make_shared<hui::xui::List>();
    stops->push_back(number(0.0f));
    stops->push_back(number(1.0f));
    Value positions;
    positions.v = stops;
    auto colours = std::make_shared<hui::xui::List>();
    for (int i = 0; i < 2; ++i)
    {
        Value c;
        c.v = hui::xui::Argb{255, 255, 255, 255};
        colours->push_back(c);
    }
    Value tints;
    tints.v = colours;
    auto gradient = std::make_shared<Props>();
    gradient->set("NumStops", whole(2));
    gradient->set("StopPos", positions);
    gradient->set("StopColor", tints);
    if (type == 3)
    {
        Value yes;
        yes.v = true;
        gradient->set("Radial", yes);
    }
    Value g;
    g.v = gradient;
    Props p;
    p.set("FillType", whole(type));
    p.set("Gradient", g);
    p.set("Rotation", number(rotation));
    return p;
}

float t_at(const hui::gfx::Gradient &g, float x, float y)
{
    const float *m = g.to_gradient;
    const float u = m[0] * x + m[2] * y + m[4];
    const float v = m[1] * x + m[3] * y + m[5];
    return g.radial ? std::sqrt(u * u + v * v) : u;
}

TEST(XuiFill, LinearRunsLeftToRightUnturned)
{
    hui::gfx::Gradient g;
    ASSERT_TRUE(hui::xui::gradient_of(fill(2, 0.0f), 100.0f, 50.0f, &g));
    EXPECT_NEAR(t_at(g, 0.0f, 25.0f), 0.0f, 1e-4f);
    EXPECT_NEAR(t_at(g, 100.0f, 25.0f), 1.0f, 1e-4f);
    EXPECT_NEAR(t_at(g, 50.0f, 0.0f), t_at(g, 50.0f, 50.0f), 1e-4f);
}

TEST(XuiFill, QuarterTurnRunsDownTheBox)
{
    // The dashboard's colour bands are turned -90: they must change from
    // top to bottom and not from side to side.
    hui::gfx::Gradient g;
    ASSERT_TRUE(hui::xui::gradient_of(fill(2, -90.0f), 100.0f, 770.0f, &g));
    EXPECT_NEAR(t_at(g, 0.0f, 300.0f), t_at(g, 100.0f, 300.0f), 1e-4f);
    EXPECT_GT(std::fabs(t_at(g, 50.0f, 0.0f) - t_at(g, 50.0f, 770.0f)), 0.99f);
}

TEST(XuiFill, ScaleAndTranslationApplyAfterCentring)
{
    // Scale stretches the gradient in box units about the centre, then
    // Translation moves it: here the box's centre lands at t = 0.5 + 0.25.
    Props p = fill(2, 0.0f);
    p.set("Scale", triple(2.0f, 1.0f));
    p.set("Translation", triple(0.25f, 0.0f));
    hui::gfx::Gradient g;
    ASSERT_TRUE(hui::xui::gradient_of(p, 100.0f, 100.0f, &g));
    EXPECT_NEAR(t_at(g, 50.0f, 50.0f), 0.75f, 1e-4f);
    EXPECT_NEAR(t_at(g, 75.0f, 50.0f), 1.25f, 1e-4f);
}

TEST(XuiFill, RadialReachesOneAtTheBoxEdge)
{
    hui::gfx::Gradient g;
    ASSERT_TRUE(hui::xui::gradient_of(fill(3, 0.0f), 100.0f, 100.0f, &g));
    EXPECT_TRUE(g.radial);
    EXPECT_NEAR(t_at(g, 50.0f, 50.0f), 0.0f, 1e-4f);
    EXPECT_NEAR(t_at(g, 100.0f, 50.0f), 1.0f, 1e-4f);
}

TEST(XuiFill, PictureFillsAreNotDrawnAsGradients)
{
    hui::gfx::Gradient g;
    EXPECT_FALSE(hui::xui::gradient_of(fill(4, 0.0f), 32.0f, 32.0f, &g));
    EXPECT_FALSE(hui::xui::gradient_of(fill(0, 0.0f), 32.0f, 32.0f, &g));
}

TEST(XuiFill, BlendNumbersFollowTheDashboard)
{
    using hui::gfx::Blend;
    EXPECT_EQ(hui::xui::blend_of(0), Blend::normal);
    EXPECT_EQ(hui::xui::blend_of(1), Blend::normal);
    EXPECT_EQ(hui::xui::blend_of(2), Blend::multiply);
    EXPECT_EQ(hui::xui::blend_of(3), Blend::additive);
    EXPECT_EQ(hui::xui::blend_of(4), Blend::subtract);
    EXPECT_EQ(hui::xui::blend_of(5), Blend::additive);
}

} // namespace fills

namespace texts
{

TEST(XuiText, BladeNamesRunDownTheRightBlades)
{
    hui::xui::Scene scene;
    std::string error;
    ASSERT_TRUE(scene.load(std::string(HUI_SOURCE_DIR) + "/assets/looks/blades", &error)) << error;
    const hui::xui::Painter painter(scene);
    // Frame 21: the second blade open; the third to fifth wait on the right.
    const auto boxes = painter.texts(21, {}, 1920.0f / 1120.0f, 1080.0f / 770.0f);
    const hui::xui::TextBox *system = nullptr;
    for (const auto &box : boxes)
        if (box.id == "blade_4_txt")
            system = &box;
    ASSERT_NE(system, nullptr);
    EXPECT_EQ(system->text, "system");
    EXPECT_GT(system->x, 1920.0f * 0.75f);
    // Turned a quarter: it reads downwards.
    EXPECT_NEAR(system->dx, 0.0f, 0.01f);
    EXPECT_NEAR(system->dy, 1.0f, 0.01f);
    // 18 points (24 pixels: XUI sizes are in points, 4/3 of a pixel);
    // turned a quarter, its height lies along the canvas's x, stretched
    // 1920 / 1120.
    EXPECT_NEAR(system->size, 24.0f * 1920.0f / 1120.0f, 0.5f);
    EXPECT_NEAR(system->colour.a, 150.0f / 255.0f, 0.01f);
    // The line sits at the top of its 50-high box, not in its middle: turned
    // a quarter, the box's top is its right edge, so the line's middle lies
    // half a line (0.65 of the size) left of it, not 25 scene units.
    const auto at21 = scene.flatten(21);
    for (const auto &p : at21)
        if (p.element->id() == "blade_4_txt")
        {
            const float right = p.to_screen.apply(0.0f, 0.0f)[0] * 1920.0f / 1120.0f;
            EXPECT_NEAR(right - system->x, 0.65f * system->size, 0.5f);
        }
    EXPECT_GT(system->shadow.a, 0.0f);
}

TEST(XuiText, HiddenTextIsLeftOut)
{
    hui::xui::Scene scene;
    std::string error;
    ASSERT_TRUE(scene.load(std::string(HUI_SOURCE_DIR) + "/assets/looks/blades", &error)) << error;
    const hui::xui::Painter painter(scene);
    for (const auto &box : painter.texts(21, {}, 1.0f, 1.0f))
        EXPECT_NE(box.id, "blade_5_txt");
}

} // namespace texts
