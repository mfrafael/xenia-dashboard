// ORION Media Center - A title's details page: its cover, its facts, Play and Favourite.
// Copyright (C) 2026 BlackBearReloaded
// Copyright (C) 2026 mfrafael
// SPDX-License-Identifier: GPL-3.0-or-later

#include "orion/title_details.hpp"

#include "core/i18n.hpp"
#include "core/save_file.hpp"
#include "core/tween.hpp"
#include "orion/drives.hpp"
#include "ui/form.hpp"
#include "ui/motion.hpp"

#include <algorithm>
#include <thread>

#include <sys/stat.h>

namespace hui::orion
{

using i18n::tr;

namespace
{

// A game's folder is thousands of files at most; past this many the size
// shown is what was counted, marked as more.
constexpr int kMostFiles = 60000;
// Where on screen the page's sounds come from: its right.
constexpr float kFrom = 1580.0f;

DetailRow row(std::string label, std::string value, int tag = 0)
{
    DetailRow item;
    item.label = std::move(label);
    item.value = std::move(value);
    item.tag = tag;
    return item;
}

DetailRow header(std::string label)
{
    DetailRow item;
    item.label = std::move(label);
    item.header = true;
    return item;
}

} // namespace

std::vector<DetailRow> title_detail_rows(const TitleFacts &facts, const std::string &size)
{
    std::vector<DetailRow> items;
    DetailRow play = row(tr("Play"), "", kDetailsPlay);
    play.focusable = true;
    items.push_back(play);
    DetailRow star = row(facts.favourite ? tr("Remove from Favorites") : tr("Add to Favorites"), "",
                         kDetailsFavourite);
    star.focusable = true;
    items.push_back(star);
    const auto add = [&](const char *label, const std::string &value, int tag = 0)
    {
        if (!value.empty())
            items.push_back(row(tr(label), value, tag));
    };
    items.push_back(header(tr("About")));
    add(i18n::marked("Title ID"), facts.id);
    add(i18n::marked("File"), facts.file);
    add(i18n::marked("Version"), facts.version);
    add(i18n::marked("Kind"), facts.kind);
    add(i18n::marked("Plays with"), facts.plays_with);
    add(i18n::marked("Release date"), facts.released);
    items.push_back(header(tr("Where it is")));
    add(i18n::marked("Kept as"), facts.kept_as);
    add(i18n::marked("Drive"), facts.drive);
    add(i18n::marked("Size"), size, kDetailsSize);
    add(i18n::marked("Path"), facts.path);
    items.push_back(header(tr("Play history")));
    add(i18n::marked("Played for"),
        facts.play_time.empty() ? tr("Not played yet") : facts.play_time);
    add(i18n::marked("Last played"), facts.last_played);
    add(i18n::marked("Added"), facts.added);
    return items;
}

std::uint64_t folder_bytes(const std::string &path, int max_entries, bool *complete)
{
    std::uint64_t bytes = 0;
    int seen = 0;
    *complete = true;
    // Xiboca's own listing: opendir is not in the console's runtime (getdents
    // is, and save::list_directory uses it there).
    std::vector<std::string> todo = {path};
    while (!todo.empty())
    {
        const std::string folder = std::move(todo.back());
        todo.pop_back();
        for (const save::DirectoryEntry &entry : save::list_directory(folder))
        {
            if (entry.name == "." || entry.name == "..")
                continue;
            if (++seen > max_entries)
            {
                *complete = false;
                return bytes;
            }
            const std::string full = folder + "/" + entry.name;
            if (entry.directory)
            {
                todo.push_back(full);
                continue;
            }
            struct stat info = {};
            if (::stat(full.c_str(), &info) == 0 && S_ISREG(info.st_mode))
                bytes += static_cast<std::uint64_t>(info.st_size);
        }
    }
    return bytes;
}

void TitleDetails::open(TitleFacts facts, ui::Feedback &feedback)
{
    preview(std::move(facts));
    focus_ = 0;
    open_ = true;
    if (facts_.folder && !facts_.path.empty())
    {
        // Added up beside the screen; "…" until then.
        count_ = std::make_shared<Count>();
        std::thread(
            [count = count_, path = facts_.path]()
            {
                bool complete = true;
                count->bytes = folder_bytes(path, kMostFiles, &complete);
                count->complete = complete;
                count->done = true;
            })
            .detach();
    }
    feedback.play(audio::Cue::modal_open, 1.0f, ui::pan_for_x(kFrom));
}

void TitleDetails::preview(TitleFacts facts)
{
    facts_ = std::move(facts);
    count_.reset();
    std::string size;
    struct stat info = {};
    if (facts_.folder && !facts_.path.empty())
        size = "…";
    else if (!facts_.path.empty() && ::stat(facts_.path.c_str(), &info) == 0 &&
             S_ISREG(info.st_mode))
        size = format_bytes(static_cast<std::uint64_t>(info.st_size));
    else if (facts_.bytes > 0)
        size = format_bytes(facts_.bytes);
    rows_ = title_detail_rows(facts_, size);
}

void TitleDetails::close(ui::Feedback &feedback)
{
    if (!open_)
        return;
    open_ = false;
    feedback.play(audio::Cue::modal_close, 1.0f, ui::pan_for_x(kFrom));
}

DetailRow *TitleDetails::tagged(int tag)
{
    const auto at = std::find_if(rows_.begin(), rows_.end(),
                                 [tag](const DetailRow &one) { return one.tag == tag; });
    return at != rows_.end() ? &*at : nullptr;
}

void TitleDetails::set_favourite(bool favourite)
{
    facts_.favourite = favourite;
    if (DetailRow *star = tagged(kDetailsFavourite))
        star->label = favourite ? tr("Remove from Favorites") : tr("Add to Favorites");
}

TitleDetails::Choice TitleDetails::handle(const InputFrame &input, ui::Feedback &feedback)
{
    if (!open_)
        return Choice::none;
    if (input.is_pressed(Action::back))
    {
        close(feedback);
        return Choice::closed;
    }
    if (input.nav != Direction::none)
    {
        const int step = input.nav == Direction::down ? 1 : input.nav == Direction::up ? -1 : 0;
        const int to = focus_ + step;
        const int count = static_cast<int>(rows_.size());
        if (step == 0 || to < 0 || to >= count || !rows_[static_cast<std::size_t>(to)].focusable)
        {
            ui::refuse(feedback, input, kFrom);
            return Choice::none;
        }
        focus_ = to;
        const float along = static_cast<float>(to) / static_cast<float>(count);
        feedback.play(audio::Cue::focus, tween::lerp(1.05f, 0.95f, along), ui::pan_for_x(kFrom));
        return Choice::none;
    }
    if (!input.is_pressed(Action::confirm) || focus_ >= static_cast<int>(rows_.size()))
        return Choice::none;
    feedback.play(audio::Cue::select, 1.0f, ui::pan_for_x(kFrom));
    const int tag = rows_[static_cast<std::size_t>(focus_)].tag;
    return tag == kDetailsPlay        ? Choice::play
           : tag == kDetailsFavourite ? Choice::favourite
                                      : Choice::none;
}

void TitleDetails::update()
{
    if (count_ == nullptr || !count_->done.load())
        return;
    if (DetailRow *size = tagged(kDetailsSize))
        size->value = format_bytes(count_->bytes.load()) + (count_->complete.load() ? "" : "+");
    count_.reset();
}

} // namespace hui::orion
