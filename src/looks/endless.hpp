// Dashboard looks - Endless scrolling: after a channel's last title, its first (System, Settings).
// Copyright (C) 2026 mfrafael
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "core/settings.hpp"
#include "looks/content.hpp"

namespace hui::looks::endless
{

// Channels of games and apps go round; the Settings tiles keep their ends.
inline bool goes_round(const Settings &settings, const Section &section)
{
    return settings.endless && section.pictures;
}

// Place i on a round of count.
constexpr int wrap(int i, int count)
{
    return count <= 0 ? 0 : (i % count + count) % count;
}

// The place `by` from `at`: past an end, the other end when the channel goes
// round, else no move.
constexpr int step(int at, int by, int count, bool round)
{
    const int next = at + by;
    if (next >= 0 && next < count)
        return next;
    return round && count > 1 ? wrap(next, count) : at;
}

// How far title i is from the focus along the row. Each title is there once:
// those just before the focus wait at its left, the rest at its right.
// `ahead`: how many the screen shows past the focus. With more titles than
// that, two wait at the left: the second is out of sight, and changes ends
// unseen.
constexpr int offset(int i, int focus, int count, int ahead, bool round)
{
    if (!round)
        return i - focus;
    const int behind = count > ahead + 2 ? 2 : count > 2 ? 1 : 0;
    return wrap(i - focus + behind, count) - behind;
}

} // namespace hui::looks::endless
