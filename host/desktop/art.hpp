// Xenia Dashboard - The covers: searched in the background and put on the games.
// Copyright (C) 2026 mfrafael
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "app/shell.hpp"
#include "gfx/gl_batch.hpp"
#include "library/library.hpp"
#include "looks/cover_fetcher.hpp"
#include "looks/grid_fetcher.hpp"
#include "looks/xenia_manager.hpp"

#include <set>
#include <string>
#include <vector>

namespace hui::desktop
{

class Art
{
  public:
    // Puts the player's and the sources' pictures on the games. Games that
    // arrive with a cover keep it: only the others are searched for.
    Art(library::Library &titles, app::Shell &shell, gfx::GlBatch &batch);

    // Every frame: what Settings asked, the searches, and new pictures.
    // Ids of pictures to read go in front of `icon_queue`.
    void update(std::vector<std::string> &icon_queue);

    // The list was read again from the games' folders: their pictures and names go back on.
    void reloaded()
    {
        art_wanted_ = true;
        xenia_check_ = true;
    }
    // A picture chosen in the file window for the title `id`.
    void use_file(const std::string &id, const std::string &file,
                  std::vector<std::string> &icon_queue);

    bool busy() const
    {
        return covers_.running() || grid_.running() || xenia_.running();
    }

  private:
    library::Library &titles_;
    app::Shell &shell_;
    gfx::GlBatch &batch_;
    looks::CoverFetcher covers_;
    looks::GridFetcher grid_;
    looks::XeniaFetcher xenia_;
    std::string xenia_wanted_;
    int xenia_generation_ = -1;
    bool xenia_refresh_ = false;
    bool xenia_check_ = true;
    std::set<std::string> covered_;
    int covers_generation_ = -1;
    int grid_generation_ = -1;
    std::string covers_wanted_;
    std::string grid_wanted_;
    bool covers_refresh_ = false;
    // "Download all again", asked of each source and not yet started; then
    // the titles are read again, to show the pictures written over.
    bool covers_again_ = false, grid_again_ = false, xenia_again_ = false;
    bool reload_after_ = false;
    bool grid_refresh_ = false;
    bool grid_check_ = true;
    bool covers_were_running_ = false;
    bool art_wanted_ = false;
    bool art_chosen_ = false;
};

} // namespace hui::desktop
