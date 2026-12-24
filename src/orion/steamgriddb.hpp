// ORION Media Center - SteamGridDB: covers for games the other box art sources lack.
// Copyright (C) 2026 BlackBearReloaded
// Copyright (C) 2026 mfrafael
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include <atomic>
#include <functional>
#include <mutex>
#include <string>
#include <thread>
#include <utility>
#include <string_view>
#include <vector>

namespace hui::orion
{

// SteamGridDB (steamgriddb.com) keeps covers made by its community, for
// games on every system and for homebrew. Its API wants a key, and each
// player brings their own (free, from their profile there): none is built
// into Xiboca. Keys of other services live beside it in <state>/keys.txt:
//
//   # Xiboca's keys for other services, one a line.
//   steamgriddb = 0123456789abcdef0123456789abcdef
//
// Covers come as PNG or JPEG only: the image decoder reads no WebP.

// A key from <state_dir>/keys.txt; empty when there is none.
std::string read_service_key(const std::string &state_dir, std::string_view service);
// Writes (or, empty, removes) a key, keeping the file's other lines. Empty
// when it worked, else why not.
std::string write_service_key(const std::string &state_dir, std::string_view service,
                              std::string_view key);

inline constexpr const char *kSteamGridDb = "steamgriddb";

// One cover: the picture, and a small copy of it.
struct GridCover
{
    std::string url;
    std::string thumb;
};

// What a name is searched by: a ROM's tags ("(USA)", "[!]") and extra
// spaces left out, so "Chrono Trigger (USA) [!]" finds Chrono Trigger.
std::string grid_query(std::string_view name);
// The API's addresses: games by name, and a game's covers (portrait, or
// square for players whose tabs show square icons; PNG or JPEG, still,
// neither NSFW nor joke covers).
std::string grid_search_url(std::string_view name);
std::string grid_covers_url(long long game, bool square = false);
// Its answers: the games' IDs, best first; the covers. False when the answer
// is not a successful one.
// first_name: what the best-matching game is called there.
bool parse_grid_search(std::string_view json, std::vector<long long> *games,
                       std::string *first_name = nullptr);
bool parse_grid_covers(std::string_view json, std::vector<GridCover> *covers);

// Fetches a URL with request headers into *body (at most limit bytes).
using HttpGetWith =
    std::function<bool(const std::string &url, const std::vector<std::string> &headers,
                       std::size_t limit, std::string *body, std::string *error)>;

// Up to `most` covers for a name: the best-matching game's. Blocking (call
// it from a worker thread). False with *error when SteamGridDB could not be
// asked; true with no covers when it knows no such game.
bool find_grid_covers(const HttpGetWith &get, const std::string &key, std::string_view name,
                      std::size_t most, std::vector<GridCover> *covers, std::string *error,
                      bool square = false, std::string *game = nullptr);

} // namespace hui::orion
