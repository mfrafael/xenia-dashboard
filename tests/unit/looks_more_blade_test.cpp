// Dashboard looks - Tests for Blades's More blade (looks/more_blade.hpp).
// Copyright (C) 2026 mfrafael
// SPDX-License-Identifier: GPL-3.0-or-later

#include "looks/more_blade.hpp"

#include "xui/painter.hpp"
#include "xui/scene.hpp"

#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <string>
#include <utility>

#ifndef HUI_SOURCE_DIR
#define HUI_SOURCE_DIR "."
#endif

namespace hui
{
namespace
{

namespace blade = looks::more_blade;

TEST(LooksMoreBlade, FollowsTheSkinsGreyBladeDownTheScreen)
{
    ASSERT_TRUE(xui::load_dashboard(std::string(HUI_SOURCE_DIR) + "/assets"));
    const blade::Shape shape = blade::shape(xui::dashboard());
    const std::vector<blade::Edge> &edges = shape.edges;
    ASSERT_GT(edges.size(), 100u);
    EXPECT_LE(edges.front().y, 0.0f);
    EXPECT_GE(edges.back().y, 1080.0f);
    float widest = 0.0f;
    float narrowest = 1e9f;
    for (const blade::Edge &edge : edges)
    {
        // Always right of what the panel holds, and never inside out.
        EXPECT_GT(edge.left, blade::kRight) << edge.y;
        EXPECT_LT(edge.right, blade::kTravel) << edge.y;
        widest = std::max(widest, edge.right - edge.left);
        narrowest = std::min(narrowest, edge.right - edge.left);
    }
    // The tab stands out from the rest of the blade.
    EXPECT_GT(narrowest, 5.0f);
    EXPECT_GT(widest, narrowest * 1.8f);
    gfx::DrawList list;
    blade::draw(list, xui::Painter(xui::dashboard()), shape);
    EXPECT_FALSE(list.empty());
}

TEST(LooksMoreBlade, TheRimIsOneLineWithoutABreak)
{
    ASSERT_TRUE(xui::load_dashboard(std::string(HUI_SOURCE_DIR) + "/assets"));
    const std::vector<blade::RimPoint> rim = blade::shape(xui::dashboard()).rim;
    ASSERT_GT(rim.size(), 50u);
    EXPECT_GE(rim.front().y, 1080.0f);
    EXPECT_LE(rim.back().y, 0.0f);
    for (std::size_t i = 1; i < rim.size(); ++i)
    {
        const blade::RimPoint &a = rim[i - 1];
        const blade::RimPoint &b = rim[i];
        EXPECT_LT(std::hypot(b.x - a.x, b.y - a.y), 40.0f) << b.y;
        // It turns a little at a time, and always faces out.
        EXPECT_GT(a.out_x * b.out_x + a.out_y * b.out_y, 0.8f) << b.y;
        EXPECT_TRUE(b.out_x > 0.0f || b.out_y < 0.0f) << b.y;
    }
}

TEST(LooksMoreBlade, FromTheRightIsTheSameMirrored)
{
    ASSERT_TRUE(xui::load_dashboard(std::string(HUI_SOURCE_DIR) + "/assets"));
    const blade::Shape shape = blade::shape(xui::dashboard());
    const xui::Painter painter(xui::dashboard());
    const auto span = [&](blade::Side side)
    {
        gfx::DrawList list;
        blade::draw(list, painter, shape, side);
        float low = 1e9f;
        float high = -1e9f;
        for (const auto &v : list.mesh_vertices())
        {
            low = std::min(low, v.x);
            high = std::max(high, v.x);
        }
        return std::pair<float, float>(low, high);
    };
    const auto left = span(blade::Side::left);
    const auto right = span(blade::Side::right);
    EXPECT_NEAR(right.first, 1920.0f - left.second, 1.0f);
    EXPECT_NEAR(right.second, 1920.0f - left.first, 1.0f);
}

TEST(LooksMoreBlade, IsStraightWithoutTheSkin)
{
    const xui::Scene none;
    for (const blade::Edge &edge : blade::shape(none).edges)
        EXPECT_GT(edge.right, edge.left);
}

} // namespace
} // namespace hui
