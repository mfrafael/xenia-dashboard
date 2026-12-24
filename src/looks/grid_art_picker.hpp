// Dashboard looks - Choose picture's other source: a title's covers on SteamGridDB, fetched.
// Copyright (C) 2026 mfrafael
// SPDX-License-Identifier: GPL-3.0-or-later
//
// The owner keeps LaunchBox's cover as the usual one; when it is not to his
// liking (a title in another script on it, say), SteamGridDB's are the
// alternative. Like ArtPicker, the pictures are saved one after another as
// <state>/steamgriddb-pick/<ID>-<n>.png (launchbox::kCoverSize on a side),
// so More shows and keeps them the same way; another title's are deleted
// as the picker starts on a new one.
//
//   GridArtPicker picker(http_get_with);
//   picker.start(state_dir, key, "PPSA00012", "Quiet Bay", square);
//   ...every frame:
//   if (picker.state(n) == ArtPicker::State::ready) show picker.file(n);

#pragma once

#include "looks/art_picker.hpp"
#include "orion/steamgriddb.hpp"

#include <atomic>
#include <cstddef>
#include <memory>
#include <mutex>
#include <string>
#include <vector>

namespace hui::looks
{

// A dozen is plenty to choose from, and each is a full download.
inline constexpr std::size_t kMostGridPicks = 12;

class GridArtPicker
{
  public:
    explicit GridArtPicker(orion::HttpGetWith get);
    ~GridArtPicker();
    GridArtPicker(const GridArtPicker &) = delete;
    GridArtPicker &operator=(const GridArtPicker &) = delete;

    // Starts on a title (square: a system shown square). A run before it is
    // told to stop and left to end on its own, after the download under
    // way: the UI thread never waits for one.
    void start(std::string state_dir, std::string key, std::string id, std::string name,
               bool square);
    // One picture whose address is already known (Xenia Manager's box art),
    // kept in <state>/<folder> the same way. A square list starts elsewhere:
    // it is a portrait cover.
    void start_url(std::string state_dir, std::string folder, std::string id, std::string url,
                   bool square, std::string name = {});
    void stop();
    // Waits for every run this picker started to end (tests).
    void wait();

    // What the source calls the game its covers are of; empty while unknown.
    std::string matched() const;
    // -1 while SteamGridDB is asked, then how many covers it offered.
    int found() const;
    // How many of them, the first ones, are in the shape asked for; known
    // once found() is.
    int first_shape() const;
    // Why it found nothing it could ask for ("no SteamGridDB key", a
    // network error); empty otherwise.
    std::string error() const;
    ArtPicker::State state(int n) const;
    std::string file(int n) const;

  private:
    struct Job
    {
        std::string state_dir;
        std::string folder = "steamgriddb-pick";
        std::string url; // one known picture: nothing is searched for
        std::string id;
        std::string part;    // this run's download file, after the ID
        bool square = false; // square covers first, kept as <ID>-s<n>.png
        std::atomic<bool> stop{false};
        std::atomic<int> found{-1};
        std::atomic<int> first_shape{0};
        std::mutex mutex;
        std::vector<ArtPicker::State> states; // under mutex
        std::string error;                    // under mutex
        std::string game;                     // under mutex
    };
    static void run(Job &job, const orion::HttpGetWith &get, const std::string &key,
                    const std::string &name, bool square);

    void launch(std::string key, std::string name, bool square);

    orion::HttpGetWith get_;
    std::shared_ptr<Job> job_;
    std::shared_ptr<std::atomic<int>> runs_ = std::make_shared<std::atomic<int>>(0);
};

} // namespace hui::looks
