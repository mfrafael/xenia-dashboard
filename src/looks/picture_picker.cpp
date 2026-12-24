// Dashboard looks - Choose picture over every source: LaunchBox's and SteamGridDB's, in order.
// Copyright (C) 2026 mfrafael
// SPDX-License-Identifier: GPL-3.0-or-later

#include "looks/picture_picker.hpp"

#include "looks/metadata_sources.hpp"
#include "looks/xenia_manager.hpp"

#include <cstring>
#include <utility>

namespace hui::looks
{
namespace
{

// Known to Xenia Manager's catalogue by its title ID.
bool xbox_game(const launchbox::Want &want)
{
    return want.id.size() == 8 &&
           want.id.find_first_not_of("0123456789ABCDEF") == std::string::npos;
}

} // namespace

std::string picture_sources(const orion::LibraryPrefs &prefs, bool grid_key)
{
    std::string out;
    for (const MetadataSource *source : ordered_sources(prefs))
    {
        const bool grid = std::strcmp(source->id, orion::kSteamGridDb) == 0;
        if (std::strcmp(source->id, "launchbox") != 0 && !(grid && prefs.grid_on && grid_key) &&
            !(std::strcmp(source->id, kXeniaManager) == 0 && prefs.xenia_on))
            continue;
        out += (out.empty() ? "" : " · ") + std::string(source->name);
    }
    return out;
}

PicturePicker::PicturePicker(orion::HttpGetWith get) : grid_(get), xenia_(std::move(get))
{
}

void PicturePicker::start(const std::string &state_dir, const orion::LibraryPrefs &prefs,
                          std::string key, launchbox::Want want, bool system_square,
                          bool square_list)
{
    stop();
    order_.clear();
    note_.clear();
    const bool grid = prefs.grid_on && !key.empty();
    if (prefs.grid_on && key.empty())
        note_ = "SteamGridDB: no key";
    for (const MetadataSource *source : ordered_sources(prefs))
    {
        if (std::strcmp(source->id, "launchbox") == 0)
            order_.push_back(Source::launchbox);
        else if (std::strcmp(source->id, orion::kSteamGridDb) == 0 && grid)
            order_.push_back(Source::grid);
        else if (std::strcmp(source->id, kXeniaManager) == 0 && prefs.xenia_on &&
                 xbox_game(want))
            order_.push_back(Source::xenia);
    }
    if (grid)
    {
        const std::string name = want.names.empty() ? std::string() : want.names.front();
        grid_.start(state_dir, std::move(key), want.id, name, system_square || square_list);
    }
    if (prefs.xenia_on && xbox_game(want))
        xenia_.start_url(state_dir, "xeniamanager-pick", want.id,
                         std::string(kXeniaManagerBase) + "titles/" + want.id +
                             "/artwork/boxart.jpg",
                         system_square || square_list, xenia_name(state_dir, want.id));
    launchbox_.start(state_dir, std::move(want), square_list);
}

void PicturePicker::stop()
{
    launchbox_.stop();
    grid_.stop();
    xenia_.stop();
}

void PicturePicker::wait()
{
    grid_.wait();
    xenia_.wait();
}

int PicturePicker::count(Source source) const
{
    if (source == Source::xenia)
        return xenia_.found();
    return source == Source::launchbox ? launchbox_.found() : grid_.found();
}

int PicturePicker::first_shape(Source source) const
{
    if (source == Source::xenia)
        return xenia_.first_shape();
    return source == Source::launchbox ? launchbox_.first_shape() : grid_.first_shape();
}

int PicturePicker::found() const
{
    int total = 0;
    for (const bool first : {true, false})
    {
        for (const Source source : order_)
        {
            const int n = count(source);
            // Nothing listed yet while a source still looks: still looking,
            // not "no pictures", or the player leaves before they come.
            if (n < 0)
                return total == 0 ? -1 : total;
            total += first ? first_shape(source) : n - first_shape(source);
        }
    }
    return total;
}

bool PicturePicker::locate(int n, Source *source, int *at) const
{
    if (n < 0 || n >= found())
        return false;
    for (const bool first : {true, false})
    {
        for (const Source each : order_)
        {
            const int head = first_shape(each);
            const int size = first ? head : count(each) - head;
            if (n < size)
            {
                *source = each;
                *at = first ? n : head + n;
                return true;
            }
            n -= size;
        }
    }
    return false;
}

ArtPicker::State PicturePicker::state(int n) const
{
    Source source = Source::launchbox;
    int at = 0;
    if (!locate(n, &source, &at))
        return ArtPicker::State::waiting;
    if (source == Source::xenia)
        return xenia_.state(at);
    return source == Source::launchbox ? launchbox_.state(at) : grid_.state(at);
}

std::string PicturePicker::file(int n) const
{
    Source source = Source::launchbox;
    int at = 0;
    if (!locate(n, &source, &at))
        return {};
    if (source == Source::xenia)
        return xenia_.file(at);
    return source == Source::launchbox ? launchbox_.file(at) : grid_.file(at);
}

std::string PicturePicker::source(int n) const
{
    Source source = Source::launchbox;
    int at = 0;
    if (!locate(n, &source, &at))
        return {};
    if (source == Source::xenia)
        return "Xenia Manager";
    return source == Source::launchbox ? "LaunchBox" : "SteamGridDB";
}

std::string PicturePicker::name(int n) const
{
    Source source = Source::launchbox;
    int at = 0;
    if (!locate(n, &source, &at) || source == Source::launchbox)
        return {};
    return source == Source::xenia ? xenia_.matched() : grid_.matched();
}

std::string PicturePicker::note() const
{
    return note_;
}

bool PicturePicker::index_missing() const
{
    return launchbox_.index_missing();
}

} // namespace hui::looks
