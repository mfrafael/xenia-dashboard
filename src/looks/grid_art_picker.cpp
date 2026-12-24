// Dashboard looks - Choose picture's other source: a title's covers on SteamGridDB, fetched.
// Copyright (C) 2026 mfrafael
// SPDX-License-Identifier: GPL-3.0-or-later

#include "looks/grid_art_picker.hpp"

#include "core/save_file.hpp"
#include "looks/launchbox.hpp"

#include <unistd.h>

#include <chrono>
#include <thread>
#include <utility>

namespace hui::looks
{
namespace
{

constexpr std::size_t kMaxPicture = 32u << 20;

std::string picture_file(const std::string &folder, const std::string &id, int n, bool square)
{
    return folder + "/" + id + (square ? "-s" : "-") + std::to_string(n) + ".png";
}

// Another title's pictures go: the folder holds the one being chosen for.
void forget_others(const std::string &folder, const std::string &id)
{
    // save::list_directory, not readdir: readdir lists nothing on the
    // console's /data, which left every title's pictures behind.
    for (const save::DirectoryEntry &entry : save::list_directory(folder))
    {
        if (entry.name.compare(0, id.size() + 1, id + "-") != 0)
            ::unlink((folder + "/" + entry.name).c_str());
    }
}

} // namespace

GridArtPicker::GridArtPicker(orion::HttpGetWith get) : get_(std::move(get))
{
}

GridArtPicker::~GridArtPicker()
{
    // Not waited for: a run ends after its download under way, on its own.
    stop();
}

void GridArtPicker::stop()
{
    if (job_ != nullptr)
        job_->stop = true;
}

void GridArtPicker::wait()
{
    while (runs_->load() > 0)
        std::this_thread::sleep_for(std::chrono::milliseconds(5));
}

void GridArtPicker::start(std::string state_dir, std::string key, std::string id, std::string name,
                          bool square)
{
    stop();
    job_ = std::make_shared<Job>();
    job_->state_dir = std::move(state_dir);
    job_->id = std::move(id);
    job_->square = square;
    launch(std::move(key), std::move(name), square);
}

void GridArtPicker::start_url(std::string state_dir, std::string folder, std::string id,
                              std::string url, bool square, std::string name)
{
    stop();
    job_ = std::make_shared<Job>();
    job_->state_dir = std::move(state_dir);
    job_->folder = std::move(folder);
    job_->id = std::move(id);
    job_->url = std::move(url);
    job_->game = std::move(name);
    launch({}, {}, square);
}

std::string GridArtPicker::matched() const
{
    if (!job_)
        return {};
    const std::lock_guard<std::mutex> lock(job_->mutex);
    return job_->game;
}

void GridArtPicker::launch(std::string key, std::string name, bool square)
{
    static std::atomic<unsigned> runs_ever{0};
    // Its own: a run still ending for the same title has a download too.
    job_->part = "-download-" + std::to_string(++runs_ever) + ".part";
    runs_->fetch_add(1);
    std::thread(
        [job = job_, get = get_, runs = runs_, key = std::move(key), name = std::move(name), square]
        {
            run(*job, get, key, name, square);
            runs->fetch_sub(1);
        })
        .detach();
}

int GridArtPicker::found() const
{
    return job_ == nullptr ? 0 : job_->found.load();
}

std::string GridArtPicker::error() const
{
    if (job_ == nullptr)
        return {};
    const std::lock_guard<std::mutex> lock(job_->mutex);
    return job_->error;
}

int GridArtPicker::first_shape() const
{
    return job_ == nullptr ? 0 : job_->first_shape.load();
}

ArtPicker::State GridArtPicker::state(int n) const
{
    if (job_ == nullptr)
        return ArtPicker::State::waiting;
    const std::lock_guard<std::mutex> lock(job_->mutex);
    if (n < 0 || static_cast<std::size_t>(n) >= job_->states.size())
        return ArtPicker::State::waiting;
    return job_->states[static_cast<std::size_t>(n)];
}

std::string GridArtPicker::file(int n) const
{
    return job_ == nullptr ? std::string()
                           : picture_file(job_->state_dir + "/" + job_->folder, job_->id, n, job_->square);
}

void GridArtPicker::run(Job &job, const orion::HttpGetWith &get, const std::string &key,
                        const std::string &name, bool square)
{
    std::vector<orion::GridCover> covers;
    std::string error;
    if (!job.url.empty())
    {
        covers.push_back({job.url, {}});
        job.first_shape = square ? 0 : 1;
    }
    else
    {
        // Its covers in the shape asked for, then in the other (any may suit).
        std::string game;
        bool asked = orion::find_grid_covers(get, key, name, kMostGridPicks, &covers, &error,
                                             square, &game);
        {
            const std::lock_guard<std::mutex> lock(job.mutex);
            job.game = game;
        }
        job.first_shape = static_cast<int>(covers.size());
        if (asked && !job.stop.load())
        {
            std::vector<orion::GridCover> others;
            if (orion::find_grid_covers(get, key, name, kMostGridPicks, &others, &error, !square))
                covers.insert(covers.end(), others.begin(), others.end());
        }
        if (!asked)
        {
            {
                const std::lock_guard<std::mutex> lock(job.mutex);
                job.error = error;
            }
            job.found = 0;
            return;
        }
    }
    {
        const std::lock_guard<std::mutex> lock(job.mutex);
        job.states.assign(covers.size(), ArtPicker::State::waiting);
    }
    job.found = static_cast<int>(covers.size());
    const std::string folder = job.state_dir + "/" + job.folder;
    save::ensure_directory(folder);
    forget_others(folder, job.id);
    const std::string download = folder + "/" + job.id + job.part;
    for (std::size_t n = 0; n < covers.size() && !job.stop.load(); ++n)
    {
        const std::string saved =
            picture_file(job.state_dir + "/" + job.folder, job.id, static_cast<int>(n), job.square);
        std::string bytes;
        std::string why;
        const bool ok = get(covers[n].url, {}, kMaxPicture, &bytes, &why) &&
                        save::write_atomic(download, std::exchange(bytes, {})).empty() &&
                        launchbox::save_cover(download, saved, &why);
        ::unlink(download.c_str());
        const std::lock_guard<std::mutex> lock(job.mutex);
        job.states[n] = ok ? ArtPicker::State::ready : ArtPicker::State::failed;
    }
}

} // namespace hui::looks
