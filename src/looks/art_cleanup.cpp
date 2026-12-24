// Dashboard looks - Pictures left behind: gone games' covers, Choose picture's downloads.
// Copyright (C) 2026 mfrafael
// SPDX-License-Identifier: GPL-3.0-or-later

#include "looks/art_cleanup.hpp"

#include "core/save_file.hpp"

#include <cstdio>
#include <set>
#include <sys/stat.h>
#include <thread>
#include <unistd.h>
#include <utility>

namespace hui::looks
{

Leftovers find_leftovers(const std::string &state_dir, const std::vector<library::Title> &titles)
{
    std::set<std::string> kept;
    for (const library::Title &title : titles)
        kept.insert(title.id);
    Leftovers found;
    std::set<std::string> gone;
    for (const char *folder : {"launchbox-art", "steamgriddb-art", "xeniamanager-art", "custom-art"})
    {
        for (const char *under : {"", "/square"})
        {
            const std::string path = state_dir + "/" + folder + under;
            // save::list_directory, not readdir: readdir lists nothing on
            // the console's /data.
            for (const save::DirectoryEntry &entry : save::list_directory(path))
            {
                if (entry.directory || entry.name.rfind("rom-", 0) != 0)
                    continue;
                const std::string id = entry.name.substr(0, entry.name.find('.'));
                if (kept.count(id) != 0)
                    continue;
                const std::string file = path + "/" + entry.name;
                struct stat info{};
                if (::stat(file.c_str(), &info) == 0)
                    found.bytes += static_cast<std::uint64_t>(info.st_size);
                found.files.push_back(file);
                gone.insert(id);
            }
        }
    }
    found.titles = static_cast<int>(gone.size());
    return found;
}

void Cleaner::start(Leftovers leftovers)
{
    if (busy())
        return;
    job_ = std::make_shared<Job>();
    job_->leftovers = std::move(leftovers);
    std::thread(
        [job = job_]
        {
            for (const std::string &file : job->leftovers.files)
            {
                ::unlink(file.c_str());
                ++job->done;
            }
            job->finished = true;
        })
        .detach();
}

bool Cleaner::busy() const
{
    return job_ != nullptr && !job_->finished;
}

int Cleaner::done() const
{
    return job_ == nullptr ? 0 : job_->done.load();
}

int Cleaner::total() const
{
    return job_ == nullptr ? 0 : static_cast<int>(job_->leftovers.files.size());
}

std::string leftovers_text(const Leftovers &leftovers)
{
    const double megabytes = static_cast<double>(leftovers.bytes) / 1e6;
    char size[32];
    std::snprintf(size, sizeof size, megabytes < 10.0 ? "%.1f MB" : "%.0f MB", megabytes);
    return std::to_string(leftovers.titles) + (leftovers.titles == 1 ? " game" : " games") +
           " \xC2\xB7 " + size;
}

void forget_picks(const std::string &state_dir)
{
    for (const char *folder : {"launchbox-pick", "steamgriddb-pick", "xeniamanager-pick"})
    {
        const std::string path = state_dir + "/" + folder;
        for (const save::DirectoryEntry &entry : save::list_directory(path))
        {
            if (!entry.directory)
                ::unlink((path + "/" + entry.name).c_str());
        }
    }
}

} // namespace hui::looks
