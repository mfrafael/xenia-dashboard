// Dashboard looks - Design "NXE": the New Xbox Experience dashboard (2008).
// Copyright (C) 2026 mfrafael
// SPDX-License-Identifier: GPL-3.0-or-later
//
// A replica of dashboard 2.0.7371, ported from the Xenia Dashboard's NXE view
// (skins/nxe there): the same pictures, the same measurements (an 852 x 480
// capture, kept in vw/vh and turned into the 1920 x 1080 canvas here) and the
// same timings. What makes it feel like the console:
//
//   - the deck: the focused tile full size at the left, each next one smaller
//     and tucked behind the one before on a single centre line, the one before
//     leaning out faded at the left edge; every tile glides to its place on
//     springs tuned to the CSS ease it replaces (0.42 s, a fast start);
//   - channels: the ones passed are stacked above the open one, each smaller
//     and fainter, and Down brings the next one up into place (the list wraps);
//     the deck rises or falls into the new channel and fades in;
//   - the floor: the top of a huge grey sphere under the wallpaper, with the
//     dashboard's horizon glow, and the tiles mirrored faintly on it;
//   - the orb floats in the corner and, as it reaches the bottom of its float,
//     drops a ripple of three rings that open out and fade, like a drop on
//     water (the console draws it live: there is no video);
//   - the dashboard's own sounds: panel right and left along the deck, the
//     channel change, select and back.
//

#include "concepts/concepts.hpp"

#include "core/i18n.hpp"
#include "core/tween.hpp"
#include "looks/buttons.hpp"
#include "looks/content.hpp"
#include "looks/endless.hpp"
#include "looks/gallery.hpp"
#include "looks/more.hpp"
#include "looks/name_scroll.hpp"
#include "looks/nxe_guide.hpp"
#include "looks/nxe_panels.hpp"
#include "looks/pointer.hpp"
#include "looks/settings_screen.hpp"
#include "looks/launch.hpp"
#include "looks/order.hpp"
#include "looks/search.hpp"
#include "looks/systems.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <string>
#include <utility>
#include <vector>

namespace hui::concepts
{

namespace
{

using gfx::Color;
using gfx::Rect;

// The measurements, in percent of the screen as the Xenia Dashboard keeps them.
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

// The deck (nxe-skin.js: SCALES, OVERLAPS, LEFT, TOP, WIDTH, HEIGHT, COVER).
constexpr std::array<float, 6> kScales = {1.0f, 0.745f, 0.59f, 0.49f, 0.41f, 0.35f};
constexpr std::array<float, 5> kOverlaps = {0.994f, 0.978f, 0.78f, 0.637f, 0.554f};
constexpr float kLeft = vw(7.4f);
constexpr float kTop = vh(34.4f);
constexpr float kTileH = vh(44.1f);
constexpr float kTileW = vw(32.7f);
constexpr float kCentre = kTop + kTileH / 2.0f;
constexpr float kRadius = vh(0.6f);
// cubic-bezier(.16,.84,.24,1) over 0.42 s settles like a spring of this stiffness.
constexpr float kOmega = 13.0f;

const Color kWhite = Color::rgb(0xffffff);
const Color kCounter = Color::rgb(0x6c787d);
const Color kTileGreen = Color::rgb(0x8cc63f);

enum class Kind
{
    games, // pictures: covers, the console's titles
    tiles, // landscape tiles: the dashboard's slot texture and a pictogram
};

// A settings tile: its slot texture, and a glossy 3D pictogram where the
// dashboard has one, else a flat white one.
enum class Slot
{
    blank,
    games,
    settings,
    music,
    photos,
    videos
};

struct Item
{
    std::string title;
    looks::Entry entry; // what a picture tile shows (looks/content.hpp)
    Slot slot = Slot::blank;
    const looks::Picture *glossy = nullptr;
    const looks::Picture *icon = nullptr;
};

struct Channel
{
    std::string label;
    Kind kind = Kind::tiles;
    float aspect = 1.0f; // the shape of a picture tile
    // Shown Square (Settings, Metadata): every tile square, a picture of
    // another shape fitted in it, not each tile the shape of its picture.
    bool square = false;
    std::vector<Item> items;
    int index = 0;
};

// Where a tile sits for a given distance from the focus (layout() in nxe-skin.js).
struct Place
{
    float x, scale, opacity;
};

// Tiles of a deck can differ in width: a cover keeps its own shape (a PS5
// box portrait, a PS1 one square, a SNES one wide). `widths` are the
// deck's at full size; the tile `offset` places from the focus on `index`,
// counted on past the deck's ends when it goes round (looks/endless.hpp).
Place place_of(int offset, int index, const std::vector<float> &widths, Kind kind)
{
    const int count = static_cast<int>(widths.size());
    const auto width = [&](int i)
    { return widths[static_cast<std::size_t>(looks::endless::wrap(i, count))]; };
    const float w0 = width(index + offset);
    if (offset < 0)
    {
        // A landscape tile leans out larger, as on the original; a portrait
        // cover keeps its size, just clear of the focus.
        const float scale = kind == Kind::games ? 1.0f : 1.2f;
        float x = -w0 * 2.0f;
        if (offset == -1)
            x = kind == Kind::games ? kLeft - w0 - vw(1.2f) : kLeft * 2.7f - w0 * scale;
        return {x, scale, offset == -1 ? 0.5f : 0.0f};
    }
    if (offset > 5)
        return {kW + 20.0f, kScales[5], 0.0f};
    float x = kLeft;
    for (int step = 0; step < offset; ++step)
        x += width(index + step) * kScales[static_cast<std::size_t>(step)] *
             kOverlaps[static_cast<std::size_t>(step)];
    return {x, kScales[static_cast<std::size_t>(offset)], 1.0f};
}

// One tile's motion: where it is, eased toward where it should be.
struct TileMotion
{
    tween::Spring x, scale, opacity;

    void snap(const Place &p)
    {
        x.snap(p.x);
        scale.snap(p.scale);
        opacity.snap(p.opacity);
    }
    void aim(const Place &p)
    {
        x.target = p.x;
        scale.target = p.scale;
        opacity.target = p.opacity;
    }
    void update(float dt)
    {
        x.update(dt, kOmega);
        scale.update(dt, kOmega);
        // opacity .3s ease in the CSS: a little quicker than the movement.
        opacity.update(dt, kOmega * 1.3f);
    }
};

// The ripple keyframes (nv-wave): invisible until 45 % of the 3.2 s cycle,
// then it appears small, opens out and fades by 95 %.
struct Wave
{
    float scale, opacity;
};

float ease_wave(float t)
{
    // cubic-bezier(.2,.6,.35,1): a quick start that settles.
    return 1.0f - std::pow(1.0f - tween::clamp01(t), 2.4f);
}

Wave wave_at(float t)
{
    if (t < 0.45f)
        return {0.12f, 0.0f};
    if (t < 0.5f)
    {
        const float k = ease_wave((t - 0.45f) / 0.05f);
        return {tween::lerp(0.12f, 0.15f, k), tween::lerp(0.0f, 0.55f, k)};
    }
    if (t < 0.95f)
    {
        const float k = ease_wave((t - 0.5f) / 0.45f);
        return {tween::lerp(0.15f, 1.0f, k), tween::lerp(0.55f, 0.0f, k)};
    }
    return {1.0f, 0.0f};
}

constexpr float kCycle = 3.2f; // the orb's float and ripple, in seconds

// The NXE pictures (assets/looks/nxe), looked up once when the design is built.
struct Art
{
    looks::Picture wallpaper, floor, marker, orb, ripple;
    looks::Picture others[Settings::kWallpapers]; // Settings' Wallpaper 1 and on
    looks::Picture legend_a, legend_b, legend_x, legend_y;
    looks::Picture tile_blank, tile_games, tile_settings, tile_music, tile_photos, tile_videos;
    looks::Picture glossy_disc, glossy_games, glossy_settings, glossy_xenia, glossy_music, glossy_dashboard;
    looks::Picture icon_profiles, icon_themes, icon_console;

    Art()
    {
        const auto get = [](const char *name)
        { return looks::picture(std::string("nxe/") + name); };
        wallpaper = get("wallpaper");
        for (int n = 0; n < Settings::kWallpapers; ++n)
            others[n] = get(("wallpaper-" + std::to_string(n + 1)).c_str());
        floor = get("floor");
        marker = get("marker");
        orb = get("orb");
        ripple = get("ripple");
        legend_a = get("legend-a");
        legend_b = get("legend-b");
        legend_x = get("legend-x");
        legend_y = get("legend-y");
        tile_blank = get("tile-blank");
        tile_games = get("tile-games");
        tile_settings = get("tile-settings");
        tile_music = get("tile-music");
        tile_photos = get("tile-photos");
        tile_videos = get("tile-videos");
        glossy_disc = get("glossy-disc");
        glossy_games = get("glossy-games");
        glossy_settings = get("glossy-settings");
        glossy_xenia = get("glossy-xenia");
        glossy_music = get("glossy-music");
        glossy_dashboard = get("glossy-dashboard");
        icon_profiles = get("icon-profiles");
        icon_themes = get("icon-themes");
        icon_console = get("icon-console");
    }
};

class Nxe final : public app::Concept
{
  public:
    explicit Nxe(app::Context &context) : context_(context)
    {
        menu_.set_page();
        menu_.set_panel([this](gfx::DrawList &list, const looks::MorePanel &panel)
                        { draw_more(list, panel); }, 0.22f);
        settings_.set_about([this](gfx::DrawList &list, const looks::AboutPage &page)
                            { return draw_about(list, page); });
        settings_.set_panel([this](gfx::DrawList &list, const looks::SettingsPanel &panel)
                            { draw_settings(list, panel); }, 0.22f);
        sections_ = looks::sections(context_);
        generation_ = context.library.generation;
        make_channels({});
        rebuild(true);
        channel_slide_.snap(0.0f);
        deck_slide_.snap(0.0f);
        deck_fade_.snap(1.0f);
    }

    const app::ConceptInfo &info() const override
    {
        static const app::ConceptInfo kInfo{
            "nxe",
            "NXE",
            "The New Xbox Experience (2008): the deck of tiles, the channels and the orb",
            audio::SoundSet::nxe,
            Color::rgb(0x8cc63f),
            ui::Face::dashboard,
        };
        return kInfo;
    }

    void enter() override
    {
        arriving_ = true;
        settings_.close_quietly(context_);
        age_ = 0.0f;
        // The deck slides in from the right as the channel opens (translateX 3vw).
        deck_slide_.snap(vw(3.0f));
        deck_slide_.target = 0.0f;
        deck_fade_.snap(0.0f);
        deck_fade_.target = 1.0f;
        deck_vertical_ = false;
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
            context_, raw, search_.is_open() ? nullptr : focused_entry(), dt, feedback);
        const InputFrame input =
            looks::look_input(in_settings || search_.update(context_, raw, focused_entry(), dt,
                                                            feedback, launcher_, menu_),
                              raw, Direction::down);
        age_ += dt;
        clock_ += dt;
        // Titles joined the library: the channels again, the focus kept.
        std::vector<int> places;
        for (const Channel &open : channels_)
            places.push_back(open.index);
        // R3 changed the order: the channels again, from their first titles.
        if (order_.update(context_, input, dt, feedback))
        {
            generation_ = -1;
            std::fill(places.begin(), places.end(), 0);
        }
        // L1/R1 on Emulators: another system, from its first game.
        if (systems_.update(context_, input,
                            active_ >= 0 && static_cast<std::size_t>(active_) < sections_.size()
                                ? &sections_[static_cast<std::size_t>(active_)]
                                : nullptr,
                            dt, feedback))
        {
            generation_ = -1;
            if (static_cast<std::size_t>(active_) < places.size())
                places[static_cast<std::size_t>(active_)] = 0;
        }
        // Just switched to: the channels again, at the player's place in the
        // look before; otherwise the place is noted for the next look.
        const bool arrived = std::exchange(arriving_, false);
        if (arrived)
            generation_ = -1;
        else
            looks::note_place(context_, sections_, places, active_);
        if (looks::refresh(context_, generation_, sections_, places, active_, arrived))
        {
            make_channels(places);
            rebuild(true);
        }
        Channel &channel = current();
        const int count = static_cast<int>(channel.items.size());
        want_icons(channel);

        if (input.ends != 0 && count > 0)
        {
            const int to = input.ends < 0 ? 0 : count - 1;
            if (to != channel.index)
            {
                channel.index = to;
                feedback.play(audio::Cue::focus);
                aim();
            }
        }
        else if (input.nav == Direction::right || input.nav == Direction::left)
        {
            const int step = input.nav == Direction::right ? 1 : -1;
            const int next = looks::endless::step(channel.index, step, count, round(channel));
            if (next != channel.index)
            {
                channel.index = next;
                feedback.play(step > 0 ? audio::Cue::focus : audio::Cue::flip);
                aim();
            }
        }
        else if (input.nav == Direction::down || input.nav == Direction::up)
        {
            const int total = static_cast<int>(channels_.size());
            const int step = input.nav == Direction::down ? 1 : -1;
            active_ = (active_ + step + total) % total;
            feedback.play(audio::Cue::tab);
            // The channel names move by one line; the new deck comes from the
            // side the channel came from (translateY 9vh) and fades in.
            channel_slide_.snap(vh(step > 0 ? 4.0f : -4.0f));
            channel_slide_.target = 0.0f;
            channel_fade_ = 0.4f;
            deck_slide_.snap(vh(step > 0 ? 9.0f : -9.0f));
            deck_slide_.target = 0.0f;
            deck_fade_.snap(0.0f);
            deck_fade_.target = 1.0f;
            deck_vertical_ = true;
            rebuild(true);
        }
        if (input.is_pressed(Action::confirm) && count > 0)
        {
            launcher_.press(context_, channel.items[static_cast<std::size_t>(channel.index)].entry,
                            feedback);
            press_.kick(-2.4f);
        }
        looks::add_game_pressed(context_, input, sections_[static_cast<std::size_t>(active_)],
                                feedback);
        launcher_.update(context_, dt);
        if (input.is_pressed(Action::back))
            feedback.play(audio::Cue::back);

        // Pictures arrive (LaunchBox covers, emulators' box art) and change
        // the tiles' widths: the deck follows them.
        aim();
        for (TileMotion &motion : motions_)
            motion.update(dt);
        names_.update(focused_entry(), dt);
        channel_slide_.update(dt, 16.0f);
        channel_fade_ = std::min(1.0f, channel_fade_ + dt / 0.3f);
        deck_slide_.update(dt, 12.0f);
        deck_fade_.update(dt, 12.0f);
        press_.update(dt, 22.0f, 0.55f);
    }

    // The wallpaper chosen; its own when that one is not there.
    const looks::Picture &backdrop() const
    {
        const int n = context_.settings.wallpaper;
        if (n > 0 && n <= Settings::kWallpapers && art_.others[n - 1].texture != 0)
            return art_.others[n - 1];
        return art_.wallpaper;
    }

    void draw(app::Frame &frame) const override
    {
        frame.ground = Color::rgb(0x6f8a52);
        gfx::DrawList &list = frame.scene;
        const Art &a = art_;

        picture(list, backdrop(), {0, 0, kW, kH}, kWhite);
        picture(list, a.floor, {0, 0, kW, kH}, kWhite);
        // Behind the settings all the way in there is only the wallpaper.
        if (settings_.shown() < 1.0f)
        {
            draw_deck(list);
            draw_channels(list);
            list.push_opacity(1.0f - menu_.shown()); // the Guide has its own
            draw_counter_and_legend(list);
            list.pop_opacity();
            draw_orb(list);
            order_.draw(list, context_);   // over everything, for a moment after R3
            systems_.draw(list, context_); // the system, for a moment after L1/R1
            search_.draw(list, context_);
        }
        menu_.draw(list, context_);     // a title's options (Square)
        settings_.draw(list, context_); // a Settings tile's page
        launcher_.draw(list);           // the launch scene over that
    }

    std::span<const app::TourStep> tour() const override
    {
        static constexpr app::TourStep kTour[] = {
            {0.8f, 0, Direction::right},
            {0.6f, 0, Direction::right, "deck"},
            {0.6f, 0, Direction::right},
            {0.6f, 0, Direction::down, "moved"},
            {0.9f, 0, Direction::right, "lower"},
            {0.6f, 0, Direction::down, "lower-next"},
            {0.9f, 0, Direction::down, "apps"},
            {0.9f, 0, Direction::none, "settings"},
            {1.4f, 0, Direction::none, "ripple"},
            {0.3f, 0, Direction::down},
            {0.9f, 0, Direction::none, "back-home"},
            {0.4f, 0, Direction::up},
            {0.8f, action_bit(Action::confirm), Direction::none},
            {0.8f, action_bit(Action::back), Direction::none, "settings-dashboard"},
            {0.4f, 0, Direction::right},
            {0.4f, action_bit(Action::confirm), Direction::none},
            {0.8f, 0, Direction::down, "settings-page"},
            {0.6f, action_bit(Action::back), Direction::none, "settings-page-second"},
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
            {0.4f, 0, Direction::right},
            {0.4f, action_bit(Action::confirm), Direction::none},
            {0.6f, action_bit(Action::back), Direction::none, "settings-sound"},
            {0.4f, 0, Direction::right},
            {0.4f, action_bit(Action::confirm), Direction::none},
            {0.4f, action_bit(Action::north), Direction::none},
            {1.5f, action_bit(Action::back), Direction::none, "settings-system"},
            {0.4f, action_bit(Action::back), Direction::none},
            {0.4f, 0, Direction::down},
            {0.8f, action_bit(Action::menu), Direction::none},
            {0.1f, 0, Direction::none},
            {0.2f, 0, Direction::none, "more-mid"},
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
        panels_.draw_help(
            list, context_.fonts, context_.settings, help,
            [&](looks::Pad pad, float x, float y)
            {
                const looks::Picture &glyph = pad == looks::Pad::confirm  ? art_.legend_a
                                              : pad == looks::Pad::back   ? art_.legend_b
                                              : pad == looks::Pad::square ? art_.legend_x
                                                                          : art_.legend_y;
                // legend-*.png: the button fills 79 % of the picture.
                constexpr float kSide = 54.0f;
                const gfx::Rect at = {x - kSide / 2.0f, y - kSide / 2.0f, kSide, kSide};
                if (!looks::draw_face(list, context_.fonts, context_.settings, pad, at, true,
                                      0.79f))
                    picture(list, glyph, at, kWhite);
            });
        list.push_opacity(help.shown);
        ui::text(list, context_.fonts.regular, help.version, kLeft, vh(85.7f) + 8.0f, vh(2.3f),
                 kWhite.with_alpha(0.75f));
        draw_keys(list, {{&art_.legend_b, looks::Pad::back, i18n::marked("Back")}});
        list.pop_opacity();
    }

  private:
    // What a panel opens over: the wallpaper again, its name at the top, as
    // the console wrote it there, and the orb.
    void draw_behind(gfx::DrawList &list, const std::string &name, float shown) const
    {
        list.push_opacity(std::min(1.0f, shown * 1.6f));
        picture(list, backdrop(), {0, 0, kW, kH}, kWhite);
        picture(list, art_.floor, {0, 0, kW, kH}, kWhite);
        shadowed(list, context_.fonts.regular, name, kLeft, vh(9.4f) + 17.0f, 48.0f, 0.85f);
        draw_orb(list);
        list.pop_opacity();
    }
    float panel_clock() const
    {
        return context_.settings.reduced_motion ? -1.0f : clock_;
    }
    void draw_more(gfx::DrawList &list, const looks::MorePanel &panel) const
    {
        namespace guide = looks::nxe_guide;
        list.rounded_rect({0, 0, kW, kH}, 0.0f, Color::rgb(0x000000, 0.87f * panel.shown));
        guide::draw_more(list, context_.fonts.regular, panel);
        std::vector<Key> keys = {{&art_.legend_a, looks::Pad::confirm, i18n::marked("Select")}};
        const bool small = panel.front < 0.5f;
        if (panel.favourite && small)
            keys.push_back({&art_.legend_x, looks::Pad::square, i18n::marked("Favorite")});
        keys.push_back({&art_.legend_b, looks::Pad::back, i18n::marked("Back")});
        const gfx::Rect &sheet = small ? guide::kGuide : guide::kWide;
        list.push_opacity(panel.shown * panel.behind *
                          std::max(0.0f, 3.0f * std::abs(1.0f - 2.0f * panel.front) - 2.0f));
        draw_keys(list, keys, sheet.x + 14.0f, sheet.y + sheet.h + 13.0f);
        list.pop_opacity();
    }
    int draw_about(gfx::DrawList &list, const looks::AboutPage &page) const
    {
        draw_behind(list, page.name, page.shown);
        list.push_opacity(page.shown);
        const gfx::Rect at = {220.0f, 185.0f, 1480.0f, 710.0f};
        looks::nxe_panels::draw_panel(list, at);
        const int last = looks::draw_about_body(
            list, context_.fonts.regular, page,
            {at.x + 40.0f, at.y + 36.0f, at.w - 80.0f, at.h - 66.0f},
            {kWhite, Color::rgb(0xc4cbd1), Color::rgb(0xa8d85a)});
        draw_keys(list, {{&art_.legend_b, looks::Pad::back, i18n::marked("Back")}});
        list.pop_opacity();
        return last;
    }

    void draw_settings(gfx::DrawList &list, const looks::SettingsPanel &panel) const
    {
        draw_behind(list, panel.name, panel.shown);
        panels_.draw_settings(list, context_.fonts.regular, panel, context_.boot_preview_texture,
                              panel_clock());
        list.push_opacity(panel.shown);
        std::vector<Key> keys = {{&art_.legend_a, looks::Pad::confirm, i18n::marked("Select")},
                                 {&art_.legend_b, looks::Pad::back, i18n::marked("Back")}};
        if (panel.previews)
            keys.push_back({&art_.legend_y, looks::Pad::triangle,
                            panel.previewing ? i18n::marked("Close") : i18n::marked("Preview")});
        draw_keys(list, keys);
        list.pop_opacity();
    }

    Channel &current()
    {
        return channels_[static_cast<std::size_t>(active_)];
    }
    const Channel &current() const
    {
        return channels_[static_cast<std::size_t>(active_)];
    }

    // The title in focus, for its options (Square); none in an empty channel.
    const looks::Entry *focused_entry() const
    {
        if (active_ < 0 || static_cast<std::size_t>(active_) >= channels_.size())
            return nullptr;
        const Channel &open = current();
        if (open.index < 0 || static_cast<std::size_t>(open.index) >= open.items.size())
            return nullptr;
        return &open.items[static_cast<std::size_t>(open.index)].entry;
    }

    // One channel per section, each item dressed in the NXE's own tile.
    void make_channels(const std::vector<int> &places)
    {
        channels_.clear();
        for (std::size_t s = 0; s < sections_.size(); ++s)
        {
            const looks::Section &section = sections_[s];
            Channel channel;
            channel.label = section.label;
            channel.kind = section.pictures ? Kind::games : Kind::tiles;
            channel.aspect = section.aspect;
            channel.square = looks::square_tiles(section);
            channel.index = s < places.size() ? places[s] : 0;
            for (const looks::Entry &entry : section.entries)
            {
                Item item;
                item.title = entry.title;
                item.entry = entry;
                dress(item, looks::art_role(entry), art_);
                channel.items.push_back(item);
            }
            channels_.push_back(std::move(channel));
        }
    }

    // The emulator games in view (and a few ahead) get their pictures.
    void want_icons(const Channel &channel)
    {
        const looks::Section &section = sections_[static_cast<std::size_t>(active_)];
        if (channel.kind != Kind::games)
        {
            looks::want_sharp(context_, section, 0, 0, 0);
            return;
        }
        looks::want_icons(context_, section, channel.index - 2, channel.index + 8, round(channel));
        // The focused tile is full size, those after it still large.
        looks::want_sharp(context_, section, channel.index - 2, channel.index + 5, channel.index,
                          {}, round(channel));
    }

    // The NXE's own tile for each role: a glossy pictogram on a slot of its
    // colour, or a flat icon on the blank slot.
    static void dress(Item &item, looks::Role role, const Art &a)
    {
        switch (role)
        {
        case looks::Role::metadata:
            item.slot = Slot::photos;
            item.glossy = &a.glossy_disc;
            break;
        case looks::Role::dashboard:
            item.slot = Slot::videos;
            item.glossy = &a.glossy_dashboard;
            break;
        case looks::Role::add_game:
            item.slot = Slot::games;
            item.glossy = &a.glossy_games;
            break;
        case looks::Role::sound:
            item.slot = Slot::music;
            item.glossy = &a.glossy_music;
            break;
        case looks::Role::system:
        case looks::Role::xenia:
            item.slot = Slot::settings;
            item.glossy = role == looks::Role::xenia ? &a.glossy_xenia : &a.glossy_settings;
            break;
        case looks::Role::game:
            break;
        }
    }

    void rebuild(bool snap)
    {
        const Channel &channel = current();
        const std::vector<float> widths = widths_of(channel);
        motions_.assign(channel.items.size(), TileMotion{});
        offsets_.resize(channel.items.size());
        for (std::size_t i = 0; i < channel.items.size(); ++i)
        {
            offsets_[i] = offset_of(channel, static_cast<int>(i));
            const Place p = place_of(offsets_[i], channel.index, widths, channel.kind);
            if (snap)
                motions_[i].snap(p);
            else
                motions_[i].aim(p);
        }
    }

    void aim()
    {
        const Channel &channel = current();
        const std::vector<float> widths = widths_of(channel);
        for (std::size_t i = 0; i < motions_.size() && i < widths.size(); ++i)
        {
            const int offset = offset_of(channel, static_cast<int>(i));
            const int before = std::exchange(offsets_[i], offset);
            if (std::abs(offset - before) > 1)
            {
                // Round to the other end: it comes in from past it.
                Place past = place_of(offset + (offset > before ? 1 : -1), channel.index, widths,
                                      channel.kind);
                past.opacity = 0.0f;
                motions_[i].snap(past);
            }
            motions_[i].aim(place_of(offset, channel.index, widths, channel.kind));
        }
    }

    bool round(const Channel &channel) const
    {
        return context_.settings.endless && channel.kind == Kind::games;
    }
    int offset_of(const Channel &channel, int i) const
    {
        return looks::endless::offset(i, channel.index, static_cast<int>(channel.items.size()), 5,
                                      round(channel));
    }

    // A tile's width at full size: a cover's own shape at the deck's height
    // (the channel's usual shape until its picture has loaded), kept
    // between a slim portrait box and a wide one.
    float width_of(const Channel &channel, const Item &item) const
    {
        if (channel.kind != Kind::games)
            return kTileW;
        if (channel.square)
            return kTileH;
        const looks::Art art = looks::art_of(context_, item.entry);
        const float aspect = art.texture != 0 && art.aspect > 0.0f ? art.aspect : channel.aspect;
        return kTileH * std::clamp(aspect, 0.55f, 1.45f);
    }
    std::vector<float> widths_of(const Channel &channel) const
    {
        std::vector<float> widths;
        widths.reserve(channel.items.size());
        for (const Item &item : channel.items)
            widths.push_back(width_of(channel, item));
        return widths;
    }

    static void picture(gfx::DrawList &list, const looks::Picture &p, const Rect &r, Color tint,
                        float radius = 0.0f)
    {
        if (p.texture != 0)
            list.image(p.texture, r, gfx::kFullUv, tint, radius);
    }

    // The face of a tile at full size, with its top left at (x, y).
    void draw_face(gfx::DrawList &list, const Item &item, Kind kind, const Rect &r, float scale,
                   bool active) const
    {
        const Art &a = art_;
        list.shadow({r.x, r.y + vh(0.5f) * scale, r.w, r.h}, kRadius * scale, vh(1.2f) * scale,
                    Color::rgb(0x1e2e1a, 0.33f));
        // "Add game" has no cover: it is drawn as the icon tiles are.
        if (kind == Kind::games && item.entry.action == looks::EntryAction::none)
        {
            // A picture of another shape than the tile sits whole on a dark
            // tile (looks/content.hpp: never cropped).
            const looks::Art art = looks::art_of(context_, item.entry);
            const Rect shown = looks::fit(r, art.aspect);
            if (art.texture == 0)
                list.rounded_rect(r, kRadius * scale, Color::rgb(0x1d2420));
            else if (shown.w < r.w - 0.5f || shown.h < r.h - 0.5f)
                looks::draw_backing(list, art, r); // the cover's own blur round it
            if (art.texture != 0)
                list.image(art.texture, shown, art.uv, kWhite, kRadius * scale);
            looks::draw_update_band(list, context_, item.entry, art.texture != 0 ? shown : r);
            if (active)
            {
                // The label sits on a shade at the bottom of the focused cover.
                const Rect shade{r.x, r.y + r.h * 0.7f, r.w, r.h * 0.3f};
                list.gradient_rect(shade, kRadius * scale, Color::rgb(0x000000, 0.0f),
                                   Color::rgb(0x000000, 0.67f));
                label(list, item.title, r, vh(2.8f) * scale, true);
            }
            return;
        }
        const looks::Picture *texture = &a.tile_blank;
        switch (item.slot)
        {
        case Slot::games:
            texture = &a.tile_games;
            break;
        case Slot::settings:
            texture = &a.tile_settings;
            break;
        case Slot::music:
            texture = &a.tile_music;
            break;
        case Slot::photos:
            texture = &a.tile_photos;
            break;
        case Slot::videos:
            texture = &a.tile_videos;
            break;
        case Slot::blank:
            break;
        }
        list.rounded_rect(r, kRadius * scale, kTileGreen);
        picture(list, *texture, r, kWhite, kRadius * scale);
        if (item.glossy != nullptr && item.glossy->texture != 0)
        {
            // .nv-glossy: centred at 44 % of the height, 62 % of it tall.
            const float h = r.h * 0.62f;
            const float w = h * static_cast<float>(item.glossy->width) /
                            static_cast<float>(std::max(1, item.glossy->height));
            picture(list, *item.glossy,
                    {r.x + (r.w - w) / 2.0f, r.y + r.h * 0.44f - h / 2.0f, w, h}, kWhite);
        }
        else if (item.icon != nullptr && item.icon->texture != 0)
        {
            // .nv-icon: centred at 42 %, 30 % of the height, a soft drop shadow.
            const float h = r.h * 0.30f;
            const float w = h * static_cast<float>(item.icon->width) /
                            static_cast<float>(std::max(1, item.icon->height));
            const Rect icon{r.x + (r.w - w) / 2.0f, r.y + r.h * 0.42f - h / 2.0f, w, h};
            picture(list, *item.icon, {icon.x, icon.y + vh(0.4f) * scale, w, h},
                    Color::rgb(0x2a4a00, 0.33f));
            picture(list, *item.icon, icon, kWhite);
        }
        label(list, item.title, r, vh(3.2f) * scale, active);
    }

    void label(gfx::DrawList &list, const std::string &text, const Rect &r, float size,
               bool active) const
    {
        // left 4.5 %, bottom 7 %; the baseline sits a fifth of the size above
        // the bottom of the line box.
        const float x = r.x + r.w * 0.045f;
        const float baseline = r.y + r.h * 0.93f - size * 0.22f;
        if (active)
        {
            const float room = r.w * 0.91f;
            names_.draw(list, context_.fonts.regular, text, x + 1.0f, baseline + 1.5f, size, room,
                        Color::rgb(0x1d3a00, 0.6f));
            names_.draw(list, context_.fonts.regular, text, x, baseline, size, room, kWhite);
            return;
        }
        ui::text(list, context_.fonts.regular, text, x + 1.0f, baseline + 1.5f, size,
                 Color::rgb(0x1d3a00, 0.6f));
        ui::text(list, context_.fonts.regular, text, x, baseline, size, kWhite);
    }

    void draw_deck(gfx::DrawList &list) const
    {
        const Channel &channel = current();
        const int count = static_cast<int>(channel.items.size());
        const float dx = deck_vertical_ ? 0.0f : deck_slide_.value;
        const float dy = deck_vertical_ ? deck_slide_.value : 0.0f;
        list.push_opacity(tween::clamp01(deck_fade_.value));
        // Far tiles first: each one is partly behind the one before it.
        std::vector<int> order(static_cast<std::size_t>(count));
        for (int i = 0; i < count; ++i)
            order[static_cast<std::size_t>(i)] = i;
        std::sort(order.begin(), order.end(), [&](int l, int r)
                  { return std::abs(offset_of(channel, l)) > std::abs(offset_of(channel, r)); });
        for (const int i : order)
        {
            const TileMotion &m = motions_[static_cast<std::size_t>(i)];
            const float opacity = tween::clamp01(m.opacity.value);
            if (opacity <= 0.002f)
                continue;
            const int offset = offset_of(channel, i);
            float scale = m.scale.value;
            if (offset == 0)
                scale *= 1.0f + press_.value * 0.01f; // a small give when pressed
            const float w = width_of(channel, channel.items[static_cast<std::size_t>(i)]) * scale;
            const float h = kTileH * scale;
            const Rect r{m.x.value + dx, kCentre - h / 2.0f + dy, w, h};
            const Item &item = channel.items[static_cast<std::size_t>(i)];
            looks::pointer::go(r, offset, 0);
            list.push_opacity(opacity);
            if (offset != -1)
                draw_reflection(list, item, channel.kind, r);
            draw_face(list, item, channel.kind, r, scale, offset == 0);
            list.pop_opacity();
        }
        list.pop_opacity();
    }

    // The tile mirrored on the floor: 13 % strong at the tile's foot, gone a
    // little over a quarter of the way down (the CSS mask).
    void draw_reflection(gfx::DrawList &list, const Item &item, Kind kind, const Rect &r) const
    {
        const float depth = 0.28f;
        const Rect mirror{r.x, r.y + r.h * 1.01f, r.w, r.h * depth};
        const Color top = Color::rgb(0xffffff, 0.13f);
        const Color bottom = Color::rgb(0xffffff, 0.0f);
        const Art &a = art_;
        if (kind == Kind::games)
        {
            // Canvas textures are stored bottom row first: the mirror starts
            // at the bottom of the part shown and climbs (upside down).
            const looks::Art art = looks::art_of(context_, item.entry);
            if (art.texture == 0)
                return;
            const Rect face = looks::fit(r, art.aspect);
            const Rect under{face.x, face.y + face.h + r.h * 0.01f, face.w, face.h * depth};
            const Rect uv{art.uv.x, art.uv.y + art.uv.h, art.uv.w, -art.uv.h * depth};
            list.image_gradient(art.texture, under, uv, top, bottom);
            return;
        }
        const looks::Picture *texture = &a.tile_blank;
        switch (item.slot)
        {
        case Slot::games:
            texture = &a.tile_games;
            break;
        case Slot::settings:
            texture = &a.tile_settings;
            break;
        case Slot::music:
            texture = &a.tile_music;
            break;
        case Slot::photos:
            texture = &a.tile_photos;
            break;
        case Slot::videos:
            texture = &a.tile_videos;
            break;
        case Slot::blank:
            break;
        }
        if (texture->texture != 0)
            list.image_gradient(texture->texture, mirror, {0.0f, 1.0f, 1.0f, -depth}, top, bottom);
    }

    void draw_channels(gfx::DrawList &list) const
    {
        // Stacked from the bottom up: the open channel's line box ends at
        // 31.6 vh; each one passed sits above, smaller and fainter.
        struct Line
        {
            float font, line, opacity;
        };
        constexpr Line kOpen{vh(4.6f), vh(5.4f), 1.0f};
        constexpr std::array<Line, 4> kBack = {
            Line{vh(3.6f), vh(4.2f), 0.78f},
            Line{vh(2.9f), vh(3.6f), 0.55f},
            Line{vh(2.3f), vh(3.0f), 0.35f},
            Line{vh(1.9f), vh(2.5f), 0.2f},
        };
        const int total = static_cast<int>(channels_.size());
        const int above = std::min(total - 1, 4);
        const float shift = channel_slide_.value;
        const float fade = tween::lerp(0.4f, 1.0f, tween::cubic_out(channel_fade_));
        list.push_opacity(fade);
        float bottom = vh(31.6f) + shift;
        const auto baseline_in = [](float line_bottom, const Line &l)
        { return line_bottom - (l.line - l.font) / 2.0f - l.font * 0.2f; };
        // The open channel, with its marker in front (margin-left -1.4vh).
        {
            const float x = kLeft - vh(1.4f);
            const float base = baseline_in(bottom, kOpen);
            const float marker = vh(1.1f);
            const Art &a = art_;
            if (a.marker.texture != 0)
                picture(list, a.marker,
                        {x, base - kOpen.font * 0.32f - marker / 2.0f, marker, marker}, kWhite);
            else
                list.rounded_rect({x, base - kOpen.font * 0.32f - marker / 2.0f, marker, marker},
                                  1.0f, kWhite);
            shadowed(list, context_.fonts.semibold, current().label, x + marker + vh(0.5f), base,
                     kOpen.font, kOpen.opacity);
            bottom -= kOpen.line;
        }
        for (int step = 1; step <= above; ++step)
        {
            const Line &l = kBack[static_cast<std::size_t>(step - 1)];
            const Channel &passed =
                channels_[static_cast<std::size_t>((active_ - step + total) % total)];
            shadowed(list, context_.fonts.regular, passed.label, kLeft, baseline_in(bottom, l),
                     l.font, l.opacity);
            looks::pointer::path({kLeft, bottom - l.line, kTileW, l.line},
                                 {looks::pointer::down(-step)});
            bottom -= l.line;
        }
        list.pop_opacity();
    }

    void shadowed(gfx::DrawList &list, const ui::FontRef &font, const std::string &text, float x,
                  float baseline, float size, float opacity) const
    {
        ui::text(list, font, text, x, baseline + vh(0.15f), size,
                 Color::rgb(0x2a4a0a, 0.4f * opacity));
        ui::text(list, font, text, x, baseline, size, kWhite.with_alpha(opacity));
    }

    // A button of the legend at the bottom, and its word.
    struct Key
    {
        const looks::Picture *glyph;
        looks::Pad pad;
        const char *text;
    };
    static constexpr float kLegendTop = vh(87.9f);
    static constexpr float kLegendIcon = vh(3.4f);
    static constexpr float kLegendSize = vh(2.7f);
    // Returns where the next one goes.
    float draw_keys(gfx::DrawList &list, const std::vector<Key> &keys, float x = kLeft,
                    float top = kLegendTop) const
    {
        constexpr float icon = kLegendIcon;
        constexpr float size = kLegendSize;
        for (const Key &key : keys)
        {
            // legend-*.png: the button fills 79 % of the picture.
            if (looks::draw_face(list, context_.fonts, context_.settings, key.pad,
                                 {x, top, icon, icon}, true, 0.79f))
            {
            }
            else if (key.glyph->texture != 0)
                picture(list, *key.glyph, {x, top, icon, icon}, kWhite);
            else
                list.circle(x + icon / 2.0f, top + icon / 2.0f, icon / 2.0f, kTileGreen);
            x += icon + vw(0.6f);
            const float base = top + icon / 2.0f + size * 0.36f;
            ui::text(list, context_.fonts.regular, i18n::tr(key.text), x + 1.0f, base + 1.0f, size,
                     Color::rgb(0x000000, 0.63f));
            const float from = x - icon - vw(0.6f);
            x += ui::text(list, context_.fonts.regular, i18n::tr(key.text), x, base, size, kWhite);
            looks::pointer::press({from, top, x - from, icon}, key.pad);
            x += vw(2.6f);
        }
        return x;
    }

    void draw_counter_and_legend(gfx::DrawList &list) const
    {
        const Channel &channel = current();
        const std::string counter =
            i18n::trf("{0} of {1}", {std::to_string(channel.index + 1),
                                     std::to_string(static_cast<int>(channel.items.size()))});
        ui::text(list, context_.fonts.regular, counter, kLeft, vh(79.2f) + vh(2.3f) * 0.95f,
                 vh(2.3f), kCounter);

        const Art &a = art_;
        std::vector<Key> keys = {{&a.legend_a, looks::Pad::confirm, i18n::marked("Select")}};
        if (channel.kind == Kind::games)
            keys.push_back({&a.legend_x, looks::Pad::square, i18n::marked("Favorite")});
        keys.push_back({&a.legend_y, looks::Pad::triangle, i18n::marked("Search")});
        float x = draw_keys(list, keys);
        const float top = kLegendTop;
        const float icon = kLegendIcon;
        const float size = kLegendSize;
        // Start (Options) opens the title's More menu.
        if (active_ >= 0 && static_cast<std::size_t>(active_) < sections_.size() &&
            sections_[static_cast<std::size_t>(active_)].pictures)
        {
            x += looks::draw_key(list, context_, looks::Pad::options, x, top + icon / 2.0f, icon) +
                 vw(0.6f);
            const float base = top + icon / 2.0f + size * 0.36f;
            ui::text(list, context_.fonts.regular, i18n::tr("More"), x + 1.0f, base + 1.0f, size,
                     Color::rgb(0x000000, 0.63f));
            x += ui::text(list, context_.fonts.regular, i18n::tr("More"), x, base, size, kWhite);
            looks::pointer::widen(x);
            x += vw(2.6f);
            // R3 (RS) changes the order, named here.
            x += looks::draw_key(list, context_, looks::Pad::r3, x, top + icon / 2.0f, icon) +
                 vw(0.6f);
            const std::string sort = looks::order_legend(context_.settings);
            ui::text(list, context_.fonts.regular, sort, x + 1.0f, base + 1.0f, size,
                     Color::rgb(0x000000, 0.63f));
            x += ui::text(list, context_.fonts.regular, sort, x, base, size, kWhite);
            looks::pointer::widen(x);
            x += vw(2.6f);
        }
        // L1/R1 change the system on Emulators: LB RB, as the 360's pad says it.
        if (active_ >= 0 && static_cast<std::size_t>(active_) < sections_.size() &&
            looks::switches_systems(&sections_[static_cast<std::size_t>(active_)]))
        {
            x += looks::draw_bumpers(list, context_, x, top + icon / 2.0f, icon) + vw(0.6f);
            const float base = top + icon / 2.0f + size * 0.36f;
            ui::text(list, context_.fonts.regular, i18n::tr("System"), x + 1.0f, base + 1.0f, size,
                     Color::rgb(0x000000, 0.63f));
            x += ui::text(list, context_.fonts.regular, i18n::tr("System"), x, base, size, kWhite) +
                 vw(2.6f);
        }
        if (active_ >= 0 && static_cast<std::size_t>(active_) < sections_.size() &&
            looks::adds_games(context_, sections_[static_cast<std::size_t>(active_)]))
        {
            x += looks::draw_key(list, context_, looks::Pad::l3, x, top + icon / 2.0f, icon) +
                 vw(0.6f);
            const float base = top + icon / 2.0f + size * 0.36f;
            ui::text(list, context_.fonts.regular, i18n::tr("Add game"), x + 1.0f, base + 1.0f,
                     size, Color::rgb(0x000000, 0.63f));
            x +=
                ui::text(list, context_.fonts.regular, i18n::tr("Add game"), x, base, size, kWhite);
            looks::pointer::widen(x);
        }
    }

    void draw_orb(gfx::DrawList &list) const
    {
        const Art &a = art_;
        // .nv-corner: right 0, top 80 vh, 24 vw x 14 vh; the ripple's 210 x 100
        // view box fitted into it by height, centred.
        const float corner_x = kW - vw(24.0f);
        const float corner_y = vh(80.0f);
        const float fit = vh(14.0f) / 100.0f;
        const float box_x = corner_x + (vw(24.0f) - 210.0f * fit) / 2.0f;
        const float cx = box_x + 105.0f * fit;
        const float cy = corner_y + 54.0f * fit;
        const float rx = 92.0f * fit;
        const float ry = 34.0f * fit;
        for (int wave = 0; wave < 3; ++wave)
        {
            float t = std::fmod(clock_ - 0.25f * static_cast<float>(wave), kCycle);
            if (t < 0.0f)
                t += kCycle;
            const Wave w = wave_at(t / kCycle);
            if (w.opacity <= 0.002f || a.ripple.texture == 0)
                continue;
            // The ring picture is the whole 210 x 100 box; scale it about the
            // ellipse's centre.
            const float bw = 210.0f * fit * w.scale;
            const float bh = 100.0f * fit * w.scale;
            const Rect r{cx - bw / 2.0f, cy - (54.0f / 100.0f) * bh, bw, bh};
            picture(list, a.ripple, r, kWhite.with_alpha(w.opacity));
        }
        (void)rx;
        (void)ry;
        // The float: up 0.5 vh at the ends of the cycle, down 0.2 vh halfway,
        // eased in and out; the shadow breathes with it.
        const float phase = std::fmod(clock_, kCycle) / kCycle;
        const float k = 0.5f - 0.5f * std::cos(phase * 2.0f * 3.14159265f); // 0 -> 1 -> 0
        const float lift = tween::lerp(-vh(0.5f), vh(0.2f), k);
        const float shadow_scale = tween::lerp(0.85f, 1.05f, k);
        const float shadow_opacity = tween::lerp(0.7f, 1.0f, k);
        const float sw = vh(4.8f) * shadow_scale;
        const float sh = vh(1.2f) * shadow_scale;
        const float sx = corner_x + vw(12.0f);
        const float sy = corner_y + vh(8.6f) + vh(0.6f);
        // A soft dark ellipse (blur .3vh in the CSS): a shadow with no body.
        list.shadow({sx - sw / 2.0f, sy - sh / 2.0f, sw, sh}, sh / 2.0f, vh(0.9f),
                    Color::rgb(0x1d2a24, 0.32f * shadow_opacity));
        const float size = vh(8.4f);
        const Rect orb{corner_x + vw(12.0f) - size / 2.0f, corner_y + vh(1.2f) + lift, size, size};
        if (a.orb.texture != 0)
            picture(list, a.orb, orb, kWhite);
        else
            list.circle(orb.x + size / 2.0f, orb.y + size / 2.0f, size / 2.0f, kWhite);
    }

    app::Context &context_;
    looks::nxe_panels::Panels panels_;
    looks::Launcher launcher_;
    looks::MoreMenu menu_;
    looks::Search search_;
    looks::NameScroll names_;        // the focused title's, when it is too long
    looks::SettingsScreen settings_; // a Settings tile's page
    looks::SystemSwitch systems_;
    looks::OrderSwitch order_;
    Art art_;
    std::vector<looks::Section> sections_; // what the channels were made from
    int generation_ = 0;                   // the library's, when the channels were made
    std::vector<Channel> channels_;
    int active_ = 0;
    bool arriving_ = false; // enter() ran: go to the player's place
    std::vector<TileMotion> motions_;
    std::vector<int> offsets_; // where each tile was aimed, from the focus
    tween::Spring channel_slide_;
    float channel_fade_ = 1.0f;
    tween::Spring deck_slide_;
    tween::Spring deck_fade_;
    bool deck_vertical_ = false;
    tween::Bounce press_;
    float age_ = 0.0f;
    float clock_ = 0.0f;
};

} // namespace

std::unique_ptr<app::Concept> make_nxe(app::Context &context)
{
    return std::make_unique<Nxe>(context);
}

} // namespace hui::concepts
