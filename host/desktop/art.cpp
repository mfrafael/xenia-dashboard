// Xenia Dashboard - The covers: searched in the background and put on the games.
// Copyright (C) 2026 mfrafael
// SPDX-License-Identifier: GPL-3.0-or-later

#include "art.hpp"

#include "games.hpp"
#include "core/i18n.hpp"
#include "library/icon.hpp"
#include "looks/art_cleanup.hpp"
#include "looks/content.hpp"
#include "looks/launchbox.hpp"
#include "looks/metadata_sources.hpp"
#include "orion/prefs.hpp"
#include "orion/steamgriddb.hpp"
#include "platform/system.hpp"

#include <algorithm>
#include <cstdio>
#include <filesystem>
#include <utility>

namespace hui::desktop
{
namespace
{

// The player's pictures and the sources', over each title's own (main.cpp's).
std::vector<std::string> apply_art(library::Library &titles)
{
    const orion::LibraryPrefs prefs = orion::load_prefs(titles.state_dir);
    looks::launchbox::apply_known(titles, prefs.mame_names);
    if (prefs.xenia_names)
        looks::apply_xenia_names(titles);
    std::vector<std::string> changed = library::apply_custom_art(
        titles,
        [&](const library::Title &title)
        {
            const std::string system = looks::shape_system(title);
            const bool square = !system.empty() && prefs.square_system(system);
            return looks::art_folders(titles.state_dir, prefs, square, title.is_rom());
        });
    looks::attach_square_pictures(titles, prefs);
    return changed;
}

} // namespace

Art::Art(library::Library &titles, app::Shell &shell, gfx::GlBatch &batch)
    : titles_(titles), shell_(shell), batch_(batch),
      grid_([](const std::string &url, const std::vector<std::string> &headers, std::size_t limit,
               std::string *body, std::string *error)
            { return sys::http_get(url, headers, limit, body, error); }),
      xenia_([](const std::string &url, const std::vector<std::string> &headers, std::size_t limit,
                std::string *body, std::string *error)
             { return sys::http_get(url, headers, limit, body, error); })
{
    for (const library::Title &title : titles.titles)
    {
        const bool listed = !title.pc || title.id.rfind("pc", 0) != 0;
        if (listed && !title.icon.empty())
            covered_.insert(title.id);
    }
    looks::forget_picks(titles.state_dir);
    const orion::LibraryPrefs prefs = orion::load_prefs(titles.state_dir);
    shell.set_square_systems(prefs.square_systems);
    shell.set_square_fallback(prefs.square_fallback);
    apply_art(titles_);
}

void Art::update(std::vector<std::string> &icon_queue_)
{
    app::Shell &shell = shell_;
    if (shell.take_metadata_change())
    {
        const orion::LibraryPrefs prefs = orion::load_prefs(titles_.state_dir);
        covers_generation_ = -1;
        grid_check_ = true;
        xenia_check_ = true;
        xenia_wanted_.clear();
        shell.set_square_systems(prefs.square_systems);
        shell.set_square_fallback(prefs.square_fallback);
        art_wanted_ = art_chosen_ = true;
    }
    if (shell.take_metadata_refresh())
    {
        covers_refresh_ = true;
        sys::notify(i18n::tr("Looking for missing pictures"));
        covers_generation_ = -1;
    }
    if (shell.take_grid_refresh())
    {
        grid_refresh_ = true;
        const orion::LibraryPrefs asked = orion::load_prefs(titles_.state_dir);
        sys::notify(!asked.grid_on ||
                            orion::read_service_key(titles_.state_dir, orion::kSteamGridDb).empty()
                        ? i18n::tr("SteamGridDB is off or has no key")
                        : i18n::tr("Looking for missing pictures"));
        looks::forget_refused_key(titles_.state_dir);
        grid_wanted_.clear();
        grid_check_ = true;
    }
    if (shell.take_covers_again())
    {
        covers_again_ = grid_again_ = xenia_again_ = reload_after_ = true;
        covers_generation_ = -1;
        covers_wanted_.clear();
        grid_check_ = xenia_check_ = true;
        grid_wanted_.clear();
        xenia_wanted_.clear();
        looks::forget_refused_key(titles_.state_dir);
        sys::notify(i18n::tr("Downloading the covers again"));
    }
    if (shell.take_xenia_refresh())
    {
        xenia_refresh_ = true;
        xenia_wanted_.clear();
        xenia_check_ = true;
        sys::notify(i18n::tr("Looking for missing pictures"));
    }
    // A game with a cover of its own keeps it, and still gets the rest: the
    // square picture, its disc.
    const auto keep_covers = [&](auto &wants)
    {
        for (auto &want : wants)
            want.keep_cover = covered_.count(want.id) != 0;
    };
    if (titles_.generation != covers_generation_ && !covers_.running() && !grid_.running())
    {
        const orion::LibraryPrefs prefs = orion::load_prefs(titles_.state_dir);
        covers_generation_ = titles_.generation;
        if (std::exchange(covers_refresh_, false))
        {
            std::filesystem::remove(titles_.state_dir + "/launchbox/index.tsv");
            std::filesystem::remove(titles_.state_dir + "/launchbox/misses.txt");
            covers_wanted_.clear();
        }
        looks::launchbox::FetchChoices choices;
        choices.discs = prefs.art_discs;
        choices.carts = prefs.art_carts;
        choices.square = prefs.art_square;
        choices.again = std::exchange(covers_again_, false);
        std::vector<looks::launchbox::Want> wants = looks::launchbox::wants(titles_);
        keep_covers(wants);
        std::string wanted = std::to_string(choices.discs) + std::to_string(choices.carts) +
                             std::to_string(choices.square) + "\n";
        for (const looks::launchbox::Want &want : wants)
            wanted += want.id + "\t" + (want.names.empty() ? std::string() : want.names.front()) + "\n";
        if ((prefs.auto_art || choices.again) && !wants.empty() && wanted != covers_wanted_)
        {
            covers_wanted_ = wanted;
            std::fprintf(stderr, "LaunchBox: looking for %zu covers\n", wants.size());
            covers_.start(titles_.state_dir, std::move(wants), choices);
        }
    }
    if (titles_.generation != grid_generation_ || (covers_were_running_ && !covers_.running()))
        grid_check_ = true;
    covers_were_running_ = covers_.running();
    if (grid_check_ && !covers_.running() && !grid_.running())
    {
        grid_check_ = false;
        grid_generation_ = titles_.generation;
        const orion::LibraryPrefs prefs = orion::load_prefs(titles_.state_dir);
        const bool again = std::exchange(grid_again_, false);
        std::string key;
        if (prefs.grid_on && (grid_refresh_ || !looks::grid_key_refused(titles_.state_dir)))
            key = orion::read_service_key(titles_.state_dir, orion::kSteamGridDb);
        if (!key.empty())
        {
            std::vector<looks::GridWant> wants = looks::grid_wants(titles_, prefs);
            keep_covers(wants);
            std::string wanted = std::to_string(prefs.grid_covers) + std::to_string(prefs.grid_square);
            for (const std::string &source : prefs.source_order)
                wanted += source + ",";
            wanted += "\n";
            for (const looks::GridWant &want : wants)
                wanted += want.id + "\t" + want.name + (want.square ? "+\n" : "\n");
            if (wanted != grid_wanted_)
            {
                grid_wanted_ = wanted;
                looks::GridChoices choices;
                choices.covers = prefs.grid_covers;
                choices.square = prefs.grid_square;
                choices.again = again;
                grid_.start(titles_.state_dir, key, std::move(wants), choices, prefs,
                           std::exchange(grid_refresh_, false));
            }
        }
    }
    // After the others: it only fills what the sources above it left.
    if (titles_.generation != xenia_generation_)
        xenia_check_ = true;
    if (xenia_check_ && !grid_check_ && !covers_.running() && !grid_.running() && !xenia_.running())
    {
        xenia_check_ = false;
        xenia_generation_ = titles_.generation;
        const orion::LibraryPrefs prefs = orion::load_prefs(titles_.state_dir);
        std::vector<looks::XeniaWant> wants = looks::xenia_wants(titles_);
        keep_covers(wants);
        std::string wanted = std::to_string(prefs.xenia_on) + std::to_string(prefs.xenia_names) + "\n";
        for (const looks::XeniaWant &want : wants)
            wanted += want.id + "\n";
        const bool again = std::exchange(xenia_again_, false);
        if ((prefs.xenia_on || prefs.xenia_names) && !wants.empty() && wanted != xenia_wanted_)
        {
            xenia_wanted_ = wanted;
            xenia_.start(titles_.state_dir, std::move(wants), prefs,
                         std::exchange(xenia_refresh_, false), again);
        }
    }
    if (shell.take_custom_art_change())
        art_wanted_ = art_chosen_ = true;
    if (covers_.take_new())
        art_wanted_ = true;
    if (grid_.take_new())
        art_wanted_ = true;
    if (xenia_.take_new())
        art_wanted_ = true;
    if (reload_after_ && !covers_again_ && !grid_check_ && !xenia_check_ && !covers_.running() &&
        !grid_.running() && !xenia_.running())
    {
        reload_after_ = false;
        shell.ask_rescan();
    }
    shell.set_covers(covers_.running() || grid_.running() || xenia_.running(), covers_.progress());
    if (std::exchange(art_wanted_, false))
    {
        std::vector<std::string> squares;
        std::vector<std::string> names;
        for (const library::Title &title : titles_.titles)
        {
            squares.push_back(title.square_icon);
            names.push_back(title.name);
        }
        const std::vector<std::string> changed = apply_art(titles_);
        const auto drop = [&](std::uint32_t &texture)
        {
            if (texture != 0)
                batch_.delete_texture(texture);
            texture = 0;
        };
        for (std::size_t i = 0; i < titles_.titles.size(); ++i)
        {
            library::Title &title = titles_.titles[i];
            if (std::find(changed.begin(), changed.end(), title.id) != changed.end())
            {
                drop(title.texture);
                drop(title.sharp_texture);
                drop(title.blur_texture);
                drop(title.square_texture);
                title.sharp_width = title.sharp_height = title.square_width = title.square_height = 0;
                if (!title.icon.empty())
                    icon_queue_.insert(icon_queue_.begin(), title.id);
            }
            else if (title.square_icon != squares[i])
            {
                drop(title.square_texture);
                title.square_width = title.square_height = 0;
            }
        }
        // A new name also shows: the looks make their lists again.
        for (std::size_t i = 0; i < titles_.titles.size(); ++i)
            art_chosen_ = art_chosen_ || titles_.titles[i].name != names[i];
        if (std::exchange(art_chosen_, false))
            ++titles_.generation;
    }
}

void Art::use_file(const std::string &id, const std::string &file,
                   std::vector<std::string> &icon_queue)
{
    const auto title = std::find_if(titles_.titles.begin(), titles_.titles.end(),
                                    [&](const library::Title &one) { return one.id == id; });
    if (title == titles_.titles.end())
        return;
    if (const std::string why = use_picture(titles_.state_dir, id, file); !why.empty())
    {
        shell_.notify(i18n::trf("Could not save the picture: {0}", {why}));
        return;
    }
    apply_art(titles_);
    // The same file name as a picture chosen before: loaded again all the same.
    for (std::uint32_t *texture : {&title->texture, &title->sharp_texture, &title->blur_texture,
                                   &title->square_texture})
    {
        if (*texture != 0)
            batch_.delete_texture(*texture);
        *texture = 0;
    }
    title->sharp_width = title->sharp_height = title->square_width = title->square_height = 0;
    icon_queue.insert(icon_queue.begin(), id);
    ++titles_.generation;
    shell_.notify(i18n::trf("New picture for {0}", {title->name}));
}

} // namespace hui::desktop
