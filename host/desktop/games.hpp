// Xenia Dashboard - The games the window shows, and why one did not start.
// Copyright (C) 2026 mfrafael
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "library/library.hpp"

#include <cstdint>
#include <string>

namespace hui::desktop
{

// A path with "/" between its parts, as the app reads them (Windows writes
// "\\" too, and takes either).
std::string plain_path(std::string path);

// Whether the computer is set to do without animations: KDE's speed at
// instant, or GTK's animations off, in the config folder given.
bool reduces_motion(const std::string &config);

// Adds the games of a list file, a line each: id, name, cover, game file and
// kind ("native" for a PC game), tabs between. False when none could be read.
bool read_games(const std::string &path, library::Library &titles);

// The whole list, afresh: the file's games, the PC games added here, without
// those removed. True when the file had any.
bool load_titles(const std::string &list, const std::string &data, library::Library &titles);

// A PC game the player added: named after its file, with a picture of the
// same name beside it as its cover.
library::Title pc_title(const std::string &file);

// A picture file chosen on the computer, as the title's own cover
// (<state>/custom-art). "" or why it cannot be used.
std::string use_picture(const std::string &state_dir, const std::string &id,
                        const std::string &file);

// The player took a PC game off the list; its files are not touched. An added
// one leaves <data>/pc-games.txt; one from the 1.x list, which is only read, is
// noted in <data>/pc-removed.txt and dropped on every start.
void forget_game(const std::string &data, const library::Title &title);
void drop_removed(const std::string &data, library::Library &titles);

// What to tell the player before starting; "" when nothing is in the way.
std::string why_cannot_start(const library::Title &title);
// And after it ended: a failure in the first seconds; "" otherwise.
std::string failure_notice(const std::string &name, int code, float seconds);

// A session of a game that ran, from `start` to `end` (seconds since 1970),
// added to <data>/play-log.txt (orion/playtime.hpp reads it).
void record_play(const std::string &data, const std::string &id, std::int64_t start,
                 std::int64_t end);

} // namespace hui::desktop
