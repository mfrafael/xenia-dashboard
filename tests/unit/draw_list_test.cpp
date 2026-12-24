// ORION Media Center - 2D draw list tests.
// Copyright (C) 2026 BlackBearReloaded
// Copyright (C) 2026 mfrafael
// SPDX-License-Identifier: GPL-3.0-or-later

#include "gfx/draw_list.hpp"

#include "font_loader.hpp"

#include <gtest/gtest.h>

namespace
{

using hui::gfx::Color;
using hui::gfx::DrawList;
using hui::gfx::Rect;
using hui::gfx::Shape;

TEST(DrawList, BatchesUntexturedShapesIntoOneRun)
{
    DrawList list;
    list.rounded_rect({0, 0, 10, 10}, 2, Color{});
    list.circle(50, 50, 5, Color{});
    list.line(0, 0, 10, 10, 2, Color{});
    ASSERT_EQ(list.runs().size(), 1u);
    EXPECT_EQ(list.runs()[0].count, 3u);
    EXPECT_EQ(list.instances()[2].params[3], static_cast<float>(Shape::capsule));
}

TEST(DrawList, SplitsRunsOnTextureAndClipChanges)
{
    DrawList list;
    list.image(7, {0, 0, 10, 10}, {0, 0, 1, 1}, Color{});
    list.rounded_rect({0, 0, 10, 10}, 0, Color{}); // joins the textured run
    list.image(9, {0, 0, 10, 10}, {0, 0, 1, 1}, Color{});
    list.push_clip({0, 0, 100, 100});
    list.rounded_rect({0, 0, 10, 10}, 0, Color{});
    list.pop_clip();
    list.rounded_rect({0, 0, 10, 10}, 0, Color{});
    ASSERT_EQ(list.runs().size(), 4u);
    EXPECT_EQ(list.runs()[0].texture, 7u);
    EXPECT_EQ(list.runs()[0].count, 2u);
    EXPECT_EQ(list.runs()[1].texture, 9u);
    EXPECT_TRUE(list.runs()[2].clipped);
    EXPECT_FALSE(list.runs()[3].clipped);
}

TEST(DrawList, NestedClipsIntersect)
{
    DrawList list;
    list.push_clip({0, 0, 100, 100});
    list.push_clip({50, 50, 100, 100});
    list.rounded_rect({0, 0, 1, 1}, 0, Color{});
    const Rect clip = list.runs().back().clip;
    EXPECT_FLOAT_EQ(clip.x, 50);
    EXPECT_FLOAT_EQ(clip.w, 50);
    EXPECT_FLOAT_EQ(clip.h, 50);
}

TEST(DrawList, TransformsScaleAboutOriginAndCompose)
{
    DrawList list;
    list.push_transform(2.0f, 100.0f, 100.0f, 10.0f, 0.0f);
    list.rounded_rect({100, 100, 10, 10}, 4, Color{});
    list.push_transform(0.5f, 0.0f, 0.0f, 0.0f, 0.0f);
    list.rounded_rect({100, 100, 10, 10}, 4, Color{});
    list.pop_transform();
    list.pop_transform();
    list.rounded_rect({100, 100, 10, 10}, 4, Color{});
    const auto &i = list.instances();
    EXPECT_FLOAT_EQ(i[0].rect[0], 110.0f);
    EXPECT_FLOAT_EQ(i[0].rect[2], 20.0f);
    EXPECT_FLOAT_EQ(i[0].params[0], 8.0f); // radius scales too
    EXPECT_FLOAT_EQ(i[1].rect[2], 10.0f);  // 2 * 0.5
    EXPECT_FLOAT_EQ(i[1].rect[0], 10.0f);  // inner 100*0.5 = 50; outer 100 + (50-100)*2 + 10
    EXPECT_FLOAT_EQ(i[2].rect[0], 100.0f);
}

TEST(DrawList, QuadCarriesItsFourCornersAndPicture)
{
    DrawList list;
    list.push_transform(2.0f, 0.0f, 0.0f, 5.0f, 0.0f);
    const hui::gfx::Point corners[4] = {{10, 10}, {40, 12}, {38, 60}, {12, 58}};
    list.quad(7, corners, {0.0f, 0.0f, 1.0f, 0.5f}, Color{1, 1, 1, 1}, Color{0, 0, 0, 0.5f});
    list.pop_transform();
    list.quad(0, corners, hui::gfx::kFullUv, Color{}, Color{}, {0.1f, 0.9f});
    ASSERT_EQ(list.runs().size(), 1u); // the flat one joins the picture's run
    EXPECT_EQ(list.runs()[0].texture, 7u);
    const auto &i = list.instances();
    EXPECT_EQ(i[0].params[3], static_cast<float>(Shape::quad));
    EXPECT_FLOAT_EQ(i[0].params[0], 1.0f); // textured
    EXPECT_FLOAT_EQ(i[1].params[0], 0.0f); // the tint alone
    // Top left, top right in rect; bottom right, bottom left in the border slot.
    EXPECT_FLOAT_EQ(i[0].rect[0], 25.0f); // 10 * 2 + 5
    EXPECT_FLOAT_EQ(i[0].rect[3], 24.0f);
    EXPECT_FLOAT_EQ(i[0].border_color[0], 81.0f);
    EXPECT_FLOAT_EQ(i[0].border_color[3], 116.0f);
    EXPECT_FLOAT_EQ(i[0].extra[3], 0.5f);
    EXPECT_FLOAT_EQ(i[0].color_bottom[3], 0.5f);
    EXPECT_FLOAT_EQ(i[1].rect[0], 10.0f);
    // Square corners unless asked; a rounding is at most half the side.
    EXPECT_FLOAT_EQ(i[0].params[1], 0.0f);
    EXPECT_FLOAT_EQ(i[1].params[1], 0.1f);
    EXPECT_FLOAT_EQ(i[1].params[2], 0.5f);
}

TEST(DrawList, TextDownIsTheLineTurnedAQuarterClockwise)
{
    const hui::gfx::Font font = hui::testing::load_font("inter-semibold");
    DrawList across;
    DrawList down;
    const float length = across.text(font, 5, "Lp", 0.0f, 0.0f, 40.0f, Color{});
    EXPECT_FLOAT_EQ(down.text_down(font, 5, "Lp", 100.0f, 200.0f, 40.0f, Color{}), length);
    ASSERT_EQ(down.instances().size(), across.instances().size());
    for (std::size_t i = 0; i < down.instances().size(); ++i)
    {
        const float *a = across.instances()[i].rect;
        const float *d = down.instances()[i].rect;
        EXPECT_FLOAT_EQ(d[0], 100.0f - a[1] - a[3]); // its foot to the left
        EXPECT_FLOAT_EQ(d[1], 200.0f + a[0]);
        EXPECT_FLOAT_EQ(d[2], a[3]);
        EXPECT_FLOAT_EQ(d[3], a[2]);
        EXPECT_FLOAT_EQ(across.instances()[i].params[1], 0.0f);
        EXPECT_FLOAT_EQ(down.instances()[i].params[1], 1.0f);
    }
}

TEST(DrawList, OpacityMultipliesAlpha)
{
    DrawList list;
    list.push_opacity(0.5f);
    list.push_opacity(0.5f);
    list.rounded_rect({0, 0, 1, 1}, 0, Color{1, 1, 1, 0.8f});
    list.pop_opacity();
    list.pop_opacity();
    list.rounded_rect({0, 0, 1, 1}, 0, Color{1, 1, 1, 0.8f});
    EXPECT_FLOAT_EQ(list.instances()[0].color_top[3], 0.2f);
    EXPECT_FLOAT_EQ(list.instances()[1].color_top[3], 0.8f);
}

TEST(DrawList, ClearResetsEverything)
{
    DrawList list;
    list.push_transform(2.0f, 0, 0, 0, 0);
    list.push_clip({0, 0, 1, 1});
    list.rounded_rect({0, 0, 1, 1}, 0, Color{});
    list.clear();
    list.rounded_rect({1, 1, 1, 1}, 0, Color{});
    EXPECT_EQ(list.instances().size(), 1u);
    EXPECT_FALSE(list.runs()[0].clipped);
    EXPECT_FLOAT_EQ(list.instances()[0].rect[0], 1.0f);
}

TEST(Viewport, LetterboxesToAspect)
{
    const auto exact = hui::gfx::fit_viewport(3840, 2160);
    EXPECT_FLOAT_EQ(exact.scale, 2.0f);
    EXPECT_FLOAT_EQ(exact.offset_x, 0.0f);
    const auto wide = hui::gfx::fit_viewport(2560, 1080);
    EXPECT_FLOAT_EQ(wide.scale, 1.0f);
    EXPECT_FLOAT_EQ(wide.offset_x, 320.0f);
    EXPECT_FLOAT_EQ(wide.offset_y, 0.0f);
}

TEST(Color, ParsesHex)
{
    const Color c = Color::rgb(0xff8000, 0.5f);
    EXPECT_FLOAT_EQ(c.r, 1.0f);
    EXPECT_NEAR(c.g, 0.502f, 0.001f);
    EXPECT_FLOAT_EQ(c.b, 0.0f);
    EXPECT_FLOAT_EQ(c.a, 0.5f);
}

namespace gradient_tests
{

using hui::gfx::Blend;
using hui::gfx::Gradient;

Gradient four_stops()
{
    Gradient g;
    g.stops = 4;
    const float pos[] = {0.04f, 0.38f, 0.67f, 1.0f};
    for (int i = 0; i < 4; ++i)
    {
        g.position[i] = pos[i];
        g.color[i] = Color{0.1f * static_cast<float>(i), 0, 0, 1};
    }
    return g;
}

constexpr float kSquare[] = {0, 0, 10, 0, 10, 10, 0, 10};
constexpr std::uint32_t kTwoTriangles[] = {0, 1, 2, 0, 2, 3};

TEST(DrawList, GradientMeshStartsItsOwnRun)
{
    DrawList list;
    list.polygon(kSquare, 4, Color{});
    list.gradient_mesh(kSquare, kTwoTriangles, 6, 4, four_stops(), Blend::normal);
    ASSERT_EQ(list.runs().size(), 2u);
    EXPECT_TRUE(list.runs()[1].mesh);
    EXPECT_EQ(list.runs()[1].gradient, 0);
    EXPECT_EQ(list.runs()[1].count, 6u);
    EXPECT_EQ(list.runs()[0].gradient, hui::gfx::kNoGradient);
}

TEST(DrawList, PolygonAfterAGradientMeshStartsAPlainRun)
{
    DrawList list;
    list.gradient_mesh(kSquare, kTwoTriangles, 6, 4, four_stops(), Blend::normal);
    list.polygon(kSquare, 4, Color{});
    ASSERT_EQ(list.runs().size(), 2u);
    EXPECT_EQ(list.runs()[1].gradient, hui::gfx::kNoGradient);
}

TEST(DrawList, BlendChangeSplitsRuns)
{
    DrawList list;
    list.gradient_mesh(kSquare, kTwoTriangles, 6, 4, four_stops(), Blend::normal);
    list.gradient_mesh(kSquare, kTwoTriangles, 6, 4, four_stops(), Blend::additive);
    ASSERT_EQ(list.runs().size(), 2u);
    EXPECT_EQ(list.runs()[1].blend, Blend::additive);
    list.gradient_mesh(kSquare, kTwoTriangles, 6, 4, four_stops(), Blend::additive);
    EXPECT_EQ(list.runs().size(), 2u);
}

TEST(DrawList, GradientKeepsItsStops)
{
    DrawList list;
    list.gradient_mesh(kSquare, kTwoTriangles, 6, 4, four_stops(), Blend::normal);
    ASSERT_EQ(list.gradients().size(), 1u);
    EXPECT_EQ(list.gradients()[0].stops, 4);
    EXPECT_FLOAT_EQ(list.gradients()[0].position[1], 0.38f);
}

TEST(DrawList, GradientMeshFollowsTheTransform)
{
    DrawList list;
    list.push_transform(2, 0, 0, 10, 0);
    list.gradient_mesh(kSquare, kTwoTriangles, 6, 4, four_stops(), Blend::normal);
    list.pop_transform();
    ASSERT_EQ(list.mesh_vertices().size(), 6u);
    EXPECT_FLOAT_EQ(list.mesh_vertices()[1].x, 30.0f); // 2 * 10 + 10
}

TEST(DrawList, GradientMeshCarriesGradientCoordinates)
{
    DrawList list;
    Gradient g = four_stops();
    // u = x / 10, v = y / 10
    const float to[6] = {0.1f, 0, 0, 0.1f, 0, 0};
    std::copy(to, to + 6, g.to_gradient);
    list.gradient_mesh(kSquare, kTwoTriangles, 6, 4, g, Blend::normal);
    const auto &v = list.mesh_vertices()[2]; // corner 10, 10
    EXPECT_FLOAT_EQ(v.r, 1.0f);
    EXPECT_FLOAT_EQ(v.g, 1.0f);
}

} // namespace gradient_tests

} // namespace
