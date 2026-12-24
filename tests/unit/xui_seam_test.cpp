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

// How many of the list's two side shadow pieces cover a point of its panel.
int shadows_at(const std::vector<xui::Placed> &placed, float x, float y)
{
    int count = 0;
    for (const xui::Placed &p : placed)
    {
        const std::string id(p.element->id());
        if (!p.figure || id.rfind("side_shadow_top", 0) != 0)
            continue;
        const auto size = [&](const char *name)
        {
            const xui::Value *v = p.props.find(name);
            return v && v->floating() ? *v->floating() : 0.0f;
        };
        const xui::Mesh m = xui::tessellate(*p.figure, size("Width"), size("Height"), true);
        for (std::size_t t = 0; t + 2 < m.indices.size(); t += 3)
        {
            std::array<float, 2> v[3];
            for (int k = 0; k < 3; ++k)
                v[k] = p.point(m.xy[2 * m.indices[t + k]], m.xy[2 * m.indices[t + k] + 1]);
            float s[3];
            for (int k = 0; k < 3; ++k)
            {
                const auto &a = v[k], &b = v[(k + 1) % 3];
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

} // namespace
} // namespace hui
