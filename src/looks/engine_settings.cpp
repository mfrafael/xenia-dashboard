// Xenia Dashboard - The settings screen's pages of the emulator's own settings.
// Copyright (C) 2026 mfrafael
// SPDX-License-Identifier: GPL-3.0-or-later
//
// The categories, "Advanced" with every other section Xenia has, and a game's
// patches. Every change is asked of the window's helper at once; what it
// answers is what the rows show (looks/engine.hpp).

#include "looks/settings_screen.hpp"

#include "core/i18n.hpp"
#include "looks/settings_rows.hpp"

#include <algorithm>

namespace hui::looks
{

using i18n::tr;
using namespace settings_rows;

namespace
{

constexpr std::string_view kAdvancedPrefix = "Advanced: ";

bool advanced(const EngineCategory &category)
{
    return category.name.starts_with(kAdvancedPrefix);
}

// A path too long for its row: the file's own name.
std::string briefly(const std::string &text)
{
    const std::size_t slash = text.rfind('/');
    if (text.size() <= 28 || slash == std::string::npos || slash == 0)
        return text;
    return "\xE2\x80\xA6" + text.substr(slash);
}

// Xenia's own words are shown as they are when they have no translation.
std::string said(const std::string &text)
{
    return text.empty() ? text : tr(text);
}

} // namespace

const EngineView *SettingsScreen::engine_view(const app::Context &context) const
{
    const EngineView &view = context.engine.view;
    return view.game == game_ && view.kind == kind_ ? &view : nullptr;
}

const EngineCategory *SettingsScreen::engine_category(const app::Context &context) const
{
    const EngineView *view = engine_view(context);
    if (view == nullptr || view->categories.empty())
        return nullptr;
    if (kind_ != "settings")
        return &view->categories.front();
    if (sub_ != Sub::category || category_ < 0 ||
        static_cast<std::size_t>(category_) >= view->categories.size())
        return nullptr;
    return &view->categories[static_cast<std::size_t>(category_)];
}

void SettingsScreen::build_engine(const app::Context &context)
{
    const EngineLink &link = context.engine;
    const EngineView *view = engine_view(context);
    // A package is copied from the disk; everything else that takes long is got.
    const std::string busy = kind_ == "content" ? tr("Installing") : tr("Downloading");
    // Getting Xenia comes before its settings, and is there even with none.
    const auto versions_row = [this]
    {
        if (game_.empty() && kind_ == "settings" && sub_ == Sub::top)
            form_.add_action(kEngineVersions, tr("Version and updates")).description =
                tr("Get Xenia, update it, choose its channel");
        if (game_.empty() && kind_ == "settings" && sub_ == Sub::top)
            form_.add_action(kEngineFolders, tr("Game folders")).description =
                tr("Where your Xbox 360 games are");
    };
    versions_row();
    // The page asked for waits behind a download: how far that is comes first.
    if (view == nullptr && !link.progress.empty())
    {
        form_.add_action(kEngineNote, busy).text = link.progress;
        return;
    }
    if (view == nullptr || (!link.error.empty() && view->categories.empty()))
    {
        const bool failed = !link.error.empty();
        form_.add_action(kEngineNote, failed ? tr("Not available") : tr("Reading\xE2\x80\xA6"))
            .description = said(link.error);
        return;
    }
    shown_ids_.clear();
    pictures_.clear();
    if (!link.progress.empty())
        form_.add_action(kEngineNote, busy).text = link.progress;
    // A change that could not be made: said first, the rows as they were.
    if (!link.error.empty())
        form_.add_action(kEngineNote, tr("Not saved")).description = said(link.error);
    if (const EngineCategory *category = engine_category(context); category != nullptr)
    {
        for (std::size_t i = 0; i < category->rows.size(); ++i)
        {
            const EngineRow &row = category->rows[i];
            const int id = kEngineRow + static_cast<int>(i);
            shown_ids_.push_back(row.id);
            if (!row.icon.empty())
                pictures_[id] = {row.icon, row.faded};
            // One choice only tells something (rollback also takes a press).
            if (row.choices.size() > 1)
            {
                std::vector<std::string> choices;
                for (const std::string &choice : row.choices)
                    choices.push_back(said(choice));
                form_.add_choice(id, said(row.label), std::move(choices), row.choice).description =
                    said(row.description);
                continue;
            }
            ui::FormRow &added = form_.add_action(id, said(row.label));
            added.description = said(row.description);
            added.text = row.choices.empty() ? briefly(row.text) : said(row.choices.front());
        }
        return;
    }
    bool more = false;
    for (std::size_t i = 0; i < view->categories.size(); ++i)
    {
        const EngineCategory &category = view->categories[i];
        if (advanced(category) != (sub_ == Sub::advanced))
        {
            more = more || advanced(category);
            continue;
        }
        const std::string name = advanced(category) ? category.name.substr(kAdvancedPrefix.size())
                                                    : said(category.name);
        form_.add_action(kEngineCategory + static_cast<int>(i), name).description =
            said(category.description);
    }
    if (more && sub_ == Sub::top)
        form_.add_action(kEngineAdvanced, tr("Advanced")).description =
            tr("Every setting Xenia has, under its own names");
}

void SettingsScreen::apply_engine(app::Context &context, int id, ui::Event event,
                                  app::Feedback &feedback)
{
    if (id == kEngineVersions || id == kEngineFolders)
    {
        if (event != ui::Event::activated)
            return;
        turn_engine(context, id == kEngineVersions ? "versions" : "folders");
        form_.set_focus(0);
        return;
    }
    if (id == kEngineAdvanced || (id >= kEngineCategory && id < kEngineAdvanced))
    {
        const EngineView *view = engine_view(context);
        if (event != ui::Event::activated || view == nullptr)
            return;
        if (id == kEngineAdvanced)
            sub_ = Sub::advanced;
        else
        {
            category_ = id - kEngineCategory;
            category_name_ = view->categories[static_cast<std::size_t>(category_)].name;
            if (category_name_.starts_with(kAdvancedPrefix))
                category_name_.erase(0, kAdvancedPrefix.size());
            else
                category_name_ = said(category_name_);
            sub_ = Sub::category;
        }
        build(context);
        form_.set_focus(0);
        return;
    }
    const EngineCategory *category = engine_category(context);
    const auto at = static_cast<std::size_t>(id - kEngineRow);
    if (category == nullptr || id < kEngineRow || at >= category->rows.size())
        return;
    const EngineRow &row = category->rows[at];
    if (row.choices.size() > 1)
    {
        const int choice = form_.choice_index(id);
        if (choice == row.choice)
            return;
        // Kept here too: the rows may be made again before the answer comes.
        const auto where = static_cast<std::size_t>(category - context.engine.view.categories.data());
        context.engine.view.categories[where].rows[at].choice = choice;
        context.engine.ask(engine_ask(kind_ == "patches" ? "patch" : "set", game_, row.id, choice));
        return;
    }
    if (event != ui::Event::activated)
        return;
    if (row.id == "movexenia") // its text is the folder now; another is picked
    {
        context.request = {app::HostRequest::add_folder, "movexenia", 0.0f};
        return;
    }
    if (row.typed)
    {
        setting_ = row.id;
        field_ = Field::xenia;
        typing_.open(said(row.label), said(row.description), row.text, 512);
        feedback.play(audio::Cue::modal_open);
        return;
    }
    if (row.id == "addfolder") // the window asks for the folder first
    {
        context.request = {app::HostRequest::add_folder, "", 0.0f};
        return;
    }
    // An id with a colon names a fact, not something to do.
    if (row.id.find(':') == std::string::npos)
        context.engine.ask(engine_ask(row.id, game_));
}

void SettingsScreen::follow_engine(const app::Context &context)
{
    if (!open_ || page_ != Role::xenia || context.engine.revision == seen_)
        return;
    seen_ = context.engine.revision;
    const int focus = form_.focus();
    const auto at = static_cast<std::size_t>(form_.focus_id() - kEngineRow);
    const std::string on = at < shown_ids_.size() ? shown_ids_[at] : std::string();
    build(context);
    form_.set_focus(std::clamp(focus, 0, std::max(0, form_.row_count() - 1)));
    // Rows come and go: the focus stays with the one it was on.
    const auto again = std::find(shown_ids_.begin(), shown_ids_.end(), on);
    if (!on.empty() && again != shown_ids_.end())
        form_.focus_row(kEngineRow + static_cast<int>(again - shown_ids_.begin()));
}

// From the settings to Xenia itself and back: another page, asked for.
void SettingsScreen::turn_engine(app::Context &context, const std::string &kind)
{
    kind_ = kind;
    context.engine.view = {};
    context.engine.error.clear();
    context.engine.ask(engine_ask(kind_ == "settings" ? "open" : kind_, game_));
    seen_ = context.engine.revision;
    build(context);
}

// Back one page, to the row it came from. False at the first.
bool SettingsScreen::back_engine(app::Context &context)
{
    // The wizard opened this page alone: Back leads on, not into the settings.
    if (context.setup.away && sub_ == Sub::top)
        return false;
    if (sub_ == Sub::top && game_.empty() && (kind_ == "versions" || kind_ == "folders"))
    {
        const int from = kind_ == "versions" ? kEngineVersions : kEngineFolders;
        turn_engine(context, "settings");
        form_.focus_row(from);
        return true;
    }
    if (sub_ == Sub::top)
        return false;
    int from = kEngineCategory + category_;
    if (sub_ == Sub::advanced)
    {
        from = kEngineAdvanced;
        sub_ = Sub::top;
    }
    else
    {
        const EngineView *view = engine_view(context);
        const bool deep = view != nullptr &&
                          static_cast<std::size_t>(category_) < view->categories.size() &&
                          advanced(view->categories[static_cast<std::size_t>(category_)]);
        sub_ = deep ? Sub::advanced : Sub::top;
    }
    build(context);
    form_.focus_row(from);
    return true;
}

} // namespace hui::looks
