// Dashboard looks - What other sources lacked, fetched from SteamGridDB on a thread of its own.
// Copyright (C) 2026 mfrafael
// SPDX-License-Identifier: GPL-3.0-or-later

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

// SteamGridDB asks for no particular pace; this keeps a run of hundreds of
// games polite (two or three requests each).
inline constexpr std::chrono::milliseconds kGridPace{500};

// A title as the worker needs it (a copy: the library changes on the main
// thread): its ID (the picture's file name), the name it is searched by,
// and whether its system is shown square (Settings, Metadata).
struct GridWant
{
    std::string id;
    std::string name;
    bool square = false;
    bool keep_cover = false; // it has one: only the square picture
};

// The titles LaunchBox is asked for (launchbox::wants), searched by the
// library's name.
std::vector<GridWant> grid_wants(const library::Library &library, const orion::LibraryPrefs &prefs);

// Whether SteamGridDB refused the key at the last run (<state>/steamgriddb/
// refused): then nothing is asked until a key is saved or "Fetch now" (a
// refresh, which forgets it too).
bool grid_key_refused(const std::string &state_dir);
void forget_refused_key(const std::string &state_dir);

// What the player asked SteamGridDB for (Settings, Metadata, SteamGridDB).
struct GridChoices
{
    // Downloaded pictures are fetched again, over the ones kept.
    bool again = false;
    bool covers = true;
    bool square = false;
    bool operator==(const GridChoices &) const = default;
};

// Saves <state>/steamgriddb-art/<ID>.png (and square/<ID>.png when Square
// pictures is on: every title, for Blades' card and list) for what no source above SteamGridDB in
// the player's order has (art_folders), one title at a time and kGridPace apart. A title it knows
// nothing of is noted in <state>/steamgriddb/misses.txt and asked again only on a refresh; a run
// that cannot ask (no network, a refused key) ends there and notes nothing. Each run says what it
// did in <state>/steamgriddb/last-run.txt; the key is never written anywhere.
//
//   GridFetcher grid(http_get_with);
//   grid.start("/data/xiboca", key, grid_wants(library, prefs), choices, prefs, false);
//   ...every frame:
//   if (grid.take_new()) apply the pictures again;
class GridFetcher
{
  public:
    explicit GridFetcher(orion::HttpGetWith get, std::chrono::milliseconds pace = kGridPace);
    ~GridFetcher();
    GridFetcher(const GridFetcher &) = delete;
    GridFetcher &operator=(const GridFetcher &) = delete;

    // False while a run is going.
    bool start(std::string state_dir, std::string key, std::vector<GridWant> wants,
               GridChoices choices, orion::LibraryPrefs prefs, bool refresh);
    bool running() const
    {
        return running_.load();
    }
    // True when pictures arrived since the last call (at most once a second
    // while a run goes, and at its end).
    bool take_new();
    // Ends a run after the request under way (the app is closing).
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
    void run(std::string state_dir, std::string key, std::vector<GridWant> wants,
             GridChoices choices, orion::LibraryPrefs prefs, bool refresh);
    // Waits `pace_` in short steps; false when asked to stop meanwhile.
    bool rest() const;

    orion::HttpGetWith get_;
    std::chrono::milliseconds pace_;
    std::thread worker_;
    std::atomic<bool> running_{false};
    std::atomic<bool> stopping_{false};
    std::atomic<bool> held_{false};
    std::atomic<int> saved_{0};
    int taken_ = 0;
    std::int64_t taken_at_ = 0;
};

} // namespace hui::looks
