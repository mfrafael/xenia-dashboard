// Xenia Dashboard - The keyboard's keys as the pad's buttons.
// Copyright (C) 2026 mfrafael
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include <cstdint>

namespace hui::desktop
{

// The pad bits (core/input.hpp) an SDL keycode presses. Typing: an on-screen
// keyboard is up, so only keys that type no text press anything.
std::uint32_t key_bits(int keycode, bool typing);

// Page Up and Page Down stand for a swipe up and down (1, -1); else 0.
int key_swipe(int key, bool typing);

// Home and End go to the first and the last of a list (-1, 1); else 0.
int key_ends(int key, bool typing);

// F1 opens and closes the help with the controls, typing or not.
bool key_help(int key);

// I goes to the Information of the game in front; not while typing.
bool key_info(int key, bool typing);

// F11 or Alt+Enter: between a window and the whole screen.
bool key_window(int key, int mod);

} // namespace hui::desktop
