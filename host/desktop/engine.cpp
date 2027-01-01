// Xenia Dashboard - The settings helper (core/server.js), run beside the window.
// Copyright (C) 2026 mfrafael
// SPDX-License-Identifier: GPL-3.0-or-later

#include "engine.hpp"

#include <SDL3/SDL.h>

#include <array>
#include <cstdlib>
#include <unistd.h>
#include <vector>

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#endif

namespace hui::desktop
{
namespace
{

struct Node
{
    std::string path;
    bool electron = false; // run it as Node
};

// XD2_NODE, else the one the app carries, else node on the PATH, else the
// places it is often left, else an Electron (the 1.x dashboard's machines have
// one).
Node find_node()
{
    const auto there = [](const std::string &file)
    {
        SDL_PathInfo info{};
        return SDL_GetPathInfo(file.c_str(), &info) && info.type == SDL_PATHTYPE_FILE;
    };
    if (const char *named = std::getenv("XD2_NODE"); named != nullptr && *named != '\0')
        return {named, false};
    std::vector<std::string> folders;
#ifdef _WIN32
    constexpr char kBetween = ';';
    constexpr const char *kEnd = ".exe";
    if (const char *base = SDL_GetBasePath(); base != nullptr)
        folders.push_back(std::string(base) + "node");
#else
    constexpr char kBetween = ':';
    constexpr const char *kEnd = "";
#endif
    const char *path = std::getenv("PATH");
    const std::string all = path != nullptr ? path : "/usr/bin";
    for (std::size_t from = 0; from <= all.size();)
    {
        const std::size_t to = std::min(all.find(kBetween, from), all.size());
        folders.push_back(all.substr(from, to - from));
        from = to + 1;
    }
    if (const char *home = std::getenv("HOME"); home != nullptr)
        folders.push_back(std::string(home) + "/.local/opt/node/bin");
    for (const char *name : {"node", "electron", "electron43", "electron39"})
    {
        for (const std::string &folder : folders)
        {
            const std::string one = folder + "/" + name + kEnd;
            if (!folder.empty() && there(one))
                return {one, std::string(name) != "node"};
        }
    }
    return {};
}

} // namespace

SDL_Process *run_node(const std::vector<std::string> &given, bool piped)
{
    const Node node = find_node();
    if (node.path.empty())
        return nullptr;
    std::vector<const char *> args = {node.path.c_str()};
    for (const std::string &one : given)
        args.push_back(one.c_str());
    args.push_back(nullptr);
    SDL_Environment *environment = SDL_CreateEnvironment(true);
    if (node.electron)
        SDL_SetEnvironmentVariable(environment, "ELECTRON_RUN_AS_NODE", "1", true);
    const SDL_PropertiesID properties = SDL_CreateProperties();
    SDL_SetPointerProperty(properties, SDL_PROP_PROCESS_CREATE_ARGS_POINTER,
                           const_cast<char **>(args.data()));
    SDL_SetPointerProperty(properties, SDL_PROP_PROCESS_CREATE_ENVIRONMENT_POINTER, environment);
    if (piped)
    {
        SDL_SetNumberProperty(properties, SDL_PROP_PROCESS_CREATE_STDIN_NUMBER,
                              SDL_PROCESS_STDIO_APP);
        SDL_SetNumberProperty(properties, SDL_PROP_PROCESS_CREATE_STDOUT_NUMBER,
                              SDL_PROCESS_STDIO_APP);
    }
#ifdef _WIN32
    // Node is a console program: without this it opens a terminal over the game.
    SDL_SetBooleanProperty(properties, SDL_PROP_PROCESS_CREATE_BACKGROUND_BOOLEAN, true);
#endif
    SDL_Process *process = SDL_CreateProcessWithProperties(properties);
    SDL_DestroyProperties(properties);
    SDL_DestroyEnvironment(environment);
    if (process == nullptr)
        SDL_Log("node: %s", SDL_GetError());
    return process;
}

bool node_ended(SDL_Process *process, int &code)
{
    if (!SDL_WaitProcess(process, false, &code))
        return false;
#ifdef _WIN32
    // SDL still holds the process, so its id is not another's yet.
    const auto id = static_cast<DWORD>(SDL_GetNumberProperty(
        SDL_GetProcessProperties(process), SDL_PROP_PROCESS_PID_NUMBER, 0));
    if (const HANDLE ended = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, id);
        ended != nullptr)
    {
        if (DWORD told = 0; GetExitCodeProcess(ended, &told))
            code = static_cast<int>(told);
        CloseHandle(ended);
    }
#endif
    return true;
}

bool Engine::start(const std::string &script, const std::string &library, const std::string &data)
{
    SDL_PathInfo info{};
    if (!SDL_GetPathInfo(script.c_str(), &info))
        return false;
    // An empty library: the one in the data folder.
    process_ = run_node({script, library, data}, true);
    return process_ != nullptr;
}

bool Engine::send(const std::string &line)
{
    if (process_ == nullptr)
        return false;
    SDL_IOStream *in = SDL_GetProcessInput(process_);
    const std::string whole = line + "\n";
    return in != nullptr && SDL_WriteIO(in, whole.data(), whole.size()) == whole.size() &&
           SDL_FlushIO(in);
}

std::optional<std::string> Engine::poll()
{
    if (process_ == nullptr)
        return std::nullopt;
    SDL_IOStream *out = SDL_GetProcessOutput(process_);
    std::array<char, 16384> buffer{};
    bool gone = out == nullptr;
    while (out != nullptr)
    {
        const std::size_t got = SDL_ReadIO(out, buffer.data(), buffer.size());
        if (got == 0)
        {
            gone = SDL_GetIOStatus(out) != SDL_IO_STATUS_NOT_READY;
            break;
        }
        waiting_.append(buffer.data(), got);
    }
    if (const std::size_t end = waiting_.find('\n'); end != std::string::npos)
    {
        std::string line = waiting_.substr(0, end);
        waiting_.erase(0, end + 1);
        return line;
    }
    if (!gone)
        return std::nullopt;
    SDL_DestroyProcess(process_);
    process_ = nullptr;
    return std::string(R"({"error":"The settings helper stopped."})");
}

Engine::~Engine()
{
    if (process_ == nullptr)
        return;
    // Its input closed, it leaves once the last write is done.
    SDL_CloseIO(SDL_GetProcessInput(process_));
    for (int i = 0; i < 100 && !SDL_WaitProcess(process_, false, nullptr); ++i)
        SDL_Delay(10);
    SDL_DestroyProcess(process_);
}

} // namespace hui::desktop
