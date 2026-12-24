// Xenia Dashboard - The keyboard's keys as the pad's buttons.
// Copyright (C) 2026 mfrafael
// SPDX-License-Identifier: GPL-3.0-or-later

#include "keys.hpp"

#include "core/input.hpp"

#include <SDL3/SDL_keycode.h>

namespace hui::desktop
{
namespace
{

// The keys with a meaning of their own.
std::uint32_t always(int key)
{
    switch (key)
    {
    case SDLK_UP:
        return pad_bits::kUp;
    case SDLK_DOWN:
        return pad_bits::kDown;
    case SDLK_LEFT:
        return pad_bits::kLeft;
    case SDLK_RIGHT:
        return pad_bits::kRight;
    case SDLK_RETURN:
    case SDLK_KP_ENTER:
        return pad_bits::kCross;
    case SDLK_ESCAPE:
        return pad_bits::kCircle;
    case SDLK_TAB:
        return pad_bits::kOptions;
    default:
        return 0;
    }
}

} // namespace

std::uint32_t key_bits(int key, bool typing)
{
    // With an on-screen keyboard up, a real one types: its keys are for the
    // controller (and the mouse), Enter is done and Left and Right walk the text.
    if (typing)
    {
        switch (key)
        {
        case SDLK_RETURN:
        case SDLK_KP_ENTER:
            return pad_bits::kOptions;
        case SDLK_ESCAPE:
            return pad_bits::kCircle;
        case SDLK_LEFT:
            return pad_bits::kL1;
        case SDLK_RIGHT:
            return pad_bits::kR1;
        default:
            return 0;
        }
    }
    if (const std::uint32_t bits = always(key); bits != 0)
        return bits;
    switch (key)
    {
    case SDLK_W:
        return pad_bits::kUp;
    case SDLK_S:
        return pad_bits::kDown;
    case SDLK_A:
        return pad_bits::kLeft;
    case SDLK_D:
        return pad_bits::kRight;
    case SDLK_BACKSPACE:
        return pad_bits::kCircle;
    case SDLK_N:
        return pad_bits::kL3;
    case SDLK_X:
        return pad_bits::kSquare;
    case SDLK_Y:
        return pad_bits::kTriangle;
    case SDLK_H:
        return pad_bits::kTouchpad;
    case SDLK_Q:
        return pad_bits::kL2;
    case SDLK_E:
        return pad_bits::kR2;
    case SDLK_1:
        return pad_bits::kL1;
    case SDLK_2:
        return pad_bits::kR1;
    case SDLK_R:
        return pad_bits::kR3;
    default:
        return 0;
    }
}

int key_swipe(int key, bool typing)
{
    if (typing)
        return 0;
    return key == SDLK_PAGEDOWN ? 1 : key == SDLK_PAGEUP ? -1 : 0;
}

int key_ends(int key, bool typing)
{
    if (typing)
        return 0;
    return key == SDLK_END ? 1 : key == SDLK_HOME ? -1 : 0;
}

bool key_info(int key, bool typing)
{
    return !typing && key == SDLK_I;
}

bool key_help(int key)
{
    return key == SDLK_F1;
}

bool key_window(int key, int mod)
{
    if (key == SDLK_F11)
        return true;
    return (mod & SDL_KMOD_ALT) != 0 && (key == SDLK_RETURN || key == SDLK_KP_ENTER);
}

} // namespace hui::desktop
