// Dashboard looks - A title's More menu (Options), its favourite (Square) and its channel.
// Copyright (C) 2026 mfrafael
// SPDX-License-Identifier: GPL-3.0-or-later

#include "looks/more.hpp"


#include "looks/buttons.hpp"
#include "looks/launch.hpp"
#include "looks/content.hpp"
#include "looks/launchbox.hpp"

#include "core/i18n.hpp"
#include "core/tween.hpp"
#include "core/save_file.hpp"
#include "library/system_names.hpp"
#include "library/favourites.hpp"
#include "library/library.hpp"
#include "orion/drives.hpp"
#include "orion/playtime.hpp"
#include "orion/prefs.hpp"
#include "orion/steamgriddb.hpp"
#include "platform/system.hpp"
#include "ui/fonts.hpp"

#include <sys/stat.h>
#include <unistd.h>

#include <cmath>
#include <cstdint>
#include <ctime>

#include <algorithm>
#include <cctype>
#include <cstddef>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace hui::looks
{
namespace
{

using i18n::tr;
using i18n::trf;

constexpr float kNoteFor = 1.6f;

// The player's own pictures (main.cpp's apply_art reads them before
// LaunchBox's covers).
std::string custom_art(const library::Library &library)
{
    return library.state_dir + "/custom-art";
}

// The title's own file among them (by its ID), or empty.
std::string custom_picture(const library::Library &library, const std::string &id)
{
    for (const char *extension : {".png", ".jpg", ".jpeg"})
    {
        const std::string path = custom_art(library) + "/" + id + extension;
        struct stat info{};
        if (::stat(path.c_str(), &info) == 0)
            return path;
    }
    return "";
}

// Whether the player chose its secondary cover.
bool custom_square(const library::Library &library, const std::string &id)
{
    struct stat info{};
    return ::stat((custom_art(library) + "/square/" + id + ".png").c_str(), &info) == 0;
}

// What LaunchBox is asked about the title, when it is one the covers are for.
bool want_of(const library::Library &library, const std::string &id, launchbox::Want *out)
{
    for (launchbox::Want &want : launchbox::wants(library))
    {
        if (want.id == id)
        {
            *out = std::move(want);
            return true;
        }
    }
    return false;
}

// prefs.json changed one way and written again; empty when written, else why.
template <typename Change> std::string change_prefs(const library::Library &library, Change change)
{
    if (library.state_dir.empty())
        return tr("there is nowhere to keep it");
    orion::LibraryPrefs prefs = orion::load_prefs(library.state_dir);
    if (!change(prefs))
        return tr("too many are hidden");
    if (!orion::save_prefs(library.state_dir, prefs))
        return tr("could not write it down");
    return "";
}

// The play records, as ORION's library reads them: what the launch helper
// wrote beside the app and in the state folder, then the system's own time.
orion::PlayLog load_plays(const library::Library &library)
{
    std::string text;
    std::string more;
    if (!library.self_path.empty())
        save::read_file(library.self_path + "/play-log.txt", &text, 4u << 20);
    if (!library.state_dir.empty() &&
        save::read_file(library.state_dir + "/play-log.txt", &more, 4u << 20))
        text += "\n" + more;
    orion::PlayLog log = orion::read_play_log(text);
    std::string system;
    if (!library.state_dir.empty() &&
        save::read_file(library.state_dir + "/system-playtime.txt", &system, 1u << 20))
        orion::merge_system_play_time(system, &log);
    return log;
}

bool windows_program(const std::string &path)
{
    if (path.size() < 4)
        return false;
    std::string end = path.substr(path.size() - 4);
    for (char &c : end)
        c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return end == ".exe";
}

} // namespace

void load_choices(library::Library &library)
{
    library.favourites.clear();
    library.hidden.clear();
    library.hidden_systems.clear();
    if (library.state_dir.empty())
        return;
    library.favourites = library::load_favourites(library.state_dir);
    orion::LibraryPrefs prefs = orion::load_prefs(library.state_dir);
    library::apply_names(library, prefs.title_names);
    library.hidden = std::move(prefs.hidden_titles);
}

bool is_favourite(const library::Library &library, const std::string &id)
{
    return std::find(library.favourites.begin(), library.favourites.end(), id) !=
           library.favourites.end();
}

bool is_hidden(const library::Library &library, const std::string &id)
{
    return std::find(library.hidden.begin(), library.hidden.end(), id) != library.hidden.end();
}

std::string set_hidden(const library::Library &library, const std::string &id, bool on)
{
    return change_prefs(library,
                        [&](orion::LibraryPrefs &prefs) { return prefs.set_title_hidden(id, on); });
}

std::string set_favourite(const library::Library &library, const std::string &id, bool on)
{
    if (library.state_dir.empty())
        return tr("there is nowhere to keep it");
    std::vector<std::string> ids;
    for (const std::string &kept : library.favourites)
    {
        if (kept != id)
            ids.push_back(kept);
    }
    if (on)
        ids.push_back(id);
    if (!library::save_favourites(library.state_dir, ids))
        return tr("could not write it down");
    return "";
}

const Entry *focused_entry(const std::vector<Section> &all, const std::vector<int> &index,
                           int active)
{
    if (active < 0 || static_cast<std::size_t>(active) >= all.size() ||
        static_cast<std::size_t>(active) >= index.size())
        return nullptr;
    const std::vector<Entry> &entries = all[static_cast<std::size_t>(active)].entries;
    const int at = index[static_cast<std::size_t>(active)];
    if (at < 0 || static_cast<std::size_t>(at) >= entries.size())
        return nullptr;
    return &entries[static_cast<std::size_t>(at)];
}

InputFrame look_input(bool taken, const InputFrame &raw, Direction next)
{
    if (taken)
        return InputFrame{};
    InputFrame input = raw;
    if (next == Direction::none || input.nav != Direction::none)
        return input;
    const Direction back = next == Direction::down    ? Direction::up
                           : next == Direction::up    ? Direction::down
                           : next == Direction::right ? Direction::left
                                                      : Direction::right;
    if (input.is_pressed(Action::jump_next))
        input.nav = next;
    else if (input.is_pressed(Action::jump_prev))
        input.nav = back;
    return input;
}

MoreMenu::MoreMenu()
    : covers_([](const std::string &url, const std::vector<std::string> &headers, std::size_t limit,
                 std::string *body, std::string *error)
              { return sys::http_get(url, headers, limit, body, error); })
{
}

void MoreMenu::say(std::string note)
{
    note_ = std::move(note);
    note_for_ = kNoteFor;
}

void MoreMenu::favourite(app::Context &context, int title_at, app::Feedback &feedback)
{
    const library::Title &title = context.library.titles[static_cast<std::size_t>(title_at)];
    const bool on = !is_favourite(context.library, title.id);
    const std::string why = set_favourite(context.library, title.id, on);
    if (!why.empty())
    {
        say(trf("Could not change {0}: {1}", {title.name, why}));
        feedback.play(audio::Cue::error);
        return;
    }
    context.choices_changed = true;
    say(on ? trf("{0} is in Favorites", {title.name}) : trf("{0} left Favorites", {title.name}));
    feedback.play(on ? audio::Cue::favorite_on : audio::Cue::favorite_off);
}

void MoreMenu::open_list(const app::Context &context)
{
    const library::Title &title = context.library.titles[static_cast<std::size_t>(title_at_)];
    items_.clear();
    items_.push_back({Do::launch});
    if (context.engine.present && title.update_pending)
        items_.push_back({Do::update});
    // The About page has the details in it.
    const bool about = context.engine.present;
    if (!about)
        items_.push_back({Do::details});
    // What the launch scene shows, without the launch: games only, as in ORION.
    if (title.is_rom() || title.category == library::Category::game)
        items_.push_back({Do::open_case});
    if (about)
        items_.push_back({Do::about});
    items_.push_back({Do::favourite});
    items_.push_back({Do::hide});
    items_.push_back({Do::rename});
    if (launchbox::Want want;
        !context.library.state_dir.empty() && want_of(context.library, title.id, &want))
    {
        items_.push_back({Do::picture});
        if (square_choice_)
            items_.push_back({Do::square_picture});
        items_.push_back({Do::file_picture});
        // Read as the menu opens, not while drawing.
        const orion::LibraryPrefs prefs = orion::load_prefs(context.library.state_dir);
        picture_sources_ = picture_sources(
            prefs,
            prefs.grid_on &&
                !orion::read_service_key(context.library.state_dir, orion::kSteamGridDb).empty());
    }
    if (title.pc)
        items_.push_back({Do::remove});
    if (context.engine.present && title.pc && windows_program(title.path))
        items_.push_back({Do::runner});
    if (context.engine.present && !title.pc)
    {
        items_.push_back({Do::engine});
        items_.push_back({Do::achievements});
        items_.push_back({Do::content});
        items_.push_back({Do::patches});
        items_.push_back({Do::optimized});
    }
    sure_ = false;
    arrange_tabs();
    choice_ = 0;
    if (page_)
    {
        details_.preview(facts_of(context));
        if (mode_ == Mode::closed)
            behind_ = front_ = 0.0f;
    }
    mode_ = Mode::list;
}

// What goes together on a computer's More: what the game is (its facts, cover
// and name), and Xenia's settings for it.
int MoreMenu::tab_of(Do what)
{
    switch (what)
    {
    case Do::details:
    case Do::open_case:
    case Do::about:
    case Do::rename:
    case Do::picture:
    case Do::square_picture:
    case Do::file_picture:
        return 1;
    case Do::engine:
    case Do::content:
    case Do::patches:
    case Do::optimized:
        return 2;
    default:
        return 0;
    }
}

void MoreMenu::move_to_row(int row)
{
    if (!tabs_.empty() && tab_index(row) != tab_index(choice_))
    {
        tab_start_ = tab_at();
        tab_from_ = tab_index(choice_);
        tab_for_ = 0.0f;
    }
    choice_ = row;
    sure_ = false;
}

void MoreMenu::ask_update(const app::Context &)
{
    items_ = {{Do::update_first}, {Do::play_as_is}};
    choice_ = 0;
    if (page_)
        behind_ = front_ = 0.0f;
    mode_ = Mode::update_ask;
}

void MoreMenu::arrange_tabs()
{
    // By tab; on Play in this order, the others as they were listed.
    const auto rank = [](Do what)
    {
        constexpr Do kPlay[] = {Do::launch, Do::update, Do::favourite, Do::achievements,
                                Do::runner, Do::hide, Do::remove};
        const auto *at = std::find(std::begin(kPlay), std::end(kPlay), what);
        return std::pair{tab_of(what), at - std::begin(kPlay)};
    };
    std::stable_sort(items_.begin(), items_.end(), [&rank](const Item &l, const Item &r)
                     { return rank(l.what) < rank(r.what); });
    tabs_.clear();
    for (const Item &item : items_)
    {
        if (tabs_.empty() || tabs_.back() != tab_of(item.what))
            tabs_.push_back(tab_of(item.what));
    }
    tab_for_ = 1.0f;
}

int MoreMenu::tab_index(int row) const
{
    if (row < 0 || static_cast<std::size_t>(row) >= items_.size())
        return 0;
    const int kind = tab_of(items_[static_cast<std::size_t>(row)].what);
    const auto at = std::find(tabs_.begin(), tabs_.end(), kind);
    return at == tabs_.end() ? 0 : static_cast<int>(at - tabs_.begin());
}

float MoreMenu::tab_at() const
{
    const float t = tab_for_ * tab_for_ * (3.0f - 2.0f * tab_for_);
    return tween::lerp(tab_start_, static_cast<float>(tab_index(choice_)), t);
}

orion::TitleFacts MoreMenu::facts_of(const app::Context &context) const
{
    const library::Title &title = context.library.titles[static_cast<std::size_t>(title_at_)];
    orion::TitleFacts facts;
    facts.name = title.name;
    if (title.is_rom())
    {
        const std::size_t slash = title.path.rfind('/');
        facts.file = slash == std::string::npos ? title.path : title.path.substr(slash + 1);
        facts.kind = system_label(title.system);
        facts.plays_with = library::platform_name(title.platform);
    }
    else
    {
        facts.id = title.id;
        facts.version = title.version;
        facts.kind = title.homebrew                              ? tr("Homebrew")
                     : title.category == library::Category::game ? tr("Game")
                                                                 : tr("App");
        facts.plays_with = library::platform_name(title.platform);
        facts.kept_as = title.source == library::Source::image       ? tr("Image")
                        : title.source == library::Source::installed ? tr("Installed")
                        : title.source == library::Source::payload   ? tr("ELF program")
                                                                     : tr("Folder");
        facts.folder = title.source == library::Source::folder;
    }
    facts.released = launchbox::release_text(title.released);
    facts.path = title.path;
    facts.drive = orion::drive_name(orion::drive_of(title.path));
    const orion::PlayLog plays = load_plays(context.library);
    const std::int64_t now = static_cast<std::int64_t>(std::time(nullptr));
    if (const auto found = plays.find(title.id); found != plays.end() && found->second.sessions > 0)
    {
        facts.play_time = orion::play_time_text(found->second.seconds);
        facts.last_played = orion::ago_text(found->second.last, now);
    }
    if (title.added > 0)
        facts.added = orion::ago_text(title.added, now);
    facts.favourite = is_favourite(context.library, title.id);
    facts.texture = title.sharp_texture != 0 ? title.sharp_texture : title.texture;
    const int w = title.sharp_texture != 0 ? title.sharp_width : title.icon_width;
    const int h = title.sharp_texture != 0 ? title.sharp_height : title.icon_height;
    facts.aspect = w > 0 && h > 0 ? static_cast<float>(w) / static_cast<float>(h) : 1.0f;
    return facts;
}

void MoreMenu::open_details(const app::Context &context, app::Feedback &feedback)
{
    details_.open(facts_of(context), feedback);
    mode_ = Mode::details;
}

// The details come out once More is in, and are gone before it goes.
void MoreMenu::move_page(float dt)
{
    constexpr float kOut = 0.3f;
    constexpr float kIn = 0.12f;
    constexpr float kTurn = 0.28f;
    const bool paired = mode_ == Mode::list || mode_ == Mode::details || mode_ == Mode::discs ||
                        mode_ == Mode::update_ask || mode_ == Mode::updating ||
                        mode_ == Mode::name_ask;
    if (!paired)
        behind_ = std::max(0.0f, behind_ - dt / kIn);
    else if (shown_ >= 1.0f)
        behind_ = std::min(1.0f, behind_ + dt / kOut);
    if (paired)
    {
        const float step = mode_ == Mode::details ? dt / kTurn : -dt / kTurn;
        front_ = std::clamp(front_ + step, 0.0f, 1.0f);
    }
}

// The row a step from the one chosen; itself where there is none.
int MoreMenu::row_after(Direction way) const
{
    // The rows of the tab open (of the whole list, without tabs).
    int first = 0;
    int end = static_cast<int>(items_.size());
    const bool tabbed = mode_ == Mode::list && tabs_.size() > 1;
    const int tab = tabbed ? tab_index(choice_) : 0;
    if (tabbed)
    {
        while (first < end && tab_index(first) != tab)
            ++first;
        while (end > first && tab_index(end - 1) != tab)
            --end;
    }
    const int at = choice_ - first;
    int next = choice_;
    if (way == Direction::down || way == Direction::up)
    {
        next += way == Direction::down ? 1 : -1;
        if (high_ > 0 && (next - first) / high_ != at / high_)
            return choice_; // the column ends
    }
    else if (high_ > 0 && way == Direction::left && at >= high_)
        next -= high_;
    else if (high_ > 0 && way == Direction::right && at / high_ < (end - first - 1) / high_)
        next = std::min(choice_ + high_, end - 1); // a shorter last column
    else if (tabbed && way != Direction::none)
    {
        // The first row of the tab beside this one.
        const int to = tab + (way == Direction::right ? 1 : -1);
        for (int i = 0; i < static_cast<int>(items_.size()); ++i)
        {
            if (tab_index(i) == to)
                return i;
        }
        return choice_;
    }
    return next >= first && next < end ? next : choice_;
}

// The name typed: the player's name for it from now on, or with nothing
// typed (or its own name), its own back. The app renames it between frames
// (Context::new_names), as ORION's library does.
void MoreMenu::rename(app::Context &context, std::string name, app::Feedback &feedback)
{
    const library::Title &title = context.library.titles[static_cast<std::size_t>(title_at_)];
    while (!name.empty() && name.back() == ' ')
        name.pop_back();
    while (!name.empty() && name.front() == ' ')
        name.erase(0, 1);
    const std::string own = title.own_name.empty() ? title.name : title.own_name;
    if (name == own)
        name.clear();
    const std::string why = change_prefs(context.library,
                                         [&](orion::LibraryPrefs &prefs)
                                         {
                                             prefs.set_title_name(title.id, name);
                                             return true;
                                         });
    if (!why.empty())
    {
        say(trf("Could not rename {0}: {1}", {title.name, why}));
        feedback.play(audio::Cue::error);
        return;
    }
    context.new_names.emplace_back(title.id, name);
    say(name.empty() ? trf("{0} has its own name again", {own}) : trf("Renamed to {0}", {name}));
    feedback.play(audio::Cue::saved);
}

std::string keep_cover(const std::string &state_dir, const std::string &id,
                       const std::string &bytes, bool square)
{
    // One level at a time: the first cover chosen may be two deep.
    std::string folder = state_dir + "/custom-art";
    save::ensure_directory(folder);
    if (square)
    {
        folder += "/square";
        save::ensure_directory(folder);
    }
    for (const char *old : {".png", ".jpg", ".jpeg"})
        ::unlink((folder + "/" + id + old).c_str());
    return save::write_atomic(folder + "/" + id + ".png", bytes);
}

// The picture chosen becomes the player's own for the title (custom-art,
// which wins over LaunchBox's cover); the app shows it between frames.
void MoreMenu::offer_name(app::Context &context, const std::string &official,
                          app::Feedback &feedback)
{
    const library::Title &title = context.library.titles[static_cast<std::size_t>(title_at_)];
    const auto same = [](const std::string &a, const std::string &b)
    {
        return std::equal(a.begin(), a.end(), b.begin(), b.end(),
                          [](unsigned char x, unsigned char y)
                          { return std::tolower(x) == std::tolower(y); });
    };
    if (official.empty() || official.size() > orion::kMaxTitleName || same(official, title.name))
        return;
    official_ = official;
    items_ = {{Do::name_keep}, {Do::name_take}};
    choice_ = 0;
    if (page_)
        behind_ = front_ = 0.0f;
    mode_ = Mode::name_ask;
    feedback.play(audio::Cue::modal_open);
}

void MoreMenu::take_picture(app::Context &context, app::Feedback &feedback)
{
    const library::Title &title = context.library.titles[static_cast<std::size_t>(title_at_)];
    // A square cover is kept apart: it is Blades' card and list, not the
    // large picture (looks::attach_square_pictures reads it first).
    const std::string folder = custom_art(context.library) + (picking_square_ ? "/square" : "");
    std::string bytes;
    std::string why;
    if (!save::read_file(covers_.file(), &bytes, 32u << 20))
        why = tr("could not read it");
    else
        why = keep_cover(context.library.state_dir, title.id, bytes, picking_square_);
    if (!why.empty())
    {
        say(trf("Could not save the picture: {0}", {why}));
        feedback.play(audio::Cue::error);
        return;
    }
    const std::string official = covers_.found_name();
    covers_.close();
    mode_ = Mode::closed;
    context.custom_art_changed = true;
    // The same file name as a picture chosen before: loaded again all the same.
    if (!picking_square_)
        context.new_icons.emplace_back(title.id, folder + "/" + title.id + ".png");
    else // the same path as a square chosen before: loaded again all the same
        context.new_squares.push_back(title.id);
    say(trf("New picture for {0}", {title.name}));
    feedback.play(audio::Cue::saved);
    offer_name(context, official, feedback);
}

// The cover the player chose goes: the sources' own shows again, main or
// secondary, whichever was being chosen. The app puts it back between frames.
void MoreMenu::automatic_picture(app::Context &context, app::Feedback &feedback)
{
    const library::Title &title = context.library.titles[static_cast<std::size_t>(title_at_)];
    const std::string folder = custom_art(context.library) + (picking_square_ ? "/square/" : "/");
    for (const char *old : {".png", ".jpg", ".jpeg"})
        ::unlink((folder + title.id + old).c_str());
    covers_.close();
    mode_ = Mode::closed;
    context.custom_art_changed = true;
    say(trf("{0} has its automatic cover again", {title.name}));
    feedback.play(audio::Cue::saved);
}

void MoreMenu::act(app::Context &context, const Item &item, app::Feedback &feedback,
                   Launcher &launcher)
{
    const library::Title &title = context.library.titles[static_cast<std::size_t>(title_at_)];
    left_at_ = item.what;
    switch (item.what)
    {
    case Do::launch:
        mode_ = Mode::closed;
        launcher.press(context, entry_, feedback);
        return;
    case Do::update_first:
        context.engine.error.clear();
        context.engine.ask(engine_ask("tu", title.id));
        mode_ = Mode::updating;
        items_ = {{Do::stop}};
        choice_ = 0;
        feedback.play(audio::Cue::select);
        return;
    case Do::name_keep:
        mode_ = Mode::closed;
        feedback.play(audio::Cue::modal_close);
        return;
    case Do::name_take:
        mode_ = Mode::closed;
        rename(context, official_, feedback);
        return;
    case Do::play_as_is:
        mode_ = Mode::closed;
        launcher.press_as_is(context, entry_, feedback, update_disc_);
        return;
    case Do::disc:
        mode_ = Mode::closed;
        launcher.press(context, entry_, feedback, item.player);
        return;
    case Do::stop:
        // An update goes on installing; only the start is given up.
        mode_ = Mode::closed;
        feedback.play(audio::Cue::modal_close);
        return;
    case Do::details:
        open_details(context, feedback);
        return;
    case Do::open_case:
        mode_ = launcher.look(context, entry_, feedback) ? Mode::looking : Mode::closed;
        return;
    case Do::favourite:
        mode_ = Mode::closed;
        favourite(context, title_at_, feedback);
        return;

    case Do::remove:
        if (!sure_)
        {
            sure_ = true;
            feedback.play(audio::Cue::select);
            return;
        }
        mode_ = Mode::closed;
        shown_ = 0.0f; // no fading out over a title that is about to be gone
        context.request = {app::HostRequest::remove_game, title.id, 0.0f};
        feedback.play(audio::Cue::select);
        return;
    case Do::about:
        context.engine.about = facts_of(context);
        [[fallthrough]];
    case Do::engine:
    case Do::patches:
    case Do::content:
    case Do::achievements:
    case Do::runner:
    case Do::optimized:
    case Do::update:
        mode_ = Mode::closed;
        shown_ = 0.0f; // the settings screen comes in its place
        context.engine.open_game = title.id;
        context.engine.open_kind = item.what == Do::patches     ? "patches"
                                   : item.what == Do::content   ? "content"
                                   : item.what == Do::achievements ? "achievements"
                                   : item.what == Do::about ? "about"
                                   : item.what == Do::runner    ? "runner"
                                   : item.what == Do::update    ? "tu"
                                   : item.what == Do::optimized ? "optimized"
                                                                : "settings";
        feedback.play(audio::Cue::select);
        return;
    case Do::hide:
    {
        mode_ = Mode::closed;
        const bool hide = !is_hidden(context.library, title.id);
        const std::string why = set_hidden(context.library, title.id, hide);
        if (!why.empty())
        {
            say(trf("Could not change {0}: {1}", {title.name, why}));
            feedback.play(audio::Cue::error);
            return;
        }
        context.choices_changed = true;
        say(hide ? trf("{0} is hidden: it is in Hidden, at the end", {title.name})
                 : trf("{0} is back in its channel", {title.name}));
        feedback.play(audio::Cue::select);
        return;
    }
    case Do::rename:
        typing_.open(tr("Rename"),
                     trf("Empty gives it its own name back: {0}",
                         {title.own_name.empty() ? title.name : title.own_name}),
                     title.name, orion::kMaxTitleName);
        mode_ = Mode::typing;
        naming_new_ = false;
        feedback.play(audio::Cue::modal_open);
        return;
    case Do::picture:
    case Do::square_picture:
    {
        launchbox::Want want;
        if (!want_of(context.library, title.id, &want))
            return;
        // SteamGridDB's covers too when it is on (Settings, Metadata), the
        // shape the title is shown in; read here, once, as the picker opens.
        const std::string &state_dir = context.library.state_dir;
        const orion::LibraryPrefs prefs = orion::load_prefs(state_dir);
        const std::string system = shape_system(title);
        const bool square = !system.empty() && prefs.square_system(system);
        std::string key;
        if (prefs.grid_on && !state_dir.empty())
            key = orion::read_service_key(state_dir, orion::kSteamGridDb);
        picking_square_ = item.what == Do::square_picture;
        covers_.open(state_dir, prefs, std::move(key), std::move(want), square, picking_square_,
                     picking_square_ ? title.square_icon : title.icon,
                     picking_square_ ? custom_square(context.library, title.id)
                                     : !custom_picture(context.library, title.id).empty(),
                     title.name,
                     picking_square_  ? tr("Choose secondary cover")
                     : square_choice_ ? tr("Choose main cover")
                                      : tr("Choose picture"));
        mode_ = Mode::pictures;
        feedback.play(audio::Cue::modal_open);
        return;
    }
    case Do::file_picture:
        mode_ = Mode::closed;
        context.request = {app::HostRequest::pick_picture, title.id, 0.0f};
        feedback.play(audio::Cue::select);
        return;
    }
}

void MoreMenu::come_back(const app::Context &context, app::Feedback &feedback)
{
    open_list(context);
    choice_ = 0;
    for (int i = 0; i < static_cast<int>(items_.size()); ++i)
    {
        if (items_[static_cast<std::size_t>(i)].what == left_at_)
            choice_ = i;
    }
    feedback.play(audio::Cue::back);
}


bool MoreMenu::update(app::Context &context, const InputFrame &input, const Entry *focused,
                      float dt, app::Feedback &feedback, Launcher &launcher)
{
    const bool listing = mode_ == Mode::list || mode_ == Mode::discs ||
                         mode_ == Mode::update_ask || mode_ == Mode::updating ||
                         mode_ == Mode::name_ask;
    const bool panels = listing || (page_ && mode_ == Mode::details);
    const float step = dt / fade_for_;
    if (listing)
        listed_ = mode_;
    shown_ = std::clamp(shown_ + (panels ? step : -step), 0.0f, 1.0f);
    if (page_)
        move_page(dt);
    tab_for_ = std::min(1.0f, tab_for_ + dt / 0.2f);
    note_for_ = std::max(0.0f, note_for_ - dt);
    details_.update();
    details_shown_ = std::clamp(details_shown_ + (details_.is_open() ? step : -step), 0.0f, 1.0f);
    typing_.update(dt);
    const std::vector<library::Title> &titles = context.library.titles;
    const bool valid = title_at_ >= 0 && static_cast<std::size_t>(title_at_) < titles.size() &&
                       titles[static_cast<std::size_t>(title_at_)].id == title_id_;
    if (mode_ != Mode::closed && !valid)
    {
        covers_.close();
        mode_ = Mode::closed;
    }
    if (mode_ != Mode::pictures && std::exchange(showing_, false))
        context.backdrop_path.clear();

    if (mode_ == Mode::closed && !context.ask_name.empty())
    {
        const std::string id = std::exchange(context.ask_name, {});
        for (std::size_t i = 0; i < titles.size(); ++i)
        {
            if (titles[i].id != id)
                continue;
            title_at_ = static_cast<int>(i);
            title_id_ = id;
            typing_.open(tr("Name this game"), tr("Press Back to keep the file's name"),
                         titles[i].name, orion::kMaxTitleName);
            mode_ = Mode::typing;
            naming_new_ = true;
            feedback.play(audio::Cue::modal_open);
            return true;
        }
    }

    switch (mode_)
    {
    case Mode::closed:
    {
        // Once an opened case has shut, or the page More opened was left.
        if (!launcher.playing() && (std::exchange(context.engine.back_to_more, false) ||
                                    std::exchange(case_back_, false)))
        {
            if (valid)
            {
                come_back(context, feedback);
                return true;
            }
        }
        const bool title = focused != nullptr && focused->title_at >= 0 &&
                           static_cast<std::size_t>(focused->title_at) < titles.size();
        if (Entry asked; launcher.take_question(&asked) && asked.title_at >= 0 &&
                         static_cast<std::size_t>(asked.title_at) < titles.size())
        {
            title_at_ = asked.title_at;
            title_id_ = titles[static_cast<std::size_t>(title_at_)].id;
            entry_ = asked;
            items_.clear();
            const std::size_t discs = titles[static_cast<std::size_t>(title_at_)].discs.size();
            for (std::size_t i = 0; i < discs; ++i)
                items_.push_back({Do::disc, Kind::games, static_cast<int>(i)});
            choice_ = 0;
            if (page_)
            {
                details_.preview(facts_of(context)); // its cover and name
                behind_ = front_ = 0.0f;
            }
            mode_ = Mode::discs;
            feedback.play(audio::Cue::modal_open);
            return true;
        }
        int disc = -1;
        if (Entry asked; launcher.take_update_question(&asked, &disc) && asked.title_at >= 0 &&
                         static_cast<std::size_t>(asked.title_at) < titles.size())
        {
            title_at_ = asked.title_at;
            title_id_ = titles[static_cast<std::size_t>(title_at_)].id;
            entry_ = asked;
            update_disc_ = disc;
            ask_update(context);
            feedback.play(audio::Cue::modal_open);
            return true;
        }
        // I: straight to the Information tab.
        const bool info = input.info && title;
        const bool square = input.is_pressed(Action::west);
        if (!info && !square && !input.is_pressed(Action::menu))
            return false;
        if (!title)
        {
            // A tile that is not a title (Settings) has neither.
            feedback.play(audio::Cue::error);
            return true;
        }
        if (square)
        {
            favourite(context, focused->title_at, feedback);
            return true;
        }
        title_at_ = focused->title_at;
        title_id_ = titles[static_cast<std::size_t>(title_at_)].id;
        entry_ = *focused;
        open_list(context);
        if (info)
        {
            for (int i = static_cast<int>(items_.size()) - 1; i >= 0; --i)
            {
                if (tab_of(items_[static_cast<std::size_t>(i)].what) == 1)
                    choice_ = i;
            }
        }
        feedback.play(audio::Cue::modal_open);
        return true;
    }
    case Mode::looking:
        // The case stays open until a button shuts it; it shuts backwards.
        if (!launcher.playing())
        {
            mode_ = Mode::closed;
            return true;
        }
        if (input.is_pressed(Action::back) || input.is_pressed(Action::confirm) ||
            input.is_pressed(Action::menu))
        {
            launcher.close_look();
            case_back_ = !input.is_pressed(Action::menu);
            feedback.play(audio::Cue::toggle);
        }
        return true;
    case Mode::details:
        if (page_ && input.is_pressed(Action::back))
        {
            details_.close(feedback);
            mode_ = Mode::list;
            return true;
        }
        switch (details_.handle(input, feedback))
        {
        case orion::TitleDetails::Choice::play:
            details_.close(feedback);
            mode_ = Mode::closed;
            launcher.press(context, entry_, feedback);
            break;
        case orion::TitleDetails::Choice::favourite:
        {
            // The favourites are read again between frames: the star is
            // the other one once the file was written.
            const bool was =
                is_favourite(context.library, titles[static_cast<std::size_t>(title_at_)].id);
            context.choices_changed = false;
            favourite(context, title_at_, feedback);
            details_.set_favourite(context.choices_changed ? !was : was);
            break;
        }
        case orion::TitleDetails::Choice::closed:
            mode_ = Mode::closed;
            break;
        case orion::TitleDetails::Choice::none:
            if (!details_.is_open())
                mode_ = Mode::closed;
            break;
        }
        return true;
    case Mode::typing:
    {
        const Typing::Ended ended = typing_.handle(input, feedback);
        if (ended == Typing::Ended::no)
            return true;
        mode_ = Mode::closed;
        feedback.play(audio::Cue::modal_close);
        if (ended == Typing::Ended::done)
            rename(context, typing_.text(), feedback);
        // Given up with Back: the name of a game just added has no More behind.
        else if (input.is_pressed(Action::back) && !naming_new_)
            come_back(context, feedback);
        return true;
    }
    case Mode::pictures:
    {
        switch (covers_.update(context, input, dt, feedback))
        {
        case CoverGrid::Done::no:
            break;
        case CoverGrid::Done::taken:
            take_picture(context, feedback);
            break;
        case CoverGrid::Done::automatic:
            automatic_picture(context, feedback);
            break;
        case CoverGrid::Done::back:
            covers_.close();
            open_list(context);
            for (int i = 0; i < static_cast<int>(items_.size()); ++i)
            {
                if (items_[static_cast<std::size_t>(i)].what ==
                    (picking_square_ ? Do::square_picture : Do::picture))
                    choice_ = i;
            }
            break;
        case CoverGrid::Done::closed:
            covers_.close();
            mode_ = Mode::closed;
            feedback.play(audio::Cue::modal_close);
            break;
        }
        // The cover viewed is the one the shell loads as the backdrop.
        if (mode_ == Mode::pictures && covers_.viewing())
        {
            context.backdrop_path = covers_.file();
            showing_ = true;
        }
        else if (std::exchange(showing_, false))
            context.backdrop_path.clear();
        return true;
    }
    case Mode::updating:
        if (!context.engine.waiting)
        {
            if (context.engine.error.empty())
            {
                mode_ = Mode::closed;
                launcher.press_as_is(context, entry_, feedback, update_disc_);
            }
            else
            {
                // Not started: asked again, told why.
                say(context.engine.error);
                ask_update(context);
                feedback.play(audio::Cue::error);
            }
            return true;
        }
        break;
    case Mode::list:
    case Mode::discs:
    case Mode::update_ask:
    case Mode::name_ask:
        break;
    }

    const int count = static_cast<int>(items_.size());
    // The triggers step through the tabs (and a click on one presses them).
    const int tab_step = input.is_pressed(Action::jump_next)   ? 1
                         : input.is_pressed(Action::jump_prev) ? -1
                                                               : 0;
    if (tab_step != 0 && mode_ == Mode::list && tabs_.size() > 1)
    {
        const int to = tab_index(choice_) + tab_step;
        for (int i = 0; i < count; ++i)
        {
            if (tab_index(i) == to)
            {
                move_to_row(i);
                feedback.play(audio::Cue::tab);
                break;
            }
        }
    }
    else if (const int next = row_after(input.nav); next != choice_)
    {
        move_to_row(next);
        feedback.play(high_ > 0 && input.nav == Direction::left ? audio::Cue::flip
                                                               : audio::Cue::focus);
    }
    else if (input.is_pressed(Action::back) || input.is_pressed(Action::menu))
    {
        mode_ = Mode::closed;
        feedback.play(audio::Cue::modal_close);
    }
    else if (input.is_pressed(Action::west) && mode_ == Mode::list)
    {
        mode_ = Mode::closed;
        favourite(context, title_at_, feedback);
    }
    else if (input.is_pressed(Action::confirm) && choice_ >= 0 && choice_ < count)
        act(context, items_[static_cast<std::size_t>(choice_)], feedback, launcher);
    return true;
}

std::string MoreMenu::label_of(const app::Context &context, const Item &item) const
{
    const library::Title &title = context.library.titles[static_cast<std::size_t>(title_at_)];
    switch (item.what)
    {
    case Do::launch:
        return tr("Launch");
    case Do::details:
        return tr("Details…");
    case Do::open_case:
        return tr("Open case");
    case Do::favourite:
        return is_favourite(context.library, title.id) ? tr("Remove from Favorites")
                                                       : tr("Add to Favorites");
    case Do::hide:
        return is_hidden(context.library, title.id) ? tr("Show this title") : tr("Hide this title");
    case Do::rename:
        return tr("Rename…");
    case Do::picture:
        return square_choice_ ? tr("Choose main cover…") : tr("Choose picture…");
    case Do::square_picture:
        return tr("Choose secondary cover…");
    case Do::file_picture:
        return tr("Picture from a file…");
    case Do::remove:
        return sure_ ? tr("Press again to remove") : tr("Remove game");
    case Do::engine:
        return tr("Xenia Settings…");
    case Do::patches:
        return tr("Game patches…");
    case Do::content:
        return tr("DLC and updates…");
    case Do::achievements:
        return tr("Achievements…");
    case Do::about:
        return tr("About this game…");
    case Do::update:
        return tr("Install update");
    case Do::runner:
        return tr("Run with…");
    case Do::optimized:
        return tr("Optimized settings…");
    case Do::disc:
        return item.player >= 0 && static_cast<std::size_t>(item.player) < title.discs.size()
                   ? title.discs[static_cast<std::size_t>(item.player)].label
                   : "";
    case Do::stop:
        return listed_ == Mode::updating ? tr("Cancel") : tr("Stop");
    case Do::update_first:
        return tr("Yes, update first");
    case Do::play_as_is:
        return tr("No, just play");
    case Do::name_keep:
        return trf("Keep {0}", {title.name});
    case Do::name_take:
        return trf("Use {0}", {official_});
    }
    return "";
}

std::string MoreMenu::hint_of(const app::Context &context, const Item &item) const
{
    switch (item.what)
    {
    case Do::favourite:
        return tr(button_name(context.settings, Pad::square));
    case Do::stop:
        return listed_ == Mode::updating ? context.engine.progress : "";
    case Do::picture:
    case Do::square_picture:
        return picture_sources_;
    case Do::remove:
        return tr("The game's files stay");
    default:
        return "";
    }
}

MorePanel tab_page(const MorePanel &panel)
{
    MorePanel page = panel;
    if (panel.tabs.empty())
        return page;
    page.rows.clear();
    page.choice = 0;
    for (int i = 0; i < static_cast<int>(panel.rows.size()); ++i)
    {
        if (panel.rows[static_cast<std::size_t>(i)].tab != panel.tab)
            continue;
        if (i == panel.choice)
            page.choice = static_cast<int>(page.rows.size());
        page.rows.push_back(panel.rows[static_cast<std::size_t>(i)]);
    }
    return page;
}

int steps_to(const orion::TitleDetails &details, int row)
{
    const int focus = details.focus();
    int steps = 0;
    for (int i = std::min(focus, row) + 1; i <= std::max(focus, row); ++i)
        steps += i >= 0 && details.rows()[static_cast<std::size_t>(i)].focusable ? 1 : 0;
    return row < focus ? -steps : steps;
}

void MoreMenu::draw_list(gfx::DrawList &list, const app::Context &context, float a) const
{
    if (!panel_)
        return;
    const library::Title &title = context.library.titles[static_cast<std::size_t>(title_at_)];
    const std::string heading =
        listed_ == Mode::discs ? tr("Choose a disc")
        : listed_ == Mode::update_ask ? tr("Install the update?")
        : listed_ == Mode::updating ? tr("Installing the update…")
        : listed_ == Mode::name_ask ? tr("Which name?")
            : tr("More");
    MorePanel panel;
    panel.heading = heading;
    panel.name = title.name;
    panel.entry = &entry_;
    for (const Item &item : items_)
        panel.rows.push_back(
            {label_of(context, item), hint_of(context, item)});
    panel.choice = choice_;
    if (listed_ == Mode::list && tabs_.size() > 1)
    {
        for (const int kind : tabs_)
            panel.tabs.push_back(kind == 0 ? tr("Play") : kind == 1 ? tr("Information") : "Xenia");
        for (std::size_t i = 0; i < panel.rows.size(); ++i)
            panel.rows[i].tab = tab_index(static_cast<int>(i));
        panel.tab = tab_index(choice_);
        panel.tab_from = tab_from_;
        panel.tab_for = tab_for_;
        panel.tab_at = tab_at();
    }
    panel.favourite = listed_ == Mode::list;
    panel.shown = a;
    if (page_)
    {
        panel.details = &details_;
        panel.behind = behind_;
        panel.front = front_;
    }
    panel_(list, panel);
}

void MoreMenu::draw(gfx::DrawList &list, const app::Context &context) const
{
    const ui::FontRef &bold = context.fonts.semibold;
    if (bold.font == nullptr)
        return;
    const std::vector<library::Title> &titles = context.library.titles;
    const bool valid = title_at_ >= 0 && static_cast<std::size_t>(title_at_) < titles.size();
    if (valid && shown_ > 0.0f)
        draw_list(list, context, shown_);
    if (valid && mode_ == Mode::typing)
        typing_.draw(list, context);
    if (valid && mode_ == Mode::pictures)
        covers_.draw(list, context);
    if (page_)
    {
        // Drawn with More's.
    }
    else if (details_panel_ && details_shown_ > 0.0f)
    {
        details_panel_(list, details_, details_shown_);
    }
    if (note_for_ > 0.0f)
    {
        const float alpha = std::min(1.0f, note_for_ / 0.3f);
        constexpr float kSize = 30.0f;
        constexpr float kPad = 34.0f;
        constexpr float kHeight = 64.0f;
        const float width = bold.measure(note_, kSize) + kPad * 2.0f;
        const gfx::Rect pill = {(1920.0f - width) / 2.0f, 72.0f, width, kHeight};
        list.rounded_rect(pill, kHeight / 2.0f, gfx::Color::rgb(0x000000, 0.72f * alpha));
        ui::text(list, bold, note_, 960.0f, pill.y + 43.0f, kSize, gfx::Color::rgb(0xffffff, alpha),
                 gfx::Align::center);
    }
}

} // namespace hui::looks
