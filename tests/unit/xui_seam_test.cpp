// Dashboard looks - Tests for the joins of the dashboard's drawings (xui/scene.hpp).
// Copyright (C) 2026 mfrafael
// SPDX-License-Identifier: GPL-3.0-or-later

#include "looks/blades.hpp"
#include "xui/painter.hpp"

#include <gtest/gtest.h>

#include <string>

namespace hui
{
namespace
{

// A figure's points on screen, three by three as its triangles.
std::vector<std::array<float, 2>> vertices(const xui::Placed &p)
{
    const auto size = [&](const char *name)
    {
        const xui::Value *v = p.props.find(name);
        return v && v->floating() ? *v->floating() : 0.0f;
    };
    std::vector<std::array<float, 2>> out;
    const xui::Mesh m = xui::tessellate(*p.figure, size("Width"), size("Height"), true);
    for (const auto i : m.indices)
        out.push_back(p.point(m.xy[2 * i], m.xy[2 * i + 1]));
    return out;
}

// How many of the pieces cover a point of the screen.
int covering(const std::vector<xui::Placed> &placed, float x, float y)
{
    int count = 0;
    for (const xui::Placed &p : placed)
    {
        if (!p.figure)
            continue;
        const auto v = vertices(p);
        for (std::size_t t = 0; t + 2 < v.size(); t += 3)
        {
            float s[3];
            for (int k = 0; k < 3; ++k)
            {
                const auto &a = v[t + k], &b = v[t + (k + 1) % 3];
                s[k] = (b[0] - a[0]) * (y - a[1]) - (b[1] - a[1]) * (x - a[0]);
            }
            if ((s[0] > 0 && s[1] > 0 && s[2] > 0) || (s[0] < 0 && s[1] < 0 && s[2] < 0))
            {
                ++count;
                break;
            }
        }
    }
    return count;
}

// The same over the list's two side shadow pieces alone.
int shadows_at(const std::vector<xui::Placed> &placed, float x, float y)
{
    std::vector<xui::Placed> two;
    for (const xui::Placed &p : placed)
        if (std::string(p.element->id()).rfind("side_shadow_top", 0) == 0)
            two.push_back(p);
    return covering(two, x, y);
}

// The list's side shadow stops short of its end piece by about a fifth of a
// unit. Left so, a bright line shows on a large screen; overlapped, a dark
// one, as both let through. They have to share their edge.
TEST(XuiSeams, TheListsSideShadowAndItsEndPieceShareAnEdge)
{
    ASSERT_TRUE(xui::load_dashboard(std::string(HUI_SOURCE_DIR) + "/assets"));
    const xui::Scene &scene = xui::dashboard();
    for (const bool card : {false, true})
    {
        for (int row = 1; row < 5; ++row)
        {
            const char *panel = looks::blades::panel_of(card);
            const std::string named = looks::blades::panel_frame(row, row, card);
            const int end = scene.frame_in(panel, named + "End");
            const int frame = end >= 0 ? end : scene.frame_in(panel, named);
            const auto placed = scene.flatten_visual(panel, 345.0f, 240.0f, frame);
            float join = 0.0f;
            for (const xui::Placed &p : placed)
                if (p.element->id() == "side_shadow_topEndPiece")
                    join = p.join;
            ASSERT_NE(join, 0.0f) << card << " " << row;
            // Across the join, between the points the triangles are cut at.
            for (const float x : {-13.37f, -8.23f})
                for (float y = join - 0.6f; y < join + 0.6f; y += 0.013f)
                    EXPECT_EQ(shadows_at(placed, x, y), 1) << card << " " << row << " " << x
                                                           << " " << y - join;
        }
    }
}

// The shading under a page's header and over its footer is three pieces that
// let through: a middle and two ends. The skin's files leave them a fraction of
// a unit over each other (a dark line) or short of each other (a light one).
TEST(XuiSeams, ThePagesShadingPiecesShareTheirEdges)
{
    ASSERT_TRUE(xui::load_dashboard(std::string(HUI_SOURCE_DIR) + "/assets"));
    const xui::Scene &scene = xui::dashboard();
    int joints = 0;
    for (int slot = 0; slot < 5; ++slot)
    {
        const auto placed = scene.flatten(scene.frame_of(looks::blades::rest_frame(slot)),
                                          looks::blades::overrides_for(slot));
        for (std::size_t i = 0; i < placed.size(); ++i)
        {
            if (std::string(placed[i].element->id()).rfind("Panel_shadow", 0) != 0)
                continue;
            ASSERT_LT(i + 3, placed.size());
            const xui::Placed &middle = placed[i + 1];
            float left = 1e9f, right = -1e9f, top = 1e9f, foot = -1e9f;
            const auto corners = vertices(middle);
            for (const auto &v : corners)
            {
                left = std::min(left, v[0]);
                right = std::max(right, v[0]);
                top = std::min(top, v[1]);
                foot = std::max(foot, v[1]);
            }
            const std::vector<xui::Placed> three(placed.begin() + static_cast<long>(i) + 1,
                                                 placed.begin() + static_cast<long>(i) + 4);
            for (const float join : {left, right})
            {
                for (float x = join - 0.3f; x < join + 0.3f; x += 0.0131f)
                    EXPECT_EQ(covering(three, x, (top + foot) / 2.0f + 0.0137f), 1)
                        << slot << " " << i << " " << x - join;
                ++joints;
            }
        }
    }
    EXPECT_EQ(joints, 20);
}

} // namespace
} // namespace hui
