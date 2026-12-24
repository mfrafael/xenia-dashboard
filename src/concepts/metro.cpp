// Dashboard looks - Design "Metro": the Metro dashboard of the Xbox 360 (2011).
// Copyright (C) 2026 mfrafael
// SPDX-License-Identifier: GPL-3.0-or-later
//
// A replica of dashboard 2.0.15574, ported from the Xenia Dashboard's Metro
// view (skins/metro-v1 there; measured on a 1280 x 720 capture, in vw/vh).
// What makes it feel like the console:
//
//   - the lowercase pivot of channel names along the top, the open one white;
//   - under it a grid of square green tiles two rows high, filled column by
//     column; game covers keep the grid's height and take a cover's width;
//   - the grid is centred while it fits between the pivot's margins, and
//     otherwise glides just enough to keep the focused column inside them;
//   - Left and Right walk the columns and, past the first or the last one,
//     open the next channel (the pivot stops at both ends); L2 and R2 do it
//     at once (the console's bumpers did; here L1 and R1 change the system
//     on Emulators, the owner's choice, looks/systems.hpp);
//   - the Kinect dashboard's sounds, which this one plays too.

#include "concepts/concepts.hpp"

#include "core/i18n.hpp"
#include "core/tween.hpp"
#include "looks/buttons.hpp"
#include "library/icon.hpp"
#include "looks/content.hpp"
#include "looks/endless.hpp"
#include "looks/gallery.hpp"
#include "looks/help.hpp"
#include "looks/light_panels.hpp"
#include "looks/metro_page.hpp"
#include "looks/more.hpp"
#include "looks/name_scroll.hpp"
#include "looks/pointer.hpp"
#include "looks/settings_screen.hpp"
#include "looks/launch.hpp"
#include "looks/order.hpp"
#include "looks/search.hpp"
#include "looks/systems.hpp"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <string>
#include <utility>
#include <vector>

namespace hui::concepts
{

namespace
{

namespace light = looks::light_panels;
using gfx::Color;
using gfx::Rect;

constexpr float kW = 1920.0f;
constexpr float kH = 1080.0f;
constexpr float vw(float percent)
{
    return percent * kW / 100.0f;
}
constexpr float vh(float percent)
{
    return percent * kH / 100.0f;
}

// metro-v1-skin.js: ROWS, TOP, TILE, GAP, LEFT, RIGHT, COVER.
constexpr int kRows = 2;
constexpr float kTop = vh(30.8f);
constexpr float kTile = vh(20.83f);
constexpr float kGap = vh(0.42f);
constexpr float kLeft = vw(14.7f);
constexpr float kRight = vw(85.3f);
// cubic-bezier(.18,.74,.25,1) over 0.3 s.
constexpr float kOmega = 17.0f;

const Color kWhite = Color::rgb(0xffffff);
const Color kTileGreen = Color::rgb(0x5a9e1e);
const Color kTileFocus = Color::rgb(0x6fb12f);

struct Art
{
    looks::Picture background, button_a, button_b, button_x, button_y;
    looks::Picture console, profiles, games, advanced, disc, themes, sound, family;

    Art()
    {
        const auto get = [](const char *name)
        { return looks::picture(std::string("metro/") + name); };
        background = get("background");
        button_a = get("button-a");
        button_b = get("button-b");
        button_x = get("button-x");
        button_y = get("button-y");
        console = get("icon-console");
        profiles = get("icon-profiles");
        games = get("icon-games");
        advanced = get("icon-xenia");
        disc = get("icon-disc");
        themes = get("icon-themes");
        sound = get("icon-sound");
        family = get("icon-family");
    }

    const looks::Picture &icon(looks::Role role) const
    {
        switch (role)
        {
        case looks::Role::game:
        case looks::Role::add_game:
            return games;
        case looks::Role::metadata:
            return disc;
        case looks::Role::dashboard:
            return themes;
        case looks::Role::sound:
            return sound;
        case looks::Role::system:
            return console;
        case looks::Role::xenia:
            return advanced;
        }
        return console;
    }
};

class Metro final : public app::Concept
{
  public:
    explicit Metro(app::Context &context)
        : context_(context), sections_(looks::sections(context)), index_(sections_.size(), 0)
    {
        menu_.set_page();
        menu_.set_columns(looks::metro_page::kHigh);
        menu_.set_panel([this](gfx::DrawList &list, const looks::MorePanel &panel)
                        { draw_more(list, panel); }, 0.25f);
        settings_.set_about([this](gfx::DrawList &list, const looks::AboutPage &page)
                            { return draw_about(list, page); });
        settings_.set_panel([this](gfx::DrawList &list, const looks::SettingsPanel &panel)
                            { draw_settings(list, panel); }, 0.25f);
        generation_ = context.library.generation;
        scroll_.snap(scroll_target());
        focus_.snap(0.0f);
        grid_slide_.snap(0.0f);
        grid_fade_.snap(1.0f);
    }

    const app::ConceptInfo &info() const override
    {
        static const app::ConceptInfo kInfo{
            "metro",
            "Metro",
            "The Metro dashboard (2011): a pivot of channels over a grid of tiles",
            audio::SoundSet::kinect,
            Color::rgb(0x5a9e1e),
            ui::Face::segoe,
        };
        return kInfo;
    }

    void enter() override
    {
        arriving_ = true;
        settings_.close_quietly(context_);
        open_section(active_, 1, false);
    }

    void leave() override
    {
        // What Settings, Metadata changed is written before another look runs.
        settings_.close_quietly(context_);
    }

    void update(const InputFrame &raw, float dt, app::Feedback &feedback) override
    {
        // Options: the focused title's More, which takes the input while open;
        // Square: its favourite. L2 and R2 change channel.
        // Cross on a Settings tile: its page, which takes the input while open.
        const bool in_settings = settings_.update(
            context_, raw,
            search_.is_open() ? nullptr : looks::focused_entry(sections_, index_, active_), dt,
            feedback);
        const InputFrame input = looks::look_input(
            in_settings ||
                search_.update(context_, raw, looks::focused_entry(sections_, index_, active_), dt,
                               feedback, launcher_, menu_),
            raw, Direction::none);
        // R3 changed the order: the channels again, from their first titles.
        if (order_.update(context_, input, dt, feedback))
        {
            generation_ = -1;
            std::fill(index_.begin(), index_.end(), 0);
        }
        // L1/R1 on Emulators: another system, from its first game.
        if (systems_.update(context_, input,
                            active_ >= 0 && static_cast<std::size_t>(active_) < sections_.size()
                                ? &sections_[static_cast<std::size_t>(active_)]
                                : nullptr,
                            dt, feedback))
        {
            generation_ = -1;
            if (static_cast<std::size_t>(active_) < index_.size())
                index_[static_cast<std::size_t>(active_)] = 0;
        }
        // Just switched to: the channels again, at the player's place in the
        // look before; otherwise the place is noted for the next look.
        const bool arrived = std::exchange(arriving_, false);
        if (arrived)
            generation_ = -1;
        else
            looks::note_place(context_, sections_, index_, active_);
        if (looks::refresh(context_, generation_, sections_, index_, active_, arrived))
        {
            scroll_.snap(scroll_target());
            focus_.snap(static_cast<float>(index_[static_cast<std::size_t>(active_)]));
        }
        const looks::Section &section = sections_[static_cast<std::size_t>(active_)];
        int &index = index_[static_cast<std::size_t>(active_)];
        const int count = static_cast<int>(section.entries.size());
        // Every cover on the screen and two columns each side, all sharp. The
        // tiles are 450 pixels tall on a 4K screen; only More shows its
        // title's larger.
        const float step = tile_width() + kGap;
        const int left = static_cast<int>(std::floor(-scroll_.target / step)) - 2;
        const int right = static_cast<int>(std::ceil((kW - scroll_.target) / step)) + 2;
        if (section.pictures)
            looks::want_icons(context_, section, left * kRows, right * kRows, joined());
        looks::want_sharp(
            context_, section, left * kRows, right * kRows, index,
            {menu_.is_open() ? library::kSharpSize : library::kTileSize, library::kTileSize},
            joined());
        const int column = index / kRows;
        const int row = index % kRows;
        const int last_column = (count - 1) / kRows;
        // Going round, the ends lead to each other, and only L2 and R2 to
        // the channels beside.
        const bool round =
            looks::endless::goes_round(context_.settings, section) && last_column > 0;
        int next = index;
        int section_step = 0;
        switch (input.nav)
        {
        case Direction::up:
            if (row > 0)
                next = index - 1;
            break;
        case Direction::down:
            if (row + 1 < kRows && index + 1 < count)
                next = index + 1;
            break;
        case Direction::right:
            if (column < last_column)
                next = std::min(index + kRows, count - 1);
            else if (round)
                next = row;
            else if (!input.nav_repeat)
                section_step = 1;
            break;
        case Direction::left:
            if (column > 0)
                next = index - kRows;
            else if (round)
                next = std::min(last_column * kRows + row, count - 1);
            else if (!input.nav_repeat)
                section_step = -1;
            break;
        default:
            break;
        }
        if (input.ends != 0 && count > 0)
            next = input.ends < 0 ? 0 : count - 1;
        if (input.is_pressed(Action::jump_next))
            section_step = 1;
        if (input.is_pressed(Action::jump_prev))
            section_step = -1;

        if (next != index)
        {
            index = next;
            feedback.play(input.nav == Direction::left ? audio::Cue::flip : audio::Cue::focus);
        }
        else if (section_step != 0)
        {
            const int target = active_ + section_step;
            if (target >= 0 && target < static_cast<int>(sections_.size()))
            {
                feedback.play(audio::Cue::tab);
                open_section(target, section_step, true);
            }
        }
        if (input.is_pressed(Action::confirm))
        {
            const looks::Section &open = sections_[static_cast<std::size_t>(active_)];
            const int at = index_[static_cast<std::size_t>(active_)];
            if (at >= 0 && at < static_cast<int>(open.entries.size()))
                launcher_.press(context_, open.entries[static_cast<std::size_t>(at)], feedback);
        }
        looks::add_game_pressed(context_, input, sections_[static_cast<std::size_t>(active_)],
                                feedback);
        launcher_.update(context_, dt);
        if (input.is_pressed(Action::back))
            feedback.play(audio::Cue::back);

        names_.update(looks::focused_entry(sections_, index_, active_), dt);
        scroll_.target = scroll_target();
        if (joined())
        {
            // The same place, a round nearer: the numbers stay small.
            const float laps = std::floor(scroll_.target / round_width()) + 1.0f;
            scroll_.target -= laps * round_width();
            scroll_.value -= laps * round_width();
        }
        scroll_.update(dt, kOmega);
        focus_.target = static_cast<float>(index_[static_cast<std::size_t>(active_)]);
        focus_.update(dt, 30.0f);
        grid_slide_.update(dt, 14.0f);
        grid_fade_.update(dt, 14.0f);
        pivot_fade_ = std::min(1.0f, pivot_fade_ + dt / 0.2f);
    }

    void draw(app::Frame &frame) const override
    {
        frame.ground = Color::rgb(0x2b2d2f);
        gfx::DrawList &list = frame.scene;
        if (art_.background.texture != 0)
            list.image(art_.background.texture, {0, 0, kW, kH}, gfx::kFullUv, kWhite);
        // Under a panel the home flies nearer and is gone; all the way in,
        // there is none of it to draw.
        const float away = std::max(menu_.shown(), settings_.shown());
        if (away < 1.0f)
            draw_home(list, light::ease(away));
        menu_.draw(list, context_);     // a title's options (Square)
        settings_.draw(list, context_); // a Settings tile's page
        launcher_.draw(list);           // the launch scene over that
    }

    std::span<const app::TourStep> tour() const override
    {
        static constexpr app::TourStep kTour[] = {
            {0.6f, 0, Direction::right},
            {0.4f, 0, Direction::right},
            {0.4f, 0, Direction::right},
            {0.4f, 0, Direction::down},
            {0.4f, 0, Direction::right},
            {0.6f, 0, Direction::right, "scrolled"},
            {0.4f, 0, Direction::right},
            {0.6f, 0, Direction::right, "end"},
            {0.7f, 0, Direction::down, "lower"},
            {0.4f, 0, Direction::right},
            {0.4f, 0, Direction::right},
            {0.4f, 0, Direction::right},
            {0.4f, 0, Direction::right},
            {0.7f, 0, Direction::none, "settings"},
            {0.4f, action_bit(Action::confirm), Direction::none},
            {0.8f, 0, Direction::down, "settings-dashboard"},
            {0.4f, action_bit(Action::back), Direction::none, "settings-second"},
            {0.4f, 0, Direction::down},
            {0.4f, action_bit(Action::confirm), Direction::none},
            {0.8f, action_bit(Action::back), Direction::none, "settings-metadata"},
            {0.4f, 0, Direction::up},
            {0.4f, 0, Direction::right},
            {0.4f, action_bit(Action::confirm), Direction::none},
            {0.6f, action_bit(Action::confirm), Direction::none, "settings-emulators"},
            {0.6f, action_bit(Action::back), Direction::none, "settings-emulated"},
            {0.3f, action_bit(Action::back), Direction::none},
            {0.4f, 0, Direction::down},
            {0.4f, action_bit(Action::confirm), Direction::none},
            {0.6f, action_bit(Action::confirm), Direction::none, "settings-network"},
            {0.6f, action_bit(Action::back), Direction::none, "settings-drive"},
            {0.3f, 0, Direction::down},
            {0.4f, action_bit(Action::confirm), Direction::none},
            {0.5f, 0, Direction::down, "settings-start"},
            {0.2f, 0, Direction::down},
            {0.2f, 0, Direction::down},
            {0.4f, action_bit(Action::confirm), Direction::none},
            {0.4f, action_bit(Action::confirm), Direction::none},
            {0.6f, action_bit(Action::back), Direction::none, "settings-steps"},
            {0.3f, action_bit(Action::back), Direction::none},
            {0.2f, 0, Direction::up},
            {0.2f, 0, Direction::up},
            {0.2f, 0, Direction::up},
            {0.4f, action_bit(Action::confirm), Direction::none},
            {0.8f, action_bit(Action::confirm), Direction::none, "settings-search"},
            {0.6f, action_bit(Action::back), Direction::none, "settings-type"},
            {0.2f, action_bit(Action::back), Direction::none},
            {0.2f, action_bit(Action::back), Direction::none},
            {0.3f, action_bit(Action::back), Direction::none},
            {0.4f, action_bit(Action::jump_prev)},
            {0.7f, action_bit(Action::jump_prev), Direction::none, "back-lower"},
            {0.7f, 0, Direction::none, "back-home"},
            {0.8f, action_bit(Action::menu), Direction::none},
            {0.1f, 0, Direction::none},
            {0.15f, 0, Direction::none, "more-mid"},
            {0.8f, 0, Direction::none},
            {0.4f, 0, Direction::down, "more"},
            {0.4f, action_bit(Action::confirm), Direction::none, "more-second"},
            {0.12f, 0, Direction::none, "turn-mid"},
            {0.6f, action_bit(Action::back), Direction::none, "details"},
            {0.4f, 0, Direction::right},
            {0.3f, 0, Direction::right, "more-column"},
            {0.4f, action_bit(Action::back), Direction::none, "more-last"},
            {0.4f, action_bit(Action::menu), Direction::none},
            {0.4f, 0, Direction::right},
            {0.2f, 0, Direction::down},
            {0.2f, 0, Direction::down},
            {0.4f, action_bit(Action::confirm), Direction::none},
            {0.4f, action_bit(Action::jump_prev), Direction::none, "rename"},
            {0.4f, action_bit(Action::back), Direction::none, "rename-symbols"},
            {0.4f, action_bit(Action::back), Direction::none},
            {0.4f, action_bit(Action::north), Direction::none},
            {0.4f, action_bit(Action::confirm), Direction::none, "search"},
            {0.4f, action_bit(Action::menu), Direction::none, "search-typed"},
            {0.4f, action_bit(Action::back), Direction::none, "search-found"},
            {0.4f, 0, Direction::none},
        };
        return kTour;
    }

    // On the panel the settings are on.
    void draw_help(gfx::DrawList &list, const looks::HelpPanel &help) const override
    {
        draw_behind(list, i18n::tr("Controls"), help.shown);
        light::draw_help(list, context_.fonts, context_.settings, light::metro(), help,
                         [&](looks::Pad pad, float x, float y)
                         {
                             const looks::Picture &glyph =
                                 pad == looks::Pad::confirm  ? art_.button_a
                                 : pad == looks::Pad::back   ? art_.button_b
                                 : pad == looks::Pad::square ? art_.button_x
                                                             : art_.button_y;
                             // button-*.png: the button fills 75 % of the picture.
                             constexpr float kSide = 58.0f;
                             const Rect at = {x - kSide / 2.0f, y - kSide / 2.0f, kSide, kSide};
                             if (!looks::draw_face(list, context_.fonts, context_.settings, pad, at,
                                                   true, 0.75f))
                                 list.image(glyph.texture, at, gfx::kFullUv, kWhite);
                         });
        list.push_opacity(help.shown);
        ui::text(list, context_.fonts.regular, help.version, light::kWide.x + light::kWide.w,
                 vh(87.6f) + 28.0f, 25.0f, kWhite.with_alpha(0.75f), gfx::Align::right);
        draw_keys(list, {{&art_.button_b, looks::Pad::back, i18n::marked("Back")}});
        list.pop_opacity();
    }

  private:
    struct Key
    {
        const looks::Picture *glyph;
        looks::Pad pad;
        const char *text;
    };

    // What a panel opens over: the background again, near black as the
    // console made it there, and the panel's name.
    void draw_behind(gfx::DrawList &list, const std::string &name, float shown) const
    {
        list.push_opacity(std::min(1.0f, shown * 1.6f));
        list.image(art_.background.texture, {0, 0, kW, kH}, gfx::kFullUv, Color::rgb(0x646468));
        ui::text(list, context_.fonts.regular,
                 context_.fonts.regular.font->fit(name, 46.0f, 1480.0f), vw(11.33f), 122.0f, 46.0f,
                 kWhite);
        list.pop_opacity();
    }
    void draw_home(gfx::DrawList &list, float away) const
    {
        list.push_opacity(1.0f - away);
        list.push_transform(1.0f + 0.22f * away, kW / 2.0f, kH / 2.0f, 0.0f, 0.0f);
        draw_pivot(list);
        draw_grid(list);
        draw_caption(list);
        list.pop_transform();
        draw_legend(list);
        order_.draw(list, context_);   // over everything, for a moment after R3
        systems_.draw(list, context_); // the system, for a moment after L1/R1
        search_.draw(list, context_);
        list.pop_opacity();
    }
    void draw_more(gfx::DrawList &list, const looks::MorePanel &panel) const
    {
        draw_behind(list, "", panel.shown); // the page has the name
        looks::metro_page::draw(list, context_.fonts.regular, panel);
        list.push_opacity(panel.shown);
        std::vector<Key> keys = {{&art_.button_a, looks::Pad::confirm, i18n::marked("Select")}};
        if (panel.favourite && panel.front < 0.5f)
            keys.push_back({&art_.button_x, looks::Pad::square, i18n::marked("Favorite")});
        keys.push_back({&art_.button_b, looks::Pad::back, i18n::marked("Back")});
        draw_keys(list, keys);
        list.pop_opacity();
    }
    int draw_about(gfx::DrawList &list, const looks::AboutPage &page) const
    {
        // As the dashboard's page of a game: on the dark, no sheet.
        draw_behind(list, page.name, page.shown);
        list.push_opacity(page.shown);
        const int last = looks::draw_about_body(
            list, context_.fonts.regular, page, {240.0f, 200.0f, 1440.0f, 700.0f},
            {kWhite, Color::rgb(0xb9bcc0), Color::rgb(0x8cc63f)});
        draw_keys(list, {{&art_.button_b, looks::Pad::back, i18n::marked("Back")}});
        list.pop_opacity();
        return last;
    }

    void draw_settings(gfx::DrawList &list, const looks::SettingsPanel &panel) const
    {
        draw_behind(list, panel.name, panel.shown);
        light::draw_settings(list, context_.fonts.regular, light::metro(), panel,
                             context_.boot_preview_texture);
        list.push_opacity(panel.shown);
        std::vector<Key> keys = {{&art_.button_a, looks::Pad::confirm, i18n::marked("Select")},
                                 {&art_.button_b, looks::Pad::back, i18n::marked("Back")}};
        if (panel.previews)
            keys.push_back({&art_.button_y, looks::Pad::triangle,
                            panel.previewing ? i18n::marked("Close") : i18n::marked("Preview")});
        draw_keys(list, keys);
        list.pop_opacity();
    }

    // The section opens with the grid coming from the side it was reached
    // from (translateX 6vw) and fading in.
    void open_section(int section, int from, bool animate)
    {
        active_ = section;
        const float start = vw(from < 0 ? -6.0f : 6.0f);
        grid_slide_.snap(animate || from != 0 ? start : 0.0f);
        grid_slide_.target = 0.0f;
        grid_fade_.snap(0.0f);
        grid_fade_.target = 1.0f;
        pivot_fade_ = 0.0f;
        if (joined())
            scroll_.target = kLeft; // from the first column, as the ends have it
        scroll_.snap(scroll_target());
        focus_.snap(static_cast<float>(index_[static_cast<std::size_t>(active_)]));
    }

    float tile_width() const
    {
        const looks::Section &section = sections_[static_cast<std::size_t>(active_)];
        // A channel of covers takes its covers' shape (looks::cover_shape):
        // each holds one system (or the Game Library), so a PS2's tiles are
        // portrait and a Dreamcast's square, with no blurred copy filling a
        // square tile (owner, 2026-12-13). Settings and Media tiles stay
        // Metro's squares.
        return section.pictures ? kTile * looks::cover_shape(context_, section) : kTile;
    }

    // Where the grid's first column starts: centred while the grid fits
    // between the margins, otherwise shifted just enough to keep the focused
    // column inside them.
    float scroll_target() const
    {
        const looks::Section &section = sections_[static_cast<std::size_t>(active_)];
        const int count = static_cast<int>(section.entries.size());
        const float width = tile_width();
        const float step = width + kGap;
        const int columns = (count + kRows - 1) / kRows;
        const float total = static_cast<float>(columns) * step - kGap;
        if (total <= kRight - kLeft)
            return (kW - total) / 2.0f;
        const int column = index_[static_cast<std::size_t>(active_)] / kRows;
        float scroll = scroll_.target;
        if (joined())
        {
            // The column's nearest place to what is shown.
            const float lap = round_width();
            float at = scroll + static_cast<float>(column) * step;
            at -= std::round((at + width / 2.0f - kW / 2.0f) / lap) * lap;
            return scroll + std::clamp(at, kLeft, kRight - width) - at;
        }
        const float x = scroll + static_cast<float>(column) * step;
        if (x < kLeft)
            scroll = kLeft - static_cast<float>(column) * step;
        if (x + width > kRight)
            scroll = kRight - width - static_cast<float>(column) * step;
        return std::clamp(scroll, kRight - total, kLeft);
    }

    // All the columns, side by side.
    float round_width() const
    {
        const int count =
            static_cast<int>(sections_[static_cast<std::size_t>(active_)].entries.size());
        return static_cast<float>((count + kRows - 1) / kRows) * (tile_width() + kGap);
    }
    // Going round, the last column is drawn beside the first, when there are
    // enough to fill the screen with no title on it twice. With fewer the
    // focus goes round and the grid comes back.
    bool joined() const
    {
        const looks::Section &section = sections_[static_cast<std::size_t>(active_)];
        return looks::endless::goes_round(context_.settings, section) &&
               round_width() >= kW + tile_width() + kGap;
    }

    void draw_pivot(gfx::DrawList &list) const
    {
        // .mt-pivot: top 18.6 vh, 4.4 vh light type, 3 vw apart.
        const float size = vh(4.4f);
        const float baseline = vh(18.6f) + size * 0.95f;
        float x = kLeft;
        for (std::size_t i = 0; i < sections_.size(); ++i)
        {
            const bool open = static_cast<int>(i) == active_;
            const float alpha = open ? tween::lerp(0.35f, 1.0f, pivot_fade_) : 0.35f;
            const std::string label = i18n::lowercase(sections_[i].label);
            const float from = x;
            const int steps = static_cast<int>(i) - active_;
            x += ui::text(list, context_.fonts.regular, label, x, baseline, size,
                          kWhite.with_alpha(alpha));
            if (steps != 0)
                looks::pointer::path(
                    {from, vh(17.6f), x - from, vh(7.0f)},
                    {looks::pointer::button(steps < 0 ? Action::jump_prev : Action::jump_next,
                                            std::abs(steps))});
            x += vw(3.0f);
        }
    }

    void draw_grid(gfx::DrawList &list) const
    {
        const looks::Section &section = sections_[static_cast<std::size_t>(active_)];
        const int index = index_[static_cast<std::size_t>(active_)];
        const float width = tile_width();
        const float step = width + kGap;
        list.push_opacity(tween::clamp01(grid_fade_.value));
        const float lap = joined() ? round_width() : 0.0f;
        const auto rect_of = [&](int i)
        {
            float x = scroll_.value + static_cast<float>(i / kRows) * step;
            if (lap > 0.0f) // the one of its places nearest the screen's middle
                x -= std::round((x + width / 2.0f - kW / 2.0f) / lap) * lap;
            x += grid_slide_.value;
            const float y = kTop + static_cast<float>(i % kRows) * (kTile + kGap);
            return Rect{x, y, width, kTile};
        };
        for (std::size_t i = 0; i < section.entries.size(); ++i)
        {
            const int position = static_cast<int>(i);
            if (position == index)
                continue; // drawn last, over its neighbours
            const Rect r = rect_of(position);
            if (r.x > kW || r.x + r.w < 0.0f)
                continue;
            const int across = static_cast<int>(std::round((r.x - rect_of(index).x) / step));
            if (lap > 0.0f && across != 0) // along the first row: the last column can be short
                looks::pointer::path(r, {looks::pointer::down(-(index % kRows)),
                                         looks::pointer::across(across),
                                         looks::pointer::down(position % kRows)});
            else
                looks::pointer::go(r, across, position % kRows - index % kRows);
            draw_tile(list, section.entries[i], section.pictures, r, false);
        }
        looks::pointer::go(rect_of(index), 0, 0);
        draw_tile(list, section.entries[static_cast<std::size_t>(index)], section.pictures,
                  rect_of(index), true);
        list.pop_opacity();
    }

    void draw_tile(gfx::DrawList &list, const looks::Entry &entry, bool games, const Rect &r,
                   bool active) const
    {
        if (active)
        {
            // The focus: a pale outline just outside the tile and a shadow.
            const float ring = games ? vh(0.5f) : vh(0.32f);
            list.shadow({r.x, r.y + vh(0.6f), r.w, r.h}, 0.0f, vh(1.6f),
                        Color::rgb(0x000000, games ? 0.53f : 0.4f));
            list.rounded_rect({r.x - ring, r.y - ring, r.w + ring * 2.0f, r.h + ring * 2.0f}, 0.0f,
                              Color::rgb(games ? 0xf2f7ea : 0xdbe9c9));
        }
        // "Add game" has no cover: it is drawn as the icon tiles are.
        if (games && entry.action == looks::EntryAction::none)
        {
            // The picture whole, framed by a soft copy of itself when its
            // shape is not the tile's (looks::draw_framed).
            const looks::Art cover = looks::art_of(context_, entry);
            list.rounded_rect(r, 0.0f, Color::rgb(0x1d1f21));
            looks::draw_framed(list, cover, r);
            looks::draw_update_band(list, context_, entry, r);
            return;
        }
        list.rounded_rect(r, 0.0f, active ? kTileFocus : kTileGreen);
        const looks::Picture &icon = art_.icon(looks::art_role(entry));
        if (icon.texture != 0)
        {
            // .mt-icon: centred at 40 %, 34 % of the height, at most 60 % wide.
            float h = r.h * 0.34f;
            float w = h * icon.aspect();
            if (w > r.w * 0.6f)
            {
                w = r.w * 0.6f;
                h = w / icon.aspect();
            }
            // Xenia's mark is a low diamond with empty corners, as in Blades.
            if (looks::art_role(entry) == looks::Role::xenia)
            {
                w *= 1.25f;
                h *= 1.25f;
            }
            list.image(icon.texture, {r.x + (r.w - w) / 2.0f, r.y + r.h * 0.4f - h / 2.0f, w, h},
                       gfx::kFullUv, kWhite);
        }
        const float size = vh(2.75f);
        const float pad = r.w * 0.065f;
        // A name too long for the tile takes a second line, above the first's place.
        const ui::ParagraphLines name =
            ui::paragraph_lines(context_.fonts.regular, entry.title, size, r.w - pad * 2.0f, 2);
        const float step = size * 1.2f;
        float y = r.y + r.h * 0.94f - size * 0.22f -
                  step * static_cast<float>(name.lines.empty() ? 0 : name.lines.size() - 1);
        for (const auto &line : name.lines)
        {
            ui::text(list, context_.fonts.regular, line, r.x + pad, y, size, kWhite);
            y += step;
        }
    }

    void draw_caption(gfx::DrawList &list) const
    {
        // .mt-caption: under the grid, the focused game's name (a cover tile
        // shows only the cover).
        const looks::Section &section = sections_[static_cast<std::size_t>(active_)];
        if (!section.pictures)
            return;
        const looks::Entry &entry =
            section.entries[static_cast<std::size_t>(index_[static_cast<std::size_t>(active_)])];
        const float size = vh(3.2f);
        const float baseline = vh(75.2f) + size * 0.95f;
        list.push_opacity(tween::clamp01(grid_fade_.value));
        const float room = kW - kLeft * 2.0f;
        names_.draw(list, context_.fonts.regular, entry.title, kLeft, baseline + vh(0.1f), size,
                    room, Color::rgb(0x000000, 0.5f));
        names_.draw(list, context_.fonts.regular, entry.title, kLeft, baseline, size, room, kWhite);
        list.pop_opacity();
    }

    // The face buttons of a legend and their words; gives where the next goes.
    float draw_keys(gfx::DrawList &list, const std::vector<Key> &keys) const
    {
        float x = vw(10.9f);
        const float top = vh(87.6f);
        const float icon = vh(4.6f);
        const float size = vh(2.6f);
        for (const Key &key : keys)
        {
            const Rect glyph{x - vw(0.3f), top - vh(0.6f), icon, icon};
            // button-*.png: the button fills 75 % of the picture.
            if (looks::draw_face(list, context_.fonts, context_.settings, key.pad, glyph, true,
                                 0.75f))
            {
            }
            else if (key.glyph->texture != 0)
                list.image(key.glyph->texture, glyph, gfx::kFullUv, kWhite);
            else
                list.circle(glyph.x + icon / 2.0f, glyph.y + icon / 2.0f, icon / 2.0f, kTileGreen);
            x += icon - vw(0.6f) + vw(0.7f);
            const float base = top - vh(0.6f) + icon / 2.0f + size * 0.36f;
            ui::text(list, context_.fonts.regular, i18n::tr(key.text), x, base + vh(0.1f), size,
                     Color::rgb(0x000000, 0.55f));
            x += ui::text(list, context_.fonts.regular, i18n::tr(key.text), x, base, size, kWhite);
            looks::pointer::press({glyph.x, glyph.y, x - glyph.x, icon}, key.pad);
            x += vw(2.2f);
        }
        return x;
    }

    void draw_legend(gfx::DrawList &list) const
    {
        const looks::Section &section = sections_[static_cast<std::size_t>(active_)];
        std::vector<Key> keys = {{&art_.button_a, looks::Pad::confirm, i18n::marked("Select")}};
        if (section.pictures)
        {
            keys.push_back({&art_.button_x, looks::Pad::square, i18n::marked("Favorite")});
        }
        keys.push_back({&art_.button_y, looks::Pad::triangle, i18n::marked("Search")});
        float x = draw_keys(list, keys);
        const float top = vh(87.6f);
        const float icon = vh(4.6f);
        const float size = vh(2.6f);
        // Start (Options) opens the title's More menu.
        if (section.pictures)
        {
            const float cy = top - vh(0.6f) + icon / 2.0f;
            x +=
                looks::draw_key(list, context_, looks::Pad::options, x, cy, icon * 0.8f) + vw(0.7f);
            const float base = cy + size * 0.36f;
            ui::text(list, context_.fonts.regular, i18n::tr("More"), x, base + vh(0.1f), size,
                     Color::rgb(0x000000, 0.55f));
            x += ui::text(list, context_.fonts.regular, i18n::tr("More"), x, base, size, kWhite);
            looks::pointer::widen(x);
            x += vw(2.2f);
            // R3 (RS) changes the order, named here.
            x += looks::draw_key(list, context_, looks::Pad::r3, x, cy, icon * 0.8f) + vw(0.7f);
            const std::string sort = looks::order_legend(context_.settings);
            ui::text(list, context_.fonts.regular, sort, x, base + vh(0.1f), size,
                     Color::rgb(0x000000, 0.55f));
            x += ui::text(list, context_.fonts.regular, sort, x, base, size, kWhite);
            looks::pointer::widen(x);
            x += vw(2.2f);
        }
        // L1/R1 change the system on Emulators: LB RB, as the 360's pad says it.
        if (looks::switches_systems(&section))
        {
            const float cy = top - vh(0.6f) + icon / 2.0f;
            x += looks::draw_bumpers(list, context_, x, cy, icon * 0.8f) + vw(0.7f);
            const float base = cy + size * 0.36f;
            ui::text(list, context_.fonts.regular, i18n::tr("System"), x, base + vh(0.1f), size,
                     Color::rgb(0x000000, 0.55f));
            x += ui::text(list, context_.fonts.regular, i18n::tr("System"), x, base, size, kWhite) +
                 vw(2.2f);
        }
        if (looks::adds_games(context_, section))
        {
            const float cy = top - vh(0.6f) + icon / 2.0f;
            x += looks::draw_key(list, context_, looks::Pad::l3, x, cy, icon * 0.8f) + vw(0.7f);
            const float base = cy + size * 0.36f;
            ui::text(list, context_.fonts.regular, i18n::tr("Add game"), x, base + vh(0.1f), size,
                     Color::rgb(0x000000, 0.55f));
            x +=
                ui::text(list, context_.fonts.regular, i18n::tr("Add game"), x, base, size, kWhite);
            looks::pointer::widen(x);
        }
    }

    app::Context &context_;
    looks::Launcher launcher_;
    looks::MoreMenu menu_;
    looks::Search search_;
    looks::NameScroll names_;        // the focused title's, when it is too long
    looks::SettingsScreen settings_; // a Settings tile's page
    looks::SystemSwitch systems_;
    looks::OrderSwitch order_;
    Art art_;
    std::vector<looks::Section> sections_;
    int generation_ = 0; // the library's, when the channels were made
    std::vector<int> index_;
    int active_ = 0;
    bool arriving_ = false; // enter() ran: go to the player's place
    tween::Spring scroll_;
    tween::Spring focus_;
    tween::Spring grid_slide_;
    tween::Spring grid_fade_;
    float pivot_fade_ = 1.0f;
};

} // namespace

std::unique_ptr<app::Concept> make_metro(app::Context &context)
{
    return std::make_unique<Metro>(context);
}

} // namespace hui::concepts
