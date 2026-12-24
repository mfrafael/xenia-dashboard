// ORION Media Center - Player settings and their save format.
// Copyright (C) 2026 BlackBearReloaded
// Copyright (C) 2026 mfrafael
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include <cstdint>
#include <string>
#include <string_view>

namespace hui
{

// What was last used to play with, which the legends name. Typing is a
// keyboard while an on-screen keyboard is up: its letters go to the text.
enum class Device
{
    pad,
    keyboard,
    typing,
};

// Everything the settings screen edits. The values are live: the app applies
// them the frame they change (see Shell::take_settings_changed) and stores
// them when the screen is left.
struct Settings
{
    // The dashboard's music is on or off, as in the 1.x: 0 off, else it plays
    // at this level.
    static constexpr int kMusicLevel = 7;
    int music_volume = kMusicLevel;
    int sfx_volume = 8;   // 0..10
    int ui_volume = 7;    // 0..10
    // A focused title's own song, apart from the Music volume: 10 plays it
    // at twice its measured loudness (audio/title_music.hpp).
    int title_volume = 5; // 0..10
    bool reduced_motion = false;
    // Desktop's Animations: 0 on, 1 as the computer asks, 2 off. It decides
    // reduced_motion (apply_motion).
    int animations = 0;
    // The NXE's background: 0 its own, 1 and on looks/nxe/wallpaper-N.
    static constexpr int kWallpapers = 9;
    int wallpaper = 0;
    // New versions of the dashboard: 0 not looked for, 1 told, 2 installed.
    int app_updates = 2;
    // Not saved: the computer asks for less motion; the window says so.
    bool system_reduces = false;
    bool swap_confirm = false; // Circle confirms, Cross goes back
    bool show_fps = false;
    bool haptics = true;   // controller rumble on errors and big moments
    bool light_bar = true; // the controller's light follows the design's accent
    // Display resolution, an index into kResolutions; applies at the next start.
    int resolution = 2;
    // How large on-screen controller hints are: 0 small, 1 medium, 2 large.
    int hint_size = 1;
    // The design shown when the app opens (index into the concept list).
    int concept_index = 0;
    // How the dashboard looks order their titles (looks/order.hpp, R3).
    int title_order = 0;
    // The dashboard looks' Settings (looks/settings_screen.hpp): the Xbox 360
    // boot video as the app opens, and the buttons named the Xbox way (A, B,
    // LB) or the PlayStation way (Cross, Circle, L1).
    bool boot_video = true;
    // Which opening plays when it is on: 0 the classic one, 1 the Kinect
    // update's (looks::boot_folder).
    int boot_intro = 0;
    bool xbox_glyphs = true;
    // Desktop: PC games in Games, not in a tab of their own.
    bool pc_together = false;
    // Desktop: 0 a window, 1 borderless fullscreen, 2 exclusive fullscreen.
    int window_mode = 0;
    // Desktop: the case, disc and console shown as a game is opened.
    bool disc_animation = true;
    // Desktop: games with a title update to install are looked for and marked.
    bool check_updates = true;
    // How long a notification stays, in half seconds; 0 turns them off.
    static constexpr int kMostNotice = 10;
    int notice_halves = kMostNotice;
    // Not saved: the window says it each frame.
    Device device = Device::pad;
    // The language's code, the name of its file (looks/languages.hpp).
    std::string language = "en";
    // After a channel's last title comes its first (looks/endless.hpp).
    bool endless = false;

    struct Resolution
    {
        int width;
        int height;
        const char *label;
    };
    static constexpr int kResolutionCount = 3;
    static constexpr Resolution kResolutions[kResolutionCount] = {
        {1920, 1080, "1080p"}, {2560, 1440, "1440p"}, {3840, 2160, "4K"}};

    static float gain(int volume)
    {
        // Perceptual curve: 0..10 steps map to roughly -40..0 dB.
        const float t = static_cast<float>(volume) / 10.0f;
        return t * t;
    }
    float music_gain() const
    {
        return music_volume > 0 ? gain(kMusicLevel) : 0.0f;
    }
};

// reduced_motion after what was chosen and what the computer asks.
void apply_motion(Settings &settings);

// The seconds a notification stays. A failure is told even with them off,
// and long enough to be read.
float notice_seconds(int halves, bool failure);

std::string encode_settings(const Settings &settings);
// Out-of-range values are clamped. Returns false (leaving settings
// untouched) for malformed data or an unknown version.
bool decode_settings(std::string_view data, Settings *settings);

} // namespace hui
