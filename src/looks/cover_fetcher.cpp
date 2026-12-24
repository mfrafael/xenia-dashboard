// ORION Media Center - The looks' covers fetched from LaunchBox on a thread of their own.
// Copyright (C) 2026 BlackBearReloaded
// Copyright (C) 2026 mfrafael
// SPDX-License-Identifier: GPL-3.0-or-later

#include "looks/cover_fetcher.hpp"

#include "core/i18n.hpp"
#include "core/save_file.hpp"
#include "library/art_match.hpp"
#include "library/icon.hpp"
#include "platform/system.hpp"
#include "platform/zip_stream.hpp"
#include "third_party/stb/image.h"

#include <algorithm>
#include <ctime>
#include <set>
#include <sys/stat.h>
#include <unistd.h>

namespace hui::looks
{
namespace
{

constexpr std::size_t kMaxDatabase = 400u << 20; // about 110 MB in 2026
constexpr std::size_t kMaxIndex = 32u << 20;
constexpr std::size_t kMaxPicture = 32u << 20;
// What the covers on disk are: a change in how they are saved (1024-pixel
// PNGs since 2) has the old ones fetched again.
constexpr const char *kArtVersion = "2";
constexpr std::time_t kIndexAge = 30 * 24 * 3600; // LaunchBox's own pace is weekly

bool exists(const std::string &path)
{
    struct stat info{};
    return ::stat(path.c_str(), &info) == 0;
}

// The other pictures a player can ask for: where each is saved, and how a
// title LaunchBox has none of is noted in misses.txt ("disc:<ID>\t<name>").
struct OtherKind
{
    bool launchbox::FetchChoices::*wanted;
    const char *folder;
    std::vector<std::string> launchbox::Match::*files;
};
constexpr OtherKind kOthers[] = {
    {&launchbox::FetchChoices::discs, launchbox::kDiscFolder, &launchbox::Match::discs},
    {&launchbox::FetchChoices::carts, launchbox::kCartFolder, &launchbox::Match::carts},
    {&launchbox::FetchChoices::square, launchbox::kSquareFolder, &launchbox::Match::squares},
};

// A miss is of a title under one name: renamed, it is asked again.
std::string miss_of(const launchbox::Want &want, const std::string &kind = "")
{
    const std::string name = want.names.empty() ? "" : want.names.front();
    const std::string other = library::other_numerals(name);
    return (kind.empty() ? "" : kind + ":") + want.id + "\t" + name +
           (other.empty() ? "" : "\t" + other);
}

// Whether a title still wants something LaunchBox was not already found
// without: its cover, or a picture of another kind the player asked for.
bool wants_more(const std::string &art, const launchbox::Want &want,
                const launchbox::FetchChoices &choices, const std::set<std::string> &misses)
{
    if (choices.again && !want.keep_cover)
        return true;
    // A game that came with its cover is still asked when it was released.
    if (want.keep_cover && misses.count(miss_of(want)) == 0 &&
        launchbox::read_known(art.substr(0, art.rfind('/')), want.id).released.empty())
        return true;
    if (want.keep_cover || launchbox::complete(art, want.id, launchbox::FetchChoices{}))
    {
        for (const OtherKind &kind : kOthers)
        {
            if (choices.*kind.wanted &&
                (choices.again || !exists(art + "/" + kind.folder + "/" + want.id + ".png")) &&
                misses.count(miss_of(want, kind.folder)) == 0)
                return true;
        }
        return false;
    }
    return misses.count(miss_of(want)) == 0;
}

// The first of a title's pictures that downloads and reads, saved as <to>.
bool fetch_first(const std::vector<std::string> &pictures, const std::string &download,
                 const std::string &to, std::string *why)
{
    std::string error;
    for (const std::string &picture : pictures)
    {
        if (!sys::http_download(launchbox::kImageBase + picture, download, kMaxPicture, &error))
        {
            *why = error;
            continue;
        }
        if (launchbox::save_cover(download, to, why))
        {
            ::unlink(download.c_str());
            return true;
        }
    }
    ::unlink(download.c_str());
    return false;
}

bool young(const std::string &path)
{
    struct stat info{};
    return ::stat(path.c_str(), &info) == 0 && std::time(nullptr) - info.st_mtime < kIndexAge;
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

} // namespace

CoverFetcher::~CoverFetcher()
{
    wait();
}

bool CoverFetcher::start(std::string state_dir, std::vector<launchbox::Want> wants,
                         launchbox::FetchChoices choices)
{
    if (running_.load())
        return false;
    wait();
    running_ = true;
    done_ = total_ = 0;
    worker_ =
        std::thread([this, state_dir = std::move(state_dir), wants = std::move(wants),
                     choices]() mutable { run(std::move(state_dir), std::move(wants), choices); });
    return true;
}

bool CoverFetcher::take_new()
{
    const int saved = saved_.load();
    if (saved == taken_)
        return false;
    // While a run goes, at most once a second (each time reloads the
    // library's pictures); then whatever is left at its end.
    const std::int64_t now = sys::monotonic_us();
    if (running_.load() && now - taken_at_ < 1'000'000)
        return false;
    taken_ = saved;
    taken_at_ = now;
    return true;
}

void CoverFetcher::rest_while_held() const
{
    while (held_.load())
        sys::sleep_us(50'000);
}

void CoverFetcher::wait()
{
    held_ = false;
    if (worker_.joinable())
        worker_.join();
}

void CoverFetcher::run(std::string state_dir, std::vector<launchbox::Want> wants,
                       launchbox::FetchChoices choices)
{
    const std::string folder = state_dir + "/launchbox";
    const std::string art = state_dir + "/launchbox-art";
    save::ensure_directory(state_dir);
    save::ensure_directory(folder);
    save::ensure_directory(art);
    for (const OtherKind &kind : kOthers)
    {
        if (choices.*kind.wanted)
            save::ensure_directory(art + "/" + kind.folder);
    }
    if (std::string version;
        !save::read_file(folder + "/art-version.txt", &version, 64) || version != kArtVersion)
    {
        for (const save::DirectoryEntry &entry : save::list_directory(art))
        {
            if (!entry.directory)
                ::unlink((art + "/" + entry.name).c_str());
        }
        ::unlink((folder + "/misses.txt").c_str());
        save::write_atomic(folder + "/art-version.txt", kArtVersion);
    }
    const std::string index_path = folder + "/index.tsv";
    const std::string misses_path = folder + "/misses.txt";
    std::string report;
    std::string error;

    // Only titles with no cover yet and not already missed send anything.
    std::set<std::string> misses = read_lines(misses_path);
    if (choices.again)
        misses.clear(); // all of them asked about
    std::vector<launchbox::Want> open;
    for (const launchbox::Want &want : wants)
    {
        if (wants_more(art, want, choices, misses))
            open.push_back(want);
    }
    const std::vector<std::string> platforms = launchbox::platforms_of(open);

    // One index in memory at a time, Choose picture's included.
    std::unique_lock<std::mutex> one(launchbox::index_lock(), std::defer_lock);
    if (!open.empty())
        one.lock();
    launchbox::Index index;
    std::string text;
    if (!open.empty() && save::read_file(index_path, &text, kMaxIndex))
        index.load(text, open); // only theirs: it stays until the last download
    std::string().swap(text);   // its room back, not only its length
    bool fresh = false;
    if (!open.empty() && (!young(index_path) || !index.covers(platforms)))
    {
        // A new index: every title LaunchBox had nothing for is asked again,
        // whatever platform it is on (the database grows).
        // The console's own platforms always: its installed games join the
        // library a little after the rest, and must not cost a second index.
        std::vector<std::string> wanted = launchbox::platforms_of(wants);
        for (const char *own : {launchbox::kPs5Platform, launchbox::kPs4Platform})
        {
            if (std::find(wanted.begin(), wanted.end(), own) == wanted.end())
                wanted.emplace_back(own);
        }
        // The old index goes first: the heap is fixed, and the new one is
        // built beside nothing. A run whose rebuild fails then matches
        // nothing, so no picture is put down as missing against an index
        // that never listed its kind.
        index = launchbox::Index{};
        sys::notify(i18n::tr("Downloading the LaunchBox database (about 110 MB)"));
        sys::log("[LOOKS] LaunchBox: fetching the database for %zu platforms", wanted.size());
        const std::string zip = folder + "/Metadata.zip";
        std::string built;
        int games = 0;
        bool read = false;
        {
            // Scoped: the builder's games are let go before the index
            // is read back from its text.
            launchbox::IndexBuilder builder(wanted);
            const auto feed = [this, &builder](std::string_view chunk)
            {
                rest_while_held();
                builder.feed(chunk);
                return true;
            };
            if (!sys::http_download(launchbox::kMetadataUrl, zip, kMaxDatabase, &error))
                report += "database download failed: " + error + "\n";
            else
            {
                sys::notify(i18n::tr("Reading the LaunchBox database (a minute or two)"));
                read = sys::read_zip_entry(zip, launchbox::kMetadataEntry, feed, &error);
                if (!read)
                    report += "database unreadable: " + error + "\n";
                // MAME's set names, only for Arcade; a set without its name
                // only misses its cover, so a failure here is reported and
                // passed over.
                else if (std::find(wanted.begin(), wanted.end(), launchbox::kArcadePlatform) !=
                             wanted.end() &&
                         !sys::read_zip_entry(zip, launchbox::kMameEntry, feed, &error))
                    report += "MAME names unreadable: " + error + "\n";
            }
            if (read)
            {
                built = builder.finish();
                games = builder.games();
            }
        }
        if (read)
        {
            const std::string written = save::write_atomic(index_path, built);
            if (!written.empty())
                report += "index not saved: " + written + "\n";
            index.load(built, wants);
            std::string().swap(built);
            misses.clear();
            fresh = true;
            report += "index: " + std::to_string(games) + " games, " +
                      std::to_string(index.size()) + " names\n";
        }
        ::unlink(zip.c_str());
        // Everything wanted is asked again with a new index.
        if (fresh)
        {
            open.clear();
            for (const launchbox::Want &want : wants)
            {
                if (wants_more(art, want, choices, misses))
                    open.push_back(want);
            }
        }
    }

    int saved = 0;
    int missed = 0;
    int failed = 0;
    if (index.size() > 0)
    {
        // What to download: (title, its pictures best first, where it goes).
        struct Fetch
        {
            const launchbox::Want *want;
            std::vector<std::string> pictures;
            std::string to;
        };
        std::vector<Fetch> found;
        for (const launchbox::Want &want : open)
        {
            launchbox::Match match = index.match(want);
            if (want.keep_cover && !match.released.empty())
                save::write_atomic(art + "/" + want.id + ".txt", launchbox::known_line(match));
            if (match.pictures.empty())
            {
                misses.insert(miss_of(want));
                ++missed;
                continue;
            }
            // What the looks say about it: its release, who made it and, for a
            // MAME set, its game's name.
            if (!want.keep_cover)
                save::write_atomic(art + "/" + want.id + ".txt", launchbox::known_line(match));
            if (want.keep_cover && match.released.empty())
                misses.insert(miss_of(want));
            if (!want.keep_cover && (choices.again || !exists(art + "/" + want.id + ".png")))
                found.push_back({&want, match.pictures, art + "/" + want.id + ".png"});
            for (const OtherKind &kind : kOthers)
            {
                const std::string to = art + "/" + kind.folder + "/" + want.id + ".png";
                if (!(choices.*kind.wanted) || (!choices.again && exists(to)))
                    continue;
                if ((match.*kind.files).empty())
                    misses.insert(miss_of(want, kind.folder));
                else
                    found.push_back({&want, match.*kind.files, to});
            }
        }
        if (!found.empty())
            sys::notify(i18n::trf("Downloading {0} pictures from LaunchBox",
                                  {std::to_string(found.size())}));
        const std::string download = folder + "/download.part";
        int done = 0;
        total_ = static_cast<int>(found.size());
        for (const Fetch &fetch : found)
        {
            rest_while_held();
            std::string why;
            const bool ok = fetch_first(fetch.pictures, download, fetch.to, &why);
            if (ok)
            {
                ++saved;
                saved_.fetch_add(1);
            }
            else
            {
                ++failed;
                report += fetch.want->id + ": " + why + "\n";
            }
            // Where it is, now and then: the console's notifications are
            // the only window a thread has.
            ++done;
            done_ = done;
            if (done % 25 == 0 && done < static_cast<int>(found.size()))
                sys::notify(i18n::trf("Covers from LaunchBox: {0} of {1}",
                                      {std::to_string(done), std::to_string(found.size())}));
        }
        save::write_atomic(misses_path, join_lines(misses));
        // New details alone also show: the looks read them as they rebuild.
        if (open.size() > static_cast<std::size_t>(missed))
            saved_.fetch_add(1);
    }
    report = "asked " + std::to_string(open.size()) + ", saved " + std::to_string(saved) +
             ", not on LaunchBox " + std::to_string(missed) + ", failed " + std::to_string(failed) +
             "\n" + report;
    save::write_atomic(folder + "/last-run.txt", report);
    sys::log("[LOOKS] LaunchBox: %s", report.c_str());
    if (fresh || saved > 0)
        sys::notify(i18n::trf("{0} pictures from LaunchBox", {std::to_string(saved)}));
    running_ = false;
}

} // namespace hui::looks
