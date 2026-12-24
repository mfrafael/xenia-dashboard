// Dashboard looks - Xenia Manager's catalogue: Xbox 360 games' names and box art.
// Copyright (C) 2026 mfrafael
// SPDX-License-Identifier: GPL-3.0-or-later
//
// The x360db repository Xenia Manager publishes lists games by title ID, the
// ID read from the game itself, so a match is exact however the file is named.

#pragma once

#include "library/library.hpp"
#include "orion/prefs.hpp"
#include "orion/steamgriddb.hpp"

#include <atomic>
#include <chrono>
#include <cstdint>
#include <string>
#include <thread>
#include <vector>

namespace hui::looks
{

inline constexpr const char *kXeniaManagerBase =
    "https://raw.githubusercontent.com/xenia-manager/x360db/main/";

// An Xbox 360 game as the worker needs it: its title ID, and whether it
// came with a cover (then only its name is looked up).
struct XeniaWant
{
    std::string id;
    bool keep_cover = false;
};

// The titles known by a title ID (eight hex digits).
std::vector<XeniaWant> xenia_wants(const library::Library &library);

// Gives games the catalogue's names, from what the fetcher kept
// (<state>/xeniamanager/names.tsv). As launchbox::apply_known: it is the name
// the game came with that changes, so a name the player gave stays. The
// titles whose name changed.
int apply_xenia_names(library::Library &library);

// The catalogue's name for a title ID, from what the fetcher kept.
std::string xenia_name(const std::string &state_dir, const std::string &id);

// Looks the wanted games up in the catalogue (fetched only when one of them
// was never looked up) and, while Xenia Manager is a source (prefs.xenia_on),
// saves <state>/xeniamanager-art/<ID>.png for what no source above it has.
// Each run says what it did in <state>/xeniamanager/last-run.txt.
class XeniaFetcher
{
  public:
    explicit XeniaFetcher(orion::HttpGetWith get,
                          std::chrono::milliseconds pace = std::chrono::milliseconds(250));
    ~XeniaFetcher();
    XeniaFetcher(const XeniaFetcher &) = delete;
    XeniaFetcher &operator=(const XeniaFetcher &) = delete;

    // False while a run is going. refresh: everything is looked up again.
    bool start(std::string state_dir, std::vector<XeniaWant> wants, orion::LibraryPrefs prefs,
               bool refresh, bool again = false);
    bool running() const
    {
        return running_.load();
    }
    // True when names or covers arrived since the last call.
    bool take_new();
    void stop()
    {
        stopping_ = true;
    }
    // As CoverFetcher::hold.
    void hold(bool held)
    {
        held_ = held;
    }
    void wait();

  private:
    void run(std::string state_dir, std::vector<XeniaWant> wants, orion::LibraryPrefs prefs,
             bool refresh, bool again);

    orion::HttpGetWith get_;
    std::chrono::milliseconds pace_;
    std::thread worker_;
    std::atomic<bool> running_{false};
    std::atomic<bool> stopping_{false};
    std::atomic<bool> held_{false};
    std::atomic<int> saved_{0};
    int taken_ = 0;
};

} // namespace hui::looks
