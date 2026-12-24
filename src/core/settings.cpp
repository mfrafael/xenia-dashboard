// ORION Media Center - Player settings and their save format.
// Copyright (C) 2026 BlackBearReloaded
// Copyright (C) 2026 mfrafael
// SPDX-License-Identifier: GPL-3.0-or-later

#include "core/settings.hpp"

#include "core/bytes.hpp"

#include <algorithm>

namespace hui
{

namespace
{
// 2 added title_volume at the end, 3 title_order, 4 boot_video and
// xbox_glyphs, 5 boot_intro, 6 language, 7 endless; older files read with
// their defaults. 8 added pc_together, 9 window_mode, 10 disc_animation,
// 11 check_updates, 12 notice_halves, 13 animations,
// 14 wallpaper, 15 app_updates.
constexpr std::uint8_t kVersion = 15;
constexpr std::size_t kLongestCode = 32;
} // namespace

void apply_motion(Settings &settings)
{
    settings.reduced_motion =
        settings.animations == 2 || (settings.animations == 1 && settings.system_reduces);
}

float notice_seconds(int halves, bool failure)
{
    constexpr float kFailure = 5.0f;
    const float asked = static_cast<float>(halves) * 0.5f;
    return failure ? std::max(asked, kFailure) : asked;
}

std::string encode_settings(const Settings &settings)
{
    bytes::Writer w;
    w.put(kVersion);
    w.put(static_cast<std::uint8_t>(settings.music_volume));
    w.put(static_cast<std::uint8_t>(settings.sfx_volume));
    w.put(static_cast<std::uint8_t>(settings.ui_volume));
    w.put_bool(settings.reduced_motion);
    w.put_bool(settings.swap_confirm);
    w.put_bool(settings.show_fps);
    w.put_bool(settings.haptics);
    w.put_bool(settings.light_bar);
    w.put(static_cast<std::uint8_t>(settings.resolution));
    w.put(static_cast<std::uint8_t>(settings.hint_size));
    w.put(static_cast<std::uint8_t>(settings.concept_index));
    w.put(static_cast<std::uint8_t>(settings.title_volume));
    w.put(static_cast<std::uint8_t>(settings.title_order));
    w.put_bool(settings.boot_video);
    w.put_bool(settings.xbox_glyphs);
    w.put(static_cast<std::uint8_t>(settings.boot_intro));
    const std::string language = settings.language.substr(0, kLongestCode);
    w.put(static_cast<std::uint8_t>(language.size()));
    for (const char c : language)
        w.put(static_cast<std::uint8_t>(c));
    w.put_bool(settings.endless);
    w.put_bool(settings.pc_together);
    w.put(static_cast<std::uint8_t>(settings.window_mode));
    w.put_bool(settings.disc_animation);
    w.put_bool(settings.check_updates);
    w.put(static_cast<std::uint8_t>(settings.notice_halves));
    w.put(static_cast<std::uint8_t>(settings.animations));
    w.put(static_cast<std::uint8_t>(settings.wallpaper));
    w.put(static_cast<std::uint8_t>(settings.app_updates));
    return w.data();
}

bool decode_settings(std::string_view data, Settings *settings)
{
    bytes::Reader r(data);
    const std::uint8_t version = r.get<std::uint8_t>();
    if (version < 1 || version > kVersion)
        return false;
    Settings s;
    s.music_volume = std::clamp<int>(r.get<std::uint8_t>(), 0, 10);
    s.sfx_volume = std::clamp<int>(r.get<std::uint8_t>(), 0, 10);
    s.ui_volume = std::clamp<int>(r.get<std::uint8_t>(), 0, 10);
    s.reduced_motion = r.get_bool();
    s.swap_confirm = r.get_bool();
    s.show_fps = r.get_bool();
    s.haptics = r.get_bool();
    s.light_bar = r.get_bool();
    s.resolution = std::clamp<int>(r.get<std::uint8_t>(), 0, Settings::kResolutionCount - 1);
    s.hint_size = std::clamp<int>(r.get<std::uint8_t>(), 0, 2);
    s.concept_index = r.get<std::uint8_t>();
    if (version >= 2)
        s.title_volume = std::clamp<int>(r.get<std::uint8_t>(), 0, 10);
    if (version >= 3)
        s.title_order = r.get<std::uint8_t>(); // looks/order.hpp keeps it in range
    if (version >= 4)
    {
        s.boot_video = r.get_bool();
        s.xbox_glyphs = r.get_bool();
    }
    if (version >= 5)
        s.boot_intro = std::clamp<int>(r.get<std::uint8_t>(), 0, 1);
    if (version >= 6)
    {
        const std::size_t length = r.get<std::uint8_t>();
        if (length > kLongestCode)
            return false;
        s.language.clear();
        for (std::size_t i = 0; i < length; ++i)
            s.language += static_cast<char>(r.get<std::uint8_t>());
    }
    if (version >= 7)
        s.endless = r.get_bool();
    if (version >= 8)
        s.pc_together = r.get_bool();
    if (version >= 9)
        s.window_mode = std::clamp<int>(r.get<std::uint8_t>(), 0, 2);
    if (version >= 10)
        s.disc_animation = r.get_bool();
    if (version >= 11)
        s.check_updates = r.get_bool();
    if (version >= 12)
        s.notice_halves = std::clamp<int>(r.get<std::uint8_t>(), 0, Settings::kMostNotice);
    if (version >= 13)
        s.animations = std::clamp<int>(r.get<std::uint8_t>(), 0, 2);
    if (version >= 14)
        s.wallpaper = std::clamp<int>(r.get<std::uint8_t>(), 0, Settings::kWallpapers);
    if (version >= 15)
        s.app_updates = std::clamp<int>(r.get<std::uint8_t>(), 0, 2);
    if (!r.finished())
        return false;
    *settings = s;
    return true;
}

} // namespace hui
