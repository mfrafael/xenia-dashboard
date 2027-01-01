// Xenia Dashboard - The settings helper (core/server.js), run beside the window.
// Copyright (C) 2026 mfrafael
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include <optional>
#include <string>
#include <vector>

struct SDL_Process;

namespace hui::desktop
{

// Starts Node with a script and its arguments; piped, its stdin and stdout are
// the caller's. None when there is no Node.
SDL_Process *run_node(const std::vector<std::string> &args, bool piped);

// True once it has ended, with its exit code. SDL_WaitProcess alone gives 0 for
// what runs without a console on Windows.
bool node_ended(SDL_Process *process, int &code);

// A line a request on its stdin, a line an answer on its stdout; reading
// never waits, so the window keeps drawing while a patch downloads.
class Engine
{
  public:
    Engine() = default;
    Engine(const Engine &) = delete;
    Engine &operator=(const Engine &) = delete;
    ~Engine();

    // False when there is no Node to run it with.
    bool start(const std::string &script, const std::string &library, const std::string &data);
    bool send(const std::string &line);
    // The next whole answer; an error line once if the helper is gone.
    std::optional<std::string> poll();

  private:
    SDL_Process *process_ = nullptr;
    std::string waiting_; // read, not yet a whole line
};

} // namespace hui::desktop
