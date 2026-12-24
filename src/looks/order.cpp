// Dashboard looks - The order the looks show titles in, and R3, which changes it.
// Copyright (C) 2026 mfrafael
// SPDX-License-Identifier: GPL-3.0-or-later

#include "looks/order.hpp"

#include "orion/drives.hpp"
#include "core/i18n.hpp"
#include "core/save_file.hpp"
#include "library/library.hpp"
#include "looks/content.hpp"
#include "orion/playtime.hpp"
#include "orion/sizes.hpp"
#include "ui/fonts.hpp"

#include <sys/stat.h>

#include <algorithm>
#include <ctime>
#include <cctype>
#include <string>
#include <unordered_map>

namespace hui::looks
{
namespace
{

constexpr int kOrders = static_cast<int>(Order::count);
// Long enough to read, short enough to stay out of the way.
constexpr float kShowFor = 1.6f;
constexpr float kFadeFor = 0.25f;

std::string folded(const std::string &text)
{
    std::string out(text);
    for (char &c : out)
        c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return out;
}

// A name as it sorts: "The Last Guardian" with the Ls, as shelves file it.
std::string sort_name(const std::string &name)
{
    std::string out = folded(name);
    if (out.size() > 4 && out.compare(0, 4, "the ") == 0)
        out.erase(0, 4);
    return out;
}

const library::Title *title_of(const library::Library &library, const Entry &entry)
{
    if (entry.title_at < 0 || static_cast<std::size_t>(entry.title_at) >= library.titles.size())
        return nullptr;
    return &library.titles[static_cast<std::size_t>(entry.title_at)];
}

// "<ID>\t<date>" lines (installed.txt) as seconds since 1970.
std::unordered_map<std::string, std::int64_t> read_dates(const std::string &text)
{
    std::unordered_map<std::string, std::int64_t> dates;
    std::size_t start = 0;
    while (start < text.size())
    {
        std::size_t end = text.find('\n', start);
        if (end == std::string::npos)
            end = text.size();
        const std::string_view line(text.data() + start, end - start);
        const std::size_t tab = line.find('\t');
        if (tab != std::string_view::npos && tab > 0)
        {
            const std::int64_t when = orion::parse_date_time(line.substr(tab + 1));
            if (when > 0)
                dates[std::string(line.substr(0, tab))] = when;
        }
        start = end + 1;
    }
    return dates;
}

} // namespace

Order order_of(int setting)
{
    return setting >= 0 && setting < kOrders ? static_cast<Order>(setting) : Order::name;
}

const char *order_name(Order order)
{
    switch (order)
    {
    case Order::name:
        return i18n::marked("Name A–Z");
    case Order::name_reversed:
        return i18n::marked("Name Z–A");
    case Order::installed:
        return i18n::marked("Recently installed");
    case Order::played:
        return i18n::marked("Recently played");
    case Order::largest:
        return i18n::marked("Largest first");
    case Order::system:
        return i18n::marked("System");
    case Order::most:
        return i18n::marked("Most played");
    case Order::count:
        break;
    }
    return i18n::marked("Name A–Z");
}

void sort_entries(const library::Library &library, Order order, std::vector<Entry> &entries)
{
    // By name first ("The" left out), so every other order keeps ties
    // alphabetical. Each name is made ready once, not at every comparison.
    std::vector<std::pair<std::string, std::size_t>> names;
    names.reserve(entries.size());
    for (const Entry &entry : entries)
        names.emplace_back(sort_name(entry.title), names.size());
    std::sort(names.begin(), names.end()); // equal names by their place: stable
    std::vector<Entry> sorted;
    sorted.reserve(entries.size());
    for (const auto &[name, at] : names)
        sorted.push_back(std::move(entries[at]));
    entries = std::move(sorted);
    const auto key = [&](const Entry &entry) { return title_of(library, entry); };
    switch (order)
    {
    case Order::name:
    case Order::count:
        break;
    case Order::name_reversed:
        std::reverse(entries.begin(), entries.end());
        break;
    case Order::installed:
        std::stable_sort(entries.begin(), entries.end(),
                         [&](const Entry &a, const Entry &b)
                         {
                             const library::Title *x = key(a);
                             const library::Title *y = key(b);
                             return (x != nullptr ? x->added : 0) > (y != nullptr ? y->added : 0);
                         });
        break;
    case Order::played:
        std::stable_sort(entries.begin(), entries.end(),
                         [&](const Entry &a, const Entry &b)
                         {
                             const library::Title *x = key(a);
                             const library::Title *y = key(b);
                             return (x != nullptr ? x->last_played : 0) >
                                    (y != nullptr ? y->last_played : 0);
                         });
        break;
    case Order::largest:
        std::stable_sort(entries.begin(), entries.end(),
                         [&](const Entry &a, const Entry &b)
                         {
                             const library::Title *x = key(a);
                             const library::Title *y = key(b);
                             return (x != nullptr ? x->bytes : 0) > (y != nullptr ? y->bytes : 0);
                         });
        break;
    case Order::system:
        std::stable_sort(entries.begin(), entries.end(),
                         [&](const Entry &a, const Entry &b)
                         {
                             const library::Title *x = key(a);
                             const library::Title *y = key(b);
                             if (x == nullptr || y == nullptr)
                                 return x != nullptr;
                             if (x->is_rom() != y->is_rom())
                                 return !x->is_rom();
                             if (x->is_rom())
                                 return folded(x->system) < folded(y->system);
                             return x->platform < y->platform; // PS5, PS4, unknown
                         });
        break;
    case Order::most:
        std::stable_sort(entries.begin(), entries.end(),
                         [&](const Entry &a, const Entry &b)
                         {
                             const library::Title *x = key(a);
                             const library::Title *y = key(b);
                             return (x != nullptr ? x->played_seconds : 0) >
                                    (y != nullptr ? y->played_seconds : 0);
                         });
        break;
    }
}

void apply_system_facts(library::Library &library)
{
    std::string text;
    std::unordered_map<std::string, std::int64_t> installed;
    if (!library.state_dir.empty() &&
        save::read_file(library.state_dir + "/installed.txt", &text, 1u << 20))
        installed = read_dates(text);
    const std::unordered_map<std::string, std::uint64_t> sizes =
        orion::read_sizes(library.state_dir);
    // The app's own record of what it started, and the system's of all.
    std::string log;
    save::read_file("/app0/play-log.txt", &log, 4u << 20); // <self_path> as the app sees it
    orion::PlayLog plays = orion::read_play_log(log);
    std::string system;
    if (!library.state_dir.empty() &&
        save::read_file(library.state_dir + "/system-playtime.txt", &system, 1u << 20))
        orion::merge_system_play_time(system, &plays);

    for (library::Title &title : library.titles)
    {
        if (title.is_rom() || title.source == library::Source::payload)
        {
            // One file: its own size and date, or, still on a network drive,
            // what the drive's list says.
            title.bytes = title.remote_bytes;
            struct stat info = {};
            if (!title.path.empty() && ::stat(title.path.c_str(), &info) == 0 &&
                S_ISREG(info.st_mode))
            {
                title.bytes = static_cast<std::uint64_t>(info.st_size);
                if (title.added == 0)
                    title.added = static_cast<std::int64_t>(info.st_mtime);
            }
            for (std::size_t i = 1; i < title.discs.size(); ++i)
            {
                title.bytes += ::stat(title.discs[i].path.c_str(), &info) == 0
                                   ? static_cast<std::uint64_t>(info.st_size)
                                   : title.discs[i].remote_bytes;
            }
        }
        else
        {
            if (const auto at = installed.find(title.id); at != installed.end())
                title.added = at->second;
            if (const auto at = sizes.find(title.id); at != sizes.end())
                title.bytes = at->second;
        }
        // Games for emulators share no ID with the system; the app's log
        // names them by theirs.
        if (const auto at = plays.find(title.id); at != plays.end())
        {
            title.last_played = at->second.last;
            title.played_seconds = at->second.seconds;
        }
    }
}

std::string order_legend(const Settings &settings)
{
    return i18n::trf("Sort: {0}", {i18n::tr(order_name(order_of(settings.title_order)))});
}

std::string order_reason(Order order, const library::Title &title, std::int64_t now)
{
    switch (order)
    {
    case Order::installed:
    {
        const std::time_t when = static_cast<std::time_t>(title.added);
        std::tm date{};
        if (title.added <= 0 || localtime_r(&when, &date) == nullptr)
            return "";
        return i18n::trf("Installed {0}",
                         {i18n::date_text(date.tm_year + 1900, date.tm_mon + 1, date.tm_mday)});
    }
    case Order::played:
        return title.last_played > 0
                   ? i18n::trf("Last played {0}", {orion::ago_text(title.last_played, now)})
                   : i18n::tr("Never played");
    case Order::most:
        return title.played_seconds > 0
                   ? i18n::trf("Played {0}", {orion::play_time_text(title.played_seconds)})
                   : i18n::tr("Never played");
    case Order::largest:
        return title.bytes > 0 ? orion::format_bytes(title.bytes) : "";
    case Order::name:
    case Order::name_reversed:
    case Order::system:
    case Order::count:
        break;
    }
    return "";
}

bool OrderSwitch::update(app::Context &context, const InputFrame &input, float dt,
                         app::Feedback &feedback)
{
    shown_ = std::max(0.0f, shown_ - dt);
    if (!input.is_pressed(Action::r3))
        return false;
    const int next = (static_cast<int>(order_of(context.settings.title_order)) + 1) % kOrders;
    context.settings.title_order = next;
    context.settings_changed = true;
    shown_ = kShowFor;
    feedback.play(audio::Cue::tab);
    return true;
}

void OrderSwitch::draw(gfx::DrawList &list, const app::Context &context) const
{
    if (shown_ <= 0.0f || context.fonts.semibold.font == nullptr)
        return;
    const float alpha = std::min(1.0f, shown_ / kFadeFor);
    const std::string label = i18n::tr(order_name(order_of(context.settings.title_order)));
    constexpr float kSize = 30.0f;
    constexpr float kPad = 34.0f;
    constexpr float kHeight = 64.0f;
    const float width = context.fonts.semibold.measure(label, kSize) + kPad * 2.0f;
    const gfx::Rect pill = {(1920.0f - width) / 2.0f, 72.0f, width, kHeight};
    list.rounded_rect(pill, kHeight / 2.0f, gfx::Color::rgb(0x000000, 0.72f * alpha));
    ui::text(list, context.fonts.semibold, label, 960.0f, pill.y + 43.0f, kSize,
             gfx::Color::rgb(0xffffff, alpha), gfx::Align::center);
}

} // namespace hui::looks
