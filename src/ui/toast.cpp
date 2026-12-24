// Xenia Dashboard - A notification, the same in every dashboard.
// Copyright (C) 2026 mfrafael
// SPDX-License-Identifier: GPL-3.0-or-later

#include "ui/toast.hpp"

#include <algorithm>
#include <string>

namespace hui::ui
{

namespace
{
// The 1.x's sizes on the 1920 x 1080 canvas, a tenth smaller; the corner it
// sits in is the 1.x's.
constexpr float kScale = 0.9f;
constexpr float kRight = 1824.0f;
constexpr float kTop = 65.0f;
constexpr float kHeight = 128.0f * kScale;
constexpr float kPad = 10.0f * kScale;
constexpr float kIcon = 108.0f * kScale;
constexpr float kGap = 27.0f * kScale;
constexpr float kEnd = 61.0f * kScale;
constexpr float kNarrowest = 576.0f * kScale;
constexpr float kWidest = 998.0f * kScale;
constexpr float kTitle = 37.0f * kScale;
constexpr float kText = 28.0f * kScale;
constexpr float kSlide = 0.5f;
constexpr float kFade = 0.35f;
constexpr float kRoom = kWidest - kPad - kIcon - kGap - kEnd;

float eased(float t)
{
    const float left = 1.0f - std::clamp(t, 0.0f, 1.0f);
    return 1.0f - left * left * left;
}

// The download arrow in its ring, from the 1.x's drawing (a 100-unit square).
void draw_icon(gfx::DrawList &list, float cx, float cy)
{
    constexpr float k = kIcon / 100.0f; // already a tenth smaller
    constexpr float kQuarter = 1.5707963f;
    list.circle(cx, cy, 48.0f * k, gfx::Color::rgb(0x0d0f0f));
    list.ring(cx, cy, 42.5f * k, 9.0f * k, gfx::Color::rgb(0x6b7777));
    // Clockwise from the top: the quarter from the left to it.
    list.arc(cx, cy, 42.5f * k, 9.0f * k, 3.0f * kQuarter, kQuarter, gfx::Color::rgb(0x62c45a),
             false);
    list.circle(cx, cy, 30.0f * k, gfx::Color::rgb(0x161a1a));
    const gfx::Color green = gfx::Color::rgb(0x7fd873);
    list.rounded_rect({cx - 5.0f * k, cy - 25.0f * k, 10.0f * k, 26.0f * k}, 2.0f * k, green);
    list.triangle({cx - 17.0f * k, cy - 2.0f * k, 34.0f * k, 19.0f * k}, green, 0.0f,
                  2.0f * kQuarter);
    list.line(cx - 18.0f * k, cy + 24.0f * k, cx + 18.0f * k, cy + 24.0f * k, 6.0f * k,
              gfx::Color::rgb(0xffffff));
}
} // namespace

gfx::Rect toast_box(const Fonts &fonts, std::string_view title, std::string_view text, float age,
                    float left, bool still)
{
    const float words = std::max(fonts.semibold.measure(upper(title), kTitle),
                                 fonts.semibold.measure(text, kText));
    const float width =
        std::clamp(kPad + kIcon + kGap + words + kEnd, kNarrowest, kWidest);
    const float there = still ? 1.0f : std::min(eased(age / kSlide), eased(left / kSlide));
    const float rest = kRight - width;
    return {rest + (1.0f - there) * (gfx::kVirtualWidth - rest), kTop, width, kHeight};
}

void draw_toast(gfx::DrawList &list, const Fonts &fonts, std::string_view title,
                std::string_view text, float age, float left, bool still)
{
    const gfx::Rect box = toast_box(fonts, title, text, age, left, still);
    constexpr float kRound = kHeight / 2.0f;
    list.push_opacity(std::clamp(std::min(age, left) / kFade, 0.0f, 1.0f));
    list.shadow({box.x, box.y + 8.0f * kScale, box.w, box.h}, kRound, 22.0f * kScale,
                gfx::Color::rgb(0x000000, 0.6f));
    list.gradient_rect(box, kRound, gfx::Color::rgb(0x788484), gfx::Color::rgb(0x535d5d));
    list.bordered_rect(box, kRound, gfx::Color::rgb(0x000000, 0.0f), 1.5f,
                       gfx::Color::rgb(0xffffff, 0.18f));
    draw_icon(list, box.x + kPad + kIcon / 2.0f, box.cy());

    const float x = box.x + kPad + kIcon + kGap;
    const float room = std::min(box.w - kPad - kIcon - kGap - kEnd, kRoom);
    const ParagraphLines lines = paragraph_lines(fonts.semibold, text, kText, room + 1.0f, 2);
    const bool two = lines.lines.size() > 1;
    ui::text(list, fonts.semibold, fonts.semibold.font->fit(upper(title), kTitle, room + 1.0f), x,
             box.y + (two ? 48.0f : 59.0f) * kScale, kTitle, gfx::Color::rgb(0xffffff));
    paragraph(list, fonts.semibold, lines, x, box.y + (two ? 80.0f : 96.0f) * kScale, kText, 32.0f * kScale,
              gfx::Color::rgb(0xffffff, 0.95f));
    list.pop_opacity();
}

} // namespace hui::ui
