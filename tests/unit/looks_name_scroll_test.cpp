// Dashboard looks - Tests for a long name sliding in its place (looks/name_scroll.hpp).
// Copyright (C) 2026 mfrafael
// SPDX-License-Identifier: GPL-3.0-or-later

#include "concept_fixture.hpp"

#include "looks/name_scroll.hpp"

#include <gtest/gtest.h>

#include <algorithm>
#include <string>
#include <utility>

namespace hui
{
namespace
{

class NameScrollTest : public testing::ConceptFixture
{
  protected:
    // Where the letters of `name` are drawn, left and right, in a place
    // 200 pixels wide at 100.
    std::pair<float, float> drawn(const looks::NameScroll &names, const std::string &name) const
    {
        gfx::DrawList list;
        names.draw(list, context_.fonts.regular, name, 100.0f, 300.0f, 30.0f, 200.0f,
                   gfx::Color::rgb(0xffffff));
        float left = 1e9f;
        float right = -1e9f;
        for (const gfx::Instance &letter : list.instances())
        {
            left = std::min(left, letter.rect[0]);
            right = std::max(right, letter.rect[0] + letter.rect[2]);
        }
        return {left, right};
    }
};

TEST_F(NameScrollTest, WaitsSlidesSlowlyToTheEndAndStaysThere)
{
    // 120 pixels too long at 60 a second: two seconds on the way.
    EXPECT_FLOAT_EQ(looks::name_shift(0.0f, 120.0f, 60.0f), 0.0f);
    EXPECT_FLOAT_EQ(looks::name_shift(1.9f, 120.0f, 60.0f), 0.0f);
    EXPECT_FLOAT_EQ(looks::name_shift(3.0f, 120.0f, 60.0f), 60.0f);
    for (const float t : {4.1f, 6.0f, 60.0f, 3600.0f})
        EXPECT_FLOAT_EQ(looks::name_shift(t, 120.0f, 60.0f), 120.0f);
}

TEST_F(NameScrollTest, ANameThatFitsStaysStill)
{
    for (const float t : {0.0f, 2.0f, 30.0f})
        EXPECT_FLOAT_EQ(looks::name_shift(t, 0.0f, 60.0f), 0.0f);
    EXPECT_FLOAT_EQ(looks::name_shift(2.0f, -40.0f, 60.0f), 0.0f);
}

TEST_F(NameScrollTest, ALongNameShowsItsEndAndAnotherTitleStartsAtItsBeginning)
{
    const std::string name = "Lantern Comet and the Very Long Way Home";
    looks::Entry entry;
    entry.title = name;
    entry.title_at = 3;
    looks::NameScroll names;
    names.update(&entry, 0.016f);
    const auto start = drawn(names, name);
    EXPECT_NEAR(start.first, 100.0f, 6.0f);
    EXPECT_GT(start.second, 310.0f); // the clip keeps it in
    // The end of the name comes to the end of the place.
    float least = start.second;
    for (int i = 0; i < 600; ++i)
    {
        names.update(&entry, 0.016f);
        least = std::min(least, drawn(names, name).second);
    }
    EXPECT_NEAR(least, 300.0f, 6.0f);
    EXPECT_NEAR(drawn(names, name).second, 300.0f, 6.0f); // and stays there
    entry.title_at = 4; // a disc of the same name, or a copy: another title
    names.update(&entry, 0.016f);
    EXPECT_NEAR(drawn(names, name).first, 100.0f, 6.0f);
}

} // namespace
} // namespace hui
