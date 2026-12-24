// Dashboard looks - NXE's panels: Settings and the help.
// Copyright (C) 2026 mfrafael
// SPDX-License-Identifier: GPL-3.0-or-later
//
// The original's own panel picture, in nine parts, and its focus bar drawn
// from its skin (btn_MarketGray, XuiButton), shine and all. Sizes are the
// scenes' (TitleActionsPanel, Details, dashSysCslSet, 1280 x 720 units, 1.5
// canvas pixels each); where they sit and how they come in was measured on a
// video of the console.

#pragma once

#include "gfx/draw_list.hpp"
#include "looks/gallery.hpp"
#include "looks/more.hpp"
#include "looks/settings_screen.hpp"
#include "ui/fonts.hpp"
#include "xui/painter.hpp"

#include "looks/help.hpp"

#include <functional>
#include <string>

namespace hui::looks::nxe_panels
{

// Canvas pixels to a unit of the scenes.
constexpr float kUnit = 1.5f;

// The first row shown of a list that shows `most`, the focused one in view.
int first_row(int focus, int count, int most);

// The dashboard's slate panel, its soft edge outside `at`.
void draw_panel(gfx::DrawList &list, const gfx::Rect &at);

class Panels
{
  public:
    Panels();

    void draw_settings(gfx::DrawList &list, const ui::FontRef &font, const SettingsPanel &panel,
                       std::uint32_t preview, float clock) const;

    // What each button does, in two columns on the settings' panel. `face`
    // draws a face button centred on a point.
    void draw_help(gfx::DrawList &list, const ui::Fonts &fonts, const Settings &settings,
                   const HelpPanel &help, const std::function<void(Pad, float, float)> &face) const;

  private:
    void row(gfx::DrawList &list, const ui::FontRef &font, const char *visual, float x, float y,
             const std::string &label, const std::string &value, bool on, bool sideways,
             float clock, float indent = 0.0f) const;
    xui::Painter painter_;
};

// The skin's button, read once at start from <assets>/looks/nxe.
// Without it the focus bar is a plain green one.
bool load_skin(const std::string &assets);

} // namespace hui::looks::nxe_panels
