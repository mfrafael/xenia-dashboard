// Dashboard looks - More's Choose picture: a title's covers in LaunchBox, fetched to choose from.
// Copyright (C) 2026 mfrafael
// SPDX-License-Identifier: GPL-3.0-or-later
//
// The owner wants a title's other pictures from LaunchBox, the source of its
// cover already (looks/launchbox.hpp), not from SteamGridDB as in ORION. The
// index keeps a dozen fronts a game, every region; the picker reads it on a
// thread of its own and saves them one after another, best first, as
// <state>/launchbox-pick/<ID>-<n>.png (launchbox::kCoverSize on a side).
// Pictures already there are not fetched again; another title's are deleted
// as the picker starts on a new one, so the folder holds one title's.
//
//   ArtPicker picker;
//   picker.start(state_dir, want);
//   ...every frame:
//   if (picker.state(n) == ArtPicker::State::ready) show picker.file(n);

#pragma once

#include "looks/launchbox.hpp"

#include <atomic>
#include <memory>
#include <mutex>
#include <string>
#include <vector>

namespace hui::looks
{

class ArtPicker
{
  public:
    enum class State
    {
        waiting, // not fetched yet
        ready,   // file(n) is there
        failed,  // could not be fetched or read
    };

    ArtPicker() = default;
    ~ArtPicker();
    ArtPicker(const ArtPicker &) = delete;
    ArtPicker &operator=(const ArtPicker &) = delete;

    // Starts on a title. A run before it is told to stop and left to end on
    // its own (a download is not cut short): nothing here waits for one.
    // square: its Square pictures, then its fronts, kept apart as
    // <ID>-s<n>.png (Blades' Choose secondary cover).
    void start(std::string state_dir, launchbox::Want want, bool square = false);
    void stop();

    // How many pictures LaunchBox has for it: -1 while the index is read,
    // 0 for none (or no index yet: index_missing()).
    int found() const;
    // How many of them, the first ones, are in the shape asked for; known
    // once found() is.
    int first_shape() const;
    bool index_missing() const;
    State state(int n) const;
    std::string file(int n) const;

  private:
    struct Job
    {
        std::string state_dir;
        launchbox::Want want;
        bool square = false;
        std::atomic<bool> stop{false};
        std::atomic<int> found{-1};
        std::atomic<int> first_shape{0};
        std::atomic<bool> missing{false};
        std::mutex mutex;
        std::vector<State> states; // under mutex
    };
    static void run(const std::shared_ptr<Job> &job);

    std::shared_ptr<Job> job_;
};

} // namespace hui::looks
