// Dashboard looks - The Xbox 360's on-screen keyboard, as each dashboard drew it.
// Copyright (C) 2026 mfrafael
// SPDX-License-Identifier: GPL-3.0-or-later

#include "looks/keypad.hpp"

#include "core/i18n.hpp"
#include "looks/buttons.hpp"
#include "looks/gallery.hpp"
#include "looks/light_panels.hpp"
#include "looks/nxe_panels.hpp"
#include "looks/pointer.hpp"
#include "ui/fonts.hpp"

#include <algorithm>
#include <array>
#include <string_view>
#include <utility>

namespace hui::looks
{

namespace
{

using gfx::Color;
using gfx::Rect;
using i18n::tr;

constexpr int kRows = 4;
constexpr int kColumns = 10;
constexpr int kLast = kRows; // Backspace and Space

// Forty keys a page, one after another.
constexpr std::array<std::string_view, 3> kPages = {
    "1234567890qwertyuiopasdfghjkl-zxcvbnm_@.",
    "!\"#$%&'()*+,-./:;<=>?@[\\]^_`{|}~€£¥§©®°·",
    "àáâãäåæçèéêëìíîïñòóôõöøœßùúûüýÿ¡¿čšžłğşő",
};

// How far a held Square waits before it deletes again, and between two.
constexpr float kFirstRepeat = 0.42f;
constexpr float kRepeat = 0.09f;

bool goes_on(char c) // a UTF-8 character's later bytes
{
    return (static_cast<unsigned char>(c) & 0xc0) == 0x80;
}

std::size_t next_of(std::string_view text, std::size_t at)
{
    if (at < text.size())
        ++at;
    while (at < text.size() && goes_on(text[at]))
        ++at;
    return at;
}

std::size_t before(std::string_view text, std::size_t at)
{
    if (at > 0)
        --at;
    while (at > 0 && goes_on(text[at]))
        --at;
    return at;
}

std::string capital(const std::string &letter)
{
    char32_t code = static_cast<unsigned char>(letter[0]);
    if (letter.size() == 2)
        code = (code & 0x1f) << 6 | (static_cast<unsigned char>(letter[1]) & 0x3f);
    else if (letter.size() != 1)
        return letter;
    const char32_t up = ui::upper_letter(code);
    if (up < 0x80)
        return std::string(1, static_cast<char>(up));
    return {static_cast<char>(0xc0 | up >> 6), static_cast<char>(0x80 | (up & 0x3f))};
}

// The tall key beside a row, counted down.
constexpr int side_of(int row)
{
    return row < 2 ? 0 : (row < 4 ? 1 : 2);
}
constexpr std::array<int, 3> kRowOfSide = {0, 2, 4};

// ---- what differs between the dashboards ----

// Places, in units from the keyboard's corner.
struct Places
{
    float key_w, key_h, step_y;
    float wide_y, wide_h;
    float side_w, side_h, side_step;
    bool word_first; // the tall keys' word over their button
};

constexpr float kFirstColumn = 146.0f;
constexpr float kStepX = 51.0f;

constexpr Places kNxe = {47.0f, 37.0f, 41.0f, 172.0f, 47.0f, 136.0f, 68.0f, 75.5f, true};
constexpr Places kKinect = {48.0f, 37.0f, 40.6f, 202.0f, 37.0f, 138.0f, 77.0f, 81.0f, false};
constexpr Places kBlades = {49.0f, 40.0f, 43.0f, 178.0f, 43.0f, 138.0f, 71.0f, 75.0f, false};

const Places &places(Dashboard look)
{
    return look == Dashboard::blades ? kBlades : (look == Dashboard::nxe ? kNxe : kKinect);
}

struct Cap
{
    Rect at;
    bool on = false;   // in front
    bool held = false; // Caps, or a page, that is on
};

void draw_cap(gfx::DrawList &list, Dashboard look, const Cap &cap, float scale)
{
    const Rect &r = cap.at;
    const float line = std::max(1.5f, scale);
    const Rect in = {r.x + line, r.y + line, r.w - 2.0f * line, r.h - 2.0f * line};
    switch (look)
    {
    case Dashboard::blades:
    {
        // The skin's: a dark line round brushed grey, pale green in front.
        const float round = 4.0f * scale;
        list.rounded_rect(r, round, Color::rgb(0x555659));
        const bool lit = cap.on || cap.held;
        const Color edge = Color::rgb(cap.on ? 0xdcf9d8 : (lit ? 0xd3e3cf : 0xe0e1e4));
        const Color middle = Color::rgb(cap.on ? 0xcdefc6 : (lit ? 0xb9cfb4 : 0xbfc0c2));
        const Rect top = {in.x, in.y, in.w, in.h / 2.0f + round};
        const Rect bottom = {in.x, in.y + in.h / 2.0f, in.w, in.h / 2.0f};
        list.gradient_rect(top, round * 0.7f, edge, middle);
        list.gradient_rect(bottom, round * 0.7f, middle, edge);
        list.gradient_rect({in.x, in.y + in.h / 2.0f, in.w, in.h / 2.0f - round}, 0.0f, middle,
                           Color::rgb(cap.on ? 0xd5f5cf : (lit ? 0xcadcc6 : 0xd0d1d4)));
        return;
    }
    case Dashboard::nxe:
    {
        const float round = 3.0f * scale;
        list.rounded_rect(r, round, Color::rgb(cap.on ? 0x9ee04a : 0x46565f));
        if (cap.on)
        {
            list.rounded_rect(in, round * 0.7f, Color::rgb(0x62b414));
            list.gradient_rect({in.x, in.y, in.w, in.h * 0.5f}, round * 0.7f, Color::rgb(0xa5dd5c),
                               Color::rgb(0x77c42c));
        }
        else
            list.rounded_rect(in, round * 0.7f, Color::rgb(cap.held ? 0x3f6a1c : 0x1f2c35));
        return;
    }
    case Dashboard::kinect:
    case Dashboard::metro:
        if (cap.on)
        {
            list.rounded_rect(r, 0.0f, Color::rgb(0x3f7a08));
            list.gradient_rect(in, 0.0f, Color::rgb(0x6fb40f), Color::rgb(0x4a8d0a));
            return;
        }
        // Only a line round the panel's own grey.
        list.rounded_rect(r, 0.0f, Color::rgb(0x8d9498));
        list.gradient_rect(in, 0.0f, Color::rgb(cap.held ? 0xbcd896 : 0xd8dddd),
                           Color::rgb(cap.held ? 0xaccb84 : 0xcfd5d5));
        return;
    }
}

Color ink(Dashboard look, bool on)
{
    if (look == Dashboard::nxe)
        return Color::rgb(0xffffff, on ? 1.0f : 0.94f);
    if (look == Dashboard::blades)
        return Color::rgb(0x17191b);
    return on ? Color::rgb(0xffffff) : Color::rgb(0x2a2f33);
}

// A shoulder button, a trigger, the stick or Start, in the one tone the
// keyboard has them, centred on cx, cy. Gives its width.
float draw_marked(gfx::DrawList &list, const app::Context &context, Dashboard look, Pad button,
                  float cx, float cy, float size)
{
    const bool night = look == Dashboard::nxe;
    const Color cap = Color::rgb(night ? 0x9aa3a7 : 0x22262a);
    const Color mark = Color::rgb(night ? 0x1b262e : 0xe4e8e8);
    if (button == Pad::options && context.settings.xbox_glyphs &&
        context.settings.device == Device::pad)
    {
        const float across = size * 0.42f;
        list.circle(cx, cy, size / 2.0f, cap);
        list.triangle({cx - across / 2.0f + size * 0.04f, cy - across / 2.0f, across, across}, mark,
                      0.0f, 1.57079633f);
        return size;
    }
    const ui::FontRef &bold = context.fonts.semibold;
    const std::string name = button_name(context.settings, button);
    const float text = size * 0.62f;
    const float wide = std::max(size * 1.35f, bold.measure(name, text) + size * 0.6f);
    list.rounded_rect({cx - wide / 2.0f, cy - size * 0.44f, wide, size * 0.88f}, size * 0.3f, cap);
    ui::text(list, bold, name, cx, cy + text * 0.36f, text, mark, gfx::Align::center);
    return wide;
}

void centred(gfx::DrawList &list, const ui::FontRef &font, const std::string &value, float x,
             float y, float size, float room, Color color)
{
    const float wide = font.measure(value, size);
    if (wide > room)
        size *= room / wide;
    ui::text(list, font, value, x, y + size * 0.35f, size, color, gfx::Align::center);
}

} // namespace

Dashboard dashboard_of(const app::Context &context)
{
    return static_cast<Dashboard>(std::clamp(context.look, 0, 3));
}

float draw_dashboard_button(gfx::DrawList &list, const app::Context &context, Pad button, float x,
                            float cy, float size)
{
    static constexpr std::array<std::string_view, 4> kNames = {"blades", "nxe", "kinect", "metro"};
    const std::string_view letter = button == Pad::confirm  ? "a"
                                    : button == Pad::back   ? "b"
                                    : button == Pad::square ? "x"
                                                            : "y";
    if (context.settings.device != Device::pad) // as wide as the key's name
        return draw_hint_button(list, context.fonts, context.settings, button, x, cy, size * 0.85f);
    const Rect at = {x, cy - size / 2.0f, size, size};
    pointer::press(at, button);
    if (draw_face(list, context.fonts, context.settings, button, at))
        return size;
    const Dashboard look = dashboard_of(context);
    const Picture face =
        picture(std::string(kNames[static_cast<std::size_t>(look)]) +
                (look == Dashboard::nxe ? "/legend-" : "/button-") + std::string(letter));
    if (face.texture == 0)
        return draw_hint_button(list, context.fonts, context.settings, button, x, cy, size);
    list.image(face.texture, at, gfx::kFullUv, Color::rgb(0xffffff));
    return size;
}

void draw_key_sheet(gfx::DrawList &list, const app::Context &context, const Rect &at, float upper)
{
    const Dashboard look = dashboard_of(context);
    if (look == Dashboard::nxe)
    {
        nxe_panels::draw_panel(list, at);
        return;
    }
    if (look == Dashboard::blades)
    {
        // The grey blade's brushed panel, with its light edge.
        list.rounded_rect({at.x - 3.0f, at.y - 3.0f, at.w + 6.0f, at.h + 6.0f}, 11.0f,
                          Color::rgb(0x6f726f));
        list.rounded_rect({at.x - 1.5f, at.y - 1.5f, at.w + 3.0f, at.h + 3.0f}, 9.5f,
                          Color::rgb(0xf4f5f4));
        list.gradient_rect(at, 8.0f, Color::rgb(0xcfd0cf), Color::rgb(0xb4b5b4));
        return;
    }
    const light_panels::Shades &shades =
        look == Dashboard::kinect ? light_panels::kinect() : light_panels::metro();
    list.gradient_rect(at, 0.0f, shades.sheet_top, shades.sheet_bottom);
    if (upper > 0.0f)
        list.gradient_rect({at.x, at.y, at.w, upper}, 0.0f, shades.grey_top, shades.grey_bottom);
}

void draw_key_field(gfx::DrawList &list, const app::Context &context, const Rect &at,
                    const std::string &line, std::size_t caret, float opacity)
{
    const ui::FontRef &font = context.fonts.regular;
    const Dashboard look = dashboard_of(context);
    const float round = look == Dashboard::blades ? 6.0f : (look == Dashboard::nxe ? 5.0f : 0.0f);
    if (look == Dashboard::blades || look == Dashboard::nxe)
        list.rounded_rect({at.x - 2.0f, at.y - 2.0f, at.w + 4.0f, at.h + 4.0f}, round + 2.0f,
                          Color::rgb(0x555b5e, opacity));
    list.gradient_rect(at, round, Color::rgb(0xd2d8d8, opacity), Color::rgb(0xeef1f1, opacity));
    const float size = at.h * 0.56f;
    const float pad = at.h * 0.24f;
    const float room = at.w - 2.0f * pad;
    const bool typing = caret != std::string::npos;
    const float before =
        typing ? font.measure(line.substr(0, std::min(caret, line.size())), size) : 0.0f;
    const float x = at.x + pad - std::max(0.0f, before - room);
    list.push_clip({at.x + pad * 0.5f, at.y, at.w - pad, at.h});
    ui::text(list, font, line, x, at.y + at.h / 2.0f + size * 0.35f, size,
             Color::rgb(0x17191b, opacity));
    if (typing)
        list.rounded_rect({x + before, at.y + at.h * 0.1f, 4.5f, at.h * 0.8f}, 0.0f,
                          Color::rgb(0x7dbb3a, opacity));
    list.pop_clip();
}

float Keypad::tall(Dashboard look)
{
    const Places &p = places(look);
    return 2.0f * p.side_step + p.side_h;
}

void Keypad::open(std::string text, std::size_t most)
{
    text_ = std::move(text);
    most_ = most;
    cursor_ = text_.size();
    page_ = Page::letters;
    caps_ = false;
    row_ = 2; // in the middle of the letters
    column_ = 4;
    held_ = 0.0f;
}

void Keypad::update(float dt)
{
    dt_ = dt;
}

std::string Keypad::key_at(int row, int column) const
{
    const std::string_view page = kPages[static_cast<std::size_t>(page_)];
    std::size_t at = 0;
    for (int i = 0; i < row * kColumns + column; ++i)
        at = next_of(page, at);
    const std::string letter(page.substr(at, next_of(page, at) - at));
    return caps_ && page_ != Page::symbols ? capital(letter) : letter;
}

std::string Keypad::focused() const
{
    if (column_ < 0 || column_ >= kColumns)
        return "";
    if (row_ == kLast)
        return column_ < kColumns / 2 ? "" : " ";
    return key_at(row_, column_);
}

Keypad::Result Keypad::type(const std::string &letter, app::Feedback &feedback)
{
    if (letter.empty() || text_.size() + letter.size() > most_)
    {
        feedback.play(audio::Cue::error);
        return Result::none;
    }
    text_.insert(cursor_, letter);
    cursor_ += letter.size();
    feedback.play(audio::Cue::focus);
    return Result::changed;
}

Keypad::Result Keypad::erase(app::Feedback &feedback)
{
    if (cursor_ == 0)
    {
        feedback.play(audio::Cue::error);
        return Result::none;
    }
    const std::size_t from = before(text_, cursor_);
    text_.erase(from, cursor_ - from);
    cursor_ = from;
    feedback.play(audio::Cue::focus);
    return Result::changed;
}

void Keypad::step_cursor(bool on, app::Feedback &feedback)
{
    const std::size_t to = on ? next_of(text_, cursor_) : before(text_, cursor_);
    feedback.play(to == cursor_ ? audio::Cue::error : audio::Cue::focus);
    cursor_ = to;
}

void Keypad::turn(Page page, app::Feedback &feedback)
{
    page_ = page_ == page ? Page::letters : page;
    feedback.play(audio::Cue::focus);
}

Keypad::Result Keypad::press_side(int key, app::Feedback &feedback)
{
    switch (key)
    {
    case 0:
    case 3:
        step_cursor(key == 3, feedback);
        break;
    case 1:
        turn(Page::symbols, feedback);
        break;
    case 2:
        caps_ = !caps_;
        feedback.play(audio::Cue::focus);
        break;
    case 4:
        turn(Page::accents, feedback);
        break;
    default:
        return Result::done;
    }
    return Result::none;
}

Keypad::Result Keypad::press(app::Feedback &feedback)
{
    if (column_ < 0 || column_ >= kColumns)
        return press_side(side_of(row_) + (column_ < 0 ? 0 : 3), feedback);
    if (row_ == kLast && column_ < kColumns / 2)
        return erase(feedback);
    return type(focused(), feedback);
}

bool Keypad::move(Direction way)
{
    const bool aside = column_ < 0 || column_ >= kColumns;
    if (way == Direction::left || way == Direction::right)
    {
        const int by = way == Direction::left ? -1 : 1;
        // Backspace and Space are one key each, five columns wide.
        if (row_ == kLast && !aside)
            column_ = column_ < kColumns / 2 ? (by < 0 ? -1 : kColumns / 2)
                                             : (by < 0 ? kColumns / 2 - 1 : kColumns);
        else
            column_ += by;
        if (column_ < -1)
            column_ = kColumns;
        else if (column_ > kColumns)
            column_ = -1;
        return true;
    }
    const int by = way == Direction::up ? -1 : 1;
    const int from = aside ? side_of(row_) : row_;
    const int last = aside ? 2 : kLast;
    if (from + by < 0 && exits_up_)
        return false;
    const int to = from + by < 0 ? last : (from + by > last ? 0 : from + by);
    row_ = aside ? kRowOfSide[static_cast<std::size_t>(to)] : to;
    return true;
}

Keypad::Result Keypad::handle(const InputFrame &input, app::Feedback &feedback)
{
    const float dt = std::exchange(dt_, 0.0f);
    feedback.keypad_up = true;
    if (!input.typed.empty() || input.erases > 0)
    {
        Result result = Result::none;
        for (int i = 0; i < input.erases && cursor_ > 0; ++i)
            result = erase(feedback);
        const std::string &typed = input.typed;
        for (std::size_t at = 0, next = 0; at < typed.size(); at = next)
        {
            // A character at a time: its bytes go in together.
            next = at + 1;
            while (next < typed.size() && goes_on(typed[next]))
                ++next;
            if (type(typed.substr(at, next - at), feedback) != Result::changed)
                break;
            result = Result::changed;
        }
        return result;
    }
    if (input.is_pressed(Action::back))
        return Result::cancelled;
    if (input.is_pressed(Action::menu))
        return Result::done;
    if (input.is_pressed(Action::west))
    {
        held_ = kFirstRepeat;
        return erase(feedback);
    }
    if (input.is_held(Action::west) && held_ > 0.0f)
    {
        held_ -= dt;
        if (held_ <= 0.0f)
        {
            held_ = kRepeat;
            return cursor_ > 0 ? erase(feedback) : Result::none;
        }
    }
    if (input.is_pressed(Action::north))
        return type(" ", feedback);
    constexpr std::pair<Action, int> kSides[] = {{Action::page_prev, 0},
                                                 {Action::jump_prev, 1},
                                                 {Action::l3, 2},
                                                 {Action::page_next, 3},
                                                 {Action::jump_next, 4}};
    for (const auto &[action, key] : kSides)
    {
        if (input.is_pressed(action))
            return press_side(key, feedback);
    }
    if (input.is_pressed(Action::confirm))
        return press(feedback);
    if (input.nav == Direction::none)
        return Result::none;
    if (!move(input.nav))
        return Result::up;
    feedback.play(audio::Cue::focus);
    return Result::none;
}

void Keypad::draw(gfx::DrawList &list, const app::Context &context, float x, float y, float scale,
                  bool active) const
{
    const ui::FontRef &font = context.fonts.regular;
    if (font.font == nullptr)
        return;
    const Dashboard look = dashboard_of(context);
    const Places &p = places(look);
    const auto at = [&](float ux, float uy, float uw, float uh) -> Rect
    { return {x + ux * scale, y + uy * scale, uw * scale, uh * scale}; };
    // Only a controller walks these keys. With a keyboard and mouse they are
    // there to be clicked: none is lit and none names a button.
    const bool typed = context.settings.device != Device::pad;
    const bool lit = active && !typed;
    const bool middle = lit && column_ >= 0 && column_ < kColumns;

    const float letter = 21.0f * scale;
    for (int row = 0; row < kRows; ++row)
    {
        for (int column = 0; column < kColumns; ++column)
        {
            const bool on = middle && row == row_ && column == column_;
            const Rect r = at(kFirstColumn + kStepX * static_cast<float>(column),
                              p.step_y * static_cast<float>(row), p.key_w, p.key_h);
            draw_cap(list, look, {r, on}, scale);
            // From the keys at the sides first in among the letters.
            const int in = std::clamp(column_, 0, kColumns - 1);
            pointer::path(r, {pointer::down(active ? 0 : 1), pointer::across(in - column_),
                              pointer::down(row - row_), pointer::across(column - in),
                              pointer::button(Action::confirm)});
            centred(list, font, key_at(row, column), r.x + r.w / 2.0f, r.y + r.h / 2.0f, letter,
                    r.w, ink(look, on));
        }
    }

    const float word = 19.0f * scale;
    const auto wide = [&](int half, Pad pad, const std::string &name)
    {
        const bool on = middle && row_ == kLast && column_ / (kColumns / 2) == half;
        const Rect r = at(kFirstColumn + static_cast<float>(half) * 5.0f * kStepX, p.wide_y,
                          4.0f * kStepX + p.key_w, p.wide_h);
        draw_cap(list, look, {r, on}, scale);
        const float face = 25.0f * scale;
        const float cy = r.y + r.h / 2.0f;
        const float from = r.x + 8.0f * scale;
        const float taken =
            typed ? 0.0f : draw_dashboard_button(list, context, pad, from, cy, face);
        ui::text(list, font, name, from + taken + 7.0f * scale, cy + word * 0.35f, word,
                 ink(look, on));
        pointer::path(r, {pointer::down(active ? 0 : 1),
                          pointer::button(half == 0 ? Action::west : Action::north)});
    };
    wide(0, Pad::square, tr("Backspace"));
    wide(1, Pad::triangle, tr("Space"));

    const auto tall = [&](int key, Pad pad, const std::string &name, bool held, float arrow)
    {
        const bool right = key > 2;
        const bool on = lit && column_ == (right ? kColumns : -1) && side_of(row_) == key % 3;
        const Rect r = at(right ? kWide - p.side_w : 0.0f,
                          p.side_step * static_cast<float>(key % 3), p.side_w, p.side_h);
        draw_cap(list, look, {r, on, held}, scale);
        const float cx = r.x + r.w / 2.0f;
        const float upper = r.y + r.h * 0.31f;
        const float lower = r.y + r.h * 0.71f;
        const float cy = p.word_first ? lower : upper;
        const float size = 29.0f * scale;
        const float cap =
            typed ? 0.0f : draw_marked(list, context, look, pad, cx, cy, size);
        if (arrow != 0.0f)
        {
            constexpr float kQuarter = 1.57079633f;
            const float side = 11.0f * scale;
            const float ax = cx + arrow * (cap / 2.0f + side * 1.1f);
            list.triangle({ax - side / 2.0f, cy - side / 2.0f, side, side}, ink(look, on), 0.0f,
                          arrow * kQuarter);
        }
        centred(list, font, name, cx, p.word_first ? upper : lower, word, r.w - 8.0f * scale,
                ink(look, on));
        constexpr Action kKeys[] = {Action::page_prev, Action::jump_prev, Action::l3,
                                    Action::page_next, Action::jump_next, Action::menu};
        pointer::path(r, {pointer::down(active ? 0 : 1), pointer::button(kKeys[key])});
    };
    tall(0, Pad::page_prev, tr("Cursor"), false, -1.0f);
    tall(1, Pad::jump_prev, page_ == Page::symbols ? tr("Letters") : tr("Symbols"),
         page_ == Page::symbols, 0.0f);
    tall(2, Pad::l3, tr("Caps"), caps_, 0.0f);
    tall(3, Pad::page_next, tr("Cursor"), false, 1.0f);
    tall(4, Pad::jump_next, page_ == Page::accents ? tr("Letters") : tr("Accents"),
         page_ == Page::accents, 0.0f);
    tall(5, Pad::options, tr("Done"), false, 0.0f);
}

} // namespace hui::looks
