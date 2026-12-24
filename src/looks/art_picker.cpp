// Dashboard looks - More's Choose picture: a title's covers in LaunchBox, fetched to choose from.
// Copyright (C) 2026 mfrafael
// SPDX-License-Identifier: GPL-3.0-or-later

#include "looks/art_picker.hpp"

#include "core/save_file.hpp"
#include "platform/system.hpp"

#include <sys/stat.h>
#include <unistd.h>

#include <algorithm>
#include <cstddef>
#include <thread>
#include <utility>

namespace hui::looks
{
namespace
{

constexpr std::size_t kMaxIndex = 32u << 20;
constexpr std::size_t kMaxPicture = 32u << 20;

std::string pick_folder(const std::string &state_dir)
{
    return state_dir + "/launchbox-pick";
}

bool exists(const std::string &path)
{
    struct stat info{};
    return ::stat(path.c_str(), &info) == 0;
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

std::string picture_file(const std::string &state_dir, const std::string &id, int n, bool square)
{
    return pick_folder(state_dir) + "/" + id + (square ? "-s" : "-") + std::to_string(n) + ".png";
}

} // namespace

ArtPicker::~ArtPicker()
{
    stop();
}

void ArtPicker::stop()
{
    if (job_ != nullptr)
        job_->stop = true;
}

void ArtPicker::start(std::string state_dir, launchbox::Want want, bool square)
{
    stop();
    job_ = std::make_shared<Job>();
    job_->state_dir = std::move(state_dir);
    job_->want = std::move(want);
    job_->square = square;
    std::thread([job = job_] { run(job); }).detach();
}

int ArtPicker::found() const
{
    return job_ == nullptr ? 0 : job_->found.load();
}

bool ArtPicker::index_missing() const
{
    return job_ != nullptr && job_->missing.load();
}

int ArtPicker::first_shape() const
{
    return job_ == nullptr ? 0 : job_->first_shape.load();
}

ArtPicker::State ArtPicker::state(int n) const
{
    if (job_ == nullptr)
        return State::waiting;
    const std::lock_guard<std::mutex> lock(job_->mutex);
    if (n < 0 || static_cast<std::size_t>(n) >= job_->states.size())
        return State::waiting;
    return job_->states[static_cast<std::size_t>(n)];
}

std::string ArtPicker::file(int n) const
{
    return job_ == nullptr ? std::string()
                           : picture_file(job_->state_dir, job_->want.id, n, job_->square);
}

void ArtPicker::run(const std::shared_ptr<Job> &job)
{
    std::vector<std::string> pictures;
    {
        // One index in memory at a time (launchbox::index_lock); a run the
        // player has already left does not read it at all.
        const std::lock_guard<std::mutex> one(launchbox::index_lock());
        if (job->stop)
        {
            job->found = 0;
            return;
        }
        std::string text;
        if (job->state_dir.empty() ||
            !save::read_file(job->state_dir + "/launchbox/index.tsv", &text, kMaxIndex))
        {
            job->missing = true;
            job->found = 0;
            return;
        }
        launchbox::Index index;
        index.load(text, {job->want});
        std::string().swap(text);
        // Its fronts, then its Square pictures; square: the other way round.
        // Any of them may be the one the player wants.
        pictures = index.pictures(job->want);
        std::vector<std::string> others = index.match(job->want).squares;
        if (job->square)
            pictures.swap(others);
        job->first_shape = static_cast<int>(pictures.size());
        for (std::string &other : others)
        {
            if (std::find(pictures.begin(), pictures.end(), other) == pictures.end())
                pictures.push_back(std::move(other));
        }
    }
    {
        const std::lock_guard<std::mutex> lock(job->mutex);
        job->states.assign(pictures.size(), State::waiting);
    }
    job->found = static_cast<int>(pictures.size());
    const std::string folder = pick_folder(job->state_dir);
    save::ensure_directory(folder);
    forget_others(folder, job->want.id);
    // Its own: a run still ending for another title has a download of its own.
    const std::string download = folder + "/" + job->want.id + "-download.part";
    for (std::size_t n = 0; n < pictures.size() && !job->stop; ++n)
    {
        const std::string saved =
            picture_file(job->state_dir, job->want.id, static_cast<int>(n), job->square);
        bool ok = exists(saved);
        if (!ok && launchbox::safe_picture_name(pictures[n]))
        {
            std::string why;
            ok = sys::http_download(launchbox::kImageBase + pictures[n], download, kMaxPicture,
                                    &why) &&
                 launchbox::save_cover(download, saved, &why);
            ::unlink(download.c_str());
        }
        const std::lock_guard<std::mutex> lock(job->mutex);
        job->states[n] = ok ? State::ready : State::failed;
    }
}

} // namespace hui::looks
