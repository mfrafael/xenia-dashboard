// Xenia Dashboard - Tests for the keyboard's keys as the pad's buttons (host/desktop/keys.hpp).
// Copyright (C) 2026 mfrafael
// SPDX-License-Identifier: GPL-3.0-or-later

#include "../../host/desktop/keys.hpp"

#include "core/input.hpp"

#include <SDL3/SDL_keycode.h>
#include <gtest/gtest.h>

namespace hui
{
namespace
{

using desktop::key_bits;

TEST(DesktopKeys, WasdWalksLikeTheArrows)
{
    EXPECT_EQ(key_bits(SDLK_W, false), key_bits(SDLK_UP, false));
    EXPECT_EQ(key_bits(SDLK_A, false), pad_bits::kLeft);
    EXPECT_EQ(key_bits(SDLK_S, false), pad_bits::kDown);
    EXPECT_EQ(key_bits(SDLK_D, false), pad_bits::kRight);
    EXPECT_EQ(key_bits(SDLK_RETURN, false), pad_bits::kCross);
    EXPECT_EQ(key_bits(SDLK_ESCAPE, false), pad_bits::kCircle);
    EXPECT_EQ(key_bits(SDLK_BACKSPACE, false), pad_bits::kCircle);
}

// With an on-screen keyboard up, a real one types: Enter is done, Left and
// Right walk the text, and the keys on screen are not walked at all.
TEST(DesktopKeys, TypingEndsWithEnterAndLeavesTheScreensKeysAlone)
{
    for (const int letter : {SDLK_W, SDLK_A, SDLK_X, SDLK_H, SDLK_1, SDLK_SPACE})
        EXPECT_EQ(key_bits(letter, true), 0u) << letter;
    EXPECT_EQ(key_bits(SDLK_RETURN, true), pad_bits::kOptions);
    EXPECT_EQ(key_bits(SDLK_KP_ENTER, true), pad_bits::kOptions);
    EXPECT_EQ(key_bits(SDLK_ESCAPE, true), pad_bits::kCircle);
    EXPECT_EQ(key_bits(SDLK_LEFT, true), pad_bits::kL1);
    EXPECT_EQ(key_bits(SDLK_RIGHT, true), pad_bits::kR1);
    for (const int other : {SDLK_UP, SDLK_DOWN, SDLK_TAB, SDLK_F1, SDLK_PAGEUP})
        EXPECT_EQ(key_bits(other, true), 0u) << other;
    EXPECT_EQ(key_bits(SDLK_BACKSPACE, true), 0u); // erases instead
}

TEST(DesktopKeys, TabOpensMore)
{
    EXPECT_EQ(key_bits(SDLK_TAB, false), pad_bits::kOptions);
    EXPECT_EQ(key_bits(SDLK_LCTRL, false), 0u);
    EXPECT_EQ(key_bits(SDLK_RCTRL, false), 0u);
    EXPECT_EQ(key_bits(SDLK_M, false), 0u);
}

// Page Up and Page Down change the dashboard: Page Down as a swipe up (the
// next one), Page Up as a swipe down (the last).
TEST(DesktopKeys, PageKeysChangeTheDashboard)
{
    EXPECT_EQ(desktop::key_swipe(SDLK_PAGEUP, false), -1);
    EXPECT_EQ(desktop::key_swipe(SDLK_PAGEDOWN, false), 1);
    EXPECT_EQ(desktop::key_swipe(SDLK_UP, false), 0);
    EXPECT_EQ(desktop::key_swipe(SDLK_PAGEUP, true), 0); // turns the keyboard's page
}

TEST(DesktopKeys, HomeAndEndGoToTheEndsOfTheList)
{
    EXPECT_EQ(desktop::key_ends(SDLK_HOME, false), -1);
    EXPECT_EQ(desktop::key_ends(SDLK_END, false), 1);
    EXPECT_EQ(desktop::key_ends(SDLK_UP, false), 0);
    EXPECT_EQ(desktop::key_ends(SDLK_END, true), 0); // typing
}

} // namespace
TEST(DesktopKeys, IAsksForTheInformationUnlessTyping)
{
    EXPECT_TRUE(desktop::key_info(SDLK_I, false));
    EXPECT_FALSE(desktop::key_info(SDLK_I, true));
    EXPECT_FALSE(desktop::key_info(SDLK_O, false));
}

TEST(DesktopKeys, F1AsksForTheHelp)
{
    EXPECT_TRUE(desktop::key_help(SDLK_F1));
    EXPECT_FALSE(desktop::key_help(SDLK_F2));
    EXPECT_FALSE(desktop::key_help(SDLK_H));
}

TEST(DesktopKeys, F11AndAltEnterSwitchTheScreen)
{
    EXPECT_TRUE(desktop::key_window(SDLK_F11, SDL_KMOD_NONE));
    EXPECT_TRUE(desktop::key_window(SDLK_RETURN, SDL_KMOD_LALT));
    EXPECT_TRUE(desktop::key_window(SDLK_KP_ENTER, SDL_KMOD_RALT));
    EXPECT_FALSE(desktop::key_window(SDLK_RETURN, SDL_KMOD_NONE));
    EXPECT_FALSE(desktop::key_window(SDLK_A, SDL_KMOD_LALT));
}

} // namespace hui
