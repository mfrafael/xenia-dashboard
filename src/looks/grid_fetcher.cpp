// Dashboard looks - What other sources lacked, fetched from SteamGridDB on a thread of its own.
// Copyright (C) 2026 mfrafael
// SPDX-License-Identifier: GPL-3.0-or-later

#include "looks/grid_fetcher.hpp"

#include "core/i18n.hpp"
#include "core/save_file.hpp"
#include "looks/content.hpp"
#include "looks/launchbox.hpp"
#include "looks/metadata_sources.hpp"
#include "platform/system.hpp"

#include <algorithm>
#include <set>
#include <sys/stat.h>
#include <unistd.h>
#include <unordered_map>
#include <utility>

namespace hui::looks
{
namespace
{

constexpr std::size_t kMaxPicture = 32u << 20;
constexpr const char *kArt = "steamgriddb-art";
// Failures in a row that end a run: the network is down, not one title.
constexpr int kFailuresInARow = 5;

bool exists(const std::string &path)
{
    struct stat info{};
    return ::stat(path.c_str(), &info) == 0;
}

std::set<std::string> read_lines(const std::string &path)
{
    std::set<std::string> lines;
    std::string text;
    if (!save::read_file(path, &text, 4u << 20))
        return lines;
    std::size_t start = 0;
    while (start < text.size())
    {
        std::size_t end = text.find('\n', start);
        if (end == std::string::npos)
            end = text.size();
        if (end > start)
            lines.insert(text.substr(start, end - start));
        start = end + 1;
    }
    return lines;
}

std::string join_lines(const std::set<std::string> &lines)
{
    std::string text;
    for (const std::string &line : lines)
        text += line + "\n";
    return text;
}

// A miss is of a title under one name: renamed, it is asked again.
std::string miss_of(const GridWant &want, bool square)
{
    return (square ? "square:" : "") + want.id + "\t" + want.name;
}

bool refused(const std::string &error)
{
    return error.find("401") != std::string::npos || error.find("403") != std::string::npos;
}

// What a failed request says to the player: a refused key is theirs to fix.
std::string plain_error(const std::string &error)
{
    return refused(error) ? "the key was refused" : error;
}

} // namespace

bool grid_key_refused(const std::string &state_dir)
{
    return exists(state_dir + "/steamgriddb/refused");
}

void forget_refused_key(const std::string &state_dir)
{
    ::unlink((state_dir + "/steamgriddb/refused").c_str());
}

std::vector<GridWant> grid_wants(const library::Library &library, const orion::LibraryPrefs &prefs)
{
    std::unordered_map<std::string, const library::Title *> by_id;
    for (const library::Title &title : library.titles)
        by_id.emplace(title.id, &title);
    std::vector<GridWant> out;
    for (const launchbox::Want &want : launchbox::wants(library))
    {
        const auto title = by_id.find(want.id);
        if (want.names.empty() || title == by_id.end())
            continue;
        GridWant grid;
        grid.id = want.id;
        grid.keep_cover = want.keep_cover;
        grid.name = want.names.front();
        const std::string system = shape_system(*title->second);
        grid.square = !system.empty() && prefs.square_system(system);
        out.push_back(std::move(grid));
    }
    return out;
}

GridFetcher::GridFetcher(orion::HttpGetWith get, std::chrono::milliseconds pace)
    : get_(std::move(get)), pace_(pace)
{
}

GridFetcher::~GridFetcher()
{
    stop();
    wait();
}

bool GridFetcher::start(std::string state_dir, std::string key, std::vector<GridWant> wants,
                        GridChoices choices, orion::LibraryPrefs prefs, bool refresh)
{
    if (running_.load())
        return false;
    wait();
    stopping_ = false;
    running_ = true;
    worker_ = std::thread(
        [this, state_dir = std::move(state_dir), key = std::move(key), wants = std::move(wants),
         choices, prefs = std::move(prefs), refresh]() mutable
        {
            run(std::move(state_dir), std::move(key), std::move(wants), choices, std::move(prefs),
                refresh);
        });
    return true;
}

bool GridFetcher::take_new()
{
    const int saved = saved_.load();
    if (saved == taken_)
        return false;
    const std::int64_t now = sys::monotonic_us();
    if (running_.load() && now - taken_at_ < 1'000'000)
        return false;
    taken_ = saved;
    taken_at_ = now;
    return true;
}

void GridFetcher::wait()
{
    held_ = false;
    if (worker_.joinable())
        worker_.join();
}

bool GridFetcher::rest() const
{
    constexpr std::chrono::milliseconds kStep{50};
    for (std::chrono::milliseconds left = pace_; left.count() > 0; left -= kStep)
    {
        if (stopping_.load())
            return false;
        std::this_thread::sleep_for(std::min(left, kStep));
    }
    while (held_.load() && !stopping_.load())
        std::this_thread::sleep_for(kStep);
    return !stopping_.load();
}

void GridFetcher::run(std::string state_dir, std::string key, std::vector<GridWant> wants,
                      GridChoices choices, orion::LibraryPrefs prefs, bool refresh)
{
    const std::string folder = state_dir + "/steamgriddb";
    const std::string art = state_dir + "/" + kArt;
    save::ensure_directory(folder);
    save::ensure_directory(art);
    save::ensure_directory(art + "/square");
    const std::string misses_path = folder + "/misses.txt";
    if (refresh || choices.again)
    {
        ::unlink(misses_path.c_str());
        forget_refused_key(state_dir);
    }
    std::set<std::string> misses = read_lines(misses_path);
    const std::vector<std::string> covers_order = art_folders(state_dir, prefs, false, true);
    const std::vector<std::string> square_order = art_folders(state_dir, prefs, true, false);

    // What to ask for: (title, square or not), each once.
    struct Ask
    {
        const GridWant *want;
        bool square;
    };
    std::vector<Ask> asks;
    for (const GridWant &want : wants)
    {
        if (choices.covers && !want.keep_cover && misses.count(miss_of(want, false)) == 0 &&
            !picture_above(covers_order, art, want.id) &&
            (choices.again || !exists(art + "/" + want.id + ".png")))
            asks.push_back({&want, false});
        if (choices.square && misses.count(miss_of(want, true)) == 0 &&
            !picture_above(square_order, art + "/square", want.id) &&
            (choices.again || !exists(art + "/square/" + want.id + ".png")))
            asks.push_back({&want, true});
    }
    if (!asks.empty())
        sys::notify(
            i18n::trf("Looking for {0} pictures on SteamGridDB", {std::to_string(asks.size())}));

    int saved = 0;
    int missed = 0;
    int failed = 0;
    // Every request asks first whether the app is closing, so a stop lands
    // between the search and the covers too.
    const orion::HttpGetWith get = [this](const std::string &url,
                                          const std::vector<std::string> &headers,
                                          std::size_t limit, std::string *body, std::string *error)
    {
        if (stopping_.load())
        {
            *error = "stopped";
            return false;
        }
        return get_(url, headers, limit, body, error);
    };
    std::string report;
    std::string stopped;
    int in_a_row = 0;
    // On disk at once: the app ends without its destructors.
    const auto note_miss = [&](const Ask &ask)
    {
        misses.insert(miss_of(*ask.want, ask.square));
        save::write_atomic(misses_path, join_lines(misses));
        ++missed;
    };
    const std::string download = folder + "/download.part";
    for (const Ask &ask : asks)
    {
        if (!rest())
            break;
        std::vector<orion::GridCover> covers;
        std::string error;
        if (orion::grid_query(ask.want->name).empty())
        {
            note_miss(ask);
            continue;
        }
        if (!orion::find_grid_covers(get, key, ask.want->name, 1, &covers, &error, ask.square))
        {
            // SteamGridDB could not be asked: nothing is known missing. A
            // refused key ends the run (and is remembered); anything else
            // costs this title, unless it keeps happening.
            if (stopping_.load())
                break;
            if (refused(error))
            {
                stopped = plain_error(error);
                save::write_atomic(folder + "/refused", "");
                break;
            }
            ++failed;
            report += ask.want->id + ": " + error + "\n";
            if (++in_a_row >= kFailuresInARow)
            {
                stopped = error;
                break;
            }
            continue;
        }
        in_a_row = 0;
        if (covers.empty())
        {
            note_miss(ask);
            continue;
        }
        if (!rest())
            break;
        std::string bytes;
        std::string why;
        const std::string to = art + (ask.square ? "/square/" : "/") + ask.want->id + ".png";
        if (get(covers.front().url, {}, kMaxPicture, &bytes, &why) &&
            save::write_atomic(download, std::exchange(bytes, {})).empty() &&
            launchbox::save_cover(download, to, &why))
        {
            ++saved;
            saved_.fetch_add(1);
        }
        else
        {
            ++failed;
            report += ask.want->id + ": " + why + "\n";
        }
        ::unlink(download.c_str());
    }
    save::write_atomic(misses_path, join_lines(misses));
    std::string head = "asked " + std::to_string(asks.size()) + ", saved " + std::to_string(saved) +
                       ", not found " + std::to_string(missed) + ", failed " +
                       std::to_string(failed) + "\n";
    if (stopping_.load())
        head += "stopped: the app closed\n";
    else if (!stopped.empty())
    {
        head += "stopped: " + stopped + "\n";
        sys::notify("SteamGridDB: " + stopped);
    }
    else if (saved > 0)
        sys::notify(i18n::trf("{0} pictures from SteamGridDB", {std::to_string(saved)}));
    save::write_atomic(folder + "/last-run.txt", head + report);
    sys::log("[LOOKS] SteamGridDB: %s", head.c_str());
    running_ = false;
}

} // namespace hui::looks
