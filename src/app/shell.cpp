// ORION Media Center - The shell: switches between designs and draws shared chrome.
// Copyright (C) 2026 BlackBearReloaded
// Copyright (C) 2026 mfrafael
// SPDX-License-Identifier: GPL-3.0-or-later

#include "app/shell.hpp"

#include "core/i18n.hpp"
#include "looks/help.hpp"

#include "core/save_file.hpp"
#include "library/icon.hpp"
#include "platform/system.hpp"
#include "ui/glyphs.hpp"
#include "ui/motion.hpp"

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <string_view>

namespace hui::app
{

namespace
{

using gfx::Color;

constexpr float kTransitionSeconds = 0.5f;
constexpr float kBannerSeconds = 3.2f;
constexpr float kHelpSeconds = 0.28f; // as More takes to come in
// The touchpad's click; the looks change by a swipe across it, which leaves
// L1 and R1 to the look.
constexpr std::uint32_t kShellActions = action_bit(Action::touch);

std::string settings_path(const std::string &data_root)
{
    return data_root + "/settings.bin";
}

// The year in a tagline ("The launch dashboard (2005): ..."), or empty.
std::string year_of(std::string_view tagline)
{
    for (std::size_t open = tagline.find('('); open != std::string_view::npos;
         open = tagline.find('(', open + 1))
    {
        const std::string_view rest = tagline.substr(open + 1);
        if (rest.size() >= 5 && rest[4] == ')' &&
            std::all_of(rest.begin(), rest.begin() + 4,
                        [](char c) { return c >= '0' && c <= '9'; }))
            return std::string(rest.substr(0, 4));
    }
    return {};
}

} // namespace

Settings Shell::load_settings(const std::string &data_root)
{
    Settings settings;
    std::string data;
    if (save::read_file(settings_path(data_root), &data))
    {
        const save::Decoded decoded = save::decode(save::Kind::settings, data);
        if (!decoded.ok || !decode_settings(decoded.payload, &settings))
            sys::log("[HUI] settings unreadable (%s), using defaults", decoded.error.c_str());
    }
    return settings;
}

Shell::Shell(const ui::Fonts &fonts, const library::Library &library, std::string data_root,
             std::span<const ConceptFactory> designs)
    : kit_fonts_(fonts), fonts_(fonts), data_root_(std::move(data_root)),
      settings_(load_settings(data_root_)), context_{fonts_, library, telemetry_, settings_}
{
    for (ConceptFactory factory : designs)
        concepts_.push_back(factory(context_));
    for (const auto &design : concepts_)
        context_.looks.push_back({design->info().name, year_of(design->info().tagline)});
    if (!concepts_.empty())
    {
        current_ = static_cast<std::size_t>(settings_.concept_index) % concepts_.size();
        previous_ = current_;
        context_.look = static_cast<int>(current_);
        wear(*concepts_[current_]);
        concepts_[current_]->enter();
    }
    banner_ = concepts_.size() > 1 ? kBannerSeconds : 0.0f;
}

audio::SoundSet Shell::sound_set() const
{
    return concepts_.empty() ? audio::SoundSet::shared : concepts_[current_]->info().sounds;
}

gfx::Color Shell::accent() const
{
    return concepts_.empty() ? Color::rgb(0xffffff) : concepts_[current_]->info().accent;
}

void Shell::set_window_mode(int mode)
{
    settings_.window_mode = mode;
    context_.settings_changed = true;
}

bool Shell::take_settings_changed()
{
    const bool changed = settings_changed_;
    settings_changed_ = false;
    return changed;
}

void Shell::save_settings()
{
    const std::string error =
        save::write_atomic(settings_path(data_root_),
                           save::encode(save::Kind::settings, 1, encode_settings(settings_)));
    if (!error.empty())
        sys::log("[HUI] settings save failed: %s", error.c_str());
}

void Shell::show(std::size_t index, bool animate)
{
    if (concepts_.empty())
        return;
    index %= concepts_.size();
    if (index == current_)
        return;
    concepts_[current_]->leave();
    previous_ = current_;
    current_ = index;
    context_.look = static_cast<int>(current_);
    wear(*concepts_[current_]);
    concepts_[current_]->enter();
    banner_ = kBannerSeconds;
    if (animate)
        transition_.start(settings_.reduced_motion ? 0.2f : kTransitionSeconds);
    else
        transition_.running = false;
    settings_.concept_index = static_cast<int>(current_);
    save_delay_ = 1.5f;
}

void Shell::set_info_open(bool open)
{
    info_open_ = open;
}

Shell::~Shell()
{
    if (backdrop_.worker.joinable())
        backdrop_.worker.join();
}

void Shell::load_picture(PictureLoad &load, const std::string &path, int size)
{
    if (path.empty() || path == load.decoding || load.busy.load())
        return;
    if (load.worker.joinable())
        load.worker.join();
    load.decoding = path;
    load.busy = true;
    const auto work = [&load, path, size]
    {
        std::string bytes;
        library::Image image;
        const bool read = save::read_file(path, &bytes, 32u << 20);
        const bool ok = read && library::decode_png(bytes, size, &image);
        // Which pictures came in, in the console's step log.
        const std::string note =
            "backdrop " + path +
            (ok     ? ": " + std::to_string(image.width) + "x" + std::to_string(image.height)
             : read ? std::string(": not decoded (") + library::png_failure() + ")"
                    : std::string(": not read"));
        sys::art_trace(note.c_str());
        {
            const std::lock_guard<std::mutex> lock(load.mutex);
            load.image = ok ? std::move(image) : library::Image();
            load.made = path;
            load.ready = true;
        }
        load.busy = false;
    };
    // On a PC the tour runs faster than the clock: load on the spot there, so
    // pictures and tests see the same thing every time.
    if (sys::on_console())
        load.worker = std::thread(work);
    else
        work();
}

void Shell::load_backdrop()
{
    // Home-screen pictures are 3840 x 2160: a third of that is enough under
    // a veil, and a sixth of the memory.
    load_picture(backdrop_, context_.backdrop_path, 1280);
}

void Shell::notify(std::string text, bool failure, std::string title)
{
    const float stays = notice_seconds(context_.settings.notice_halves, failure);
    if (stays <= 0.0f)
        return;
    notice_ = std::move(text);
    notice_title_ = title.empty() ? "Xenia Dashboard" : std::move(title);
    notice_age_ = 0.0f;
    notice_new_ = true;
    notice_left_ = stays;
}

void Shell::update(const InputFrame &input, float dt)
{
    feedback_.clear();
    notice_age_ += dt;
    if ((notice_left_ -= dt) <= 0.0f)
        notice_.clear();
    if (concepts_.empty())
        return;
    if (!welcomed_)
    {
        welcomed_ = true;
        feedback_.play(audio::Cue::welcome);
    }
    if (std::exchange(notice_new_, false))
        feedback_.play(audio::Cue::modal_open);

    const int count = static_cast<int>(concepts_.size());
    // Not while a title is being started: the look that does it closes the app.
    if (count > 1 && input.swipe != 0)
    {
        direction_ = input.swipe;
        show(static_cast<std::size_t>((static_cast<int>(current_) + direction_ + count) % count),
             true);
        feedback_.play(audio::Cue::tab, 1.0f, direction_ > 0 ? 0.3f : -0.3f);
    }
    // Settings opens it too (System, Controls).
    if (input.is_pressed(Action::touch) || std::exchange(context_.help_wanted, false))
    {
        info_open_ = !info_open_;
        feedback_.play(info_open_ ? audio::Cue::modal_open : audio::Cue::modal_close);
    }
    else if (info_open_ && input.is_pressed(Action::back))
    {
        info_open_ = false;
        feedback_.play(audio::Cue::modal_close);
    }
    else if (info_open_ && looks::turn_buttons(input, settings_))
    {
        context_.settings_changed = true;
        feedback_.play(audio::Cue::toggle);
    }

    // The active design sees everything the shell does not use; nothing at
    // all while the info panel covers it.
    const std::uint32_t taken = kShellActions;
    InputFrame forwarded = input;
    forwarded.pressed &= ~taken;
    forwarded.released &= ~taken;
    forwarded.held &= ~taken;
    if (info_open_)
    {
        forwarded = InputFrame{};
        forwarded.connected = input.connected;
    }
    context_.thumbs.clear();
    context_.boot_preview = 0;
    concepts_[current_]->update(forwarded, dt, feedback_);
    if (std::exchange(context_.test_notice, false))
    {
        // Off shows nothing else, so the try says why.
        const bool off = context_.settings.notice_halves == 0;
        notify(off ? i18n::tr("Notifications are off")
                   : i18n::tr("This is how a notification looks"),
               off, i18n::tr("Test notification"));
    }
    const int wanted = std::exchange(context_.look_wanted, -1);
    if (wanted >= 0 && wanted < count && wanted != static_cast<int>(current_))
    {
        direction_ = wanted > static_cast<int>(current_) ? 1 : -1;
        show(static_cast<std::size_t>(wanted), true);
        feedback_.clear(); // the swipe's sound, not the row's over it
        feedback_.play(audio::Cue::tab, 1.0f, direction_ > 0 ? 0.3f : -0.3f);
    }
    load_backdrop();

    if (context_.settings_changed)
    {
        context_.settings_changed = false;
        settings_changed_ = true;
        save_delay_ = 0.75f; // sliders change every frame: save once they rest
    }
    if (save_delay_ > 0.0f)
    {
        save_delay_ -= dt;
        if (save_delay_ <= 0.0f)
            save_settings();
    }

    transition_.update(dt);
    banner_ = std::max(0.0f, banner_ - dt);
    banner_show_.target = banner_ > 0.0f && !info_open_ ? 1.0f : 0.0f;
    banner_show_.update(dt, 10.0f);
    help_shown_ = tween::clamp01(help_shown_ + (info_open_ ? dt : -dt) / kHelpSeconds);
    telemetry_.uptime += static_cast<double>(dt);
}

void Shell::record(Frame &frame, const Concept &design, float opacity, float dx, float scale)
{
    frame.reset();
    if (opacity < 1.0f || dx != 0.0f || scale != 1.0f)
    {
        for (gfx::DrawList *list : {&frame.scene, &frame.overlay})
        {
            list->push_opacity(opacity);
            list->push_transform(scale, gfx::kVirtualWidth * 0.5f, gfx::kVirtualHeight * 0.5f, dx,
                                 0.0f);
        }
    }
    // Between two looks each is drawn in its own letters.
    wear(design);
    design.draw(frame);
    wear(*concepts_[current_]);
}

void Shell::rehearse()
{
    if (!concepts_.empty())
        record(frames_[0], *concepts_[current_], 1.0f, 0.0f, 1.0f);
}

void Shell::draw_chrome()
{
    const ConceptInfo &info = concepts_[current_]->info();
    const Color white = Color::rgb(0xffffff);
    char text[96];

    // ---- switcher banner: "(pad)  03 / 12  Name  (pad)", then the tagline:
    // a swipe across the touchpad changes the look ----
    const float banner = banner_show_.value;
    if (banner > 0.01f)
    {
        std::snprintf(text, sizeof(text), "%02zu / %02zu", current_ + 1, concepts_.size());
        const float count_w = fonts_.regular.measure(text, 22);
        const float name_w = fonts_.semibold.measure(info.name, 28);
        const float width = 28 + 22 + count_w + 20 + name_w + 22 + 28;
        const float x = 960 - width * 0.5f;
        const float y = 34 - 30 * (1.0f - banner);
        chrome_.push_opacity(banner);
        chrome_.shadow({x, y + 10, width, 64}, 32, 30, Color::rgb(0x000000, 0.45f));
        chrome_.bordered_rect({x, y, width, 64}, 32, Color::rgb(0x0b0d16, 0.88f), 1.5f,
                              info.accent.with_alpha(0.55f));
        float cursor = x + 28;
        cursor += 22;
        ui::text(chrome_, fonts_.regular, text, cursor, y + 40, 22, white.with_alpha(0.6f));
        cursor += count_w + 20;
        ui::text(chrome_, fonts_.semibold, info.name, cursor, y + 42, 28, white);
        // Under the name only the design's year, the "(2005)" of its tagline
        // (the owner's choice).
        if (const std::string year = year_of(info.tagline); !year.empty())
        {
            const float tag_w = fonts_.regular.measure(year, 20) + 40;
            chrome_.rounded_rect({960 - tag_w * 0.5f, y + 74, tag_w, 36}, 18,
                                 Color::rgb(0x0b0d16, 0.7f));
            ui::text(chrome_, fonts_.regular, year, 960, y + 99, 20, white.with_alpha(0.82f),
                     gfx::Align::center);
        }
        chrome_.pop_opacity();
    }

    // ---- help: on the design's own panel ----
    if (help_shown_ > 0.0f)
    {
        std::vector<std::string> names;
        for (const LookName &look : context_.looks)
            names.push_back(look.name);
        concepts_[current_]->draw_help(
            chrome_, {looks::help_rows(names, settings_.xbox_glyphs,
                                       {settings_.pc_together,
                                        settings_.device != Device::pad}),
                      version_.empty()
                          ? version_
                          : "Xenia Dashboard " + version_,
                      help_shown_});
    }

    if (settings_.show_fps && telemetry_.fps > 0.0f)
    {
        std::snprintf(text, sizeof(text), "%3.0f FPS  %4.1f ms  %zu draws  %zu shapes",
                      static_cast<double>(telemetry_.fps),
                      static_cast<double>(telemetry_.average_ms), telemetry_.draw_calls,
                      telemetry_.instances);
        const float w = fonts_.regular.measure(text, 18) + 28;
        chrome_.rounded_rect({20, 1036, w, 30}, 8, Color::rgb(0x000000, 0.55f));
        ui::text(chrome_, fonts_.regular, text, 34, 1058, 18, white.with_alpha(0.9f));
    }
}

} // namespace hui::app
