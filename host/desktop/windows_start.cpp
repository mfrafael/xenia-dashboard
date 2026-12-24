// Xenia Dashboard - On Windows, what app.sh does before the app on Linux.
// Copyright (C) 2026 mfrafael
// SPDX-License-Identifier: GPL-3.0-or-later

#include "windows_start.hpp"

#ifdef _WIN32

#include "engine.hpp"

#include <SDL3/SDL.h>

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <filesystem>

namespace hui::desktop
{

std::vector<std::string> windows_start()
{
    const auto plain = [](std::string path)
    {
        std::replace(path.begin(), path.end(), '\\', '/');
        while (path.size() > 3 && path.back() == '/')
            path.pop_back();
        return path;
    };
    const char *base = SDL_GetBasePath();
    const std::string root = plain(base != nullptr ? base : ".");
    const char *roaming = std::getenv("APPDATA");
    std::string data = plain(roaming != nullptr ? roaming : root) + "/Xenia Dashboard 2.0";
    // The portable .exe says where it was started from; an unpacked folder is
    // where it is.
    const char *portable = std::getenv("PORTABLE_EXECUTABLE_DIR");
    const std::string beside =
        (portable != nullptr ? plain(portable) : root) + "/Xenia Dashboard Data";
    std::string old;
    if (std::filesystem::is_directory(beside))
    {
        old = beside;
        data = beside + "/2.0";
        SDL_setenv_unsafe("XD2_XENIA_DIR", (beside + "/xenia").c_str(), 1);
    }
    std::error_code failed;
    std::filesystem::create_directories(data, failed);
    std::FILE *log = nullptr;
    freopen_s(&log, (data + "/log.txt").c_str(), "w", stderr);
    if (log != nullptr)
        std::setvbuf(stderr, nullptr, _IONBF, 0);
    // The games, looked for again each time (the 1.x library is brought over
    // once). When that fails the last list is kept.
    std::vector<std::string> args = {root + "/core/library.js", data};
    if (!old.empty())
        args.push_back(old);
    if (SDL_Process *scan = run_node(args, false); scan != nullptr)
    {
        SDL_WaitProcess(scan, true, nullptr);
        SDL_DestroyProcess(scan);
    }
    const std::string games = data + "/games.tsv";
    if (!std::filesystem::exists(games))
    {
        std::FILE *empty = nullptr;
        if (fopen_s(&empty, games.c_str(), "wb") == 0 && empty != nullptr)
            std::fclose(empty);
    }
    return {root + "/assets", data, games, root + "/core/launch.js"};
}

} // namespace hui::desktop

#endif
