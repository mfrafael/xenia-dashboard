// Dashboard looks - Design "Kinect": the Kinect dashboard of the Xbox 360 (2010).
// Copyright (C) 2026 mfrafael
// SPDX-License-Identifier: GPL-3.0-or-later
//
// A replica of dashboard 2.0.13604, ported from the Xenia Dashboard's Kinect
// view (skins/kinect there; measured on a 1280 x 720 capture, kept in vw/vh).
// What makes it feel like the console:
//
//   - the green aura over a white floor, and a row of white tiles with the
//     green swoosh: the focused tile first, full size, the rest waiting at 78 %
//     to its right, the one before peeking in faded at the left edge;
//   - game covers are portrait: the waiting tiles are narrow (a cover and a
//     corner of the swoosh) and only the focused one opens out to the full
//     tile, the cover at its left and the whole swoosh at its right; the tiles
//     change size on the same springs that move them;
//   - channels stacked above the row, the ones passed fading upward, Down
//     bringing the next one into place (the list wraps);
//   - the dashboard's own sounds.

#include "concepts/concepts.hpp"

#include "core/i18n.hpp"
#include "core/tween.hpp"
#include "looks/buttons.hpp"
#include "looks/content.hpp"
#include "looks/endless.hpp"
#include "looks/gallery.hpp"
#include "looks/help.hpp"
#include "looks/light_panels.hpp"
#include "looks/more.hpp"
#include "looks/name_scroll.hpp"
#include "looks/pointer.hpp"
#include "looks/settings_screen.hpp"
#include "looks/launch.hpp"
#include "looks/order.hpp"
#include "looks/search.hpp"
#include "looks/systems.hpp"

#include <algorithm>
#include <array>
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

// kinect-skin.js: LEFT, WIDTH, TOP, HEIGHT, SMALL, GAP, LINE, COVER_WIDTH, NARROW.
constexpr float kLeft = vw(11.33f);
constexpr float kTileW = vw(32.66f);
constexpr float kTop = vh(32.36f);
constexpr float kTileH = vh(44.44f);
constexpr float kSmall = 0.78f;
constexpr float kGap = vw(0.4f);
constexpr float kLine = vh(4.7f);
constexpr float kCoverW = vw(30.0f); // the focused game tile
constexpr float kNarrow = 0.74f;     // a waiting game tile: width = height x 0.74
// cubic-bezier(.18,.74,.25,1) over 0.36 s.
constexpr float kOmega = 15.0f;

const Color kWhite = Color::rgb(0xffffff);
const Color kInk = Color::rgb(0x2c2c2c);

struct Art
{
    looks::Picture background, floor, orb, swoosh;
    looks::Picture button_a, button_b, button_x, button_y;
    looks::Picture dashboard, disc, gamelib, musiclib, settings, profiles, family,
        advanced;

    Art()
    {
        const auto get = [](const char *name)
        { return looks::picture(std::string("kinect/") + name); };
        background = get("background");
        floor = get("floor");
        orb = get("orb");
        swoosh = get("swoosh");
        button_a = get("button-a");
        button_b = get("button-b");
        button_x = get("button-x");
        button_y = get("button-y");
        dashboard = get("icon-dashboard");
        disc = get("icon-disc");
        musiclib = get("icon-musiclib");
        gamelib = get("icon-gamelib");
        settings = get("icon-settings");
        profiles = get("icon-profiles");
        family = get("icon-consolecontrols");
        advanced = get("icon-xenia");
    }

    const looks::Picture &icon(looks::Role role) const
    {
        switch (role)
        {
        case looks::Role::game:
        case looks::Role::metadata:
            return disc;
        case looks::Role::add_game:
            return gamelib;
        case looks::Role::dashboard:
            return dashboard;
        case looks::Role::sound:
            return musiclib;
        case looks::Role::system:
            return settings;
        case looks::Role::xenia:
            return advanced;
        }
        return settings;
    }
};

// Where a tile goes, by its distance from the focus, and how big it is.
struct Place
{
    float x, w, h, opacity;
};

// narrow: a waiting game tile's width / height (square for a system the
// player shows square, looks::square_tiles).
Place place_of(int offset, bool games, float narrow = kNarrow)
{
    const int near = std::clamp(offset, -2, games ? 14 : 5);
    if (games)
    {
        const float h0 = kTileH;
        const float h1 = h0 * kSmall;
        const float w1 = h1 * narrow;
        if (near == 0)
            return {kLeft, kCoverW, h0, 1.0f};
        const float x = near > 0
                            ? kLeft + kCoverW + kGap + static_cast<float>(near - 1) * (w1 + kGap)
                            : kLeft + static_cast<float>(near) * (w1 + kGap);
        const bool visible = offset >= -1 && x < kW;
        return {x, w1, h1, visible ? (offset < 0 ? 0.6f : 1.0f) : 0.0f};
    }
    const float small = kTileW * kSmall;
    const bool visible = offset >= -1 && offset <= 4;
    if (near == 0)
        return {kLeft, kTileW, kTileH, 1.0f};
    if (near < 0)
    {
        const float back = static_cast<float>(-near);
        return {kLeft - kGap - small * back - kGap * (back - 1.0f), small, kTileH * kSmall,
                visible ? 0.6f : 0.0f};
    }
    return {kLeft + kTileW + kGap + static_cast<float>(near - 1) * (small + kGap), small,
            kTileH * kSmall, visible ? 1.0f : 0.0f};
}

struct TileMotion
{
    tween::Spring x, w, h, opacity;

    void snap(const Place &p)
    {
        x.snap(p.x);
        w.snap(p.w);
        h.snap(p.h);
        opacity.snap(p.opacity);
    }
    void aim(const Place &p)
    {
        x.target = p.x;
        w.target = p.w;
        h.target = p.h;
        opacity.target = p.opacity;
    }
    void update(float dt)
    {
        x.update(dt, kOmega);
        w.update(dt, kOmega);
        h.update(dt, kOmega);
        opacity.update(dt, kOmega * 1.4f); // opacity .25s in the CSS
    }
};

class Kinect final : public app::Concept
{
  public:
    explicit Kinect(app::Context &context)
        : context_(context), sections_(looks::sections(context)), index_(sections_.size(), 0)
    {
        menu_.set_page();
        menu_.set_panel([this](gfx::DrawList &list, const looks::MorePanel &panel)
                        { draw_more(list, panel); }, 0.18f);
        settings_.set_about([this](gfx::DrawList &list, const looks::AboutPage &page)
                            { return draw_about(list, page); });
        settings_.set_panel([this](gfx::DrawList &list, const looks::SettingsPanel &panel)
                            { draw_settings(list, panel); }, 0.25f);
        generation_ = context.library.generation;
        rebuild();
        channel_slide_.snap(0.0f);
        row_slide_.snap(0.0f);
        row_fade_.snap(1.0f);
    }

    const app::ConceptInfo &info() const override
    {
        static const app::ConceptInfo kInfo{
            "kinect",
            "Kinect",
            "The Kinect dashboard (2010): white tiles with the green swoosh",
            audio::SoundSet::kinect,
            Color::rgb(0x7cc62a),
            ui::Face::segoe,
        };
        return kInfo;
    }

    void enter() override
    {
        arriving_ = true;
        settings_.close_quietly(context_);
        // The row slides in from the right as the view opens (translateX 3vw).
        row_slide_.snap(vw(3.0f));
        row_slide_.target = 0.0f;
        row_fade_.snap(0.0f);
        row_fade_.target = 1.0f;
        row_vertical_ = false;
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
            raw, Direction::down);
        clock_ += dt;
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
            rebuild();
        const looks::Section &section = sections_[static_cast<std::size_t>(active_)];
        int &index = index_[static_cast<std::size_t>(active_)];
        const int count = static_cast<int>(section.entries.size());
        const bool round = looks::endless::goes_round(context_.settings, section);
        if (section.pictures)
            looks::want_icons(context_, section, index - 2, index + 8, round);
        // Every cover on the screen, and the next to come.
        looks::want_sharp(context_, section, index - 2, index + 6, index, {}, round);
        if (input.ends != 0 && count > 0)
        {
            const int to = input.ends < 0 ? 0 : count - 1;
            if (to != index)
            {
                index = to;
                feedback.play(audio::Cue::focus);
                aim();
            }
        }
        else if (input.nav == Direction::right || input.nav == Direction::left)
        {
            const int step = input.nav == Direction::right ? 1 : -1;
            const int next = looks::endless::step(index, step, count, round);
            if (next != index)
            {
                index = next;
                feedback.play(step > 0 ? audio::Cue::focus : audio::Cue::flip);
                aim();
            }
        }
        else if (input.nav == Direction::down || input.nav == Direction::up)
        {
            const int total = static_cast<int>(sections_.size());
            const int step = input.nav == Direction::down ? 1 : -1;
            active_ = (active_ + step + total) % total;
            feedback.play(audio::Cue::tab);
            channel_slide_.snap(step > 0 ? kLine : -kLine);
            channel_slide_.target = 0.0f;
            channel_fade_ = 0.0f;
            row_slide_.snap(vh(step > 0 ? 9.0f : -9.0f));
            row_slide_.target = 0.0f;
            row_fade_.snap(0.0f);
            row_fade_.target = 1.0f;
            row_vertical_ = true;
            rebuild();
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

        aim(); // Endless scrolling can have been switched meanwhile
        for (TileMotion &motion : motions_)
            motion.update(dt);
        names_.update(looks::focused_entry(sections_, index_, active_), dt);
        channel_slide_.update(dt, 16.0f);
        channel_fade_ = std::min(1.0f, channel_fade_ + dt / 0.3f);
        row_slide_.update(dt, 13.0f);
        row_fade_.update(dt, 13.0f);
    }

    void draw(app::Frame &frame) const override
    {
        frame.ground = Color::rgb(0x5cae1c);
        gfx::DrawList &list = frame.scene;
        picture(list, art_.background, {0, 0, kW, kH}, kWhite);
        picture(list, art_.floor, {0, 0, kW, kH}, kWhite);
        // Under a settings page the home flies nearer and is gone; all the way
        // in, there is none of it to draw. More goes over it, as the Guide.
        const float away = settings_.shown();
        if (away < 1.0f)
            draw_home(list, light::ease(away));
        menu_.draw(list, context_);     // a title's options (Square)
        settings_.draw(list, context_); // a Settings tile's page
        launcher_.draw(list);           // the launch scene over that
    }

    std::span<const app::TourStep> tour() const override
    {
        static constexpr app::TourStep kTour[] = {
            {0.8f, 0, Direction::right},
            {0.6f, 0, Direction::right, "row"},
            {0.15f, 0, Direction::right, "moving"},
            {0.6f, 0, Direction::down, "games"},
            {0.8f, 0, Direction::right, "lower"},
            {0.6f, 0, Direction::down, "lower-next"},
            {0.8f, 0, Direction::down, "apps"},
            {0.8f, 0, Direction::none, "settings"},
            {0.4f, action_bit(Action::confirm), Direction::none},
            {0.8f, 0, Direction::down, "settings-dashboard"},
            {0.4f, action_bit(Action::back), Direction::none, "settings-second"},
            {0.4f, 0, Direction::right},
            {0.4f, action_bit(Action::confirm), Direction::none},
            {0.8f, action_bit(Action::back), Direction::none, "settings-metadata"},
            {0.4f, 0, Direction::right},
            {0.4f, action_bit(Action::confirm), Direction::none},
            {0.6f, action_bit(Action::confirm), Direction::none, "settings-emulators"},
            {0.6f, action_bit(Action::back), Direction::none, "settings-emulated"},
            {0.3f, action_bit(Action::back), Direction::none},
            {0.4f, 0, Direction::right},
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
            {0.3f, 0, Direction::down},
            {0.8f, 0, Direction::left, "back-home"},
            {0.8f, action_bit(Action::menu), Direction::none},
            {0.1f, 0, Direction::none},
            {0.15f, 0, Direction::none, "more-mid"},
            {0.8f, 0, Direction::none},
            {0.4f, 0, Direction::down, "more"},
            {0.4f, action_bit(Action::confirm), Direction::none, "more-second"},
            {0.12f, 0, Direction::none, "turn-mid"},
            {0.6f, action_bit(Action::back), Direction::none, "details"},
            {0.4f, 0, Direction::right},
            {0.4f, 0, Direction::right, "more-edit"},
            {0.1f, 0, Direction::none, "more-slide"},
            {0.4f, action_bit(Action::back), Direction::none, "more-organize"},
            {0.4f, action_bit(Action::menu), Direction::none},
            {0.4f, 0, Direction::right},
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
        light::draw_help(list, context_.fonts, context_.settings, light::kinect(), help,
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
                                 picture(list, glyph, at, kWhite);
                         });
        list.push_opacity(help.shown);
        ui::text(list, context_.fonts.regular, help.version, light::kWide.x + light::kWide.w,
                 vh(88.7f) + 28.0f, 25.0f, kWhite.with_alpha(0.75f), gfx::Align::right);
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

    // What a panel opens over: the aura without its floor, darker towards the
    // edges, the panel's name at the top and the orb.
    void draw_behind(gfx::DrawList &list, const std::string &name, float shown) const
    {
        list.push_opacity(std::min(1.0f, shown * 1.6f));
        picture(list, art_.background, {0, 0, kW, kH}, kWhite);
        // How much darker the console had it, from the top down and in from
        // the sides.
        struct Band
        {
            float y, h, from, to;
        };
        const Color dark = Color::rgb(0x001a00);
        for (const Band &band :
             {Band{0.0f, 200.0f, 0.45f, 0.1f}, Band{200.0f, 200.0f, 0.1f, 0.0f},
              Band{700.0f, 200.0f, 0.0f, 0.2f}, Band{900.0f, 180.0f, 0.2f, 0.58f}})
            list.gradient_rect({0, band.y, kW, band.h}, 0.0f, dark.with_alpha(band.from),
                               dark.with_alpha(band.to));
        list.gradient_rect_h({0, 0, 480.0f, kH}, 0.0f, dark.with_alpha(0.24f),
                             dark.with_alpha(0.0f));
        list.gradient_rect_h({kW - 480.0f, 0, 480.0f, kH}, 0.0f, dark.with_alpha(0.0f),
                             dark.with_alpha(0.24f));
        ui::text(list, context_.fonts.regular,
                 context_.fonts.regular.font->fit(name, 46.0f, 1480.0f), kLeft, 122.0f, 46.0f,
                 kWhite);
        draw_orb(list);
        list.pop_opacity();
    }
    void draw_home(gfx::DrawList &list, float away) const
    {
        list.push_opacity(1.0f - away);
        list.push_transform(1.0f + 0.22f * away, kW / 2.0f, kH / 2.0f, 0.0f, 0.0f);
        draw_row(list);
        draw_channels(list);
        list.pop_transform();
        draw_legend(list);
        draw_orb(list);
        order_.draw(list, context_);   // over everything, for a moment after R3
        systems_.draw(list, context_); // the system, for a moment after L1/R1
        search_.draw(list, context_);
        list.pop_opacity();
    }
    void draw_more(gfx::DrawList &list, const looks::MorePanel &panel) const
    {
        list.rounded_rect({0, 0, kW, kH}, 0.0f,
                          Color::rgb(0x000000, 0.92f * light::ease(panel.shown)));
        light::draw_more(list, context_.fonts.regular, panel);
        std::vector<Key> keys = {{&art_.button_a, looks::Pad::confirm, i18n::marked("Select")}};
        const bool guide = panel.front < 0.5f;
        if (panel.favourite && guide)
            keys.push_back({&art_.button_x, looks::Pad::square, i18n::marked("Favorite")});
        keys.push_back({&art_.button_b, looks::Pad::back, i18n::marked("Back")});
        // Under the sheet's left edge, whichever it is.
        const gfx::Rect &sheet = guide ? light::kGuide : light::kWide;
        list.push_opacity(panel.shown * panel.behind *
                          std::max(0.0f, 3.0f * std::abs(1.0f - 2.0f * panel.front) - 2.0f));
        draw_keys(list, keys, sheet.x + vw(0.3f), sheet.y + sheet.h + 16.0f);
        list.pop_opacity();
    }
    int draw_about(gfx::DrawList &list, const looks::AboutPage &page) const
    {
        draw_behind(list, page.name, page.shown);
        list.push_opacity(page.shown);
        const gfx::Rect at = looks::light_panels::kWide;
        list.rounded_rect(at, 4.0f, looks::light_panels::kinect().sheet_top);
        const int last = looks::draw_about_body(
            list, context_.fonts.regular, page,
            {at.x + 36.0f, at.y + 36.0f, at.w - 72.0f, at.h - 66.0f},
            {Color::rgb(0x202325), Color::rgb(0x565c60), Color::rgb(0x417304)});
        draw_keys(list, {{&art_.button_b, looks::Pad::back, i18n::marked("Back")}});
        list.pop_opacity();
        return last;
    }

    void draw_settings(gfx::DrawList &list, const looks::SettingsPanel &panel) const
    {
        draw_behind(list, panel.name, panel.shown);
        light::draw_settings(list, context_.fonts.regular, light::kinect(), panel,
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

    void rebuild()
    {
        const looks::Section &section = sections_[static_cast<std::size_t>(active_)];
        motions_.assign(section.entries.size(), TileMotion{});
        offsets_.resize(section.entries.size());
        for (std::size_t i = 0; i < motions_.size(); ++i)
        {
            offsets_[i] = offset_of(static_cast<int>(i));
            motions_[i].snap(place_of(offsets_[i], section.pictures,
                                      looks::square_tiles(section) ? 1.0f : kNarrow));
        }
    }

    void aim()
    {
        const looks::Section &section = sections_[static_cast<std::size_t>(active_)];
        const float narrow = looks::square_tiles(section) ? 1.0f : kNarrow;
        for (std::size_t i = 0; i < motions_.size(); ++i)
        {
            const int offset = offset_of(static_cast<int>(i));
            const int before = std::exchange(offsets_[i], offset);
            if (std::abs(offset - before) > 1)
            {
                // Round to the other end: it comes in from past it.
                Place past =
                    place_of(offset + (offset > before ? 1 : -1), section.pictures, narrow);
                past.opacity = 0.0f;
                motions_[i].snap(past);
            }
            motions_[i].aim(place_of(offset, section.pictures, narrow));
        }
    }

    // Tile i from the focus, along the open row.
    int offset_of(int i) const
    {
        const looks::Section &section = sections_[static_cast<std::size_t>(active_)];
        return looks::endless::offset(i, index_[static_cast<std::size_t>(active_)],
                                      static_cast<int>(section.entries.size()), 6,
                                      looks::endless::goes_round(context_.settings, section));
    }

    static void picture(gfx::DrawList &list, const looks::Picture &p, const Rect &r, Color tint)
    {
        if (p.texture != 0)
            list.image(p.texture, r, gfx::kFullUv, tint);
    }

    // A picture of the given shape fitted inside a box (object-fit: contain),
    // against its bottom edge; at the box's left (align 0) or centred (0.5).
    static Rect contain(const Rect &box, float aspect, float align)
    {
        float w = box.w;
        float h = w / aspect;
        if (h > box.h)
        {
            h = box.h;
            w = h * aspect;
        }
        return {box.x + (box.w - w) * align, box.y + box.h - h, w, h};
    }

    void draw_row(gfx::DrawList &list) const
    {
        const looks::Section &section = sections_[static_cast<std::size_t>(active_)];
        const int index = index_[static_cast<std::size_t>(active_)];
        const float dx = row_vertical_ ? 0.0f : row_slide_.value;
        const float dy = row_vertical_ ? row_slide_.value : 0.0f;
        list.push_opacity(tween::clamp01(row_fade_.value));
        std::vector<int> order(section.entries.size());
        for (std::size_t i = 0; i < order.size(); ++i)
            order[i] = static_cast<int>(i);
        std::sort(order.begin(), order.end(),
                  [&](int l, int r) { return std::abs(offset_of(l)) > std::abs(offset_of(r)); });
        for (const int i : order)
        {
            const TileMotion &m = motions_[static_cast<std::size_t>(i)];
            const float opacity = tween::clamp01(m.opacity.value);
            if (opacity <= 0.002f)
                continue;
            const float h = m.h.value;
            const Rect r{m.x.value + dx, kTop + (kTileH - h) / 2.0f + dy, m.w.value, h};
            looks::pointer::go(r, offset_of(i), 0);
            list.push_opacity(opacity);
            draw_tile(list, section.entries[static_cast<std::size_t>(i)], section.pictures, r,
                      i == index);
            list.pop_opacity();
        }
        list.pop_opacity();
    }

    void draw_tile(gfx::DrawList &list, const looks::Entry &entry, bool games, const Rect &r,
                   bool active) const
    {
        // The soft shadow on the floor under the tile (.kn-shadow).
        const Rect foot{r.x + r.w * 0.04f, r.y + r.h * 1.04f, r.w * 0.92f, r.h * 0.06f};
        list.shadow(foot, foot.h / 2.0f, vh(1.8f), Color::rgb(0x000000, active ? 0.07f : 0.035f));
        list.shadow({r.x, r.y + vh(0.2f), r.w, r.h}, 0.0f, vh(0.5f), Color::rgb(0x000000, 0.12f));
        // The face: white, a touch greyer toward the bottom (one gradient: two
        // stacked ones leave a seam where they meet).
        list.gradient_rect(r, 0.0f, Color::rgb(0xfdfdfd), Color::rgb(0xeceeee));
        // The swoosh: across the whole tile, or on a narrow game tile kept in
        // its shape at the right edge (the part that fits).
        if (art_.swoosh.texture != 0)
        {
            if (games && !active)
            {
                const float full = r.h * art_.swoosh.aspect();
                const float shown = std::min(1.0f, r.w / full);
                list.image(art_.swoosh.texture, r, {1.0f - shown, 0.0f, shown, 1.0f}, kWhite);
            }
            else
            {
                list.image(art_.swoosh.texture, r, gfx::kFullUv, kWhite);
            }
        }
        const float scale = games ? 1.0f : r.w / kTileW; // the CSS scales a tile whole
        // "Add game" has no cover: it is drawn as the icon tiles are.
        if (games && entry.action == looks::EntryAction::none)
        {
            const looks::Art cover = looks::art_of(context_, entry);
            // How far the tile is open: its cover and its name go from the
            // waiting tile's places to the open one's with it.
            const float open = tween::clamp01((r.h / kTileH - kSmall) / (1.0f - kSmall));
            const auto between = [open](float waiting, float opened)
            { return tween::lerp(waiting, opened, open); };
            const Rect box{r.x + r.w * between(0.07f, 0.06f), r.y + r.h * between(0.05f, 0.06f),
                           r.w * between(0.86f, 0.88f), r.h * between(0.73f, 0.72f)};
            // The picture whole, in its own shape (looks/content.hpp).
            const Rect art = contain(box, cover.aspect, between(0.5f, 0.0f));
            list.shadow({art.x, art.y + vh(0.4f), art.w, art.h}, 0.0f, vh(0.6f),
                        Color::rgb(0x000000, 0.27f));
            if (cover.texture != 0)
                list.image(cover.texture, art, cover.uv, kWhite);
            else
                list.rounded_rect(art, 0.0f, Color::rgb(0xd5d8da));
            looks::draw_update_band(list, context_, entry, art);
            const float size = between(vh(2.3f), vh(3.05f));
            const float left = r.x + r.w * between(0.07f, 0.06f);
            const float bottom = r.y + r.h * between(0.95f, 0.94f);
            const float room = r.x + r.w * between(0.93f, 0.75f) - left;
            if (active)
            {
                names_.draw(list, context_.fonts.regular, entry.title, left, bottom - size * 0.25f,
                            size, room, kInk);
                return;
            }
            list.push_clip({left, r.y, room, r.h});
            ui::text(list, context_.fonts.regular, entry.title, left, bottom - size * 0.25f, size,
                     kInk);
            list.pop_clip();
            return;
        }
        const looks::Picture &icon = art_.icon(looks::art_role(entry));
        if (icon.texture != 0)
        {
            // .kn-icon: centred at 45 %, 43 % of the height, at most 56 % wide.
            float h = r.h * 0.43f;
            float w = h * icon.aspect();
            if (w > r.w * 0.56f)
            {
                w = r.w * 0.56f;
                h = w / icon.aspect();
            }
            picture(list, icon, {r.x + (r.w - w) / 2.0f, r.y + r.h * 0.45f - h / 2.0f, w, h},
                    kWhite);
        }
        const float size = vh(3.05f) * scale;
        const float left = r.x + r.w * 0.046f;
        if (active)
        {
            names_.draw(list, context_.fonts.regular, entry.title, left,
                        r.y + r.h * 0.905f - size * 0.25f, size, r.w * 0.674f, kInk);
            return;
        }
        list.push_clip({left, r.y, r.w * 0.674f, r.h});
        ui::text(list, context_.fonts.regular, entry.title, left, r.y + r.h * 0.905f - size * 0.25f,
                 size, kInk);
        list.pop_clip();
    }

    void draw_channels(gfx::DrawList &list) const
    {
        // .kn-channels: the open one's line box ends at 29.6 vh; the ones
        // passed stack above it, fading upward.
        constexpr std::array<float, 4> kOpacity = {1.0f, 0.55f, 0.3f, 0.14f};
        const float size = vh(3.9f);
        const int total = static_cast<int>(sections_.size());
        const int above = std::min(total - 1, 3);
        list.push_opacity(tween::lerp(0.4f, 1.0f, tween::cubic_out(channel_fade_)));
        float bottom = vh(29.6f) + channel_slide_.value;
        for (int step = 0; step <= above; ++step)
        {
            const looks::Section &section =
                sections_[static_cast<std::size_t>((active_ - step + total) % total)];
            const float baseline = bottom - (kLine - size) / 2.0f - size * 0.2f;
            const float opacity = kOpacity[static_cast<std::size_t>(step)];
            const ui::FontRef &font = step == 0 ? context_.fonts.semibold : context_.fonts.regular;
            ui::text(list, font, section.label, kLeft, baseline + vh(0.15f), size,
                     Color::rgb(0x2a4a0a, 0.4f * opacity));
            ui::text(list, font, section.label, kLeft, baseline, size, kWhite.with_alpha(opacity));
            if (step > 0)
                looks::pointer::path({kLeft, bottom - kLine, kTileW, kLine},
                                     {looks::pointer::down(-step)});
            bottom -= kLine;
        }
        list.pop_opacity();
    }

    // The face buttons of a legend and their words; gives where the next goes.
    float draw_keys(gfx::DrawList &list, const std::vector<Key> &keys, float x = kLeft,
                    float top = vh(88.7f)) const
    {
        // As low as on the console (video): 4.6 vh glyphs pulled in by their margins.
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
                picture(list, *key.glyph, glyph, kWhite);
            else
                list.circle(glyph.x + icon / 2.0f, glyph.y + icon / 2.0f, icon / 2.0f,
                            Color::rgb(0x7cc62a));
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
        const float top = vh(88.7f);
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

    void draw_orb(gfx::DrawList &list) const
    {
        const float size = vh(12.4f);
        const Rect orb{vw(89.84f) - vh(6.2f), vh(81.7f), size, size};
        // ::after: a soft dark ellipse under the orb.
        const Rect shadow{orb.x + size * 0.3f, orb.y + size * 0.84f, size * 0.4f, size * 0.1f};
        list.shadow(shadow, shadow.h / 2.0f, vh(0.6f), Color::rgb(0x000000, 0.2f));
        if (art_.orb.texture != 0)
            picture(list, art_.orb, orb, kWhite);
        else
            list.circle(orb.x + size / 2.0f, orb.y + size / 2.0f, size / 2.0f, kWhite);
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
    std::vector<TileMotion> motions_;
    std::vector<int> offsets_; // where each tile was aimed, from the focus
    tween::Spring channel_slide_;
    float channel_fade_ = 1.0f;
    tween::Spring row_slide_;
    tween::Spring row_fade_;
    bool row_vertical_ = false;
    float clock_ = 0.0f;
};

} // namespace

std::unique_ptr<app::Concept> make_kinect(app::Context &context)
{
    return std::make_unique<Kinect>(context);
}

} // namespace hui::concepts
