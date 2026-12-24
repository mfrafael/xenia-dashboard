// Dashboard looks - Tests for the controller's button names (looks/buttons.hpp).
// Copyright (C) 2026 mfrafael
// SPDX-License-Identifier: GPL-3.0-or-later

#include "core/settings.hpp"
#include "gfx/draw_list.hpp"
#include "looks/buttons.hpp"
#include "ui/fonts.hpp"

#include <gtest/gtest.h>

#include <algorithm>
#include <string>

namespace hui
{
namespace
{

TEST(Buttons, NamesFollowTheChoice)
{
    Settings xbox;
    Settings playstation;
    playstation.xbox_glyphs = false;
    EXPECT_EQ(std::string(looks::button_name(xbox, looks::Pad::page_prev)), "LB");
    EXPECT_EQ(std::string(looks::button_name(playstation, looks::Pad::page_prev)), "L1");
    EXPECT_EQ(std::string(looks::button_name(xbox, looks::Pad::jump_next)), "RT");
    EXPECT_EQ(std::string(looks::button_name(playstation, looks::Pad::jump_next)), "R2");
    EXPECT_EQ(std::string(looks::button_name(xbox, looks::Pad::back)), "B");
    EXPECT_EQ(std::string(looks::button_name(playstation, looks::Pad::back)), "Circle");
    // The 360's pad called it Start.
    EXPECT_EQ(std::string(looks::button_name(xbox, looks::Pad::options)), "Start");
    EXPECT_EQ(std::string(looks::button_name(playstation, looks::Pad::options)), "Options");
}

// The looks' A, B, X and Y are pictures of Xbox buttons; with PlayStation
// chosen the faces are drawn instead (Cross, Circle, Square, Triangle), and
// the look's own picture is left out.
TEST(Buttons, AKeyboardNamesKeys)
{
    Settings settings;
    settings.device = Device::keyboard;
    EXPECT_EQ(std::string(looks::button_name(settings, looks::Pad::confirm)), "Enter");
    EXPECT_EQ(std::string(looks::button_name(settings, looks::Pad::back)), "Esc");
    EXPECT_EQ(std::string(looks::button_name(settings, looks::Pad::options)), "Tab");
    EXPECT_EQ(std::string(looks::button_name(settings, looks::Pad::square)), "X");
    // With an on-screen keyboard up, letters are being typed.
    settings.device = Device::typing;
    EXPECT_EQ(std::string(looks::button_name(settings, looks::Pad::options)), "Enter");
    EXPECT_EQ(std::string(looks::button_name(settings, looks::Pad::square)), "Bksp");
    settings.device = Device::pad;
    EXPECT_EQ(std::string(looks::button_name(settings, looks::Pad::confirm)), "A");
}

TEST(Buttons, FacesFollowTheChoice)
{
    Settings xbox;
    Settings playstation;
    playstation.xbox_glyphs = false;
    const ui::Fonts fonts;
    gfx::DrawList list;
    EXPECT_FALSE(looks::draw_face(list, fonts, xbox, looks::Pad::confirm, {0, 0, 40, 40}));
    EXPECT_TRUE(list.instances().empty());
    for (const looks::Pad pad :
         {looks::Pad::confirm, looks::Pad::back, looks::Pad::square, looks::Pad::triangle})
    {
        list.clear();
        EXPECT_TRUE(looks::draw_face(list, fonts, playstation, pad, {0, 0, 40, 40}));
        EXPECT_FALSE(list.instances().empty());
    }
    EXPECT_EQ(std::string(looks::button_name(playstation, looks::Pad::triangle)), "Triangle");
    EXPECT_EQ(std::string(looks::button_name(xbox, looks::Pad::triangle)), "Y");
}

// A look's Xbox picture leaves a margin round its button (a quarter of it in
// Kinect and Metro); the drawn face fills only that much of its square, so
// both choices show buttons of one size.
TEST(Buttons, FaceFillsWhatThePictureFills)
{
    Settings playstation;
    playstation.xbox_glyphs = false;
    const ui::Fonts fonts;
    gfx::DrawList list;
    ASSERT_TRUE(looks::draw_face(list, fonts, playstation, looks::Pad::confirm, {100, 100, 40, 40},
                                 true, 0.75f));
    float left = 1e9f, right = -1e9f;
    for (const gfx::Instance &shape : list.instances())
    {
        left = std::min(left, shape.rect[0]);
        right = std::max(right, shape.rect[0] + shape.rect[2]);
    }
    EXPECT_NEAR(right - left, 30.0f, 1.5f);
    EXPECT_NEAR((left + right) / 2.0f, 120.0f, 1.0f);
}

// A hint's button in the shared screens (Settings, Choose picture): the
// chosen pad's face, never its name in letters. Xbox draws the 360's
// coloured button (A green), PlayStation the face itself; both one size.
TEST(Buttons, HintButtonIsDrawnNotSpelled)
{
    Settings xbox;
    Settings playstation;
    playstation.xbox_glyphs = false;
    const ui::Fonts fonts;
    gfx::DrawList list;
    const float wide = looks::draw_hint_button(list, fonts, xbox, looks::Pad::confirm, 10, 50, 40);
    EXPECT_NEAR(wide, 40.0f, 0.5f);
    bool green = false;
    for (const gfx::Instance &shape : list.instances())
        green = green || (shape.color_top[1] > 0.6f && shape.color_top[0] < 0.5f &&
                          shape.color_top[2] < 0.4f);
    EXPECT_TRUE(green);
    list.clear();
    EXPECT_NEAR(looks::draw_hint_button(list, fonts, playstation, looks::Pad::back, 10, 50, 40),
                40.0f, 0.5f);
    EXPECT_FALSE(list.instances().empty());
    // Options is the DualSense's three-line mark, a little wider than tall.
    list.clear();
    EXPECT_NEAR(looks::draw_hint_button(list, fonts, playstation, looks::Pad::options, 10, 50, 40),
                42.0f, 0.5f);
    EXPECT_FALSE(list.instances().empty());
}
} // namespace
} // namespace hui
