// ORION Media Center - The looks' covers fetched from LaunchBox on a thread of their own.
// Copyright (C) 2026 BlackBearReloaded
// Copyright (C) 2026 mfrafael
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "looks/launchbox.hpp"

#include <atomic>
#include <cstdint>
#include <string>
#include <thread>
#include <utility>
#include <vector>

namespace hui::looks
{

// Keeps <state>/launchbox/index.tsv (looks/launchbox.hpp), built again when
// it is a month old or lacks a platform the library now has, and saves a
// cover for each title it wants as <state>/launchbox-art/<ID>.png (at most
// launchbox::kCoverSize pixels on a side),
// which library::apply_custom_art shows after the player's own pictures.
// A title LaunchBox has nothing for is noted in misses.txt and asked again
// only with a new index. Each run says what it did in <state>/launchbox/
// last-run.txt.
//
//   CoverFetcher covers;
//   covers.start("/data/xiboca", launchbox::wants(library), choices);
//   ...every frame:
//   if (covers.take_new()) apply the pictures again;
class CoverFetcher
{
  public:
    CoverFetcher() = default;
    ~CoverFetcher();
    CoverFetcher(const CoverFetcher &) = delete;
    CoverFetcher &operator=(const CoverFetcher &) = delete;

    // False while a run is going.
    // Covers always; discs, cartridge fronts and Square pictures as chosen.
    bool start(std::string state_dir, std::vector<launchbox::Want> wants,
               launchbox::FetchChoices choices = {});
    bool running() const
    {
        return running_.load();
    }
    // Of the pictures of this run, how many are done and how many there are.
    std::pair<int, int> progress() const
    {
        return {done_.load(), total_.load()};
    }
    // True when covers arrived since the last call (at most once a second
    // while a run goes, and at its end).
    bool take_new();
    // Nothing is asked or written while held: a game being copied here has
    // the disk and the network to itself.
    void hold(bool held)
    {
        held_ = held;
    }
    void wait();

  private:
    void rest_while_held() const;
    void run(std::string state_dir, std::vector<launchbox::Want> wants,
             launchbox::FetchChoices choices);

    std::thread worker_;
    std::atomic<bool> running_{false};
    std::atomic<bool> held_{false};
    std::atomic<int> saved_{0};
    std::atomic<int> done_{0};
    std::atomic<int> total_{0};
    int taken_ = 0;
    std::int64_t taken_at_ = 0;
};

} // namespace hui::looks
