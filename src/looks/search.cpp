// Dashboard looks - Triangle: any title on the console found by its name, in every look.
// Copyright (C) 2026 mfrafael
// SPDX-License-Identifier: GPL-3.0-or-later

#include "looks/pointer.hpp"
#include "looks/search.hpp"

#include "core/i18n.hpp"
#include "library/library.hpp"
#include "looks/buttons.hpp"
#include "looks/systems.hpp"
#include "ui/fonts.hpp"

#include <algorithm>
#include <cmath>
#include <tuple>
#include <utility>
#include <vector>

namespace hui::looks
{
namespace
{

using i18n::tr;

constexpr float kFadeFor = 0.15f;
constexpr std::size_t kMostTyped = 40;
constexpr int kAcross = 7;
constexpr float kLeft = 176.0f;
constexpr float kWidth = 1568.0f;
constexpr float kCardW = 200.0f;
// An Xbox 360 cover's shape (looks/content.cpp, kPortrait).
constexpr float kCardH = kCardW / 0.72f;
constexpr float kCardGap = 28.0f;
constexpr float kCardsTop = 184.0f;
constexpr float kKeysScale = 1.35f;
constexpr float kSheetPad = 28.0f;
constexpr float kKeysLeft = (1920.0f - Keypad::kWide * kKeysScale) / 2.0f;
// The keyboard's sheet.
gfx::Rect sheet_of(const app::Context &context)
{
    return {kKeysLeft - kSheetPad, 648.0f, Keypad::kWide * kKeysScale + 2.0f * kSheetPad,
            Keypad::tall(dashboard_of(context)) * kKeysScale + 2.0f * kSheetPad};
}

// The plain letters of U+00C0 to U+017F, two per character.
constexpr std::string_view kPlain =
    "a a a a a a aec e e e e i i i i d n o o o o o   o u u u u y thssa a a a a a aec e e e e i i "
    "i i d n o o o o o   o u u u u y thy a a a a a a c c c c c c c c d d d d e e e e e e e e e e "
    "g g g g g g g g h h h h i i i i i i i i i i ijijj j k k k l l l l l l l l l l n n n n n n n "
    "n n o o o o o o oeoer r r r r r s s s s s s s s t t t t t t u u u u u u u u u u u u w w y y "
    "y z z z z z z s ";
static_assert(kPlain.size() == 2 * (0x180 - 0xC0));

} // namespace

// The first of the cards on the screen, for a focus on the one at `at`.
static int first_card(int at, int count)
{
    return std::clamp(at - kAcross / 2, 0, std::max(0, count - kAcross));
}

gfx::Rect search_card(int column)
{
    return {kLeft + static_cast<float>(column) * (kCardW + kCardGap), kCardsTop, kCardW, kCardH};
}

std::string search_text(std::string_view name)
{
    std::string out;
    const auto space = [&out]
    {
        if (!out.empty() && out.back() != ' ')
            out += ' ';
    };
    for (std::size_t i = 0; i < name.size(); ++i)
    {
        const unsigned char c = static_cast<unsigned char>(name[i]);
        if (c >= 0xC3 && c <= 0xC5 && i + 1 < name.size())
        {
            const std::size_t code = static_cast<std::size_t>(c & 0x1F) << 6 |
                                     (static_cast<unsigned char>(name[++i]) & 0x3F);
            for (const char letter : kPlain.substr(2 * (code - 0xC0), 2))
            {
                if (letter != ' ')
                    out += letter;
            }
        }
        else if (c >= 'A' && c <= 'Z')
            out += static_cast<char>(c - 'A' + 'a');
        else if ((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9'))
            out += static_cast<char>(c);
        else if (c == 0xC2 && i + 1 < name.size()) // (C), (R), a raised 2: no letters
            ++i;
        else if (c == 0xE2 && i + 2 < name.size())
        {
            // A curly apostrophe is in a word as a plain one is; a trade mark
            // is no letter; a dash parts two words.
            const std::string_view mark = name.substr(i, 3);
            i += 2;
            if (mark != "\xE2\x80\x99" && mark != "\xE2\x84\xA2")
                space();
        }
        else if (c >= 0x80)
            out += static_cast<char>(c); // another alphabet, as it is
        else if (c != '\'' && c != '.')
            space();
    }
    if (!out.empty() && out.back() == ' ')
        out.pop_back();
    return out;
}

Section find_titles(const app::Context &context, std::string_view typed)
{
    Section found;
    found.pictures = true;
    const std::string text = search_text(typed);
    if (text.empty())
        return found;
    std::vector<std::string> words;
    for (std::size_t from = 0; from < text.size();)
    {
        const std::size_t to = std::min(text.find(' ', from), text.size());
        words.push_back(text.substr(from, to - from));
        from = to + 1;
    }
    struct Hit
    {
        int rank;
        std::string name;
        Entry entry;
    };
    std::vector<Hit> hits;
    const std::vector<library::Title> &titles = context.library.titles;
    for (std::size_t i = 0; i < titles.size(); ++i)
    {
        const library::Title &title = titles[i];
        // A space in front, so that a word that begins is " word".
        const std::string name = " " + search_text(title.name);
        const auto all = [&](const char *before)
        {
            return std::all_of(words.begin(), words.end(), [&](const std::string &word)
                               { return name.find(before + word) != std::string::npos; });
        };
        if (!all("") || is_hidden(context.library, title.id))
            continue;
        Hit hit{name.compare(1, text.size(), text) == 0 ? 0 : (all(" ") ? 1 : 2), name, {}};
        hit.entry.title = title.name;
        hit.entry.title_at = static_cast<int>(i);
        if (true) // as the tabs name them
            hit.entry.detail = title.pc ? "PC" : "Xbox 360";
        else if (title.is_rom())
            hit.entry.detail = system_console(title.system);
        else if (const std::string system = shape_system(title); !system.empty())
            hit.entry.detail = shape_label(system);
        else
            hit.entry.detail = tr("App");
        hits.push_back(std::move(hit));
    }
    std::stable_sort(hits.begin(), hits.end(), [](const Hit &a, const Hit &b)
                     { return std::tie(a.rank, a.name) < std::tie(b.rank, b.name); });
    for (Hit &hit : hits)
        found.entries.push_back(std::move(hit.entry));
    return found;
}

bool Search::update(app::Context &context, const InputFrame &input, const Entry *focused, float dt,
                    app::Feedback &feedback, Launcher &launcher, MoreMenu &menu)
{
    clock_ += dt;
    keys_.update(dt);
    shown_ = std::clamp(shown_ + (open_ ? dt : -dt) / kFadeFor, 0.0f, 1.0f);
    const bool starting = launcher.playing();
    if (!open_)
    {
        context.search_sharp.clear();
        if (menu.update(context, input, focused, dt, feedback, launcher))
            return true;
        if (starting || !input.is_pressed(Action::north))
            return false;
        open_ = true;
        choosing_ = false;
        keys_.set_exits_up(true); // to what was found
        keys_.open("", kMostTyped);
        find(context);
        feedback.play(audio::Cue::modal_open);
        return true;
    }
    if (generation_ != context.library.generation)
        find(context);
    const bool chosen = choosing_ && !found_.entries.empty();
    // Of the closed More a title found has Options and Square, as on a look.
    InputFrame to_menu = input;
    if (!menu.is_open())
    {
        to_menu.nav = Direction::none;
        to_menu.pressed &=
            chosen && !starting ? action_bit(Action::menu) | action_bit(Action::west) : 0u;
    }
    const Entry *entry = chosen ? &found_.entries[static_cast<std::size_t>(at_)] : nullptr;
    if (menu.update(context, to_menu, entry, dt, feedback, launcher) || starting)
        return true;
    if (input.is_pressed(Action::back))
    {
        open_ = false;
        feedback.play(audio::Cue::modal_close);
    }
    else if (chosen)
        choose(context, input, feedback, launcher);
    else
        type(context, input, feedback);
    if (open_)
        want_icons(context, found_, at_ - kAcross, at_ + 2 * kAcross);
    want_covers(context);
    return true;
}

void Search::type(app::Context &context, const InputFrame &input, app::Feedback &feedback)
{
    choosing_ = false;
    const Keypad::Result result = keys_.handle(input, feedback);
    if (result == Keypad::Result::changed)
    {
        at_ = 0;
        find(context);
    }
    if (result != Keypad::Result::done && result != Keypad::Result::up)
        return;
    choosing_ = !found_.entries.empty();
    feedback.play(choosing_ ? audio::Cue::focus : audio::Cue::error);
}

void Search::choose(app::Context &context, const InputFrame &input, app::Feedback &feedback,
                    Launcher &launcher)
{
    if (input.is_pressed(Action::confirm))
    {
        launcher.press(context, found_.entries[static_cast<std::size_t>(at_)], feedback);
        return;
    }
    if (input.nav == Direction::none)
        return;
    const int next = at_ + (input.nav == Direction::right ? 1 : -1);
    if (input.nav == Direction::down)
        choosing_ = false;
    else if (input.nav == Direction::up || next < 0 ||
             next >= static_cast<int>(found_.entries.size()))
    {
        feedback.play(audio::Cue::error);
        return;
    }
    else
        at_ = next;
    feedback.play(audio::Cue::focus);
}

void Search::find(const app::Context &context)
{
    const std::string was = at_ < static_cast<int>(found_.entries.size())
                                ? found_.entries[static_cast<std::size_t>(at_)].title
                                : std::string();
    found_ = find_titles(context, keys_.text());
    // Games that came or went meanwhile: the focus stays on its title.
    if (std::exchange(generation_, context.library.generation) != generation_)
    {
        for (std::size_t i = 0; i < found_.entries.size(); ++i)
        {
            if (found_.entries[i].title == was)
                at_ = static_cast<int>(i);
        }
    }
    at_ = std::clamp(at_, 0, std::max(0, static_cast<int>(found_.entries.size()) - 1));
}

void Search::draw(gfx::DrawList &list, const app::Context &context) const
{
    if (shown_ <= 0.0f || context.fonts.semibold.font == nullptr)
        return;
    pointer::cover();
    const float a = shown_;
    const ui::FontRef &body = context.fonts.regular;
    list.rounded_rect({0.0f, 0.0f, 1920.0f, 1080.0f}, 0.0f, gfx::Color::rgb(0x0b0c0f, 0.93f * a));
    const gfx::Rect field = {kLeft, 64.0f, kWidth, 76.0f};
    const std::string &typed = keys_.text();
    const bool blink = !choosing_ && std::fmod(clock_, 1.0f) < 0.6f;
    draw_key_field(list, context, field, typed, blink ? keys_.cursor() : std::string::npos, a);
    const float baseline = field.y + 50.0f;
    if (typed.empty())
        ui::text(list, body, tr("Search every console by name"), field.x + 34.0f, baseline, 34.0f,
                 gfx::Color::rgb(0x757b82, a));
    const std::size_t count = found_.entries.size();
    if (!typed.empty())
    {
        const std::string said =
            count == 0 ? tr("Nothing found")
                       : (choosing_ ? std::to_string(at_ + 1) + " / " : std::string()) +
                             std::to_string(count);
        ui::text(list, body, said, field.x + field.w - 24.0f, baseline, 28.0f,
                 gfx::Color::rgb(0x5a5f6a, a), gfx::Align::right);
    }
    draw_found(list, context, a);
    draw_hints(list, context, a);
    if (open_)
    {
        const gfx::Rect sheet = sheet_of(context);
        draw_key_sheet(list, context, sheet);
        keys_.draw(list, context, kKeysLeft, sheet.y + kSheetPad, kKeysScale, !choosing_);
    }
}

// Asked for anew each frame; none once it is closed.
void Search::want_covers(app::Context &context) const
{
    std::vector<std::string> ids;
    const int count = static_cast<int>(found_.entries.size());
    const int first = first_card(at_, count);
    for (int i = first; open_ && i < std::min(count, first + kAcross); ++i)
    {
        const int at = found_.entries[static_cast<std::size_t>(i)].title_at;
        if (at >= 0 && static_cast<std::size_t>(at) < context.library.titles.size())
            ids.push_back(context.library.titles[static_cast<std::size_t>(at)].id);
    }
    if (ids != context.search_sharp)
        context.search_sharp = std::move(ids);
}

void Search::draw_found(gfx::DrawList &list, const app::Context &context, float a) const
{
    const int count = static_cast<int>(found_.entries.size());
    const int first = first_card(at_, count);
    for (int i = first; i < std::min(count, first + kAcross); ++i)
    {
        const Entry &entry = found_.entries[static_cast<std::size_t>(i)];
        const gfx::Rect frame = search_card(i - first);
        const float x = frame.x;
        const bool on = choosing_ && i == at_;
        if (on)
            list.rounded_rect({x - 8.0f, kCardsTop - 8.0f, kCardW + 16.0f, kCardH + 16.0f}, 10.0f,
                              gfx::Color::rgb(0xffffff, a));
        if (choosing_)
            pointer::go(frame, i - at_, 0);
        else
            pointer::path(frame, {pointer::button(Action::menu), pointer::across(i - at_)});
        list.rounded_rect(frame, 0.0f, gfx::Color::rgb(0x2b2e33, a));
        if (const Art art = art_of(context, entry); art.texture != 0 && a >= 1.0f)
            draw_framed(list, art, frame);
        draw_update_band(list, context, entry, frame);
        ui::paragraph(list, context.fonts.semibold, entry.title, x, kCardsTop + kCardH + 40.0f,
                      24.0f, kCardW, 28.0f, gfx::Color::rgb(0xffffff, (on ? 1.0f : 0.8f) * a), 2);
        ui::paragraph(list, context.fonts.regular, entry.detail, x, kCardsTop + kCardH + 98.0f,
                      21.0f, kCardW, 24.0f, gfx::Color::rgb(0xa8adb8, a), 1);
    }
}

void Search::draw_hints(gfx::DrawList &list, const app::Context &context, float a) const
{
    if (a < 1.0f)
        return;
    const gfx::Rect sheet = sheet_of(context);
    const float cy = sheet.y - 40.0f;
    float x = sheet.x;
    const auto hint = [&](Pad pad, const std::string &text)
    {
        x += (pad == Pad::options ? draw_key(list, context, pad, x, cy, 34.0f)
                                  : draw_dashboard_button(list, context, pad, x, cy, 36.0f)) +
             12.0f;
        x += ui::text(list, context.fonts.regular, text, x, cy + 9.0f, 25.0f,
                      gfx::Color::rgb(0xd8dbe0));
        pointer::widen(x);
        x += 44.0f;
    };
    if (choosing_)
    {
        hint(Pad::confirm, tr("Open"));
        hint(Pad::square, tr("Favorite"));
        hint(Pad::options, tr("More"));
    }
    else if (!found_.entries.empty())
        hint(Pad::options, tr("Go to the results"));
    hint(Pad::back, tr("Close"));
}

} // namespace hui::looks
