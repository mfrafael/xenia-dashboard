// Dashboard looks - Where pictures and facts come from: the sources of Settings, Metadata.
// Copyright (C) 2026 mfrafael
// SPDX-License-Identifier: GPL-3.0-or-later

#include "looks/metadata_sources.hpp"

#include "core/i18n.hpp"
#include "core/save_file.hpp"
#include "orion/steamgriddb.hpp"

#include <algorithm>
#include <sys/stat.h>
#include <unordered_set>
#include <utility>

namespace hui::looks
{

using i18n::tr;

namespace
{

enum : int
{
    kUse = 1,
    kCovers,
    kDiscs,
    kSquare,
    kUpdateNow,
};

void launchbox_rows(ui::Form &form, const orion::LibraryPrefs &prefs, const app::Context &)
{
    form.add_toggle(kUse, tr("Use LaunchBox"), prefs.auto_art).description =
        tr("Pictures and facts from the LaunchBox Games Database");
    // Covers are what it is for: always on while it is.
    ui::FormRow &covers = form.add_toggle(kCovers, tr("Covers"), true);
    covers.description = tr("The front of the box: always, while LaunchBox is used");
    covers.disabled = true;
    form.add_toggle(kDiscs, tr("Discs"), prefs.art_discs).description =
        tr("A game's disc, shown as it starts");
    form.add_toggle(kSquare, tr("Square pictures"), prefs.art_square).description =
        tr("For the systems shown square, and Blades' card and list");
    form.add_action(kUpdateNow, tr("Update now")).description =
        tr("Download LaunchBox's database again and look for what was missing");
}

void launchbox_act(const ui::Form &form, int id, orion::LibraryPrefs &prefs, app::Context &context)
{
    switch (id)
    {
    case kUse:
        prefs.auto_art = form.toggle_value(kUse);
        break;
    case kDiscs:
        prefs.art_discs = form.toggle_value(kDiscs);
        break;
    case kSquare:
        prefs.art_square = form.toggle_value(kSquare);
        break;
    case kUpdateNow:
        context.metadata_refresh = true;
        break;
    default:
        break;
    }
}

// SteamGridDB's rows: ids of their own, under the screen's 900s.
enum : int
{
    kGridUse = 1,
    kGridKey,
    kGridCovers,
    kGridSquare,
    kGridFetchNow,
};

static_assert(kGridKey == kGridKeyRow);

void grid_rows(ui::Form &form, const orion::LibraryPrefs &prefs, const app::Context &context)
{
    form.add_toggle(kGridUse, tr("Use SteamGridDB"), prefs.grid_on).description =
        tr("Pictures made by its community, for what the sources above did not find");
    // Only whether there is one: the key itself is never shown.
    const bool has_key =
        !orion::read_service_key(context.library.state_dir, orion::kSteamGridDb).empty();
    {
        ui::FormRow &row = form.add_action(kGridKey, tr("Key"));
        row.text = has_key ? tr("Set") : tr("Not set");
        row.description = tr("Free at steamgriddb.com, in Preferences, API. Paste it with Ctrl+V; "
                             "empty removes it");
    }
    form.add_toggle(kGridCovers, tr("Covers"), prefs.grid_covers).description =
        tr("The front of the box");
    form.add_toggle(kGridSquare, tr("Square pictures"), prefs.grid_square).description =
        tr("For the systems shown square, and Blades' card and list");
    form.add_action(kGridFetchNow, tr("Fetch now")).description =
        tr("Look again for what was not found");
}

void grid_act(const ui::Form &form, int id, orion::LibraryPrefs &prefs, app::Context &context)
{
    switch (id)
    {
    case kGridUse:
        prefs.grid_on = form.toggle_value(kGridUse);
        break;
    case kGridCovers:
        prefs.grid_covers = form.toggle_value(kGridCovers);
        break;
    case kGridSquare:
        prefs.grid_square = form.toggle_value(kGridSquare);
        break;
    case kGridFetchNow:
        context.grid_refresh = true;
        break;
    default:
        break;
    }
}

enum : int
{
    kXeniaUse = 1,
    kXeniaNames,
    kXeniaFetchNow,
};

void xenia_rows(ui::Form &form, const orion::LibraryPrefs &prefs, const app::Context &)
{
    form.add_toggle(kXeniaUse, tr("Use Xenia Manager"), prefs.xenia_on).description =
        tr("Box art from Xenia Manager's catalogue of Xbox 360 games");
    form.add_toggle(kXeniaNames, tr("Games' proper names"), prefs.xenia_names).description =
        tr("Xbox 360 games by their names instead of their file names; a name you gave stays");
    form.add_action(kXeniaFetchNow, tr("Fetch now")).description =
        tr("Look again for what was not found");
}

void xenia_act(const ui::Form &form, int id, orion::LibraryPrefs &prefs, app::Context &context)
{
    switch (id)
    {
    case kXeniaUse:
        prefs.xenia_on = form.toggle_value(kXeniaUse);
        break;
    case kXeniaNames:
        prefs.xenia_names = form.toggle_value(kXeniaNames);
        break;
    case kXeniaFetchNow:
        context.xenia_refresh = true;
        break;
    default:
        break;
    }
}

} // namespace

const std::vector<MetadataSource> &metadata_sources()
{
    static const std::vector<MetadataSource> all = {
        {"launchbox", "LaunchBox", "launchbox-art", &launchbox_rows, &launchbox_act},
        {orion::kSteamGridDb, "SteamGridDB", "steamgriddb-art", &grid_rows, &grid_act},
        {kXeniaManager, "Xenia Manager", "xeniamanager-art", &xenia_rows, &xenia_act},
    };
    return all;
}

std::vector<const MetadataSource *> ordered_sources(const orion::LibraryPrefs &prefs)
{
    std::vector<const MetadataSource *> out;
    for (const std::string &id : prefs.source_order)
    {
        for (const MetadataSource &source : metadata_sources())
        {
            if (id == source.id && std::find(out.begin(), out.end(), &source) == out.end())
                out.push_back(&source);
        }
    }
    for (const MetadataSource &source : metadata_sources())
    {
        if (std::find(out.begin(), out.end(), &source) == out.end())
            out.push_back(&source);
    }
    return out;
}

std::vector<std::string> art_folders(const std::string &state_dir, const orion::LibraryPrefs &prefs,
                                     bool square, bool rom)
{
    const std::vector<const MetadataSource *> sources = ordered_sources(prefs);
    std::vector<std::string> folders = {state_dir + "/custom-art"};
    if (square)
    {
        for (const MetadataSource *source : sources)
            folders.push_back(state_dir + "/" + source->art + "/square");
        if (!rom)
            return folders;
    }
    for (const MetadataSource *source : sources)
        folders.push_back(state_dir + "/" + source->art);
    return folders;
}

bool picture_above(const std::vector<std::string> &folders, const std::string &own,
                   const std::string &id)
{
    for (const std::string &folder : folders)
    {
        if (folder == own)
            return false;
        for (const char *extension : {".png", ".jpg", ".jpeg"})
        {
            struct stat info{};
            if (::stat((folder + "/" + id + extension).c_str(), &info) == 0)
                return true;
        }
    }
    return false;
}

void attach_square_pictures(library::Library &library, const orion::LibraryPrefs &prefs)
{
    // Each Square folder listed once: a stat per title would cost the frame
    // it runs in, and this runs whenever pictures arrive.
    std::vector<std::pair<std::string, std::unordered_set<std::string>>> folders;
    for (const MetadataSource *source : ordered_sources(prefs))
    {
        auto &[folder, names] = folders.emplace_back();
        folder = library.state_dir + "/" + source->art + "/square/";
        for (const save::DirectoryEntry &entry : save::list_directory(folder))
        {
            if (!entry.directory)
                names.insert(entry.name);
        }
    }
    // A square cover the player chose in Blades' More comes first.
    std::unordered_set<std::string> chosen;
    for (const save::DirectoryEntry &entry :
         save::list_directory(library.state_dir + "/custom-art/square"))
        chosen.insert(entry.name);
    // A picture the player chose (a portrait one, say) shows large; the
    // card stays square all the same. With no source's square, the icon the
    // installed game came with (Title::own_icon, square on the console).
    for (library::Title &title : library.titles)
    {
        title.square_icon.clear();
        if (chosen.count(title.id + ".png") != 0)
        {
            title.square_icon = library.state_dir + "/custom-art/square/" + title.id + ".png";
            continue;
        }
        for (const auto &[folder, names] : folders)
        {
            if (names.count(title.id + ".png") != 0)
            {
                title.square_icon = folder + title.id + ".png";
                break;
            }
        }
        if (title.square_icon.empty() && title.own_icon != "-")
            title.square_icon = title.own_icon;
    }
}

bool move_source(orion::LibraryPrefs &prefs, std::string_view id, int by)
{
    const std::vector<const MetadataSource *> sources = ordered_sources(prefs);
    const auto at = std::find_if(sources.begin(), sources.end(),
                                 [id](const MetadataSource *source) { return id == source->id; });
    if (at == sources.end())
        return false;
    const long from = at - sources.begin();
    const long to = from + by;
    if (to < 0 || to >= static_cast<long>(sources.size()))
        return false;
    std::vector<std::string> order;
    for (const MetadataSource *source : sources)
        order.emplace_back(source->id);
    std::swap(order[static_cast<std::size_t>(from)], order[static_cast<std::size_t>(to)]);
    prefs.source_order = order;
    return true;
}

bool take_pictures(library::Library &library, library::Library &&read)
{
    bool renamed = false;
    for (std::size_t i = 0; i < library.titles.size() && i < read.titles.size(); ++i)
    {
        library::Title &title = library.titles[i];
        library::Title &from = read.titles[i];
        renamed = renamed || title.name != from.name;
        title.icon = std::move(from.icon);
        title.own_icon = std::move(from.own_icon);
        title.square_icon = std::move(from.square_icon);
        title.name = std::move(from.name);
        title.own_name = std::move(from.own_name);
        title.year = std::move(from.year);
        title.maker = std::move(from.maker);
        title.released = std::move(from.released);
    }
    return renamed;
}

} // namespace hui::looks
