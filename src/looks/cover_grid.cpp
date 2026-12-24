// Dashboard looks - More's choose a cover: every source's covers as tiles, one opened to confirm.
// Copyright (C) 2026 mfrafael
// SPDX-License-Identifier: GPL-3.0-or-later

#include "looks/cover_grid.hpp"

#include "core/i18n.hpp"
#include "core/save_file.hpp"
#include "library/library.hpp"
#include "looks/buttons.hpp"
#include "looks/content.hpp"
#include "looks/pointer.hpp"
#include "ui/fonts.hpp"

#include <sys/stat.h>

#include <algorithm>
#include <cmath>
#include <utility>

namespace hui::looks
{
namespace
{

using i18n::tr;
using State = ArtPicker::State;

constexpr float kLeft = 176.0f;
constexpr float kTop = 180.0f;
constexpr float kCellW = 244.0f;
constexpr float kCellH = 240.0f;
constexpr float kStepX = kCellW + 20.8f;
constexpr float kStepY = kCellH + 20.0f;
constexpr float kMargin = 10.0f; // the focus ring's room inside the clip
constexpr std::size_t kMaxPicture = 32u << 20;

long size_of(const std::string &path)
{
    struct stat info{};
    return ::stat(path.c_str(), &info) == 0 ? static_cast<long>(info.st_size) : -1;
}

} // namespace

void CoverGrid::open(const std::string &state_dir, const orion::LibraryPrefs &prefs,
                     std::string key, launchbox::Want want, bool system_square, bool square_list,
                     std::string in_use, bool chosen, std::string name, std::string heading)
{
    picker_.start(state_dir, prefs, std::move(key), std::move(want), system_square, square_list);
    in_use_ = std::move(in_use);
    chosen_ = chosen;
    name_ = std::move(name);
    heading_ = std::move(heading);
    viewing_ = false;
    pick_ = top_ = compared_ = 0;
    scroll_ = 0.0f;
    in_use_at_ = -1;
}

void CoverGrid::close()
{
    picker_.stop();
    viewing_ = false;
}

// The covers are saved the same way wherever they go, so the one in use is
// the one with the same bytes. One cover a frame, read only when the sizes
// are the same.
void CoverGrid::find_in_use()
{
    if (in_use_at_ >= 0 || in_use_.empty() || compared_ >= picker_.found() ||
        picker_.state(compared_) == State::waiting)
        return;
    const int at = compared_++;
    const std::string file = picker_.file(at);
    const long size = size_of(file);
    if (picker_.state(at) != State::ready || size <= 0 || size != size_of(in_use_))
        return;
    std::string one;
    std::string other;
    if (save::read_file(file, &one, kMaxPicture) && save::read_file(in_use_, &other, kMaxPicture) &&
        one == other)
        in_use_at_ = at;
}

void CoverGrid::move(Direction way, app::Feedback &feedback)
{
    const int found = picker_.found();
    int next = pick_;
    if (way == Direction::left || way == Direction::right)
        next += way == Direction::right ? 1 : -1;
    else if (viewing_)
        return;
    else if (way == Direction::up)
        next -= kAcross;
    else if (pick_ / kAcross < (found - 1) / kAcross) // a last row not full has its end
        next = std::min(pick_ + kAcross, found - 1);
    else
        next = found;
    if (next < 0 || next >= found)
    {
        feedback.play(audio::Cue::error);
        return;
    }
    pick_ = next;
    feedback.play(audio::Cue::focus);
}

CoverGrid::Done CoverGrid::update(app::Context &context, const InputFrame &input, float dt,
                                  app::Feedback &feedback)
{
    Done done = Done::no;
    find_in_use();
    if (input.nav != Direction::none)
        move(input.nav, feedback);
    else if (input.is_pressed(Action::confirm))
    {
        if (picker_.state(pick_) != State::ready)
            feedback.play(audio::Cue::error);
        else if (viewing_)
            done = Done::taken;
        else
        {
            viewing_ = true;
            feedback.play(audio::Cue::select);
        }
    }
    else if (input.is_pressed(Action::west) && !viewing_)
    {
        if (chosen_)
            done = Done::automatic;
        else
            feedback.play(audio::Cue::error);
    }
    else if (input.is_pressed(Action::back))
    {
        feedback.play(audio::Cue::back);
        if (!std::exchange(viewing_, false))
            done = Done::back;
    }
    else if (input.is_pressed(Action::menu))
        done = Done::closed;

    const int row = pick_ / kAcross;
    top_ = std::clamp(top_, row - kRows + 1, row);
    const float to = static_cast<float>(top_);
    scroll_ +=
        (to - scroll_) * (context.settings.reduced_motion ? 1.0f : 1.0f - std::exp(-dt * 16.0f));
    if (std::abs(to - scroll_) < 0.002f)
        scroll_ = to;
    // The rows on screen first, then the one below and the one above.
    const int first = static_cast<int>(scroll_) * kAcross;
    const auto want = [&](int from, int to_row)
    {
        for (int n = std::max(0, from); n < std::min(picker_.found(), to_row); ++n)
        {
            if (picker_.state(n) == State::ready)
                context.thumbs.push_back(picker_.file(n));
        }
    };
    want(first, first + (kRows + 1) * kAcross);
    want(first - kAcross, first);
    return done;
}

void CoverGrid::draw(gfx::DrawList &list, const app::Context &context) const
{
    pointer::cover();
    const ui::FontRef &body = context.fonts.regular;
    // Nearly black: the covers are judged on their own, not over the look.
    list.rounded_rect({0.0f, 0.0f, 1920.0f, 1080.0f}, 0.0f, gfx::Color::rgb(0x0b0c0f, 0.97f));
    const int found = picker_.found();
    const gfx::Color grey = gfx::Color::rgb(0xa8adb8);
    ui::text(list, context.fonts.semibold, name_, kLeft, 88.0f, 40.0f, gfx::Color::rgb(0xffffff));
    ui::text(list, body,
             heading_ + (picker_.note().empty() ? std::string() : "    " + picker_.note()), kLeft,
             134.0f, 28.0f, grey);
    if (found > 0)
        ui::text(list, body,
                 picker_.source(pick_) + " · " + std::to_string(pick_ + 1) + " / " +
                     std::to_string(found),
                 1920.0f - kLeft, 134.0f, 28.0f, grey, gfx::Align::right);
    if (found <= 0)
        ui::text(list, body,
                 found < 0 ? tr("Looking for pictures…")
                 : picker_.index_missing()
                     ? tr("LaunchBox's index is not here yet: it is fetched with the covers")
                     : tr("No source has pictures for it"),
                 960.0f, 560.0f, 30.0f, gfx::Color::rgb(0xd0d4dc), gfx::Align::center);
    else if (viewing_)
        draw_one(list, context);
    else
        draw_tiles(list, context);
    draw_hints(list, context);
}

void CoverGrid::draw_tiles(gfx::DrawList &list, const app::Context &context) const
{
    const ui::FontRef &body = context.fonts.regular;
    const gfx::Color white = gfx::Color::rgb(0xffffff);
    const gfx::Rect room = {kLeft - kMargin, kTop - kMargin, 1920.0f - 2.0f * (kLeft - kMargin),
                            kRows * kStepY - 20.0f + 2.0f * kMargin};
    list.push_clip(room);
    const int first = static_cast<int>(scroll_) * kAcross;
    const int last = std::min(picker_.found(), first + (kRows + 1) * kAcross);
    for (int n = first; n < last; ++n)
    {
        const gfx::Rect cell = {kLeft + static_cast<float>(n % kAcross) * kStepX,
                                kTop + (static_cast<float>(n / kAcross) - scroll_) * kStepY, kCellW,
                                kCellH};
        const auto thumb = context.library.thumbs.find(picker_.file(n));
        const bool ready = picker_.state(n) == State::ready &&
                           thumb != context.library.thumbs.end() && thumb->second.texture != 0;
        const gfx::Rect shown = ready ? fit(cell, static_cast<float>(thumb->second.width) /
                                                      static_cast<float>(thumb->second.height))
                                      : cell;
        pointer::go(cell, n % kAcross - pick_ % kAcross, n / kAcross - pick_ / kAcross);
        if (n == pick_)
            list.rounded_rect({shown.x - 7.0f, shown.y - 7.0f, shown.w + 14.0f, shown.h + 14.0f},
                              8.0f, white);
        if (ready)
            list.image(thumb->second.texture, shown, gfx::kFullUv, white);
        else
        {
            const bool failed = picker_.state(n) == State::failed;
            list.rounded_rect(shown, 4.0f, gfx::Color::rgb(0x202329));
            ui::text(list, body, failed ? tr("Not available") : "…", cell.x + cell.w / 2.0f,
                     cell.y + cell.h / 2.0f + 8.0f, 22.0f, gfx::Color::rgb(0x7d828d),
                     gfx::Align::center);
        }
        if (n == in_use_at_)
        {
            const std::string text = tr("In use");
            const float wide = context.fonts.semibold.measure(text, 20.0f) + 24.0f;
            list.rounded_rect({shown.x + 8.0f, shown.y + shown.h - 40.0f, wide, 32.0f}, 16.0f,
                              gfx::Color::rgb(0x4f9a1f));
            ui::text(list, context.fonts.semibold, text, shown.x + 20.0f, shown.y + shown.h - 17.0f,
                     20.0f, white);
        }
    }
    list.pop_clip();
    // Where this screen is among the rows, when there are more.
    const int rows = (picker_.found() + kAcross - 1) / kAcross;
    if (rows > kRows)
    {
        const gfx::Rect track = {1920.0f - kLeft + 26.0f, kTop, 6.0f, kRows * kStepY - 20.0f};
        const float part = static_cast<float>(kRows) / static_cast<float>(rows);
        list.rounded_rect(track, 3.0f, gfx::Color::rgb(0xffffff, 0.12f));
        list.rounded_rect({track.x, track.y + track.h * scroll_ / static_cast<float>(rows), track.w,
                           track.h * part},
                          3.0f, gfx::Color::rgb(0xffffff, 0.7f));
    }
}

void CoverGrid::draw_one(gfx::DrawList &list, const app::Context &context) const
{
    const gfx::Rect box = {360.0f, kTop, 1200.0f, 760.0f};
    const std::string file = picker_.file(pick_);
    const gfx::Color white = gfx::Color::rgb(0xffffff);
    const State state = picker_.state(pick_);
    const auto thumb = context.library.thumbs.find(file);
    if (state == State::ready && context.backdrop_shown == file && context.backdrop_texture != 0)
        list.image(context.backdrop_texture, fit(box, std::max(0.2f, context.backdrop_aspect)),
                   gfx::kFullUv, white);
    // Its small copy while the large one is read.
    else if (state == State::ready && thumb != context.library.thumbs.end() &&
             thumb->second.texture != 0)
        list.image(thumb->second.texture,
                   fit(box, static_cast<float>(thumb->second.width) /
                                static_cast<float>(thumb->second.height)),
                   gfx::kFullUv, white);
    else
        ui::text(list, context.fonts.regular,
                 state == State::failed ? tr("This one could not be fetched") : tr("Fetching…"),
                 960.0f, box.y + box.h / 2.0f, 30.0f, gfx::Color::rgb(0xd0d4dc),
                 gfx::Align::center);
}

void CoverGrid::draw_hints(gfx::DrawList &list, const app::Context &context) const
{
    constexpr float kText = 26.0f;
    constexpr float kKey = 36.0f;
    const float baseline = 1020.0f;
    const gfx::Color grey = gfx::Color::rgb(0xc4c8d0);
    float x = kLeft;
    const auto hint = [&](Pad pad, const std::string &text)
    {
        x += draw_hint_button(list, context.fonts, context.settings, pad, x,
                              baseline - kText * 0.36f, kKey) +
             10.0f;
        x += ui::text(list, context.fonts.regular, text, x, baseline, kText, grey) + 44.0f;
    };
    if (picker_.found() > 0)
        hint(Pad::confirm, viewing_ ? tr("Use this cover") : tr("View"));
    if (chosen_ && !viewing_)
        hint(Pad::square, tr("Back to the automatic cover"));
    hint(Pad::back, tr("Back"));
    if (viewing_)
        ui::text(list, context.fonts.regular, tr("Left and right: another"), 1920.0f - kLeft,
                 baseline, kText, grey, gfx::Align::right);
}

} // namespace hui::looks
