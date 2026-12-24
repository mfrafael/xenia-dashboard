// Xenia Dashboard - The dashboard in a desktop window (SDL3).
// Copyright (C) 2026 mfrafael
// SPDX-License-Identifier: GPL-3.0-or-later
//
// usage: xenia_dashboard <assets dir> <data dir> <games list> <launcher>
// Mouse: a click goes to what it is on (or opens it), the right button goes back, the wheel
// moves up and down, a drag to the side goes through the blades or games, and one up or
// down changes the dashboard.
// HUI_SCRIPT="frame:action,..." sends real SDL events: a key's name, "type@text", "click@x@y",
// "rclick", "dragup", "dragdown", "wheelup", "wheeldown", "paddown" (x, y on the 1920 x 1080
// screen); "shot" writes <data>/shot-<frame>.png and "quit" closes. HUI_TEST_FILE answers the file
// dialog.

#include "art.hpp"
#include "engine.hpp"
#include "games.hpp"
#include "keys.hpp"
#include "notices.hpp"
#include "single.hpp"
#ifdef _WIN32
#include "windows_start.hpp"
#include <SDL3/SDL_main.h>
#endif

#include "app/shell.hpp"
#include "audio/cues.hpp"
#include "audio/mixer.hpp"
#include "audio/music.hpp"
#include "core/i18n.hpp"
#include "core/input.hpp"
#include "core/save_file.hpp"
#include "gfx/gl_program.hpp"
#include "gfx/renderer.hpp"
#include "library/icon.hpp"
#include "library/picture_decoder.hpp"
#include "looks/boot_preview.hpp"
#include "looks/boot_screen.hpp"
#include "looks/content.hpp"
#include "looks/gallery.hpp"
#include "looks/languages.hpp"
#include "looks/more.hpp"
#include "looks/order.hpp"
#include "looks/pointer.hpp"
#include "looks/settings_screen.hpp"
#include "ui/fonts.hpp"
#include "xui/painter.hpp"
#include "xui/scene.hpp"

#include <SDL3/SDL.h>
#include <GL/glcorearb.h>

#define STB_IMAGE_WRITE_IMPLEMENTATION
#include <stb/stb_image_write.h>

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <ctime>
#include <cstdlib>
#include <deque>
#include <fstream>
#include <map>
#include <mutex>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

namespace
{
using namespace hui;

bool load_font(gfx::Renderer &renderer, const std::string &path, gfx::Font *font, ui::FontRef *ref)
{
    std::string data;
    if (!save::read_file(path, &data) || !font->load(data))
    {
        std::fprintf(stderr, "cannot load font %s\n", path.c_str());
        return false;
    }
    ref->font = font;
    ref->texture = renderer.batch().create_font_texture(*font);
    return true;
}

void SDLCALL feed_audio(void *mixer, SDL_AudioStream *stream, int wanted, int)
{
    std::int16_t grain[512 * 2];
    while (wanted > 0)
    {
        static_cast<audio::Mixer *>(mixer)->render(grain, 512);
        SDL_PutAudioStreamData(stream, grain, sizeof(grain));
        wanted -= static_cast<int>(sizeof(grain));
    }
}

std::uint32_t pad_button(Uint8 button)
{
    switch (button)
    {
    case SDL_GAMEPAD_BUTTON_SOUTH:
        return pad_bits::kCross;
    case SDL_GAMEPAD_BUTTON_EAST:
        return pad_bits::kCircle;
    case SDL_GAMEPAD_BUTTON_WEST:
        return pad_bits::kSquare;
    case SDL_GAMEPAD_BUTTON_NORTH:
        return pad_bits::kTriangle;
    case SDL_GAMEPAD_BUTTON_START:
        return pad_bits::kOptions;
    case SDL_GAMEPAD_BUTTON_BACK:
        return pad_bits::kTouchpad;
    case SDL_GAMEPAD_BUTTON_LEFT_SHOULDER:
        return pad_bits::kL1;
    case SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER:
        return pad_bits::kR1;
    case SDL_GAMEPAD_BUTTON_LEFT_STICK:
        return pad_bits::kL3;
    case SDL_GAMEPAD_BUTTON_RIGHT_STICK:
        return pad_bits::kR3;
    case SDL_GAMEPAD_BUTTON_DPAD_UP:
        return pad_bits::kUp;
    case SDL_GAMEPAD_BUTTON_DPAD_DOWN:
        return pad_bits::kDown;
    case SDL_GAMEPAD_BUTTON_DPAD_LEFT:
        return pad_bits::kLeft;
    case SDL_GAMEPAD_BUTTON_DPAD_RIGHT:
        return pad_bits::kRight;
    default:
        return 0;
    }
}

std::uint8_t axis_byte(Sint16 value)
{
    return static_cast<std::uint8_t>((static_cast<int>(value) + 32768) >> 8);
}

// The window's place to the 1920 x 1080 screen, centred as the renderer draws it.
void on_screen(SDL_Window *window, float x, float y, float *out_x, float *out_y)
{
    int w = 0, h = 0;
    SDL_GetWindowSize(window, &w, &h);
    const float scale = std::min(static_cast<float>(w) / 1920.0f, static_cast<float>(h) / 1080.0f);
    *out_x = (x - (static_cast<float>(w) - 1920.0f * scale) / 2.0f) / scale;
    *out_y = (y - (static_cast<float>(h) - 1080.0f * scale) / 2.0f) / scale;
}

// What is in front at a place on the screen.
const looks::pointer::Target *target_at(float x, float y)
{
    const auto &all = looks::pointer::targets;
    const auto found = std::find_if(all.rbegin(), all.rend(),
                                    [&](const looks::pointer::Target &one)
                                    {
                                        return x >= one.at.x && x < one.at.x + one.at.w &&
                                               y >= one.at.y && y < one.at.y + one.at.h;
                                    });
    return found == all.rend() ? nullptr : &*found;
}

// What the file dialog chose; it may answer from another thread.
std::mutex picked_lock;
std::string picked;
std::string picked_folder;
std::string picked_picture;

void SDLCALL picture_picked(void *, const char *const *files, int)
{
    if (files == nullptr)
        std::fprintf(stderr, "picture dialog: %s\n", SDL_GetError());
    else if (files[0] != nullptr)
    {
        const std::scoped_lock hold(picked_lock);
        picked_picture = desktop::plain_path(files[0]);
    }
}

void SDLCALL file_picked(void *, const char *const *files, int)
{
    if (files == nullptr)
    {
        std::fprintf(stderr, "file dialog: %s\n", SDL_GetError());
        return;
    }
    if (files[0] != nullptr)
    {
        const std::scoped_lock hold(picked_lock);
        picked = desktop::plain_path(files[0]);
    }
}

void SDLCALL folder_picked(void *, const char *const *folders, int)
{
    if (folders == nullptr)
    {
        std::fprintf(stderr, "folder dialog: %s\n", SDL_GetError());
        return;
    }
    if (folders[0] != nullptr)
    {
        const std::scoped_lock hold(picked_lock);
        picked_folder = desktop::plain_path(folders[0]);
    }
}

// 0 a window, 1 borderless fullscreen (the desktop's resolution, quick to
// leave), 2 exclusive fullscreen (the screen is taken in that mode). Some
// Wayland compositors give the second either way.
void apply_window_mode(SDL_Window *window, int mode)
{
    if (mode == 0)
    {
        SDL_SetWindowFullscreen(window, false);
        return;
    }
    const SDL_DisplayMode *screen =
        mode == 2 ? SDL_GetDesktopDisplayMode(SDL_GetDisplayForWindow(window)) : nullptr;
    if (!SDL_SetWindowFullscreenMode(window, screen) || !SDL_SetWindowFullscreen(window, true))
        SDL_Log("window mode: %s", SDL_GetError());
}

} // namespace

int main(int argc, char **argv)
{
#ifdef _WIN32
    // Opened as it is, with no app.sh before it.
    std::vector<std::string> found;
    std::vector<char *> given;
    if (argc < 5)
    {
        found = desktop::windows_start();
        given.push_back(argv[0]);
        for (std::string &one : found)
            given.push_back(one.data());
        argv = given.data();
        argc = static_cast<int>(given.size());
    }
#endif
    if (argc < 5)
        return 2;
    const std::string assets = argv[1];
    const std::string data = argv[2];
    save::ensure_directory(data);
    // One copy at a time: a second start brings the first one up.
    desktop::Single single;
    const char *activation = std::getenv("XDG_ACTIVATION_TOKEN");
    if (!single.claim(data, activation != nullptr ? activation : ""))
    {
        std::fprintf(stderr, "already open\n");
        return 0;
    }

    SDL_SetAppMetadata("Xenia Dashboard 2.0", XD_VERSION, "xenia-dashboard-2");
    if (!SDL_Init(SDL_INIT_VIDEO | SDL_INIT_GAMEPAD | SDL_INIT_AUDIO))
    {
        std::fprintf(stderr, "SDL: %s\n", SDL_GetError());
        return 1;
    }
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 4);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 5);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_CORE);
    SDL_Window *window =
        SDL_CreateWindow("Xenia Dashboard", 1600, 900,
                         SDL_WINDOW_OPENGL | SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY);
    SDL_GLContext context = window != nullptr ? SDL_GL_CreateContext(window) : nullptr;
    if (context == nullptr)
    {
        std::fprintf(stderr, "OpenGL 4.5: %s\n", SDL_GetError());
        return 1;
    }
    SDL_GL_SetSwapInterval(1);
    gfx::set_glsl_prefix("#version 450 core\n");

    gfx::Renderer renderer;
    gfx::Font regular, semibold, dashboard, segoe, segoe_semibold;
    ui::Fonts fonts;
    const std::string font_dir = assets + "/fonts/";
    if (!renderer.init() ||
        !load_font(renderer, font_dir + "inter-regular.huifont", &regular, &fonts.regular) ||
        !load_font(renderer, font_dir + "inter-semibold.huifont", &semibold, &fonts.semibold) ||
        !load_font(renderer, font_dir + "mc360.huifont", &dashboard, &fonts.dashboard) ||
        !load_font(renderer, font_dir + "selawik-regular.huifont", &segoe, &fonts.segoe) ||
        !load_font(renderer, font_dir + "selawik-semibold.huifont", &segoe_semibold,
                   &fonts.segoe_semibold))
        return 1;
    for (gfx::Font *face : {&dashboard, &segoe, &segoe_semibold})
        face->add_fallback(&regular, fonts.regular.texture);
    looks::load_gallery(renderer.batch(), assets);
    if (!xui::load_dashboard(assets))
        std::fprintf(stderr, "Blades scenes: unreadable\n");

    library::Library titles;
    titles.scanned = true;
    titles.offer_setup = true; // the install wizard, on an app with no games
    titles.state_dir = data;
    desktop::load_titles(argv[3], data, titles);
    looks::apply_system_facts(titles);
    // The launcher finds an added game's file by its id.
    const auto write_pc_ids = [&]
    {
        std::ofstream ids(data + "/pc-ids.txt");
        for (const library::Title &one : titles.titles)
            if (one.pc && one.id.rfind("pc", 0) == 0)
                ids << one.id << '\t' << one.path << '\n';
    };
    write_pc_ids();
    looks::load_choices(titles);

    auto dashboards = app::concept_registry();
    if (const char *one = std::getenv("HUI_LOOK");
        one != nullptr && *one != 0) // for screenshots of one dashboard
        dashboards = dashboards.subspan(
            std::min<std::size_t>(std::strtoul(one, nullptr, 10), dashboards.size() - 1), 1);
    app::Shell shell(fonts, titles, data, dashboards);
    shell.set_version(XD_VERSION);
    if (const char *home = std::getenv("HOME"); home != nullptr)
    {
        const char *config = std::getenv("XDG_CONFIG_HOME");
        shell.set_system_motion(desktop::reduces_motion(
            config != nullptr && *config != 0 ? config : std::string(home) + "/.config"));
    }
    // Xenia's own settings and patches, read and written by core/server.js.
    // XD2_LIBRARY: another games library (tests).
    desktop::Engine engine;
    const char *library_given = std::getenv("XD2_LIBRARY");
    shell.engine().present =
        engine.start(assets + "/../core/server.js",
                     library_given != nullptr ? library_given : data + "/games.json", data);
    // A newer Xenia: said, or installed when the player asked for that.
    if (shell.engine().present && std::getenv("HUI_SCRIPT") == nullptr)
        engine.send(R"({"cmd":"startup"})");
    // A newer dashboard: said, or installed when the player asked for that.
    if (const int mode = shell.settings().app_updates;
        mode > 0 && shell.engine().present && std::getenv("HUI_SCRIPT") == nullptr)
        engine.send(mode == 2 ? R"({"cmd":"app.update","mode":"auto"})"
                              : R"({"cmd":"app.update","mode":"notify"})");
    // The languages that come with the app, then the player's own files. The
    // first time, the computer's language; then the one chosen in System.
    const std::vector<looks::Language> languages =
        looks::find_languages({assets + "/languages", data + "/languages"});
    if (std::string marker; !save::read_file(data + "/language-set", &marker))
    {
        int count = 0;
        if (SDL_Locale **locales = SDL_GetPreferredLocales(&count); locales != nullptr)
        {
            if (count > 0 && std::string(locales[0]->language) == "pt")
                shell.set_language("pt-BR");
            SDL_free(locales);
        }
        std::ofstream(data + "/language-set") << "\n";
    }
    looks::speak(languages, shell.settings().language);
    shell.set_languages(languages);
    ++titles.generation;
    // Settings' picture of each dashboard (tools/previews.sh makes them).
    {
        std::vector<std::uint32_t> pictures;
        for (const app::LookName &look : shell.look_names())
        {
            std::string name = look.name, bytes;
            std::transform(name.begin(), name.end(), name.begin(),
                           [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
            library::Image image;
            std::uint32_t texture = 0;
            // The player's own, with their covers, else the one that ships.
            if ((save::read_file(data + "/previews/" + name + ".png", &bytes, 8u << 20) ||
                 save::read_file(assets + "/previews/" + name + ".png", &bytes, 8u << 20)) &&
                library::decode_png(bytes, 1280, &image))
                texture =
                    renderer.batch().create_texture(image.width, image.height, image.rgba.data());
            pictures.push_back(texture);
        }
        shell.set_look_pictures(std::move(pictures));
    }
    desktop::Art art(titles, shell, renderer.batch());
    const int icons = library::load_icons(titles, renderer.batch());
    std::fprintf(stderr, "library: %zu titles, %d covers\n", titles.titles.size(), icons);

    audio::Mixer mixer;
    audio::SoundBank sounds;
    sounds.load(assets + "/audio/sfx");
    const SDL_AudioSpec spec{SDL_AUDIO_S16, 2, 48000};
    // Attached to the mixer before its thread starts.
    audio::MusicPlayer music;
    music.init(mixer, assets + "/music", SDL_GetTicksNS());
    SDL_AudioStream *audio_stream =
        SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &spec, feed_audio, &mixer);
    if (audio_stream != nullptr)
        SDL_ResumeAudioStreamDevice(audio_stream);

    const bool script_given = std::getenv("HUI_SCRIPT") != nullptr;
    mixer.set_bus_gain(audio::Bus::music, shell.settings().music_gain());
    int window_mode = shell.settings().window_mode;
    apply_window_mode(window, window_mode);
    // The chosen opening, until it ends or any key, button or click.
    if (const Settings &saved = shell.settings();
        saved.boot_video && (std::getenv("HUI_SCRIPT") == nullptr || std::getenv("HUI_BOOT")))
    {
        looks::BootScreen start(saved.reduced_motion, looks::boot_folder(assets, saved));
        if (start.sound() != nullptr)
        {
            mixer.set_bus_gain(audio::Bus::sfx, Settings::gain(saved.sfx_volume));
            mixer.play_clip(start.sound(), audio::PlayParams{});
        }
        gfx::DrawList list;
        const bool scripted = std::getenv("HUI_SCRIPT") != nullptr;
        bool skipped = false;
        int frames = 0;
        for (Uint64 then = SDL_GetTicksNS(); !skipped && !start.settled();)
        {
            for (SDL_Event event; SDL_PollEvent(&event);)
            {
                skipped = skipped || event.type == SDL_EVENT_QUIT ||
                          event.type == SDL_EVENT_KEY_DOWN ||
                          event.type == SDL_EVENT_MOUSE_BUTTON_DOWN ||
                          event.type == SDL_EVENT_GAMEPAD_BUTTON_DOWN;
                if (event.type == SDL_EVENT_GAMEPAD_ADDED && !scripted)
                    SDL_OpenGamepad(event.gdevice.which);
                if (event.type == SDL_EVENT_QUIT)
                {
                    SDL_PushEvent(&event); // for the loop after
                    break;
                }
            }
            skipped = skipped || (scripted && ++frames > 90);
            const Uint64 time = SDL_GetTicksNS();
            start.update(static_cast<float>(time - then) / 1e9f, renderer.batch());
            then = time;
            list.clear();
            start.draw(list);
            renderer.begin();
            renderer.draw(list);
            int width = 0, height = 0;
            SDL_GetWindowSizeInPixels(window, &width, &height);
            glBindFramebuffer(GL_FRAMEBUFFER, 0);
            glClearColor(0, 0, 0, 1);
            glClear(GL_COLOR_BUFFER_BIT);
            renderer.present(0, width, height);
            SDL_GL_SwapWindow(window);
            SDL_Delay(2);
        }
        mixer.stop_all();
        start.release(renderer.batch());
    }

    std::multimap<long, std::string> script;
    if (const char *text = std::getenv("HUI_SCRIPT"))
    {
        std::stringstream steps(text);
        for (std::string step; std::getline(steps, step, ',');)
        {
            const std::size_t colon = step.find(':');
            if (colon != std::string::npos)
                script.emplace(std::atol(step.c_str()), step.substr(colon + 1));
        }
    }
    const std::map<std::string, SDL_Keycode> keys = {{"up", SDLK_UP},
                                                     {"down", SDLK_DOWN},
                                                     {"left", SDLK_LEFT},
                                                     {"right", SDLK_RIGHT},
                                                     {"enter", SDLK_RETURN},
                                                     {"esc", SDLK_ESCAPE},
                                                     {"backspace", SDLK_BACKSPACE},
                                                     {"w", SDLK_W},
                                                     {"a", SDLK_A},
                                                     {"s", SDLK_S},
                                                     {"d", SDLK_D},
                                                     {"x", SDLK_X},
                                                     {"y", SDLK_Y},
                                                     {"q", SDLK_Q},
                                                     {"e", SDLK_E},
                                                     {"m", SDLK_M},
                                                     {"i", SDLK_I},
                                                     {"h", SDLK_H},
                                                     {"r", SDLK_R},
                                                     {"1", SDLK_1},
                                                     {"2", SDLK_2},
                                                     {"tab", SDLK_TAB},
                                                     {"ctrl", SDLK_LCTRL},
                                                     {"pageup", SDLK_PAGEUP},
                                                     {"home", SDLK_HOME},
                                                     {"end", SDLK_END},
                                                     {"pagedown", SDLK_PAGEDOWN}};
    std::deque<looks::pointer::Step> steps; // what a click still has to press
    SDL_Cursor *arrow = SDL_CreateSystemCursor(SDL_SYSTEM_CURSOR_DEFAULT);
    SDL_Cursor *hand = SDL_CreateSystemCursor(SDL_SYSTEM_CURSOR_POINTER);
    bool dragging = false;
    float from_x = 0, from_y = 0, wheel = 0;
    int stepped = 0;
    InputTracker tracker;
    const std::string launcher = argv[4];
    std::string to_start; // the game whose launch scene is playing
    std::string start_disc; // its chosen disc, of several
    std::string to_remove;
    std::string picture_for; // the title the file window is choosing for
    std::string folder_for; // the command the folder picked is for
    float start_in = 0.0f;
    SDL_Process *game = nullptr;
    std::string updates_mode; // as the helper was last told
    std::string game_name;
    std::string game_id;
    Uint64 game_since = 0;
    std::int64_t game_started = 0; // the same moment, by the calendar
    library::PictureDecoder decoder(true);
    std::vector<std::string> icon_queue;
    PadSample pad;
    std::uint32_t pad_held = 0, key_held = 0, tapped = 0;
    SDL_Gamepad *gamepad = nullptr;
    Device device = SDL_HasGamepad() && !script_given ? Device::pad : Device::keyboard;
    bool typing = false; // an on-screen keyboard is up
    std::string typed;
    int erases = 0;
    int swipe = 0;              // a drag up or down: the next dashboard
    int ends = 0;               // Home or End: a list's first or last
    bool info = false;          // I: the game's Information
    looks::BootPreview preview; // the boot video, small, in Settings
    bool running = true;
    long frame = 0;
    Uint64 last = SDL_GetTicksNS();
    while (running && !shell.exit_requested())
    {
        ++frame;
        std::vector<PadSample> samples;
        const auto sample = [&]
        {
            pad.buttons = pad_held | key_held | tapped;
            pad.connected = true;
            pad.timestamp_us = SDL_GetTicksNS() / 1000;
            samples.push_back(pad);
        };
        std::string shot;
        const auto tap = [&](std::uint32_t button)
        {
            tapped = button;
            sample();
            tapped = 0;
            sample();
        };
        for (auto [at, end] = script.equal_range(frame); at != end; ++at)
        {
            if (at->second == "quit")
                running = false;
            else if (at->second == "shot")
                shot = data + "/shot-" + std::to_string(frame) + ".png";
            else
            {
                SDL_Event event{};
                const std::string &what = at->second;
                if (const auto key = keys.find(what); key != keys.end())
                {
                    event.type = SDL_EVENT_KEY_DOWN;
                    event.key.key = key->second;
                    SDL_PushEvent(&event);
                    event.type = SDL_EVENT_KEY_UP;
                    SDL_PushEvent(&event);
                }
                else if (what.rfind("click@", 0) == 0 || what == "rclick")
                {
                    float x = 0, y = 0;
                    std::sscanf(what.c_str(), "click@%f@%f", &x, &y);
                    int w = 0, h = 0;
                    SDL_GetWindowSize(window, &w, &h);
                    const float scale = std::min(w / 1920.0f, h / 1080.0f);
                    event.button.x = (w - 1920.0f * scale) / 2 + x * scale;
                    event.button.y = (h - 1080.0f * scale) / 2 + y * scale;
                    event.button.button = what == "rclick" ? SDL_BUTTON_RIGHT : SDL_BUTTON_LEFT;
                    event.type = SDL_EVENT_MOUSE_BUTTON_DOWN;
                    SDL_PushEvent(&event);
                    event.type = SDL_EVENT_MOUSE_BUTTON_UP;
                    SDL_PushEvent(&event);
                }
                else if (what == "dragup" || what == "dragdown")
                {
                    event.button.button = SDL_BUTTON_LEFT;
                    event.button.x = 400;
                    event.button.y = 450;
                    event.type = SDL_EVENT_MOUSE_BUTTON_DOWN;
                    SDL_PushEvent(&event);
                    event.button.y += what == "dragup" ? -200.0f : 200.0f;
                    event.type = SDL_EVENT_MOUSE_BUTTON_UP;
                    SDL_PushEvent(&event);
                }
                else if (what.rfind("type@", 0) == 0)
                {
                    static std::deque<std::string> texts; // the events point into them
                    texts.push_back(what.substr(5));
                    event.type = SDL_EVENT_TEXT_INPUT;
                    event.text.text = texts.back().c_str();
                    SDL_PushEvent(&event);
                }
                else if (what == "paddown")
                {
                    event.type = SDL_EVENT_GAMEPAD_BUTTON_DOWN;
                    event.gbutton.button = SDL_GAMEPAD_BUTTON_DPAD_DOWN;
                    SDL_PushEvent(&event);
                    event.type = SDL_EVENT_GAMEPAD_BUTTON_UP;
                    SDL_PushEvent(&event);
                }
                else if (what == "wheelup" || what == "wheeldown")
                {
                    event.type = SDL_EVENT_MOUSE_WHEEL;
                    event.wheel.y = what == "wheelup" ? 1.0f : -1.0f;
                    SDL_PushEvent(&event);
                }
            }
        }
        for (SDL_Event event; SDL_PollEvent(&event);)
        {
            // The legends follow what was used last. A resting stick may drift.
            if (event.type == SDL_EVENT_KEY_DOWN || event.type == SDL_EVENT_MOUSE_BUTTON_DOWN ||
                event.type == SDL_EVENT_MOUSE_MOTION || event.type == SDL_EVENT_MOUSE_WHEEL)
                device = Device::keyboard;
            else if (event.type == SDL_EVENT_GAMEPAD_BUTTON_DOWN ||
                     (event.type == SDL_EVENT_GAMEPAD_AXIS_MOTION &&
                      std::abs(event.gaxis.value) > 16000))
                device = Device::pad;
            switch (event.type)
            {
            case SDL_EVENT_QUIT:
                running = false;
                break;
            case SDL_EVENT_GAMEPAD_ADDED:
                // A script is the only input of a test run: the player may be
                // using the controller meanwhile.
                if (gamepad == nullptr && script_given == false)
                    gamepad = SDL_OpenGamepad(event.gdevice.which);
                break;
            case SDL_EVENT_GAMEPAD_REMOVED:
                if (gamepad != nullptr && SDL_GetGamepadID(gamepad) == event.gdevice.which)
                {
                    SDL_CloseGamepad(gamepad);
                    gamepad = nullptr;
                    pad = PadSample{};
                    pad_held = 0;
                }
                break;
            case SDL_EVENT_GAMEPAD_BUTTON_DOWN:
                pad_held |= pad_button(event.gbutton.button);
                sample();
                break;
            case SDL_EVENT_GAMEPAD_BUTTON_UP:
                pad_held &= ~pad_button(event.gbutton.button);
                sample();
                break;
            case SDL_EVENT_KEY_DOWN:
                if (desktop::key_window(static_cast<int>(event.key.key), event.key.mod))
                {
                    if (!event.key.repeat) // Enter with it is not a button
                        shell.set_window_mode(shell.settings().window_mode == 0 ? 1 : 0);
                    break;
                }
                if (desktop::key_info(static_cast<int>(event.key.key), typing) && !event.key.repeat)
                    info = true;
                if (desktop::key_help(static_cast<int>(event.key.key)) && !event.key.repeat)
                    shell.ask_help();
                if (const int by = desktop::key_swipe(static_cast<int>(event.key.key), typing);
                    by != 0 && !event.key.repeat)
                    swipe = by;
                if (const int to = desktop::key_ends(static_cast<int>(event.key.key), typing);
                    to != 0 && !event.key.repeat)
                    ends = to;
                if (typing && event.key.key == SDLK_BACKSPACE)
                    ++erases;
                else if (typing && event.key.key == SDLK_V && (event.key.mod & SDL_KMOD_CTRL))
                {
                    if (char *text = SDL_GetClipboardText(); text != nullptr)
                    {
                        for (const char *c = text; *c != 0; ++c)
                            if (static_cast<unsigned char>(*c) >= 32)
                                typed += *c;
                        SDL_free(text);
                    }
                }
                else
                    key_held |= desktop::key_bits(static_cast<int>(event.key.key), typing);
                sample();
                break;
            case SDL_EVENT_TEXT_INPUT:
                if (typing)
                    typed += event.text.text;
                break;
            case SDL_EVENT_KEY_UP:
                // Let go of it as either: typing may have started while it was down.
                key_held &= ~(desktop::key_bits(static_cast<int>(event.key.key), false) |
                              desktop::key_bits(static_cast<int>(event.key.key), true));
                sample();
                break;
            case SDL_EVENT_WINDOW_FOCUS_LOST:
                key_held = 0;
                dragging = false;
                break;
            case SDL_EVENT_MOUSE_BUTTON_DOWN:
                if (event.button.button == SDL_BUTTON_RIGHT)
                    tap(pad_bits::kCircle);
                else if (event.button.button == SDL_BUTTON_LEFT)
                {
                    dragging = true;
                    from_x = event.button.x;
                    from_y = event.button.y;
                    stepped = 0;
                }
                break;
            case SDL_EVENT_MOUSE_MOTION:
            {
                float x = 0, y = 0;
                on_screen(window, event.motion.x, event.motion.y, &x, &y);
                SDL_SetCursor(target_at(x, y) != nullptr ? hand : arrow);
                if (!dragging)
                    break;
                const float across = event.motion.x - from_x, down = event.motion.y - from_y;
                if (stepped == 0 && std::abs(down) > std::abs(across))
                    break;
                // A step each eighth of the window.
                int width = 0;
                SDL_GetWindowSize(window, &width, nullptr);
                const int now_at = static_cast<int>(across / (static_cast<float>(width) / 8.0f));
                if (now_at == stepped)
                    break;
                tap(now_at < stepped ? pad_bits::kRight : pad_bits::kLeft);
                stepped = now_at;
                break;
            }
            case SDL_EVENT_MOUSE_BUTTON_UP:
            {
                if (event.button.button != SDL_BUTTON_LEFT || !dragging)
                    break;
                dragging = false;
                if (stepped == 0)
                {
                    const float across = event.button.x - from_x, down = event.button.y - from_y;
                    if (std::abs(down) > 50 && std::abs(down) > std::abs(across))
                        swipe = down < 0 ? 1 : -1;
                }
                if (stepped != 0 || std::abs(event.button.x - from_x) > 12 ||
                    std::abs(event.button.y - from_y) > 12)
                    break;
                float x = 0, y = 0;
                on_screen(window, event.button.x, event.button.y, &x, &y);
                if (const auto *target = target_at(x, y); target != nullptr && steps.empty())
                    for (const looks::pointer::Step &step : target->steps)
                        steps.insert(steps.end(), static_cast<std::size_t>(step.times), step);
                break;
            }
            case SDL_EVENT_MOUSE_WHEEL:
                // A touchpad sends fractions: a step for each whole notch.
                wheel += event.wheel.y;
                if (std::abs(wheel) >= 1.0f)
                {
                    tap(wheel < 0 ? pad_bits::kDown : pad_bits::kUp);
                    wheel = 0;
                }
                break;
            default:
                break;
            }
        }
        if (gamepad != nullptr)
        {
            const auto axis = [&](SDL_GamepadAxis which)
            { return SDL_GetGamepadAxis(gamepad, which); };
            pad.left_x = axis_byte(axis(SDL_GAMEPAD_AXIS_LEFTX));
            pad.left_y = axis_byte(axis(SDL_GAMEPAD_AXIS_LEFTY));
            pad.right_x = axis_byte(axis(SDL_GAMEPAD_AXIS_RIGHTX));
            pad.right_y = axis_byte(axis(SDL_GAMEPAD_AXIS_RIGHTY));
            pad.l2 = static_cast<std::uint8_t>(
                std::max<int>(0, axis(SDL_GAMEPAD_AXIS_LEFT_TRIGGER)) >> 7);
            pad.r2 = static_cast<std::uint8_t>(
                std::max<int>(0, axis(SDL_GAMEPAD_AXIS_RIGHT_TRIGGER)) >> 7);
        }
        sample();

        const Uint64 now = SDL_GetTicksNS();
        const float dt =
            script.empty() ? std::min(0.05f, static_cast<float>(now - last) / 1e9f) : 1.0f / 60.0f;
        last = now;
        InputSettings buttons = tracker.settings();
        buttons.swap_confirm = shell.settings().swap_confirm;
        tracker.set_settings(buttons);
        InputFrame input = tracker.update(samples, now / 1000);
        if (!steps.empty())
        {
            input.nav = steps.front().nav;
            input.pressed |= steps.front().pressed;
            steps.pop_front();
        }
        if (game != nullptr)
        {
            input = InputFrame{}; // the game has the controller
            int code = 0;
            if (SDL_WaitProcess(game, false, &code))
            {
                std::fprintf(stderr, "game ended: %d\n", code);
                SDL_DestroyProcess(game);
                game = nullptr;
                SDL_RestoreWindow(window);
                SDL_RaiseWindow(window);
                if (audio_stream != nullptr)
                    SDL_ResumeAudioStreamDevice(audio_stream);
                const float seconds = static_cast<float>(now - game_since) / 1e9f;
                if (const std::string why = desktop::failure_notice(game_name, code, seconds);
                    !why.empty())
                    shell.notify(why, true);
                else
                {
                    desktop::record_play(data, game_id, game_started, std::time(nullptr));
                    looks::apply_system_facts(titles);
                    ++titles.generation; // an order by what was played moves it
                }
            }
        }
        if (swipe != 0)
            input.swipe = std::exchange(swipe, 0);
        if (ends != 0)
            input.ends = std::exchange(ends, 0);
        input.info = std::exchange(info, false);
        // Between one frame's drawing and the next update: the looks still hold
        // the titles' places until they update.
        if (!to_remove.empty())
        {
            const auto one =
                std::find_if(titles.titles.begin(), titles.titles.end(),
                             [&](const library::Title &t) { return t.id == to_remove; });
            if (one != titles.titles.end() && one->pc)
            {
                desktop::forget_game(data, *one);
                for (const std::uint32_t texture :
                     {one->texture, one->sharp_texture, one->blur_texture, one->square_texture})
                    if (texture != 0)
                        renderer.batch().delete_texture(texture);
                titles.titles.erase(one);
                write_pc_ids();
                ++titles.generation;
            }
            to_remove.clear();
        }
        // The helper wrote the list again: the folders changed.
        if (std::exchange(shell.engine().reload, false))
        {
            for (const library::Title &one : titles.titles)
                for (const std::uint32_t texture :
                     {one.texture, one.sharp_texture, one.blur_texture, one.square_texture})
                    if (texture != 0)
                        renderer.batch().delete_texture(texture);
            desktop::load_titles(argv[3], data, titles);
            looks::apply_system_facts(titles);
            write_pc_ids();
            looks::load_choices(titles);
            icon_queue.clear();
            library::load_icons(titles, renderer.batch());
            art.reloaded();
            ++titles.generation;
            updates_mode.clear(); // new games are looked at at once
        }
        if (const std::string said = desktop::take_notice(); !said.empty())
            shell.notify(said);
        // Started again: this window comes forward, but not over a game.
        if (const auto token = single.asked(); token && game == nullptr)
        {
            SDL_RestoreWindow(window);
            // On Wayland only a window being shown can use the leave.
            if (!token->empty())
            {
                SDL_HideWindow(window);
                SDL_SetEnvironmentVariable(SDL_GetEnvironment(), "XDG_ACTIVATION_TOKEN",
                                           token->c_str(), true);
                SDL_ShowWindow(window);
            }
            SDL_RaiseWindow(window);
        }
        input.typed = std::exchange(typed, {});
        input.erases = std::exchange(erases, 0);
        shell.set_device(device == Device::keyboard && typing ? Device::typing : device);
        // No pointer over the screen while a controller is the one playing.
        if (SDL_CursorVisible() != (device == Device::keyboard))
            device == Device::keyboard ? SDL_ShowCursor() : SDL_HideCursor();
        shell.update(input, dt);
        if (const int wanted = shell.settings().window_mode; wanted != window_mode)
            apply_window_mode(window, window_mode = wanted);
        // Games with a title update to install are looked for beside the rest,
        // never while one is played, and marked on their covers.
        if (const std::string mode = !shell.settings().check_updates ? "off"
                                     : game != nullptr              ? "pause"
                                                                    : "run";
            shell.engine().present && mode != updates_mode && script.empty())
        {
            updates_mode = mode;
            engine.send(R"({"cmd":"updates","mode":")" + mode + R"("})");
        }
        for (library::Title &one : titles.titles)
        {
            const std::vector<std::string> &pending = shell.engine().updates;
            one.update_pending =
                std::find(pending.begin(), pending.end(), one.id) != pending.end() ||
                // Screenshots: every Xbox 360 game, without asking anyone.
                (!script.empty() && !one.pc && std::getenv("HUI_TEST_UPDATE") != nullptr);
        }
        for (const std::string &line : std::exchange(shell.engine().asks, {}))
            if (!engine.send(line))
                shell.engine().answer(R"({"error":"The settings helper stopped."})");
        if (const std::optional<std::string> reply = engine.poll())
        {
            shell.engine().answer(*reply);
            if (const std::string said = std::exchange(shell.engine().notice, {}); !said.empty())
                shell.notify(said);
            if (!shell.engine().error.empty())
                std::fprintf(stderr, "xenia settings: %s\n", shell.engine().error.c_str());
        }
        typing = shell.feedback().keypad_up;
        if (typing != SDL_TextInputActive(window))
            typing ? SDL_StartTextInput(window) : SDL_StopTextInput(window);

        const app::HostRequest request = shell.take_request();
        if (request.kind == app::HostRequest::add_game)
        {
            static const SDL_DialogFileFilter filters[] = {
                {"Games (.exe, .AppImage, .sh)", "exe;AppImage;appimage;sh"}, {"All files", "*"}};
            if (script.empty())
                SDL_ShowOpenFileDialog(file_picked, nullptr, window, filters, 2, nullptr, false);
            else if (const char *test = std::getenv("HUI_TEST_FILE"))
                picked = test;
            std::fprintf(stderr, "add game asked\n");
        }
        else if (request.kind == app::HostRequest::add_folder)
        {
            // What the folder is for: the games', or where Xenia goes.
            folder_for = request.id.empty() ? "addfolder" : request.id;
            if (script.empty())
                SDL_ShowOpenFolderDialog(folder_picked, nullptr, window, nullptr, false);
            else if (const char *test = std::getenv("HUI_TEST_FOLDER"))
                picked_folder = test;
        }
        else if (request.kind == app::HostRequest::pick_picture)
        {
            static const SDL_DialogFileFilter pictures[] = {{"PNG, JPEG", "png;jpg;jpeg"}};
            picture_for = request.id;
            if (script.empty())
                SDL_ShowOpenFileDialog(picture_picked, nullptr, window, pictures, 1, nullptr,
                                       false);
            else if (const char *test = std::getenv("HUI_TEST_PICTURE"))
                picked_picture = test;
        }
        else if (request.kind == app::HostRequest::update_app)
        {
            // The answer comes as a notification.
            shell.notify(i18n::tr("Looking for a new version of the dashboard"));
            if (!engine.send(R"({"cmd":"app.install"})"))
                shell.notify(i18n::tr("The settings helper stopped."), true);
        }
        else if (request.kind == app::HostRequest::quit)
            running = false;
        else if (request.kind == app::HostRequest::toggle_pc)
            ++titles.generation;
        else if (request.kind == app::HostRequest::remove_game)
            to_remove = request.id;
        else if (request.kind == app::HostRequest::launch && game == nullptr)
        {
            to_start = request.id;
            start_disc = request.file;
            start_in = request.after; // after the launch scene
        }
        if (!to_start.empty() && (start_in -= dt) <= 0.0f)
        {
            const auto one =
                std::find_if(titles.titles.begin(), titles.titles.end(),
                             [&](const library::Title &t) { return t.id == to_start; });
            if (one != titles.titles.end())
            {
                library::Title chosen = *one;
                if (!start_disc.empty())
                    chosen.path = start_disc;
                if (const std::string why = desktop::why_cannot_start(chosen); !why.empty())
                    shell.notify(why);
                else
                {
                    std::vector<std::string> args = {launcher, data, to_start};
                    if (!start_disc.empty())
                        args.push_back(start_disc);
                    game = desktop::run_node(args, false);
                    game_name = one->name;
                    game_id = to_start;
                    game_since = now;
                    game_started = std::time(nullptr);
                    std::fprintf(stderr, "launch %s: %s\n", to_start.c_str(),
                                 game != nullptr ? "started" : SDL_GetError());
                    // Silent until the game ends. Not minimised: on Wayland a
                    // window cannot bring itself back.
                    if (game != nullptr && audio_stream != nullptr)
                        SDL_PauseAudioStreamDevice(audio_stream);
                }
            }
            to_start.clear();
        }
        {
            std::string folder;
            {
                const std::scoped_lock hold(picked_lock);
                folder.swap(picked_folder);
            }
            if (!folder.empty())
                shell.engine().ask(looks::engine_ask(folder_for, "", {}, -1, &folder));
        }
        {
            std::string file;
            {
                const std::scoped_lock hold(picked_lock);
                file.swap(picked);
            }
            const auto there = [&](const library::Title &one) { return one.path == file; };
            if (!file.empty() && std::none_of(titles.titles.begin(), titles.titles.end(), there))
            {
                titles.titles.push_back(desktop::pc_title(file));
                shell.ask_name(titles.titles.back().id);
                write_pc_ids();
                std::ofstream(data + "/pc-games.txt", std::ios::app) << file << "\n";
                looks::load_choices(titles);
                library::load_icons(titles, renderer.batch());
                ++titles.generation;
            }
        }

        if (shell.take_choices_change())
        {
            looks::load_choices(titles);
            ++titles.generation;
        }
        if (auto names = shell.take_new_names(); !names.empty())
        {
            library::apply_names(titles, names);
            ++titles.generation;
        }
        if (auto wanted = shell.take_wanted_icons(); !wanted.empty())
        {
            std::erase_if(wanted,
                          [&](const std::string &id)
                          {
                              return std::find(icon_queue.begin(), icon_queue.end(), id) !=
                                     icon_queue.end();
                          });
            icon_queue.insert(icon_queue.begin(), wanted.begin(), wanted.end());
        }
        {
            std::string file;
            {
                const std::scoped_lock hold(picked_lock);
                file = std::exchange(picked_picture, {});
            }
            if (!file.empty())
                art.use_file(picture_for, file, icon_queue);
        }
        art.update(icon_queue);
        library::note_shown(titles, shell.take_shown_icons());
        library::release_icons(titles, renderer.batch());
        if (!icon_queue.empty())
            library::ask_wanted_icons(titles, &icon_queue, decoder);
        library::ask_sharp_icons(titles, shell.sharp_icons(), shell.sharp_size(), renderer.batch(),
                                 decoder);
        library::ask_square_icons(titles, shell.square_icons(), renderer.batch(), decoder);
        library::ask_thumbs(titles, shell.thumbs(), renderer.batch(), decoder);
        library::load_disc(titles, shell.disc_wanted(), renderer.batch());
        library::upload_pictures(titles, decoder, renderer.batch(), 3);
        {
            std::string folder;
            if (const int wanted = shell.boot_preview(); wanted > 0)
            {
                Settings shown = shell.settings();
                shown.boot_intro = wanted - 1;
                folder = looks::boot_folder(assets, shown);
            }
            preview.update(folder, dt, renderer.batch(), &mixer);
            shell.set_boot_preview(preview.texture(), preview.ended());
        }
        for (const audio::CueEvent &event : shell.feedback().cues)
            if (steps.empty() && game == nullptr)
                sounds.play(mixer,
                            event.set == audio::SoundSet::count ? shell.sound_set() : event.set,
                            event);
        // Quieter under the boot video that Settings is showing.
        music.set_lowered(shell.boot_preview() > 0);
        music.pump(dt);
        if (shell.take_language_change())
            ++titles.generation;
        if (shell.take_settings_changed())
        {
            const Settings &settings = shell.settings();
            mixer.set_bus_gain(audio::Bus::sfx, Settings::gain(settings.sfx_volume));
            mixer.set_bus_gain(audio::Bus::ui, Settings::gain(settings.ui_volume));
            mixer.set_bus_gain(audio::Bus::music, settings.music_gain());
        }

        // Nothing to draw behind a game: only watched for its end.
        if (game != nullptr)
        {
            SDL_Delay(100);
            continue;
        }

        int width = 0, height = 0;
        SDL_GetWindowSizeInPixels(window, &width, &height);
        looks::pointer::cover();
        shell.compose(renderer);
        glBindFramebuffer(GL_FRAMEBUFFER, 0);
        glClearColor(0, 0, 0, 1);
        glClear(GL_COLOR_BUFFER_BIT);
        renderer.present(0, width, height);
        if (!shot.empty())
        {
            std::vector<unsigned char> pixels(static_cast<std::size_t>(width) * height * 4);
            glReadPixels(0, 0, width, height, GL_RGBA, GL_UNSIGNED_BYTE, pixels.data());
            for (std::size_t i = 3; i < pixels.size(); i += 4)
                pixels[i] = 255;
            stbi_flip_vertically_on_write(1);
            stbi_write_png(shot.c_str(), width, height, 4, pixels.data(), width * 4);
            std::fprintf(stderr, "shot %s %dx%d GL error 0x%x\n", shot.c_str(), width, height,
                         glGetError());
        }
        SDL_GL_SwapWindow(window);
        if (!script.empty())
            SDL_Delay(8); // a script's frames take real time, as downloads do
    }
    if (audio_stream != nullptr)
        SDL_DestroyAudioStream(audio_stream);
    SDL_Quit();
    if (art.busy())
        std::_Exit(0); // a search is on a thread of its own
    return 0;
}
