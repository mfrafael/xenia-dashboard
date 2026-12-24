// Dashboard looks - Settings: the install wizard, one card for each step.
// Copyright (C) 2026 mfrafael
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Part of SettingsScreen (looks/settings_screen.hpp), so it looks in each
// dashboard as Settings does there. A step's card opens the page that does
// the work; closing that page leads to the next card.

#include "looks/settings_screen.hpp"

#include "core/i18n.hpp"
#include "looks/settings_rows.hpp"

#include <algorithm>
#include <string>
#include <utility>

namespace hui::looks
{

using namespace settings_rows;
using i18n::tr;
using i18n::trf;

namespace
{

enum : int
{
    kView,
    kXenia,
    kFolders,
    kCovers,
    kSteps,
};

bool applies(const app::Context &context, int step)
{
    if (step == kXenia || step == kFolders)
        return context.engine.present; // without the helper there is no page for it
    if (step == kCovers)
        return !context.library.titles.empty();
    return true;
}

} // namespace

// By itself only on an app with nothing in it yet; one that has games is
// taken as set up, so that taking them all away does not bring it back.
void SettingsScreen::want_setup(app::Context &context)
{
    if (context.setup.looked || !context.library.offer_setup || !context.library.scanned)
        return;
    context.setup.looked = true;
    orion::LibraryPrefs prefs = orion::load_prefs(context.library.state_dir);
    if (prefs.setup_done)
        return;
    if (context.library.titles.empty())
    {
        context.setup.step = kView;
        return;
    }
    prefs.setup_done = true;
    orion::save_prefs(context.library.state_dir, prefs);
}

void SettingsScreen::show_setup(app::Context &context, app::Feedback &feedback)
{
    page_ = Role::dashboard; // for the dashboards' pictures
    sub_ = Sub::setup;
    open_ = true;
    dirty_ = sure_ = false;
    typing_.close();
    focus_setup(context);
    feedback.play(audio::Cue::modal_open);
}

std::string SettingsScreen::covers_status(const app::Context &context) const
{
    if (context.covers_busy)
        return context.covers_total > 0 ? trf("{0} of {1}", {std::to_string(context.covers_done),
                                                             std::to_string(context.covers_total)})
                                        : tr("Downloading");
    return tr("All downloaded");
}

void SettingsScreen::build_setup(const app::Context &context)
{
    form_.clear();
    if (sure_)
    {
        form_.add_action(kSetupResume, tr("Continue setup"));
        form_.add_action(kSetupSkipAll, tr("Skip setup")).description =
            tr("The wizard can be run again from Settings, Dashboard");
        return;
    }
    const std::string games = std::to_string(context.library.titles.size());
    switch (context.setup.step)
    {
    case kView:
        for (std::size_t i = 0; i < context.looks.size(); ++i)
        {
            const app::LookName &look = context.looks[i];
            ui::FormRow &row = form_.add_action(kLookRow + static_cast<int>(i), look.name);
            if (static_cast<int>(i) == context.look)
                row.text = tr("In use");
            row.description = look.year.empty() ? "" : trf("From {0}. ", {look.year});
        }
        break;
    case kXenia:
        form_.add_action(kSetupDo, tr("Install or choose Xenia")).description =
            tr("Xenia runs the Xbox 360 games. Get it here, or keep the one you have");
        break;
    case kFolders:
        form_.add_action(kSetupDo, tr("Choose game folders")).description =
            tr("Where your Xbox 360 games are. Games found so far: ") + games;
        break;
    default:
    {
        ui::FormRow &row = form_.add_action(kSetupInfo, tr("Covers"));
        row.text = covers_status(context);
        row.description = tr("Covers download by themselves, and go on after the wizard. Games: ") +
                          games;
        form_.add_action(kSetupFinish, tr("Finish"));
        return;
    }
    }
    if (context.setup.step != kView)
        form_.add_action(kSetupSkip, tr("Skip this step"));
    form_.add_action(kSetupSkipAll, tr("Skip setup")).description =
        tr("The wizard can be run again from Settings, Dashboard");
}

// The card made anew, on what it is for.
void SettingsScreen::focus_setup(const app::Context &context)
{
    build(context);
    form_.set_focus(0);
    if (context.setup.step == kView)
        form_.focus_row(kLookRow + context.look);
    else if (context.setup.step == kCovers)
        form_.focus_row(kSetupFinish);
}

void SettingsScreen::end_setup(app::Context &context)
{
    context.setup.step = -1;
    context.setup.away = false;
    orion::LibraryPrefs prefs = orion::load_prefs(context.library.state_dir);
    prefs.setup_done = true;
    orion::save_prefs(context.library.state_dir, prefs);
    open_ = false;
}

void SettingsScreen::advance_setup(app::Context &context)
{
    int step = context.setup.step + 1;
    while (step < kSteps && !applies(context, step))
        ++step;
    if (step >= kSteps)
        end_setup(context);
    else
        context.setup.step = step;
}

// To the step before; at the first, whether to give up.
void SettingsScreen::back_setup(app::Context &context, app::Feedback &feedback)
{
    feedback.play(audio::Cue::back);
    int step = context.setup.step - 1;
    while (step >= 0 && !applies(context, step))
        --step;
    if (sure_)
        sure_ = false;
    else if (step >= 0)
        context.setup.step = step;
    else
        sure_ = true;
    focus_setup(context);
}

void SettingsScreen::apply_setup(app::Context &context, int id, app::Feedback &feedback)
{
    if (id == kSetupDo)
    {
        context.engine.open_game.clear();
        context.engine.open_kind = context.setup.step == kXenia ? "versions" : "folders";
        context.setup.away = true;
        open(context, Role::xenia, feedback);
        return;
    }
    if (id == kSetupSkipAll || id == kSetupFinish)
    {
        end_setup(context);
        feedback.play(audio::Cue::modal_close);
        return;
    }
    if (id == kSetupResume)
        sure_ = false;
    else if (id == kSetupSkip)
        advance_setup(context);
    else if (id >= kLookRow &&
             static_cast<std::size_t>(id - kLookRow) < context.looks.size())
    {
        if (id - kLookRow != context.look)
            context.look_wanted = id - kLookRow;
        advance_setup(context);
    }
    else
        return;
    if (context.setup.step >= 0)
        focus_setup(context);
}

// The covers come while their card is shown.
void SettingsScreen::follow_setup(const app::Context &context)
{
    if (!open_ || sub_ != Sub::setup || context.setup.step != kCovers || sure_ ||
        form_.row_count() == 0 || form_.row_at(0).text == covers_status(context))
        return;
    const int focus = form_.focus();
    build(context);
    form_.set_focus(focus);
}

} // namespace hui::looks
