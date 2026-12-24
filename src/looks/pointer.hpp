// Dashboard looks - Where the mouse can press, in the browser's demo.
// Copyright (C) 2026 mfrafael
// SPDX-License-Identifier: GPL-3.0-or-later
//
// The looks know only a controller. As they draw, they say what each thing on
// the screen would take to reach with one: so many steps across and down, or a
// button. A click plays those steps. On the console this is all empty.

#pragma once

#include "core/input.hpp"
#include "gfx/draw_list.hpp"
#include "looks/buttons.hpp"

#include <initializer_list>

#if defined(__EMSCRIPTEN__) || defined(HUI_POINTER)
#include <cstdlib>
#include <vector>
#endif

namespace hui::looks::pointer
{

struct Step
{
    Direction nav = Direction::none;
    std::uint32_t pressed = 0;
    int times = 1;
};

#if defined(__EMSCRIPTEN__) || defined(HUI_POINTER)

struct Target
{
    gfx::Rect at;
    std::vector<Step> steps;
};
inline std::vector<Target> targets; // the last drawn are in front

inline void cover()
{
    targets.clear();
}
inline void path(const gfx::Rect &at, std::initializer_list<Step> steps)
{
    targets.push_back({at, steps});
}
inline void widen(float right)
{
    if (!targets.empty())
        targets.back().at.w = right - targets.back().at.x;
}
inline Step across(int steps)
{
    return {steps < 0 ? Direction::left : Direction::right, 0, std::abs(steps)};
}
inline Step down(int steps)
{
    return {steps < 0 ? Direction::up : Direction::down, 0, std::abs(steps)};
}
inline Step button(Action action, int times = 1)
{
    return {Direction::none, action_bit(action), times};
}
inline void go(const gfx::Rect &at, int right, int under, bool choose = false)
{
    const bool here = right == 0 && under == 0;
    path(at, {across(right), down(under), button(Action::confirm, here || choose ? 1 : 0)});
}
inline void press(const gfx::Rect &at, Pad pad)
{
    constexpr Action kActions[] = {Action::confirm,   Action::back,      Action::page_prev,
                                   Action::page_next, Action::jump_prev, Action::jump_next,
                                   Action::l3,        Action::r3,        Action::menu,
                                   Action::west,      Action::north};
    path(at, {button(kActions[static_cast<int>(pad)])});
}

#else

inline void cover()
{
}
inline void path(const gfx::Rect &, std::initializer_list<Step>)
{
}
inline void widen(float)
{
}
inline Step across(int)
{
    return {};
}
inline Step down(int)
{
    return {};
}
inline Step button(Action, int = 1)
{
    return {};
}
inline void go(const gfx::Rect &, int, int, bool = false)
{
}
inline void press(const gfx::Rect &, Pad)
{
}

#endif

} // namespace hui::looks::pointer
