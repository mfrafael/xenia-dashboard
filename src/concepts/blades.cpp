// Dashboard looks - Design "Blades": the Blades dashboard drawn from its own scene files.
// Copyright (C) 2026 mfrafael
// SPDX-License-Identifier: GPL-3.0-or-later
//
// The Xbox 360 dashboard 2.0.6717's main scene, blades skin and general skin
// (assets/looks/blades, read by src/xui), drawn live at the screen's
// size: the blades, wings, jewels, glass and background are the original's
// vector figures and gradients, placed by its own timelines. Left and Right
// play the original's moves between the blades, with the sounds the scene's
// own sound timelines start.
//
// A blade lists the first titles of its channel in the order R3 chose (all
// of them when they are few), on the original Games blade's layout (gamesbla) and with the
// skin's own rows, card and tray; its last row opens the blade to its page,
// the whole channel's list. There the triggers go to the next channel's, as
// they do between the blades, and the bumpers to the next system's. System lists Settings' tiles,
// as the original's does, and the hidden titles. The scene's own timelines fade the content in as a
// blade lands or opens.
//
// Where each place rests open (looks/blades.cpp, rest_frame):
//
//   | Place | Channel   | Colour | Frame of dashmain's root scene |
//   |-------|-----------|--------|--------------------------------|
//   | 1     | Favorites | orange | 2To1End                        |
//   | 2     | Games     | green  | 1To2End                        |
//   | 3     | Emulators | gold   | 2To3End                        |
//   | 4     | Apps      | teal   | 3To4End                        |
//   | 5     | System    | purple | 4To5End                        |

#include "concepts/concepts.hpp"

#include "core/i18n.hpp"
#include "looks/blades.hpp"
#include "looks/buttons.hpp"
#include "looks/content.hpp"
#include "looks/endless.hpp"
#include "looks/gallery.hpp"
#include "looks/help.hpp"
#include "looks/launch.hpp"
#include "looks/more.hpp"
#include "looks/more_blade.hpp"
#include "looks/name_scroll.hpp"
#include "looks/order.hpp"
#include "looks/pointer.hpp"
#include "looks/search.hpp"
#include "orion/drives.hpp"
#include "orion/playtime.hpp"
#include "looks/settings_screen.hpp"
#include "looks/systems.hpp"
#include "xui/painter.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <ctime>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace hui::concepts
{

namespace
{

using gfx::Color;

constexpr float kW = gfx::kVirtualWidth;
constexpr float kH = gfx::kVirtualHeight;
// The System blade is always the last.
int system_place()
{
    return static_cast<int>(looks::blades::kSlots.size()) - 1;
}

// The content's type, in canvas pixels: Blades' own sizes (owner,
// 2026-12-18). The original's points were drawn to be read at 720 lines and
// are a quarter larger.
constexpr float kHeading = 43.0f;
constexpr float kText = 32.0f;
constexpr float kHint = 28.0f;
constexpr float kFacts = 24.5f;

const Color kWhite = Color::rgb(0xffffff);
const Color kInk = Color::rgb(0x101010);
const Color kEmboss = Color::rgb(0xffffff, 0.28f); // the light under the dark type

// The page, in scene units: laid out as the original's My Games (measured on
// the reference video), the platforms along the top, its list and the box with
// what is known of the title in focus.
constexpr float kPageX = 144.0f;
constexpr float kTabsY = 179.0f;
constexpr float kPageTop = 205.0f;
constexpr float kPageRowW = 405.0f;
constexpr float kBoxX = 574.0f;
constexpr float kBoxW = 400.0f;
constexpr float kBoxH = 385.0f;

// The dashboard's blade colours by number (the skin's blade_N_bgcolor, its
// middle stop), for the fallback drawing.
Color colour_number(int n)
{
    static constexpr std::array<std::uint32_t, 6> kColours = {0x000000, 0x6e430f, 0x64860f,
                                                              0x0f647e, 0x553791, 0xbf480f};
    return Color::rgb(kColours[static_cast<std::size_t>(n < 1 || n > 5 ? 0 : n)]);
}

class Blades final : public app::Concept
{
  public:
    explicit Blades(app::Context &context)
        : context_(context), sections_(looks::sections(context)),
          slot_(looks::blades::start_slot(sections_)), index_(sections_.size(), 0),
          generation_(context.library.generation), painter_(xui::dashboard())
    {
        // Its rows and card are square, its large picture a cover: one each.
        menu_.set_square_choice(true);
        menu_.set_panel([this](gfx::DrawList &list, const looks::MorePanel &panel)
                        { draw_more(list, panel); }, 0.28f);
        menu_.set_details_panel([this](gfx::DrawList &list, const orion::TitleDetails &details,
                                       float shown) { draw_details(list, details, shown); });
        settings_.set_about([this](gfx::DrawList &list, const looks::AboutPage &page)
                            { return draw_about(list, page); });
        settings_.set_panel([this](gfx::DrawList &list, const looks::SettingsPanel &panel)
                            { draw_settings(list, panel); }, 0.28f);
        build_lists();
    }

    const app::ConceptInfo &info() const override
    {
        static const app::ConceptInfo kInfo{
            "blades",
            "Blades",
            "The Blades dashboard (2005), drawn from its own scene files",
            audio::SoundSet::blades,
            Color::rgb(0x64860f),
            ui::Face::dashboard,
        };
        return kInfo;
    }

    void enter() override
    {
        arriving_ = true;
        settings_.close_quietly(context_);
        rest();
    }

    void leave() override
    {
        settings_.close_quietly(context_);
    }

    void update(const InputFrame &raw, float dt, app::Feedback &feedback) override
    {
        clock_ += dt;
        move_seconds_ += dt;
        focus_seconds_ += dt;
        names_.update(focused_entry(), dt);
        const bool leaving = launcher_.playing();
        const looks::Entry *focused = content_shown() && !leaving ? focused_entry() : nullptr;
        const bool in_settings =
            settings_.update(context_, raw, search_.is_open() ? nullptr : focused, dt, feedback);
        // Between two blades, or behind a launch, there is no title to act on
        // yet: More and Favorite wait, they are not refused.
        InputFrame to_menu = raw;
        if (!menu_.is_open() && !search_.is_open() && (leaving || !content_shown()))
        {
            to_menu.pressed &=
                ~(action_bit(Action::menu) | action_bit(Action::west) | action_bit(Action::north));
            to_menu.info = false;
        }
        const bool in_menu = !in_settings && search_.update(context_, to_menu, focused, dt,
                                                            feedback, launcher_, menu_);
        // On the page L2 and R2 change the channel (step_channel).
        InputFrame input = looks::look_input(in_settings || in_menu || leaving, raw,
                                             open_ ? Direction::none : Direction::right);
        if (raw.pressed != 0 || raw.nav != Direction::none)
            touched_ = true;
        keep_lists(input, dt, feedback);
        handle(input, feedback);
        launcher_.update(context_, dt);
        play_sounds(feedback);
        want_pictures();
        const looks::Section &list = lists_[static_cast<std::size_t>(slot_)];
        cover_.update(std::to_string(slot_) + (open_ ? "page" : "blade") + list.label,
                      cover_sharp(focused_entry()), dt);
    }

    void draw(app::Frame &frame) const override
    {
        frame.ground = Color::rgb(0x000000);
        gfx::DrawList &list = frame.scene;
        const xui::Scene &scene = xui::dashboard();
        const int at = frame_now();
        if (!scene.loaded() || at < 0)
        {
            draw_fallback(list);
            return;
        }
        const xui::Overrides overrides = at < end_ ? looks::blades::overrides_moving(slot_)
                                                   : looks::blades::overrides_for(slot_);
        const looks::blades::Fit fit = looks::blades::fit(kW, kH);
        list.push_transform(1.0f, 0.0f, 0.0f, 0.0f, fit.top);
        draw_swirl(list, fit.scale);
        painter_.draw(list, at, overrides, fit.scale, fit.scale,
                      looks::blades::visual_frame(clock_, context_.settings.reduced_motion));
        draw_names(list, at, overrides, fit.scale);
        list.pop_transform();
        const float alpha = content_alpha();
        if (alpha > 0.0f)
        {
            list.push_opacity(alpha);
            if (!open_)
                draw_blade(list);
            else
                draw_page(list);
            list.pop_opacity();
        }
        // The legends name the order, and the page its platform.
        if (!open_)
            systems_.draw(list, context_);
        search_.draw(list, context_);
        menu_.draw(list, context_);
        settings_.draw(list, context_);
        launcher_.draw(list);
    }

    // On the blade the Details come on, from the right.
    void draw_help(gfx::DrawList &list, const looks::HelpPanel &help) const override
    {
        namespace blade = looks::more_blade;
        const auto content = [&](float left)
        {
            constexpr float kTop = 150.0f;
            constexpr float kKeys = 158.0f;
            const int count = static_cast<int>(help.rows.size());
            const float tall =
                (blade::kFooterTop - 6.0f - kTop) / static_cast<float>(std::max(1, count));
            const float room = kBladeWide - kKeys - 10.0f;
            for (int i = 0; i < count; ++i)
            {
                const looks::HelpRow &row = help.rows[static_cast<std::size_t>(i)];
                const gfx::Rect at = {left, kTop + tall * static_cast<float>(i), kBladeWide, tall};
                const float middle = at.y + tall / 2.0f;
                looks::draw_help_keys(list, context_.fonts, context_.settings, row, left + 10.0f,
                                      middle, 36.0f, font(), Color::rgb(0x4a4d4a),
                                      [&](looks::Pad pad, float x, float y)
                                      { button(list, pad, x, y, 44.0f, true); });
                dark(list, row.does, left + kKeys,
                     row.more.empty() ? middle + 10.0f : middle - 3.0f, 30.0f, room);
                if (!row.more.empty())
                    ui::text(list, font(), font().font->fit(row.more, 23.0f, room), left + kKeys,
                             middle + 23.0f, 23.0f, Color::rgb(0x4a4d4a));
                if (i + 1 < count)
                    blade_line(list, at, at.y + tall - 1.0f, Color::rgb(0x000000, 0.28f));
            }
            light(list, help.version, left + 8.0f, 898.0f + kHint * 0.35f, 22.0f);
        };
        draw_blade(list, blade::Side::right, help.shown, i18n::tr("Controls"), false, content,
                   false);
    }

    std::span<const app::TourStep> tour() const override
    {
        // A capture is taken before its step moves: each picture names the
        // blade the previous step opened. The snapshots open on Games.
        static constexpr app::TourStep kTour[] = {
            {0.6f, 0, Direction::left},
            {0.8f, 0, Direction::right, "slot1-favorites"},
            {0.8f, 0, Direction::down, "slot2-games"},
            {0.6f, 0, Direction::down, "slot2-second"},
            {0.2f, 0, Direction::down},
            {0.2f, 0, Direction::down},
            {0.6f, action_bit(Action::confirm), Direction::none, "slot2-all"},
            {0.2f, 0, Direction::none, "open-mid"},
            {0.6f, action_bit(Action::menu), Direction::none, "page-games"},
            {0.1f, 0, Direction::none, "more-mid"},
            {0.6f, action_bit(Action::back), Direction::none, "more-games"},
            {0.4f, action_bit(Action::menu), Direction::none},
            {0.3f, 0, Direction::down},
            {0.2f, action_bit(Action::confirm), Direction::none},
            {0.1f, 0, Direction::none, "details-mid"},
            {0.8f, action_bit(Action::back), Direction::none, "details"},
            {0.4f, 0, Direction::none},
            {0.2f, 0, Direction::down},
            {0.4f, action_bit(Action::r3), Direction::none, "page-second"},
            {0.4f, action_bit(Action::jump_next), Direction::none, "page-sorted"},
            {0.4f, action_bit(Action::page_next), Direction::none, "page-emulators"},
            {0.4f, action_bit(Action::jump_prev), Direction::none, "page-system"},
            {0.2f, 0, Direction::down},
            {0.2f, 0, Direction::down},
            {0.2f, 0, Direction::down},
            {0.2f, 0, Direction::down},
            {0.6f, action_bit(Action::back), Direction::none, "page-down"},
            {0.2f, 0, Direction::none, "close-mid"},
            {0.6f, action_bit(Action::r3), Direction::none},
            {0.6f, 0, Direction::right, "slot2-installed"},
            {0.08f, 0, Direction::none, "move-2to3-early"},
            {0.8f, 0, Direction::right, "slot3-emulators"},
            {0.8f, 0, Direction::right, "slot4-apps"},
            {0.8f, action_bit(Action::confirm), Direction::none, "slot5-system"},
            {0.8f, action_bit(Action::back), Direction::none, "settings-dashboard"},
            {0.4f, 0, Direction::down},
            {0.4f, action_bit(Action::confirm), Direction::none},
            {0.8f, action_bit(Action::confirm), Direction::none, "settings"},
            {0.6f, action_bit(Action::back), Direction::none, "settings-source"},
            {0.2f, action_bit(Action::back), Direction::none},
            {0.4f, 0, Direction::down},
            {0.2f, action_bit(Action::confirm), Direction::none},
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
            {0.4f, 0, Direction::down},
            {0.2f, 0, Direction::down},
            {0.2f, action_bit(Action::confirm), Direction::none},
            {0.4f, action_bit(Action::north), Direction::none, "settings-system"},
            {4.0f, action_bit(Action::back), Direction::none, "boot-preview"},
            {0.4f, action_bit(Action::back), Direction::none},
            {0.8f, action_bit(Action::back), Direction::none, "system-closed"},
            {0.6f, action_bit(Action::north), Direction::none},
            {0.6f, action_bit(Action::confirm), Direction::none, "search"},
            {0.6f, action_bit(Action::menu), Direction::none, "search-typed"},
            {0.4f, action_bit(Action::menu), Direction::none, "search-found"},
            {0.2f, 0, Direction::down},
            {0.2f, 0, Direction::down},
            {0.2f, 0, Direction::down},
            {0.2f, 0, Direction::down},
            {0.2f, 0, Direction::down},
            {0.2f, 0, Direction::down},
            {0.3f, action_bit(Action::confirm), Direction::none, "more"},
            {1.5f, 0, Direction::down},
            {0.4f, 0, Direction::right, "covers"},
            {0.4f, action_bit(Action::confirm), Direction::none},
            {0.8f, action_bit(Action::back), Direction::none, "cover-viewed"},
            {0.2f, action_bit(Action::back), Direction::none},
            {0.2f, action_bit(Action::back), Direction::none},
            {0.2f, action_bit(Action::back), Direction::none},
            {0.4f, 0, Direction::none},
        };
        return kTour;
    }

  private:
    // What the open blade shows: its channel's titles, the hidden ones, or
    // nothing of its own.
    enum class Page
    {
        library,
        hidden,
    };

    // ---- what is listed ----

    int section_of(looks::Kind kind) const
    {
        for (std::size_t i = 0; i < sections_.size(); ++i)
        {
            if (sections_[i].kind == kind)
                return static_cast<int>(i);
        }
        return -1;
    }
    // The channel in front: the page's, else the blade's; null when empty.
    int section_now() const
    {
        if (open_ && page_ == Page::hidden)
            return section_of(looks::Kind::hidden);
        return section_of(looks::blades::kSlots[static_cast<std::size_t>(slot_)]);
    }
    const looks::Section *shown_section() const
    {
        const int at = section_now();
        return at < 0 ? nullptr : &sections_[static_cast<std::size_t>(at)];
    }

    void build_lists()
    {
        lists_ = {}; // a blade left out keeps no rows
        for (std::size_t i = 0; i < looks::blades::kSlots.size(); ++i)
        {
            const int at = section_of(looks::blades::kSlots[i]);
            lists_[i] = at < 0 ? looks::Section{}
                               : looks::blades::blade_list(sections_[static_cast<std::size_t>(at)]);
            lists_[i].kind = looks::blades::kSlots[i];
            const int rows = row_count(static_cast<int>(i));
            row_[i] = std::clamp(row_[i], 0, std::max(0, rows - 1));
        }
    }
    // A last row that opens a page: the whole channel's, or on System the
    // hidden titles'.
    bool opens_page(int slot) const
    {
        if (slot == system_place())
            return section_of(looks::Kind::hidden) >= 0;
        const int at = section_of(looks::blades::kSlots[static_cast<std::size_t>(slot)]);
        return at >= 0 && looks::blades::has_page(sections_[static_cast<std::size_t>(at)]);
    }
    int row_count(int slot) const
    {
        return static_cast<int>(lists_[static_cast<std::size_t>(slot)].entries.size()) +
               (opens_page(slot) ? 1 : 0);
    }
    const looks::Entry *row_entry() const
    {
        const auto &entries = lists_[static_cast<std::size_t>(slot_)].entries;
        const std::size_t at = static_cast<std::size_t>(row_[static_cast<std::size_t>(slot_)]);
        return at < entries.size() ? &entries[at] : nullptr;
    }
    const looks::Entry *focused_entry() const
    {
        if (!open_)
            return row_entry();
        const looks::Section *section = shown_section();
        const int at = page_row();
        if (!section || at < 0)
            return nullptr;
        return &section->entries[static_cast<std::size_t>(at)];
    }
    // The focused title's place in the page's list; -1 when it lists none.
    int page_row() const
    {
        const looks::Section *section = shown_section();
        return !section || section->entries.empty()
                   ? -1
                   : index_[static_cast<std::size_t>(section_now())];
    }

    // R3 has titles to sort: not on System's tiles.
    bool sorts() const
    {
        const looks::Section *section = shown_section();
        return section && !section->entries.empty() && (open_ || slot_ != system_place());
    }
    // The channels again when the library, the order or the system shown
    // changed, the focus kept on a title that is there.
    void keep_lists(const InputFrame &input, float dt, app::Feedback &feedback)
    {
        if (sorts() && order_.update(context_, input, dt, feedback))
        {
            generation_ = -1;
            std::fill(index_.begin(), index_.end(), 0);
            row_.fill(0);
        }
        if (open_ && page_ == Page::library)
        {
            step_channel(input, feedback);
            step_platform(input, feedback);
        }
        const int at = section_now();
        if (!open_ && systems_.update(context_, input,
                                      at < 0 ? nullptr : &sections_[static_cast<std::size_t>(at)],
                                      dt, feedback))
        {
            generation_ = -1;
            index_[static_cast<std::size_t>(at)] = 0;
            row_[static_cast<std::size_t>(slot_)] = 0;
        }
        const bool arrived = std::exchange(arriving_, false);
        // A place kept by the look before this one; none at the app's start.
        const bool place = arrived && context_.place_kind >= 0;
        if (arrived)
            generation_ = -1;
        int active = std::max(0, at);
        const bool on_title = !open_ && row_entry() && generation_ >= 0;
        const std::string was = context_.place_title;
        const bool on_system = slot_ == system_place();
        looks::blades::set_slots(context_.settings.pc_together);
        if (static_cast<int>(looks::blades::kSlots.size()) != blades_)
        {
            blades_ = static_cast<int>(looks::blades::kSlots.size());
            slot_ = on_system ? system_place() : std::min(slot_, system_place());
            if (on_system)
                play(looks::blades::move_frame(slot_ - 1, slot_), nullptr);
        }
        if (looks::refresh(context_, generation_, sections_, index_, active, arrived))
        {
            if (place && active < static_cast<int>(sections_.size()))
            {
                go_to(active);
                touched_ = true; // the player's place: not the start blade's to take
            }
            else if (!touched_)
                slot_ = looks::blades::start_slot(sections_);
            build_lists();
            // The row goes with its title when games came or went around it.
            note_index(active);
            if (place || (on_title && context_.place_title == was))
                find_row(active);
            if (open_)
                left_row_ = -1;
        }
        // The channel on the page emptied (its last title hidden or moved).
        if (open_ && !shown_section())
            close();
        note_place();
    }
    // The blade a channel is on.
    void go_to(int section)
    {
        const looks::Kind kind = sections_[static_cast<std::size_t>(section)].kind;
        slot_ = system_place();
        for (int i = 0; i < system_place(); ++i)
        {
            if (looks::blades::kSlots[static_cast<std::size_t>(i)] == kind)
                slot_ = i;
        }
    }
    // The row of the title the look before was on; the last row, which opens
    // the page on it, when the blade does not list it.
    void find_row(int section)
    {
        if (section < 0 || section >= static_cast<int>(sections_.size()))
            return;
        if (opens_page(slot_))
            row_[static_cast<std::size_t>(slot_)] = row_count(slot_) - 1;
        const auto &all = sections_[static_cast<std::size_t>(section)].entries;
        const auto &rows = lists_[static_cast<std::size_t>(slot_)].entries;
        const std::size_t at = static_cast<std::size_t>(index_[static_cast<std::size_t>(section)]);
        for (std::size_t i = 0; at < all.size() && i < rows.size(); ++i)
        {
            if (rows[i].title == all[at].title && rows[i].title_at == all[at].title_at)
                row_[static_cast<std::size_t>(slot_)] = static_cast<int>(i);
        }
    }
    void note_index(int section)
    {
        if (section < static_cast<int>(sections_.size()))
            looks::note_place(context_, sections_, index_, section);
    }
    void note_place()
    {
        const int at = section_now();
        if (at < 0)
            return;
        if (!open_)
        {
            // The page opens on the title the blade was on.
            if (const looks::Entry *entry = row_entry())
            {
                const auto &all = sections_[static_cast<std::size_t>(at)].entries;
                for (std::size_t i = 0; i < all.size(); ++i)
                {
                    if (all[i].title_at == entry->title_at && all[i].title == entry->title)
                        index_[static_cast<std::size_t>(at)] = static_cast<int>(i);
                }
            }
        }
        looks::note_place(context_, sections_, index_, at);
    }

    // False only while the sharp copy of a title's cover is on its way.
    bool cover_sharp(const looks::Entry *entry) const
    {
        const std::vector<library::Title> &titles = context_.library.titles;
        if (!entry || entry->title_at < 0 ||
            static_cast<std::size_t>(entry->title_at) >= titles.size())
            return true;
        const library::Title &title = titles[static_cast<std::size_t>(entry->title_at)];
        return title.icon.empty() || title.sharp_texture != 0 || title.sharp_width < 0;
    }

    void want_pictures()
    {
        if (!open_)
        {
            const looks::Section &list = lists_[static_cast<std::size_t>(slot_)];
            const int row = row_[static_cast<std::size_t>(slot_)];
            const int count = static_cast<int>(list.entries.size());
            if (list.pictures)
                looks::want_icons(context_, list, 0, count);
            looks::want_sharp(context_, list, 0, count, row);
            looks::want_square(context_, list, 0, count);
            return;
        }
        const looks::Section *section = shown_section();
        if (!section)
            return;
        const int at = page_row();
        if (at < 0)
            return;
        const bool round = looks::endless::goes_round(context_.settings, *section);
        const int first = looks::blades::first_shown(at, page_size(), round);
        const int end = first + looks::blades::kPageRows + 1;
        looks::want_icons(context_, *section, first - 1, end, round);
        looks::want_square(context_, *section, first - 1, end, round);
        looks::want_sharp(context_, *section, at - 3, at + 4, at, {}, round);
    }

    // ---- moving ----

    bool landed() const
    {
        return start_ < 0 || frame_now() >= end_;
    }
    // The scene fades a blade's content in as it lands, and its page's as it
    // opens.
    float content_alpha() const
    {
        const xui::Scene &scene = xui::dashboard();
        if (landed() || !scene.loaded())
            return 1.0f;
        return scene.shown(looks::blades::content_of(slot_), frame_now());
    }
    bool content_shown() const
    {
        return content_alpha() > 0.5f;
    }

    void rest()
    {
        open_ = false;
        start_ = end_ = heard_ = -1;
    }
    void open(Page page)
    {
        open_ = true;
        page_ = page;
        left_row_ = -1;
        play(looks::blades::open_frame(slot_), nullptr);
    }
    void close()
    {
        open_ = false;
        focus_seconds_ = 0.0;
        left_row_ = -1; // the panel and the row's light are where they were
        play(looks::blades::close_frame(slot_), looks::blades::rest_frame(slot_));
    }
    // Left and Right move between the blades, Up and Down along a blade's
    // list; a press during a move starts the new one at once, as the
    // original's PlayTimeline does.
    void handle(const InputFrame &input, app::Feedback &feedback)
    {
        if (const looks::Section *section = shown_section();
            section && content_shown() &&
            looks::add_game_pressed(context_, input, *section, feedback))
            return;
        if (input.ends != 0 && content_shown())
        {
            jump(input.ends > 0, feedback);
            return;
        }
        if (open_)
        {
            handle_page(input, feedback);
            return;
        }
        if (input.nav == Direction::up || input.nav == Direction::down)
        {
            if (content_shown())
                step_row(input, feedback);
            return;
        }
        if (input.is_pressed(Action::confirm) && content_shown())
        {
            if (const looks::Entry *entry = row_entry())
                launcher_.press(context_, *entry, feedback);
            else if (opens_page(slot_))
            {
                feedback.play(audio::Cue::select);
                open(slot_ == system_place() ? Page::hidden : Page::library);
            }
            else
                feedback.play(audio::Cue::error); // an empty blade
            return;
        }
        if (input.is_pressed(Action::back))
            feedback.play(audio::Cue::back);
        if (input.nav != Direction::left && input.nav != Direction::right)
            return;
        const int step = input.nav == Direction::right ? 1 : -1;
        const int next = slot_ + step;
        if (next < 0 || next >= static_cast<int>(looks::blades::kSlots.size()))
        {
            // Soft refusal at both ends, silent on a held direction.
            if (!input.nav_repeat)
                feedback.play(audio::Cue::error);
            return;
        }
        if (input.nav_repeat)
            return;
        const char *move = looks::blades::move_frame(slot_, next);
        slot_ = next;
        focus_seconds_ = 0.0;
        left_row_ = -1;
        play(move, nullptr);
    }
    // Home and End: the first and the last of the list on screen.
    void jump(bool last, app::Feedback &feedback)
    {
        const int count = open_ ? page_size() : row_count(slot_);
        const int to = last ? count - 1 : 0;
        const int at = open_ ? page_row() : row_[static_cast<std::size_t>(slot_)];
        if (to < 0 || at < 0 || to == at)
            return;
        left_row_ = -1;
        if (open_)
            index_[static_cast<std::size_t>(section_now())] = to;
        else
            row_[static_cast<std::size_t>(slot_)] = to;
        focus_seconds_ = 0.0;
        feedback.play(audio::Cue::focus);
    }
    void step_row(const InputFrame &input, app::Feedback &feedback)
    {
        int &row = row_[static_cast<std::size_t>(slot_)];
        // A few titles are all here; with more, the page of them goes round.
        const bool round =
            !opens_page(slot_) &&
            looks::endless::goes_round(context_.settings, lists_[static_cast<std::size_t>(slot_)]);
        const int next = looks::endless::step(row, input.nav == Direction::down ? 1 : -1,
                                              row_count(slot_), round);
        if (next == row)
        {
            if (!input.nav_repeat)
                feedback.play(audio::Cue::error);
            return;
        }
        left_row_ = row;
        row = next;
        focus_seconds_ = 0.0;
        feedback.play(audio::Cue::focus);
    }
    void handle_page(const InputFrame &input, app::Feedback &feedback)
    {
        if (input.is_pressed(Action::back))
        {
            feedback.play(audio::Cue::back);
            close();
            return;
        }
        const looks::Section *section = shown_section();
        if (!section || !content_shown())
            return;
        if (input.is_pressed(Action::confirm))
        {
            if (const looks::Entry *entry = focused_entry())
                launcher_.press(context_, *entry, feedback);
            else
                feedback.play(audio::Cue::error);
            return;
        }
        if (input.nav == Direction::none)
            return;
        const int at = page_row();
        const int count = page_size();
        const bool round = looks::endless::goes_round(context_.settings, *section);
        const int next =
            looks::endless::step(at, input.nav == Direction::down ? 1 : -1, count, round);
        const bool sideways = input.nav == Direction::left || input.nav == Direction::right;
        if (sideways || at < 0 || next == at)
        {
            if (!input.nav_repeat)
                feedback.play(audio::Cue::error);
            return;
        }
        // The panel slides with the focus, and stays when the list moves.
        const int before = looks::blades::first_shown(at, count, round);
        left_row_ = before == looks::blades::first_shown(next, count, round) ? at - before : -1;
        index_[static_cast<std::size_t>(section_now())] = next;
        focus_seconds_ = 0.0;
        feedback.play(audio::Cue::focus);
    }
    // L2 and R2 on the page: the channel before and after, as on the blades;
    // the page moves to its blade.
    void step_channel(const InputFrame &input, app::Feedback &feedback)
    {
        const bool right = input.is_pressed(Action::jump_next);
        if (!right && !input.is_pressed(Action::jump_prev))
            return;
        const int to = looks::blades::next_channel(sections_, slot_, right);
        if (to < 0 || !content_shown())
        {
            feedback.play(audio::Cue::error);
            return;
        }
        slot_ = to;
        left_row_ = -1;
        focus_seconds_ = 0.0;
        // Open already: the blade's last frame, with no move and no sound of it.
        play(looks::blades::open_frame(slot_), nullptr);
        start_ = end_;
        heard_ = end_ + 1;
        feedback.play_variation(audio::Cue::tab, 4); // the original's tab_Switch
    }
    // L1 and R1 on the page: the system before and after, round and round.
    void step_platform(const InputFrame &input, app::Feedback &feedback)
    {
        const bool next = input.is_pressed(Action::page_next);
        if (!next && !input.is_pressed(Action::page_prev))
            return;
        const looks::Section *section = shown_section();
        if (!looks::switches_systems(section) || !content_shown())
        {
            feedback.play(audio::Cue::error);
            return;
        }
        const int count = static_cast<int>(section->systems.size());
        const int to = (section->system_at + (next ? 1 : count - 1)) % count;
        context_.retro_system = section->systems[static_cast<std::size_t>(to)];
        index_[static_cast<std::size_t>(section_now())] = 0;
        row_[static_cast<std::size_t>(slot_)] = 0;
        generation_ = -1;
        left_row_ = -1;
        focus_seconds_ = 0.0;
        feedback.play_variation(audio::Cue::tab, 4);
    }

    // Plays the named stretch up to its end marker ("2To3" to "2To3End"),
    // or holds rest when the scene has no such stretch.
    void play(const char *named, const char *rest)
    {
        const xui::Scene &scene = xui::dashboard();
        const int start = named ? scene.frame_of(named) : -1;
        const int end = named ? scene.frame_of(std::string(named) + "End") : -1;
        if (start < 0 || end < start)
        {
            start_ = end_ = rest ? scene.frame_of(rest) : -1;
        }
        else
        {
            start_ = start;
            end_ = end;
        }
        move_seconds_ = 0.0;
        heard_ = start_;
    }

    int frame_now() const
    {
        if (start_ < 0)
            return xui::dashboard().frame_of(looks::blades::rest_frame(slot_));
        return looks::blades::scene_frame(start_, end_, move_seconds_,
                                          context_.settings.reduced_motion);
    }

    // The sounds the scene's timelines start between the last frame heard and
    // this one, each once (the four blade gaps switch with their own).
    void play_sounds(app::Feedback &feedback)
    {
        if (start_ < 0)
            return;
        const int now = frame_now();
        if (now < heard_)
            return;
        for (const std::string &file : xui::dashboard().sounds_between(heard_, now + 1))
        {
            looks::blades::SoundCue sound;
            if (looks::blades::cue_for(file, &sound))
                feedback.play_variation(sound.cue, sound.variation);
        }
        heard_ = now + 1;
    }

    // ---- the content ----

    static float px(float units)
    {
        return units * looks::blades::fit(kW, kH).scale;
    }
    static float py(float units)
    {
        return units * looks::blades::fit(kW, kH).scale + looks::blades::fit(kW, kH).top;
    }
    const ui::FontRef &font() const
    {
        return context_.fonts.dashboard;
    }

    // One of the skin's controls at x, y in the scene's units, in a state.
    void control(gfx::DrawList &list, const char *visual, float x, float y, float w, float h,
                 int frame) const
    {
        const looks::blades::Fit fit = looks::blades::fit(kW, kH);
        list.push_transform(1.0f, 0.0f, 0.0f, 0.0f, fit.top);
        painter_.draw_visual(list, visual, x, y, w, h, frame, fit.scale, fit.scale);
        list.pop_transform();
    }
    // The skin's frame for a control that took the focus a moment ago: in
    // over "Focus", then its slow shine, round and round.
    int focus_frame(const char *visual, const char *loop, const char *last) const
    {
        const xui::Scene &scene = xui::dashboard();
        const int from = scene.frame_in(visual, "Focus");
        const int round = scene.frame_in(visual, loop);
        const int end = scene.frame_in(visual, last);
        if (context_.settings.reduced_motion || end <= round)
            return round;
        const int at = from + static_cast<int>(focus_seconds_ * 60.0);
        return at < end ? at : round + (at - round) % (end - round);
    }

    void dark(gfx::DrawList &list, const std::string &value, float x, float y, float size,
              float width, int lines = 1) const
    {
        const float leading = size * 1.2f;
        ui::paragraph(list, font(), value, x + 1.5f, y + 1.5f, size, width, leading, kEmboss,
                      lines);
        ui::paragraph(list, font(), value, x, y, size, width, leading, kInk, lines);
    }
    // The focused title's name: one line, sliding when it is too long.
    void named(gfx::DrawList &list, const std::string &name, float x, float y, float width) const
    {
        names_.draw(list, font(), name, x + 1.5f, y + 1.5f, kText, width, kEmboss);
        names_.draw(list, font(), name, x, y, kText, width, kInk);
    }
    void light(gfx::DrawList &list, const std::string &value, float x, float y, float size,
               gfx::Align align = gfx::Align::left) const
    {
        ui::text(list, font(), value, x + 2.0f, y + 2.0f, size, Color::rgb(0x000000, 0.55f), align);
        ui::text(list, font(), value, x, y, size, kWhite, align);
    }

    static const char *pictogram(looks::Role role)
    {
        switch (role)
        {
        case looks::Role::metadata:
            return "blades/icon-disc";
        case looks::Role::dashboard:
            return "blades/icon-appearance";
        case looks::Role::sound:
            return "blades/icon-sound";
        case looks::Role::system:
            return "blades/icon-system";
        case looks::Role::xenia:
            return "blades/icon-xenia";
        default:
            return "blades/icon-games";
        }
    }
    static void picture(gfx::DrawList &list, const char *name, const gfx::Rect &at)
    {
        const looks::Picture p = looks::picture(name);
        if (p.texture == 0)
            return;
        // Xenia's mark is a low diamond with empty corners: drawn larger, it
        // weighs as much as the others.
        const float more = std::string_view(name) == "blades/icon-xenia" ? 0.25f : 0.0f;
        list.image(p.texture,
                   {at.x - at.w * more / 2.0f, at.y - at.h * more / 2.0f, at.w * (1.0f + more),
                    at.h * (1.0f + more)},
                   gfx::kFullUv, kWhite);
    }
    // A title's square picture, whole over its own blur, or a tile's icon.
    void small_picture(gfx::DrawList &list, const looks::Entry &entry, bool pictures,
                       const gfx::Rect &at) const
    {
        if (!pictures || entry.action != looks::EntryAction::none)
        {
            picture(list, pictogram(entry.role), at);
            return;
        }
        looks::draw_framed(list, looks::square_art_of(context_, entry), at);
    }

    // What heads a channel, and what its last row says.
    static const char *all_of(looks::Kind kind)
    {
        switch (kind)
        {
        case looks::Kind::favourites:
            return i18n::marked("All favorites");
        case looks::Kind::apps:
            return i18n::marked("All apps");
        case looks::Kind::settings:
            return i18n::marked("Hidden titles");
        default:
            return i18n::marked("All games");
        }
    }
    std::string heading() const
    {
        static constexpr const char *kNames[5] = {i18n::marked("Favorites"), i18n::marked("Games"),
                                                  i18n::marked("Emulators"), i18n::marked("Apps"),
                                                  i18n::marked("System")};
        const looks::Section &list = lists_[static_cast<std::size_t>(slot_)];
        // Emulators shows one system at a time, by name.
        if (list.kind == looks::Kind::retro && !list.label.empty())
            return list.label;
        const int which = looks::blades::original_place(slot_);
        if (which == 1 && !context_.settings.pc_together)
            return "Xbox 360";
        if (which == 2)
            return "PC";
        return i18n::tr(kNames[which]);
    }
    int page_size() const
    {
        const int at = slot_ == system_place()
                           ? section_of(looks::Kind::hidden)
                           : section_of(looks::blades::kSlots[static_cast<std::size_t>(slot_)]);
        return at < 0 ? 0
                      : static_cast<int>(std::count_if(
                            sections_[static_cast<std::size_t>(at)].entries.begin(),
                            sections_[static_cast<std::size_t>(at)].entries.end(),
                            [](const looks::Entry &one)
                            { return one.action == looks::EntryAction::none; }));
    }

    void draw_blade(gfx::DrawList &list) const
    {
        const looks::blades::Corner c = looks::blades::corner_of(slot_);
        const looks::Section &rows = lists_[static_cast<std::size_t>(slot_)];
        const looks::Entry *entry = row_entry();
        const int count = row_count(slot_);
        light(list, heading(), px(c.header_x), py(96.0f + 23.5f) + kHeading * 0.35f, kHeading);
        if (count == 0)
        {
            draw_empty(list, c);
            draw_legends(list, c.legend_x, c.legend_x + 289.0f, false, false, false, false);
            return;
        }
        // System has no card, as the original's: its list starts at the top.
        const bool card = slot_ != system_place();
        if (card)
            draw_card(list, c, rows, entry);
        const float top = c.y + (card ? 130.0f : 2.0f);
        const int focus = row_[static_cast<std::size_t>(slot_)];
        // The focused row last: its shadow falls on its neighbours.
        for (int i = 0; i < count; ++i)
        {
            if (i != focus)
                draw_row(list, rows, i, c.x + 8.0f, top + 45.0f * static_cast<float>(i), false);
        }
        draw_row(list, rows, focus, c.x + 8.0f, top + 45.0f * static_cast<float>(focus), true);
        draw_panel(list, c.x + looks::blades::kPanelX, top, focus, card);
        draw_pane(list, c, rows, entry);
        if (card)
            draw_tray(list, c, entry != nullptr && entry->action == looks::EntryAction::none);
        draw_legends(list, c.legend_x, c.legend_x + 289.0f,
                     entry && entry->action == looks::EntryAction::none && rows.pictures,
                     looks::switches_systems(&rows), false, true,
                     looks::adds_games(context_, rows));
    }

    void draw_empty(gfx::DrawList &list, const looks::blades::Corner &c) const
    {
        static constexpr const char *kHead[5] = {
            i18n::marked("No favorites yet"), i18n::marked("No games yet"),
            i18n::marked("No emulator games yet"), i18n::marked("No apps yet"), ""};
        static constexpr const char *kBody[5] = {
            "", i18n::marked("The games on this console show here."),
            i18n::marked("Games for the emulators on this console show here."),
            i18n::marked("Homebrew and media apps show here."), ""};
        std::string body = i18n::tr(kBody[looks::blades::original_place(slot_)]);
        if (slot_ == 0)
            body = i18n::trf("Press {0} on a title, in any blade, to keep it here.",
                             {i18n::tr(looks::button_name(context_.settings, looks::Pad::square))});
        dark(list, i18n::tr(kHead[looks::blades::original_place(slot_)]), px(c.x + 12.0f),
             py(c.y + 34.0f), kText, px(640.0f));
        dark(list, body, px(c.x + 12.0f), py(c.y + 68.0f), kText, px(600.0f), 3);
    }

    // The gamer card's place: the focused title's ID on the gold band, its
    // square picture, its name and what is known about it.
    void draw_card(gfx::DrawList &list, const looks::blades::Corner &c, const looks::Section &rows,
                   const looks::Entry *entry) const
    {
        const float x = c.x;
        const float y = c.y - 6.0f;
        list.gradient_rect({px(x + 2.0f), py(y + 33.0f), px(341.0f), px(90.0f)}, px(5.0f),
                           Color::rgb(0xffffff, 0.12f), Color::rgb(0xffffff, 0.62f));
        list.gradient_rect({px(x + 2.0f), py(y + 2.0f), px(341.0f), px(31.0f)}, px(5.0f),
                           Color::rgb(0xd6c87c, 0.92f), Color::rgb(0xb9a24a, 0.92f));
        control(list, "btn_Gamercard", x, y, 345.0f, 125.0f,
                xui::dashboard().frame_in("btn_Gamercard", "Normal"));
        const std::string band = entry ? entry->title : i18n::tr(all_of(rows.kind));
        dark(list, band, px(x + 12.0f), py(y + 17.5f) + kText * 0.35f, kText, px(320.0f));
        const gfx::Rect frame{px(x + 12.0f), py(y + 43.0f), px(70.0f), px(70.0f)};
        list.rounded_rect(frame, 0.0f, Color::rgb(0xffffff, 0.85f));
        const gfx::Rect inside{frame.x + px(3.0f), frame.y + px(3.0f), px(64.0f), px(64.0f)};
        const float text_x = frame.x + px(80.0f);
        const float text_w = px(x + 336.0f) - text_x;
        if (!entry)
        {
            list.rounded_rect(inside, 0.0f, Color::rgb(0x000000, 0.35f));
            picture(list, "blades/icon-games", inside);
            dark(list, i18n::trf("{0} titles", {std::to_string(page_size())}), text_x,
                 py(y + 70.0f), kText, text_w);
            return;
        }
        small_picture(list, *entry, rows.pictures, inside);
        const std::size_t at = static_cast<std::size_t>(entry->title_at);
        if (entry->title_at < 0 || at >= context_.library.titles.size())
        {
            ui::paragraph(list, font(), entry->facts, text_x, py(y + 82.0f), kFacts, text_w, kFacts,
                          Color::rgb(0x202020, 0.9f), 2);
            return;
        }
        // When it was played, and its size; sorted by install date or by
        // time played, that stands in the size's place.
        const library::Title &title = context_.library.titles[at];
        const auto now = static_cast<std::int64_t>(std::time(nullptr));
        const looks::blades::BoxFacts facts = looks::blades::box_facts(rows, *entry, title, now);
        const looks::Order order = looks::order_of(context_.settings.title_order);
        std::string second;
        if (order == looks::Order::installed || order == looks::Order::most)
            second = looks::order_reason(order, title, now);
        if (second.empty() || second == facts.played)
            second = facts.size;
        dark(list, facts.played, text_x, py(y + (second.empty() ? 86.0f : 70.0f)), kText, text_w);
        dark(list, second, text_x, py(y + 101.0f), kText, text_w);
    }

    // The skin's row: lit in focus, its light going out in the one just left.
    void draw_row_button(gfx::DrawList &list, float x, float y, float w, bool focused,
                         bool left) const
    {
        const char *visual = "btn_1line_icon";
        int frame = xui::dashboard().frame_in(visual, "Normal");
        if (focused)
            frame = focus_frame(visual, "loop", "EndFocus");
        else if (left && !context_.settings.reduced_motion)
            frame = std::min(frame, static_cast<int>(focus_seconds_ * 60.0)); // KillFocus
        control(list, visual, x, y, w, 47.0f, frame);
    }

    void draw_row(gfx::DrawList &list, const looks::Section &rows, int i, float x, float y,
                  bool focused) const
    {
        draw_row_button(list, x, y, slot_ == system_place() ? 342.0f : 330.0f, focused,
                        i == left_row_);
        looks::pointer::go({px(x), py(y), px(330.0f), px(45.0f)}, 0,
                           i - row_[static_cast<std::size_t>(slot_)]);
        const std::size_t at = static_cast<std::size_t>(i);
        const bool listed = at < rows.entries.size();
        const std::string title = listed ? rows.entries[at].title : i18n::tr(all_of(rows.kind));
        const gfx::Rect icon{px(x + 8.0f), py(y + 8.5f), px(31.0f), px(31.0f)};
        const float baseline = py(y + 24.0f) + kText * 0.35f;
        if (listed)
            small_picture(list, rows.entries[at], rows.pictures, icon);
        else
            picture(list, slot_ == system_place() ? "blades/icon-locked" : "blades/icon-folder",
                    icon);
        float room = px(268.0f);
        const float tag = update_tag(list, listed ? rows.entries[at].title_at : -1,
                                     px(x + 322.0f), baseline);
        if (tag > 0.0f)
            room -= tag + 8.0f;
        if (focused && listed)
            named(list, title, px(x + 52.0f), baseline, room);
        else
            dark(list, title, px(x + (focused ? 52.0f : 54.0f)), baseline, kText,
                 listed ? room : px(220.0f));
        if (!listed)
            ui::text(list, font(), std::to_string(page_size()), px(x + 320.0f), baseline, kText,
                     kInk, gfx::Align::right);
    }

    // A list's pictures are too small to carry the band: a tag ending at
    // `right` says which titles have an update to install. Its width, or 0.
    float update_tag(gfx::DrawList &list, int title_at, float right, float baseline) const
    {
        if (title_at < 0 || static_cast<std::size_t>(title_at) >= context_.library.titles.size() ||
            !context_.library.titles[static_cast<std::size_t>(title_at)].update_pending)
            return 0.0f;
        const std::string tag = i18n::tr("UPDATE");
        const float size = kText * 0.66f;
        const float wide = font().measure(tag, size) + 16.0f;
        list.rounded_rect({right - wide, baseline - size - 4.0f, wide, size + 12.0f}, 4.0f,
                          Color::rgb(0xf28c00));
        ui::text(list, font(), tag, right - wide / 2.0f, baseline, size, kWhite,
                 gfx::Align::center);
        return wide;
    }

    // The skin's panel the rows lie in: its lit edge down their right side
    // bends in to meet the focused one, whose shadow falls on the next. It
    // slides there with the focus, as the original's scene does.
    void draw_panel(gfx::DrawList &list, float x, float y, int focus, bool card) const
    {
        const xui::Scene &scene = xui::dashboard();
        const char *visual = looks::blades::panel_of(card);
        const std::string named = looks::blades::panel_frame(left_row_, focus, card);
        int frame = scene.frame_in(visual, named);
        const int end = scene.frame_in(visual, named + "End");
        if (end >= 0)
            frame = context_.settings.reduced_motion
                        ? end
                        : std::min(end, frame + static_cast<int>(focus_seconds_ * 60.0));
        control(list, visual, x, y, 345.0f, 240.0f, frame);
    }

    // The right-hand side: a title's cover, large; for a tile or a page's
    // row, what it is, as the original's description pane.
    void draw_pane(gfx::DrawList &list, const looks::blades::Corner &c, const looks::Section &rows,
                   const looks::Entry *entry) const
    {
        const float x = c.x + 364.0f;
        const gfx::Rect pane{px(x), py(c.y - 4.0f), px(330.0f), px(376.0f)};
        if (entry && entry->action == looks::EntryAction::none && rows.pictures)
        {
            const looks::Art art = looks::art_of(context_, *entry);
            const gfx::Rect at = looks::fit(pane, art.aspect);
            looks::pointer::go(at, 0, 0);
            list.push_opacity(cover_.shown());
            list.shadow({at.x, at.y + 4.0f, at.w, at.h}, 0.0f, 12.0f, Color::rgb(0x000000, 0.45f));
            if (art.texture != 0)
                list.image(art.texture, at, art.uv, kWhite);
            else
                list.rounded_rect(at, 0.0f, Color::rgb(0x000000, 0.2f));
            looks::draw_update_band(list, context_, *entry, at);
            list.pop_opacity();
            return;
        }
        std::string head = entry ? entry->title : i18n::tr(all_of(rows.kind));
        std::string body;
        if (entry)
            body = entry->detail;
        else if (slot_ == system_place())
            body =
                i18n::tr("Titles you hid from the other blades. Open one's More to show it again.");
        else
            body = i18n::trf(
                rows.kind == looks::Kind::apps
                    ? i18n::marked("You have {0} apps here. Select this option to see them all.")
                    : i18n::marked("You have {0} titles here. Select this option to see them all."),
                {std::to_string(page_size())});
        const char *icon =
            entry ? pictogram(entry->role)
                  : (slot_ == system_place() ? "blades/icon-locked" : "blades/icon-folder");
        picture(list, icon, {px(x + 133.0f), py(c.y + 16.0f), px(64.0f), px(64.0f)});
        dark(list, head, px(x + 4.0f), py(c.y + 148.0f), kText, px(326.0f));
        dark(list, body, px(x + 4.0f), py(c.y + 182.0f), kText, px(326.0f), 6);
    }

    // The disc tray's pill says what the main button does.
    void draw_tray(gfx::DrawList &list, const looks::blades::Corner &c, bool title) const
    {
        const float x = c.x + 2.0f;
        const float y = c.y + 385.0f;
        control(list, "btn_tray", x, y, 694.0f, 47.0f,
                xui::dashboard().frame_in("btn_tray", "Normal"));
        const float baseline = py(y + 24.4f) + kText * 0.35f;
        dark(list, i18n::tr(title ? i18n::marked("Start") : i18n::marked("Open")), px(x + 76.0f),
             baseline, kText, px(486.0f));
        const float side = px(26.0f);
        button(list, looks::Pad::confirm, px(x + 28.7f), py(y + 24.4f), side, true);
        looks::pointer::go({px(x), py(y), px(694.0f), px(47.0f)}, 0, 0);
    }

    // A face button centred at x, y.
    void button(gfx::DrawList &list, looks::Pad pad, float x, float y, float side, bool lit) const
    {
        const gfx::Rect at{x - side / 2.0f, y - side / 2.0f, side, side};
        // A and B have their words at their left, X and Y at their right.
        if (lit)
        {
            const bool before = pad == looks::Pad::confirm || pad == looks::Pad::back;
            looks::pointer::press({before ? at.x - 2.0f * side : at.x, at.y, 3.0f * side, side},
                                  pad);
        }
        // button-*.png: the button fills 83 % of the picture (86 % unlit).
        if (looks::draw_face(list, context_.fonts, context_.settings, pad, at, lit,
                             lit ? 0.83f : 0.86f))
            return;
        const char *name =
            pad == looks::Pad::confirm  ? (lit ? "blades/button-a" : "blades/button-a-off")
            : pad == looks::Pad::back   ? (lit ? "blades/button-b" : "blades/button-b-off")
            : pad == looks::Pad::square ? (lit ? "blades/button-x" : "blades/button-x-off")
                                        : (lit ? "blades/button-y" : "blades/button-y-off");
        picture(list, name, at);
    }

    // The button legends where the scene has them: X and Y at the left, A
    // and B at the right, and between them what this app adds.
    void draw_legends(gfx::DrawList &list, float left, float right, bool title, bool systems,
                      bool back, bool select = true, bool add = false) const
    {
        const float upper = 626.0f;
        const float lower = 654.0f;
        const float side = px(26.0f);
        const float size = kHint;
        const auto middle = [size](float y) { return py(y) + size * 0.35f; };
        button(list, looks::Pad::triangle, px(left + 37.0f), py(upper), side, true);
        light(list, i18n::tr("Search"), px(left + 57.0f), middle(upper), size);
        button(list, looks::Pad::square, px(left + 18.0f), py(lower), side, title);
        if (title)
            light(list, i18n::tr("Favorite"), px(left + 38.0f), middle(lower), size);
        button(list, looks::Pad::back, px(right + 384.0f), py(upper), side, back);
        button(list, looks::Pad::confirm, px(right + 402.0f), py(lower), side, select);
        if (back)
            light(list, i18n::tr("Back"), px(right + 366.0f), middle(upper), size,
                  gfx::Align::right);
        if (select)
            light(list, i18n::tr("Select"), px(right + 384.0f), middle(lower), size,
                  gfx::Align::right);
        // Each line in the middle, between the buttons at its two sides.
        const float centre = px((left + right + 420.0f) / 2.0f);
        constexpr float kNear = 12.0f; // a key and its name
        constexpr float kApart = 52.0f;
        const std::string sort = looks::order_legend(context_.settings);
        const float more_w = looks::key_width(context_, looks::Pad::options, side) + kNear +
                             font().measure(i18n::tr("More"), size);
        const float sort_w =
            looks::key_width(context_, looks::Pad::r3, side) + kNear + font().measure(sort, size);
        const bool sorted = sorts();
        float x = centre - ((title ? more_w : 0.0f) + (sorted ? sort_w : 0.0f) +
                            (title && sorted ? kApart : 0.0f)) /
                               2.0f;
        if (title)
        {
            const float w =
                looks::draw_key(list, context_, looks::Pad::options, x, py(upper), side);
            light(list, i18n::tr("More"), x + w + kNear, middle(upper), size);
            looks::pointer::widen(x + more_w);
            x += more_w + kApart;
        }
        if (sorted)
        {
            const float w = looks::draw_key(list, context_, looks::Pad::r3, x, py(upper), side);
            light(list, sort, x + w + kNear, middle(upper), size);
            looks::pointer::widen(x + sort_w);
        }
        // Under them, what the triggers change (on the page; on the blade
        // they move as Left and Right do) and what the bumpers do.
        const bool channels = open_ && page_ == Page::library &&
                              (looks::blades::next_channel(sections_, slot_, false) >= 0 ||
                               looks::blades::next_channel(sections_, slot_, true) >= 0);
        const auto pair =
            [&](looks::Pad first, looks::Pad second, const std::string &name, bool draw)
        {
            const float keys = looks::pair_width(context_, first, second, side) + kNear;
            if (draw && first == looks::Pad::jump_prev)
                looks::draw_triggers(list, context_, x, py(lower), side);
            else if (draw)
                looks::draw_bumpers(list, context_, x, py(lower), side);
            if (draw)
                light(list, name, x + keys, middle(lower), size);
            return keys + font().measure(name, size);
        };
        const auto channel = [&](bool draw)
        {
            return pair(looks::Pad::jump_prev, looks::Pad::jump_next, i18n::tr("Change Category"),
                        draw);
        };
        const auto system = [&](bool draw)
        {
            return pair(looks::Pad::page_prev, looks::Pad::page_next, i18n::tr("Change System"),
                        draw);
        };
        const auto adding = [&](bool draw)
        {
            const std::string name = i18n::tr("Add game");
            const float keys = looks::key_width(context_, looks::Pad::l3, side) + kNear;
            if (draw)
            {
                looks::draw_key(list, context_, looks::Pad::l3, x, py(lower), side);
                light(list, name, x + keys, middle(lower), size);
                looks::pointer::widen(x + keys + font().measure(name, size));
            }
            return keys + font().measure(name, size);
        };
        const float wide = (channels ? channel(false) : 0.0f) + (systems ? system(false) : 0.0f) +
                           (add ? adding(false) : 0.0f);
        const int shown = (channels ? 1 : 0) + (systems ? 1 : 0) + (add ? 1 : 0);
        x = centre - (wide + kApart * static_cast<float>(std::max(0, shown - 1))) / 2.0f;
        if (channels)
            x += channel(true) + kApart;
        if (systems)
            x += system(true) + kApart;
        if (add)
            adding(true);
    }

    // ---- More ----

    static constexpr float kBladeWide = looks::more_blade::kRight - looks::more_blade::kLeft;

    // A grey blade from a side, over the dashboard gone dark: its heading,
    // its buttons, and what content draws from its left on.
    template <typename Content>
    void draw_blade(gfx::DrawList &list, looks::more_blade::Side side, float shown,
                    const std::string &heading, bool favourite, Content content,
                    bool select = true) const
    {
        namespace blade = looks::more_blade;
        looks::pointer::cover();
        if (more_shape_.edges.empty())
            more_shape_ = blade::shape(xui::dashboard());
        const bool still = context_.settings.reduced_motion;
        const float in = still ? 1.0f : 1.0f - std::pow(1.0f - shown, 3.0f);
        const float away = blade::kTravel * (1.0f - in);
        const bool from_left = side == blade::Side::left;
        const float left = from_left ? blade::kLeft : kW - blade::kRight;
        const float right = left + kBladeWide;
        list.rounded_rect({0.0f, 0.0f, kW, kH}, 0.0f, Color::rgb(0x000000, 0.62f * shown));
        if (still)
            list.push_opacity(shown);
        list.push_transform(1.0f, 0.0f, 0.0f, from_left ? -away : away, 0.0f);
        blade::draw(list, painter_, more_shape_, side);
        light(list, heading, left, 121.0f, 44.0f);
        content(left);
        // The buttons, where the Guide had them.
        constexpr float kSide = 40.0f;
        const float upper = 898.0f;
        const float lower = 940.0f;
        const auto middle = [](float y) { return y + kHint * 0.35f; };
        if (favourite)
        {
            button(list, looks::Pad::square, left + 8.0f, lower, kSide, true);
            light(list, i18n::tr("Favorite"), left + 36.0f, middle(lower), kHint);
        }
        button(list, looks::Pad::back, right - 38.0f, upper, kSide, true);
        light(list, i18n::tr("Back"), right - 66.0f, middle(upper), kHint, gfx::Align::right);
        if (select)
        {
            button(list, looks::Pad::confirm, right - 18.0f, lower, kSide, true);
            light(list, i18n::tr("Select"), right - 46.0f, middle(lower), kHint, gfx::Align::right);
        }
        list.pop_transform();
        if (still)
            list.pop_opacity();
    }
    // The title's card, as the Guide showed a gamer's.
    static void draw_blade_card(gfx::DrawList &list, const gfx::Rect &card)
    {
        list.rounded_rect({card.x, card.y + 1.5f, card.w, card.h}, 10.0f,
                          Color::rgb(0xffffff, 0.6f));
        list.bordered_rect(card, 10.0f, Color::rgb(0xd9dad9), 2.0f, Color::rgb(0x6f726f));
        list.gradient_rect({card.x + 3.0f, card.y + 3.0f, card.w - 6.0f, card.h * 0.46f}, 8.0f,
                           Color::rgb(0xffffff, 0.75f), Color::rgb(0xffffff, 0.1f));
    }
    // A line that fades at its ends, and a row lit between two green ones.
    static void blade_line(gfx::DrawList &list, const gfx::Rect &row, float y, Color ink)
    {
        Color gone = ink;
        gone.a = 0.0f;
        list.gradient_rect_h({row.x, y, row.w / 2.0f, 2.0f}, 0.0f, gone, ink);
        list.gradient_rect_h({row.x + row.w / 2.0f, y, row.w / 2.0f, 2.0f}, 0.0f, ink, gone);
    }
    void draw_blade_row(gfx::DrawList &list, const gfx::Rect &row, const std::string &label,
                        const std::string &hint, bool on, bool parted, bool sideways = false,
                        float indent = 0.0f) const
    {
        const float size = std::min(30.0f, row.h * 0.62f);
        if (on)
        {
            list.gradient_rect({row.x, row.y + 1.0f, row.w, row.h - 1.0f}, 6.0f,
                               Color::rgb(0xffffff, 0.95f), Color::rgb(0xffffff, 0.45f));
            blade_line(list, row, row.y, Color::rgb(0x5fae1b));
            blade_line(list, row, row.y + row.h - 1.0f, Color::rgb(0x5fae1b));
        }
        else if (parted)
            blade_line(list, row, row.y + row.h - 1.0f, Color::rgb(0x000000, 0.28f));
        const float baseline = row.y + row.h / 2.0f + size * 0.35f;
        const float hint_size = size * 0.8f;
        // What Left and Right change stands between two arrows.
        const float arrow = sideways ? 22.0f : 0.0f;
        const float value_w = font().measure(hint, hint_size);
        const float hint_w = hint.empty() ? 0.0f : value_w + 16.0f + 2.0f * arrow;
        dark(list, label, row.x + 14.0f + indent, baseline, size, row.w - 28.0f - hint_w - indent);
        if (!hint.empty())
            ui::text(list, font(), hint, row.x + row.w - 14.0f - arrow, baseline, hint_size,
                     Color::rgb(0x4a4d4a), gfx::Align::right);
        if (sideways)
        {
            const float right = row.x + row.w - 14.0f;
            blade_arrow(list, right, row.y + row.h / 2.0f, -11.0f);
            blade_arrow(list, right - 2.0f * arrow - value_w, row.y + row.h / 2.0f, 11.0f);
        }
    }
    // An arrow pointing at x: `back` is where its other side is, along x.
    static void blade_arrow(gfx::DrawList &list, float x, float y, float back)
    {
        const float xy[6] = {x, y, x + back, y - 9.0f, x + back, y + 9.0f};
        const std::uint32_t indices[3] = {0, 1, 2};
        gfx::Gradient green;
        green.stops = 1;
        green.color[0] = Color::rgb(0x5fae1b);
        list.gradient_mesh(xy, indices, 3, 3, green, gfx::Blend::normal);
    }

    void draw_more(gfx::DrawList &list, const looks::MorePanel &all) const
    {
        const looks::MorePanel panel = looks::tab_page(all);
        namespace blade = looks::more_blade;
        const auto content = [&](float left)
        {
            const gfx::Rect card = {left, 158.0f, kBladeWide, 104.0f};
            draw_blade_card(list, card);
            small_picture(list, *panel.entry, true, {card.x + 10.0f, card.y + 10.0f, 84.0f, 84.0f});
            const bool facts = !panel.entry->facts.empty();
            dark(list, panel.name, card.x + 110.0f, card.y + (facts ? 44.0f : 62.0f), 32.0f,
                 kBladeWide - 124.0f);
            if (facts)
                dark(list, panel.entry->facts, card.x + 110.0f, card.y + 80.0f, 24.0f,
                     kBladeWide - 124.0f);
            float top = card.y + card.h + 16.0f;
            const int tabs = static_cast<int>(panel.tabs.size());
            for (int i = 0; i < tabs; ++i)
            {
                const float wide = kBladeWide / static_cast<float>(tabs);
                const gfx::Rect at = {left + wide * static_cast<float>(i), top, wide - 4.0f,
                                      46.0f};
                looks::pointer::path(at, {looks::pointer::button(
                                             i < panel.tab ? Action::jump_prev : Action::jump_next,
                                             std::abs(i - panel.tab))});
                draw_blade_row(list, at, panel.tabs[static_cast<std::size_t>(i)], "",
                               i == panel.tab, false);
            }
            if (tabs > 0)
                top += 58.0f;
            const int count = static_cast<int>(panel.rows.size());
            const float tall = std::min(54.0f, (blade::kFooterTop - 10.0f - top) /
                                                   static_cast<float>(std::max(1, count)));
            for (int i = 0; i < count; ++i)
            {
                const looks::MorePanel::Row &row = panel.rows[static_cast<std::size_t>(i)];
                looks::pointer::go({left, top + tall * static_cast<float>(i), kBladeWide, tall}, 0,
                                   i - panel.choice, true);
                draw_blade_row(list, {left, top + tall * static_cast<float>(i), kBladeWide, tall},
                               row.label, row.hint, i == panel.choice,
                               i + 1 < count && i + 1 != panel.choice);
            }
        };
        draw_blade(list, blade::Side::left, panel.shown, panel.heading, panel.favourite, content);
    }

    // The title's details, on the blade from the right: its cover and name,
    // what can be done, and every fact at once.
    // "About this game": the blade, wide enough to read on.
    int draw_about(gfx::DrawList &list, const looks::AboutPage &page) const
    {
        namespace blade = looks::more_blade;
        looks::pointer::cover();
        constexpr float kWider = 1000.0f;
        if (about_shape_.edges.empty())
            about_shape_ = blade::shape(xui::dashboard(), kWider);
        const bool still = context_.settings.reduced_motion;
        const float in = still ? 1.0f : 1.0f - std::pow(1.0f - page.shown, 3.0f);
        list.rounded_rect({0.0f, 0.0f, kW, kH}, 0.0f, Color::rgb(0x000000, 0.62f * page.shown));
        list.push_opacity(still ? page.shown : 1.0f);
        list.push_transform(1.0f, 0.0f, 0.0f, -(blade::kTravel + kWider) * (1.0f - in), 0.0f);
        blade::draw(list, painter_, about_shape_, blade::Side::left);
        const float right = blade::kRight + kWider;
        light(list, page.name, blade::kLeft, 121.0f, 44.0f);
        const int last = looks::draw_about_body(
            list, font(), page,
            {blade::kLeft + 14.0f, 162.0f, right - blade::kLeft - 28.0f, blade::kFooterTop - 176.0f},
            {Color::rgb(0x1c1e1c), Color::rgb(0x4a4d4a), Color::rgb(0x3f7a00)});
        button(list, looks::Pad::back, right - 38.0f, 898.0f, 40.0f, true);
        light(list, i18n::tr("Back"), right - 66.0f, 898.0f + kHint * 0.35f, kHint,
              gfx::Align::right);
        list.pop_transform();
        list.pop_opacity();
        return last;
    }
    void draw_details(gfx::DrawList &list, const orion::TitleDetails &details, float shown) const
    {
        namespace blade = looks::more_blade;
        const auto content = [&](float left)
        {
            constexpr float kPicture = 168.0f;
            const orion::TitleFacts &facts = details.facts();
            const gfx::Rect card = {left, 152.0f, kBladeWide, kPicture + 20.0f};
            draw_blade_card(list, card);
            float beside = card.x + 16.0f;
            if (facts.texture != 0)
            {
                const float aspect = std::clamp(facts.aspect, 0.4f, 1.6f);
                list.image(facts.texture,
                           {card.x + 10.0f, card.y + 10.0f, kPicture * aspect, kPicture},
                           gfx::kFullUv, kWhite);
                beside = card.x + 26.0f + kPicture * aspect;
            }
            const float room = card.x + card.w - 14.0f - beside;
            const bool two = font().measure(facts.name, 32.0f) > room;
            const float first = card.y + (two ? 70.0f : 88.0f);
            dark(list, facts.name, beside, first, 32.0f, room, 2);
            dark(list, facts.plays_with, beside, first + (two ? 80.0f : 40.0f), 24.0f, room);

            float y = card.y + card.h + 12.0f;
            int lines = 0; // the facts', to share the room left
            for (const orion::DetailRow &item : details.rows())
                lines += item.header || item.focusable ? 0 : 1;
            constexpr float kAction = 46.0f;
            constexpr float kPart = 12.0f; // between the sections
            const float tall =
                std::min(38.0f, (blade::kFooterTop - 10.0f - y - 2.0f * kAction - 3.0f * kPart) /
                                    static_cast<float>(lines + 1));
            const float size = tall * 0.66f;
            for (int i = 0; i < static_cast<int>(details.rows().size()); ++i)
            {
                const orion::DetailRow &item = details.rows()[static_cast<std::size_t>(i)];
                if (item.header)
                {
                    blade_line(list, {left, y, kBladeWide, kPart}, y + kPart / 2.0f,
                               Color::rgb(0x000000, 0.4f));
                    y += kPart;
                    continue;
                }
                if (item.focusable)
                {
                    looks::pointer::go({left, y, kBladeWide, kAction}, 0,
                                       looks::steps_to(details, i), true);
                    draw_blade_row(list, {left, y, kBladeWide, kAction}, item.label, "",
                                   i == details.focus(), false);
                    y += kAction;
                    continue;
                }
                const float baseline = y + tall / 2.0f + size * 0.35f;
                ui::text(list, font(), item.label, left + 14.0f, baseline, size,
                         Color::rgb(0x4a4d4a));
                // A long one (a path) goes on a second line, from a slash.
                const float value_room = kBladeWide - 28.0f - 150.0f;
                const float end = left + kBladeWide - 14.0f;
                const auto value = [&](const std::string &text, float at)
                {
                    const float w = std::min(value_room, font().measure(text, size));
                    dark(list, text, end - w - 1.0f, at, size, w + 2.0f);
                };
                const std::size_t cut = path_cut(item.value, size, value_room);
                value(item.value.substr(0, cut), baseline);
                y += tall;
                if (cut < item.value.size())
                {
                    value(item.value.substr(cut), baseline + tall);
                    y += tall;
                }
            }
        };
        draw_blade(list, blade::Side::right, shown, i18n::tr("Details"), false, content);
    }
    // Settings' pages, on the blade More is on: what the page is, its rows
    // and, under them, what the focused one does.
    void draw_settings(gfx::DrawList &list, const looks::SettingsPanel &panel) const
    {
        namespace blade = looks::more_blade;
        const auto content = [&](float left)
        {
            const gfx::Rect card = {left, 158.0f, kBladeWide, 104.0f};
            draw_blade_card(list, card);
            picture(list, pictogram(panel.page), {card.x + 10.0f, card.y + 10.0f, 84.0f, 84.0f});
            const looks::Entry *tile = row_entry();
            const std::string &under =
                panel.above.empty() && tile != nullptr ? tile->detail : panel.above;
            const float first = card.y + (under.empty() ? 62.0f : 44.0f);
            dark(list, panel.name, card.x + 110.0f, first, 32.0f, kBladeWide - 124.0f);
            dark(list, under, card.x + 110.0f, card.y + 80.0f, 24.0f, kBladeWide - 124.0f);

            constexpr float kRow = 54.0f;
            constexpr float kHelp = 76.0f; // two lines, over the blade's lower bar
            constexpr int kMost = 8;
            const float top = card.y + card.h + 16.0f;
            const int count = static_cast<int>(panel.rows.size());
            const int start = std::clamp(panel.focus - kMost / 2, 0, std::max(0, count - kMost));
            const int end = std::min(count, start + kMost);
            for (int i = start; i < end; ++i)
            {
                const looks::SettingsPanel::Row &row = panel.rows[static_cast<std::size_t>(i)];
                const gfx::Rect at = {left, top + kRow * static_cast<float>(i - start), kBladeWide,
                                      kRow};
                const bool on = i == panel.focus;
                if (!row.fixed)
                    looks::pointer::go(at, 0, looks::steps_to(panel, i), true);
                if (row.dim)
                    list.push_opacity(0.5f);
                draw_blade_row(list, at, row.label, row.value, on,
                               i + 1 < end && i + 1 != panel.focus, on && row.sideways,
                               row.pictured ? at.h - 8.0f + 12.0f : 0.0f);
                if (row.pictured)
                    looks::draw_row_picture(list, row, at.x + 14.0f, at.y + 4.0f, at.h - 8.0f);
                if (row.dim)
                    list.pop_opacity();
            }
            const float help = blade::kFooterTop - kHelp;
            blade_line(list, {left, help, kBladeWide, 2.0f}, help, Color::rgb(0x000000, 0.4f));
            const std::string place =
                count > kMost
                    ? i18n::trf("{0} of {1}", {std::to_string(std::max(0, panel.focus) + 1),
                                               std::to_string(count)})
                    : std::string();
            const float place_w = place.empty() ? 0.0f : font().measure(place, 24.0f) + 20.0f;
            dark(list, panel.description, left + 14.0f, help + 31.0f, 24.0f,
                 kBladeWide - 28.0f - place_w, 2);
            ui::text(list, font(), place, left + kBladeWide - 14.0f, help + 31.0f, 24.0f,
                     Color::rgb(0x4a4d4a), gfx::Align::right);
            if (panel.previews)
            {
                button(list, looks::Pad::triangle, left + 27.0f, 898.0f, 40.0f, true);
                light(list,
                      i18n::tr(panel.previewing ? i18n::marked("Close") : i18n::marked("Preview")),
                      left + 55.0f, 898.0f + kHint * 0.35f, kHint);
            }
        };
        draw_blade(list, blade::Side::left, panel.shown, i18n::tr("Settings"), false, content);
        // The boot video in the room beside the blade, from the right.
        if (panel.preview > 0.0f)
        {
            const float in = 1.0f - std::pow(1.0f - panel.preview, 3.0f);
            constexpr float kVideo = 968.0f;
            constexpr float kTall = kVideo * 9.0f / 16.0f;
            looks::draw_preview(
                list, panel.picture != 0 ? panel.picture : context_.boot_preview_texture,
                {896.0f + (1.0f - in) * 1060.0f, (kH - kTall) / 2.0f, kVideo, kTall});
        }
    }

    // Where a path too wide for a line goes on to the next: after the last
    // slash that fits; its end when it fits, or has none.
    std::size_t path_cut(const std::string &path, float size, float room) const
    {
        if (font().measure(path, size) <= room)
            return path.size();
        for (std::size_t at = path.rfind('/'); at != std::string::npos && at > 0;
             at = path.rfind('/', at - 1))
        {
            if (font().measure(path.substr(0, at + 1), size) <= room)
                return at + 1;
        }
        return path.size();
    }

    // ---- the page ----

    void draw_page(gfx::DrawList &list) const
    {
        const looks::Section *section = shown_section();
        if (!section)
            return;
        const bool library = page_ == Page::library;
        light(list, library ? heading() : i18n::tr("Hidden titles"), px(kPageX + 12.0f),
              py(96.0f + 23.5f) + kHeading * 0.35f, kHeading);
        if (library)
            draw_platforms(list, *section);
        const int at = page_row();
        const int count = page_size();
        if (at < 0)
            return;
        const bool round = looks::endless::goes_round(context_.settings, *section) &&
                           count > looks::blades::kPageRows;
        const int first = looks::blades::first_shown(at, count, round);
        const int end = round ? first + looks::blades::kPageRows
                              : std::min(count, first + looks::blades::kPageRows);
        const auto row = [&](int i)
        {
            const looks::Entry &entry =
                section->entries[static_cast<std::size_t>(looks::endless::wrap(i, count))];
            const float y = kPageTop + 45.0f * static_cast<float>(i - first);
            draw_row_button(list, kPageX, y, kPageRowW, i == at, i - first == left_row_);
            looks::pointer::go({px(kPageX), py(y), px(kPageRowW), px(45.0f)}, 0, i - at);
            small_picture(list, entry, section->pictures,
                          {px(kPageX + 8.0f), py(y + 8.5f), px(31.0f), px(31.0f)});
            const float baseline = py(y + 24.0f) + kText * 0.35f;
            float room = px(kPageRowW - 70.0f);
            const float tag =
                update_tag(list, entry.title_at, px(kPageX + kPageRowW - 8.0f), baseline);
            if (tag > 0.0f)
                room -= tag + 8.0f;
            if (i == at)
                named(list, entry.title, px(kPageX + 52.0f), baseline, room);
            else
                dark(list, entry.title, px(kPageX + 54.0f), baseline, kText, room);
        };
        // The focused row last: its shadow falls on its neighbours.
        for (int i = first; i < end; ++i)
        {
            if (i != at)
                row(i);
        }
        row(at);
        draw_panel(list, kPageX + kPageRowW + 15.0f, kPageTop, at - first, false);
        draw_count(list, at, count, round || first > 0, round || end < count);
        draw_box(list, *section, section->entries[static_cast<std::size_t>(at)]);
        draw_legends(list, 141.0f, 570.0f, true, looks::switches_systems(section), true, true,
                     looks::adds_games(context_, *section));
    }

    // The platforms' names along the top, the one in front lit: as many as
    // fit around it.
    void draw_platforms(gfx::DrawList &list, const looks::Section &section) const
    {
        const std::vector<std::string> all = looks::blades::platforms(section);
        if (all.empty())
            return;
        constexpr float kGap = 44.0f;
        std::vector<float> widths;
        for (const std::string &name : all)
            widths.push_back(font().measure(name, kText));
        const int at = section.kind == looks::Kind::retro ? section.system_at : 0;
        const auto [first, end] = looks::blades::names_shown(
            widths, kGap, at, px(kBoxX + kBoxW - 12.0f) - px(kPageX + 12.0f));
        float x = px(kPageX + 12.0f);
        const float baseline = py(kTabsY) + kText * 0.35f;
        for (int i = first; i < end; ++i)
        {
            const std::string &name = all[static_cast<std::size_t>(i)];
            if (i == at)
                light(list, name, x, baseline, kText);
            else
                ui::text(list, font(), name, x, baseline, kText, Color::rgb(0x101010, 0.72f));
            if (i != at && section.kind == looks::Kind::retro)
                looks::pointer::path(
                    {x - kGap / 2.0f, baseline - kText * 1.4f,
                     widths[static_cast<std::size_t>(i)] + kGap, kText * 2.0f},
                    {looks::pointer::button(i < at ? Action::page_prev : Action::page_next,
                                            std::abs(i - at))});
            x += widths[static_cast<std::size_t>(i)] + kGap;
        }
    }

    // Under the list: which of how many, and the skin's scroll arrows.
    void draw_count(gfx::DrawList &list, int at, int count, bool above, bool below) const
    {
        const float y = kPageTop + 45.0f * static_cast<float>(looks::blades::kPageRows) + 18.0f;
        ui::text(
            list, font(), i18n::trf("{0} of {1}", {std::to_string(at + 1), std::to_string(count)}),
            px(kPageX + kPageRowW - 16.0f), py(y) + kHint * 0.35f, kHint, kInk, gfx::Align::right);
        const auto arrow = [&](const char *visual, float x)
        {
            control(list, visual, x, y - 13.0f, 27.0f, 27.0f,
                    xui::dashboard().frame_in(visual, "ScrollMore"));
        };
        if (above)
            arrow("scr_ScrollEndUp", kPageX + 8.0f);
        if (below)
            arrow("scr_ScrollEndDown", kPageX + 36.0f);
    }

    // The box beside the list: the cover, as large as it goes in its own
    // shape, and two lines of what the page does not say already.
    void draw_box(gfx::DrawList &list, const looks::Section &section,
                  const looks::Entry &entry) const
    {
        constexpr float kPad = 12.0f;
        constexpr float kStripY = 316.0f; // down the box, to its foot
        const float x = px(kBoxX);
        const float w = px(kBoxW);
        const std::size_t title_at = static_cast<std::size_t>(entry.title_at);
        if (entry.title_at < 0 || title_at >= context_.library.titles.size())
            return;
        const library::Title &title = context_.library.titles[title_at];
        const gfx::Rect room{x + px(kPad), py(kPageTop + kPad), w - px(kPad * 2.0f),
                             px(kStripY - kPad * 2.0f)};
        const looks::Art art = looks::art_of(context_, entry);
        const gfx::Rect at = looks::fit(room, art.aspect);
        looks::pointer::go(at, 0, 0);
        list.push_opacity(cover_.shown());
        list.shadow({at.x, at.y + 4.0f, at.w, at.h}, 0.0f, 10.0f, Color::rgb(0x000000, 0.45f));
        if (art.texture != 0)
            list.image(art.texture, at, art.uv, kWhite);
        else
        {
            list.rounded_rect(at, 0.0f, Color::rgb(0x000000, 0.2f));
            // No cover to say the name: it stands in the cover's place.
            if (title.icon.empty())
            {
                const ui::ParagraphLines name =
                    ui::paragraph_lines(font(), entry.title, kText, at.w - px(kPad * 2.0f), 4);
                const float step = kText * 1.2f;
                ui::paragraph(list, font(), name, at.x + at.w / 2.0f,
                              at.y + at.h / 2.0f + kText * 0.35f -
                                  step * static_cast<float>(name.lines.size() - 1) / 2.0f,
                              kText, step, kWhite, gfx::Align::center);
            }
        }
        looks::draw_update_band(list, context_, entry, at);
        list.pop_opacity();

        // Behind the two lines, inside the box's frame: its round corners
        // below, square above.
        const gfx::Rect strip{x + px(2.0f), py(kPageTop + kStripY), w - px(4.0f),
                              px(kBoxH - kStripY - 5.5f)};
        const float round = px(11.0f);
        list.push_clip(strip);
        list.rounded_rect({strip.x, strip.y - round, strip.w, strip.h + round}, round,
                          Color::rgb(0x0f0f0f, 0.16f));
        list.pop_clip();
        const looks::blades::BoxFacts facts = looks::blades::box_facts(
            section, entry, title, static_cast<std::int64_t>(std::time(nullptr)));
        const auto line = [&](const std::string &left, const std::string &right, float y)
        {
            const float baseline = py(kPageTop + kStripY + y) + kHint * 0.35f;
            const float all = w - px(kPad * 2.0f);
            const float taken = left.empty() ? 0.0f : font().measure(left, kHint) + px(kPad);
            dark(list, left, x + px(kPad), baseline, kHint, all);
            const std::string fitted = font().font->fit(right, kHint, std::max(0.0f, all - taken));
            ui::text(list, font(), fitted, x + w - px(kPad) + 1.5f, baseline + 1.5f, kHint, kEmboss,
                     gfx::Align::right);
            ui::text(list, font(), fitted, x + w - px(kPad), baseline, kHint, kInk,
                     gfx::Align::right);
        };
        // Nothing known of when and who: the one line in the middle.
        const bool two = !facts.released.empty() || !facts.maker.empty();
        if (two)
            line(facts.released, facts.maker, 19.0f);
        line(facts.played, facts.size, two ? 44.0f : 31.5f);
        control(list, "Metapane", kBoxX, kPageTop, kBoxW, kBoxH, 0);
    }

    // the first Blades look's swirl over the whole scene, where the original's black
    // background and rings were: the scene's colour layers tint it.
    void draw_swirl(gfx::DrawList &list, float scale) const
    {
        const looks::Picture swirl = looks::picture("blades/swirl");
        if (swirl.texture == 0)
            return;
        const int frame = looks::blades::swirl_frame(clock_, context_.settings.reduced_motion);
        const gfx::Rect uv{static_cast<float>(frame % 8) / 8.0f,
                           static_cast<float>(frame / 8) / 8.0f, 1.0f / 8.0f, 1.0f / 8.0f};
        list.image(swirl.texture, {0.0f, 0.0f, 1120.0f * scale, 770.0f * scale}, uv,
                   Color::rgb(0xffffff));
    }

    // The names down the blades, where the scene's blade_N_txt texts are.
    // The dashboard's font is not ours: the names are the label pictures the
    // Blades look already ships (MC360, drawn turned a quarter at 75 px on
    // a 90 px line), scaled to the text's point size and tinted with its
    // colour over its drop shadow.
    void draw_names(gfx::DrawList &list, int at, const xui::Overrides &overrides, float scale) const
    {
        constexpr float kPictureFont = 75.0f;
        constexpr float kCapMiddle = 0.33f; // from a line's baseline to its middle
        static constexpr const char *kNamesDown[5] = {
            i18n::marked("Favorites"), i18n::marked("Games"), i18n::marked("Emulators"),
            i18n::marked("Apps"), i18n::marked("System")};
        constexpr float kShadow = 1.5f;
        for (const xui::TextBox &box : painter_.texts(at, overrides, scale, scale))
        {
            const char *name = looks::blades::label_of(looks::blades::place_of_text(box.id));
            // The pictures read downwards; every blade name does.
            if (!name || box.dy < 0.99f)
                continue;
            if (const int steps = looks::blades::place_of_text(box.id) - slot_;
                !open_ && steps != 0)
                looks::pointer::go({box.x - 34.0f, 0.0f, 68.0f, kH}, steps, 0);
            const looks::Picture label = looks::picture(std::string("blades/label-") + name);
            const int which = looks::blades::original_place(looks::blades::place_of_text(box.id));
            // Xbox 360 and PC are names: not translated, not lowercased.
            const char *proper = which == 2                                   ? "PC"
                                 : which == 1 && !context_.settings.pc_together ? "Xbox 360"
                                                                                : nullptr;
            const std::string english =
                proper != nullptr ? proper : kNamesDown[static_cast<std::size_t>(which)];
            const std::string said = i18n::tr(english);
            const float k = box.size / kPictureFont;
            // In another language they are written, in the same font and size.
            if (said != english || proper != nullptr)
            {
                const ui::FontRef &face = context_.fonts.dashboard;
                const std::string word = proper != nullptr ? said : i18n::lowercase(said);
                const float at = box.x - kCapMiddle * box.size;
                if (box.shadow.a > 0.0f)
                    list.text_down(*face.font, face.texture, word, at + kShadow, box.y + kShadow,
                                   box.size, box.shadow);
                list.text_down(*face.font, face.texture, word, at, box.y, box.size, box.colour);
                continue;
            }
            if (label.texture == 0)
                continue;
            const float w = static_cast<float>(label.width) * k;
            const float h = static_cast<float>(label.height) * k;
            const gfx::Rect at_rest{box.x - w / 2.0f, box.y, w, h};
            if (box.shadow.a > 0.0f)
                list.image(label.texture,
                           {at_rest.x + kShadow, at_rest.y + kShadow, at_rest.w, at_rest.h},
                           gfx::kFullUv, box.shadow);
            list.image(label.texture, at_rest, gfx::kFullUv, box.colour);
        }
    }

    // Without the scene files (the unit tests, a package built without
    // them): the five blades as plain bands of their colours.
    void draw_fallback(gfx::DrawList &list) const
    {
        const float band = 60.0f;
        const int blades = system_place() + 1;
        for (int i = 0; i < blades; ++i)
        {
            const float x = i <= slot_ ? 96.0f + static_cast<float>(i) * band
                                       : kW - 96.0f - static_cast<float>(blades - i) * band;
            list.rounded_rect({x, 0, band - 8.0f, kH}, 6.0f,
                              colour_number(looks::blades::colour_of(i)));
        }
    }

    app::Context &context_;
    looks::Launcher launcher_;
    looks::MoreMenu menu_;
    looks::Search search_;
    looks::NameScroll names_; // the focused title's, when it is too long
    looks::SettingsScreen settings_;
    looks::SystemSwitch systems_;
    looks::OrderSwitch order_;
    std::vector<looks::Section> sections_;
    int slot_ = 1;
    int blades_ = 5;                      // how many there were
    std::vector<int> index_;              // the focused title of each channel, by section
    int generation_ = 0;                  // the library's, when the channels were made
    std::array<looks::Section, 5> lists_; // what each blade lists
    std::array<int, 5> row_ = {};         // the focused row of each
    bool arriving_ = false;               // enter() ran: go to the player's place
    bool touched_ = false;                // the player moved: the start blade stays
    xui::Painter painter_;
    mutable looks::more_blade::Shape more_shape_; // made as More first opens
    mutable looks::more_blade::Shape about_shape_;
    double clock_ = 0.0;                          // seconds, for the visuals' own timelines
    looks::blades::CoverEntrance cover_;          // the large cover's, on the blade and the page
    bool open_ = false;
    Page page_ = Page::library;
    double focus_seconds_ = 0.0; // since the focus moved, for the skin's shine
    int left_row_ = -1;          // the row it left, whose light goes out
    int start_ = -1, end_ = -1;  // the scene's stretch playing; -1: at rest
    double move_seconds_ = 0.0;
    int heard_ = -1; // the first frame whose sounds have not played
};

} // namespace

std::unique_ptr<app::Concept> make_blades(app::Context &context)
{
    return std::make_unique<Blades>(context);
}

} // namespace hui::concepts
