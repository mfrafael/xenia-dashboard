// Dashboard looks - Xenia Manager's catalogue: Xbox 360 games' names and box art.
// Copyright (C) 2026 mfrafael
// SPDX-License-Identifier: GPL-3.0-or-later

#include "looks/xenia_manager.hpp"

#include "core/i18n.hpp"
#include "core/save_file.hpp"
#include "library/json.hpp"
#include "looks/launchbox.hpp"
#include "looks/metadata_sources.hpp"
#include "platform/system.hpp"

#include <map>
#include <set>
#include <unistd.h>
#include <utility>

namespace hui::looks
{
namespace
{

constexpr std::size_t kMaxCatalogue = 16u << 20;
constexpr std::size_t kMaxPicture = 8u << 20;
constexpr std::size_t kMaxNames = 1u << 20;
constexpr const char *kFolder = "xeniamanager";
constexpr const char *kArt = "xeniamanager-art";
constexpr int kFailuresInARow = 5;

bool title_id(const std::string &id)
{
    return id.size() == 8 && id.find_first_not_of("0123456789ABCDEF") == std::string::npos;
}

std::vector<std::string> lines_of(const std::string &path)
{
    std::vector<std::string> lines;
    std::string text;
    if (!save::read_file(path, &text, kMaxNames))
        return lines;
    for (std::size_t start = 0; start < text.size();)
    {
        const std::size_t end = std::min(text.find('\n', start), text.size());
        if (end > start)
            lines.push_back(text.substr(start, end - start));
        start = end + 1;
    }
    return lines;
}

// ID -> the catalogue's name; "" for one it does not list.
std::map<std::string, std::string> read_names(const std::string &state_dir)
{
    std::map<std::string, std::string> names;
    for (const std::string &line : lines_of(state_dir + "/" + kFolder + "/names.tsv"))
    {
        const std::size_t tab = line.find('\t');
        if (tab != std::string::npos)
            names[line.substr(0, tab)] = line.substr(tab + 1);
    }
    return names;
}

std::string clean(std::string name)
{
    for (char &c : name)
    {
        if (static_cast<unsigned char>(c) < ' ')
            c = ' ';
    }
    const std::size_t from = name.find_first_not_of(' ');
    if (from == std::string::npos)
        return {};
    name = name.substr(from, name.find_last_not_of(' ') - from + 1);
    return name.size() > 200 ? std::string() : name;
}

} // namespace

std::vector<XeniaWant> xenia_wants(const library::Library &library)
{
    std::vector<XeniaWant> wants;
    for (const library::Title &title : library.titles)
    {
        if (!title.pc && title_id(title.id))
            wants.push_back({title.id});
    }
    return wants;
}

std::string xenia_name(const std::string &state_dir, const std::string &id)
{
    std::map<std::string, std::string> names = read_names(state_dir);
    return names[id];
}

int apply_xenia_names(library::Library &library)
{
    const std::map<std::string, std::string> names = read_names(library.state_dir);
    int changed = 0;
    for (library::Title &title : library.titles)
    {
        const auto found = names.find(title.id);
        if (title.pc || found == names.end() || found->second.empty())
            continue;
        std::string &came_with = title.own_name.empty() ? title.name : title.own_name;
        if (came_with != found->second)
        {
            came_with = found->second;
            ++changed;
        }
    }
    return changed;
}

XeniaFetcher::XeniaFetcher(orion::HttpGetWith get, std::chrono::milliseconds pace)
    : get_(std::move(get)), pace_(pace)
{
}

XeniaFetcher::~XeniaFetcher()
{
    stop();
    wait();
}

bool XeniaFetcher::start(std::string state_dir, std::vector<XeniaWant> wants,
                         orion::LibraryPrefs prefs, bool refresh, bool again)
{
    if (running_.load())
        return false;
    wait();
    stopping_ = false;
    running_ = true;
    worker_ = std::thread(
        [this, state_dir = std::move(state_dir), wants = std::move(wants),
         prefs = std::move(prefs), refresh, again]() mutable
        { run(std::move(state_dir), std::move(wants), std::move(prefs), refresh, again); });
    return true;
}

bool XeniaFetcher::take_new()
{
    const int saved = saved_.load();
    if (saved == taken_)
        return false;
    taken_ = saved;
    return true;
}

void XeniaFetcher::wait()
{
    held_ = false;
    if (worker_.joinable())
        worker_.join();
}

void XeniaFetcher::run(std::string state_dir, std::vector<XeniaWant> wants,
                       orion::LibraryPrefs prefs, bool refresh, bool again)
{
    const std::string folder = state_dir + "/" + kFolder;
    const std::string art = state_dir + "/" + kArt;
    save::ensure_directory(state_dir);
    save::ensure_directory(folder);
    save::ensure_directory(art);
    const std::string misses_path = folder + "/misses.txt";
    if (refresh || again)
        ::unlink(misses_path.c_str());
    std::map<std::string, std::string> names = read_names(state_dir);
    std::string stopped;

    bool unknown = refresh;
    for (const XeniaWant &want : wants)
        unknown = unknown || !names.contains(want.id);
    if (unknown && !wants.empty())
    {
        std::string body;
        std::string error;
        json::Value root;
        if (!get_(std::string(kXeniaManagerBase) + "games.json", {}, kMaxCatalogue, &body, &error))
            stopped = error;
        else if (!json::parse(body, &root) || !root.is_array())
            stopped = "the catalogue could not be read";
        else
        {
            std::map<std::string, std::string> catalogue;
            for (const json::Value &game : root.elements())
                catalogue[game["id"].string_or("")] = clean(game["title"].string_or(""));
            for (const XeniaWant &want : wants)
            {
                const auto found = catalogue.find(want.id);
                names[want.id] = found == catalogue.end() ? std::string() : found->second;
            }
            std::string text;
            for (const auto &[id, name] : names)
                text += id + "\t" + name + "\n";
            save::write_atomic(folder + "/names.tsv", text);
            saved_.fetch_add(1);
        }
    }

    int saved = 0;
    int failed = 0;
    std::string report;
    if (prefs.xenia_on && stopped.empty())
    {
        std::set<std::string> misses;
        for (const std::string &line : lines_of(misses_path))
            misses.insert(line);
        const std::vector<std::string> order = art_folders(state_dir, prefs, false, true);
        const std::string download = folder + "/download.part";
        int in_a_row = 0;
        for (const XeniaWant &want : wants)
        {
            const std::string to = art + "/" + want.id + ".png";
            if (want.keep_cover || names[want.id].empty() || misses.contains(want.id) ||
                picture_above(order, art, want.id) ||
                (!again && ::access(to.c_str(), F_OK) == 0))
                continue;
            while (held_.load() && !stopping_.load())
                sys::sleep_us(50'000);
            if (stopping_.load())
                break;
            std::string bytes;
            std::string why;
            const std::string url =
                std::string(kXeniaManagerBase) + "titles/" + want.id + "/artwork/boxart.jpg";
            if (get_(url, {}, kMaxPicture, &bytes, &why) &&
                save::write_atomic(download, std::exchange(bytes, {})).empty() &&
                launchbox::save_cover(download, to, &why))
            {
                ++saved;
                saved_.fetch_add(1);
                in_a_row = 0;
            }
            else
            {
                ++failed;
                report += want.id + ": " + why + "\n";
                // The server answered and has no picture: not asked again.
                if (why.find("response code") != std::string::npos)
                {
                    misses.insert(want.id);
                    std::string text;
                    for (const std::string &id : misses)
                        text += id + "\n";
                    save::write_atomic(misses_path, text);
                }
                else if (++in_a_row >= kFailuresInARow)
                {
                    stopped = why;
                    break;
                }
            }
            ::unlink(download.c_str());
            sys::sleep_us(static_cast<std::int64_t>(pace_.count()) * 1000);
        }
        ::unlink(download.c_str());
    }
    std::string head = "saved " + std::to_string(saved) + ", failed " + std::to_string(failed) + "\n";
    if (!stopped.empty())
    {
        head += "stopped: " + stopped + "\n";
        sys::notify("Xenia Manager: " + stopped);
    }
    else if (saved > 0)
        sys::notify(i18n::trf("{0} pictures from Xenia Manager", {std::to_string(saved)}));
    save::write_atomic(folder + "/last-run.txt", head + report);
    sys::log("[LOOKS] Xenia Manager: %s", head.c_str());
    running_ = false;
}

} // namespace hui::looks
