// Dashboard looks - Pictures left behind: gone games' covers, Choose picture's downloads.
// Copyright (C) 2026 mfrafael
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "library/library.hpp"

#include <atomic>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace hui::looks
{

// The covers of emulated games no longer in the library (Settings, Metadata,
// Clean up pictures): in LaunchBox's, SteamGridDB's and the player's own
// folders, square ones too. Only emulated games ("rom-"): the installed
// games join the library a little after start-up, and a drive that is not
// there yet empties it of ROMs only, which the player sees in the count
// before deleting anything.
struct Leftovers
{
    std::vector<std::string> files;
    int titles = 0;
    std::uint64_t bytes = 0;
};
Leftovers find_leftovers(const std::string &state_dir, const std::vector<library::Title> &titles);

// Deletes them behind the screen: a file takes the console about 10 ms, and
// hundreds of them held the picture for seconds. Closing the page, or the
// app's look, lets it finish.
class Cleaner
{
  public:
    void start(Leftovers leftovers);
    bool busy() const;
    int done() const;
    int total() const;

  private:
    struct Job
    {
        Leftovers leftovers;
        std::atomic<int> done{0};
        std::atomic<bool> finished{false};
    };
    std::shared_ptr<Job> job_;
};

// "12 games · 340 MB".
std::string leftovers_text(const Leftovers &leftovers);

// Choose picture's downloads, kept only while choosing: emptied at start-up,
// when nothing is choosing.
void forget_picks(const std::string &state_dir);

} // namespace hui::looks
