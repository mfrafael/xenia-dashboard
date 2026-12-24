// Dashboard looks - The Settings screen: one page per tile of the Settings channel.
// Copyright (C) 2026 mfrafael
// SPDX-License-Identifier: GPL-3.0-or-later

#include "looks/settings_screen.hpp"

#include "looks/languages.hpp"
#include "looks/settings_rows.hpp"

#include "core/i18n.hpp"
#include "looks/buttons.hpp"
#include "orion/steamgriddb.hpp"
#include "looks/metadata_sources.hpp"
#include "ui/fonts.hpp"

#include <algorithm>
#include <cmath>
#include <string>
#include <utility>
#include <vector>

namespace hui::looks
{

using namespace settings_rows;

using i18n::tr;
using i18n::trf;

namespace
{

constexpr float kSaveAfter = 0.75f; // prefs are written once the player rests

std::vector<std::string> levels()
{
    std::vector<std::string> all;
    all.push_back(tr("Off"));
    for (int i = 1; i <= 10; ++i)
        all.push_back(std::to_string(i));
    return all;
}

const char *page_name(Role page)
{
    switch (page)
    {
    case Role::metadata:
        return i18n::marked("Metadata");
    case Role::sound:
        return i18n::marked("Sound");
    case Role::system:
        return i18n::marked("System");
    case Role::dashboard:
        return i18n::marked("Dashboard");
    case Role::xenia:
        return i18n::marked("Xenia Settings");
    default:
        return i18n::marked("Settings");
    }
}

bool is_page(Role role)
{
    return role == Role::metadata || role == Role::sound || role == Role::system ||
           role == Role::dashboard || role == Role::xenia;
}

// The page that edits the library's prefs.
bool edits_prefs(Role page)
{
    return page == Role::metadata;
}

// The tiles with pages inside: Circle comes back from one to the list.
bool has_pages(Role page)
{
    return edits_prefs(page) || page == Role::xenia;
}

} // namespace

void SettingsScreen::build(const app::Context &context)
{
    const Settings &s = context.settings;
    if (sub_ == Sub::setup)
    {
        build_setup(context);
        return;
    }
    form_.clear();
    switch (page_)
    {
    case Role::xenia:
        build_engine(context);
        // The wizard opened this page: a way on that is seen.
        if (context.setup.away && sub_ == Sub::top && (kind_ == "versions" || kind_ == "folders"))
            form_.add_action(kSetupContinue, tr("Continue")).description =
                tr("On to the next step of the setup");
        break;
    case Role::sound:
        form_.add_choice(kMusic, tr("Music"), {tr("Off"), tr("On")}, s.music_volume > 0 ? 1 : 0)
            .description = tr("The dashboard's background music");
        form_.add_choice(kEffects, tr("Sound effects"), levels(), s.sfx_volume).description =
            tr("The swooshes of the looks and of opening a game");
        form_.add_choice(kMenu, tr("Menu sounds"), levels(), s.ui_volume).description =
            tr("Moving, choosing and going back");
        break;
    case Role::system:
    {
        form_
            .add_choice(kWindowMode, tr("Display mode"),
                        {tr("Windowed"), tr("Borderless fullscreen"),
                         tr("Exclusive fullscreen")},
                        s.window_mode)
            .description = tr("In a window or on the whole screen. Alt+Enter or F11 switches too");
        form_
            .add_choice(kPcGames, tr("PC games"), {tr("Separate"), tr("Together")},
                        s.pc_together ? 1 : 0)
            .description = tr("A tab of their own, or in one tab with the Xbox 360 games");
        form_
            .add_choice(kCheckUpdates, tr("Look for game updates"), {tr("Off"), tr("On")},
                        s.check_updates ? 1 : 0)
            .description = tr("Marks the games with a title update to install. Their title "
                              "IDs are sent to XboxUnity");
        form_
            .add_choice(kDiscAnimation, tr("Disc boot animation"), {tr("Off"), tr("On")},
                        s.disc_animation ? 1 : 0)
            .description = tr("The case, disc and console shown as a game is opened");
        form_
            .add_choice(kBootVideo, tr("Boot video"), {tr("Off"), tr("Classic"), tr("Kinect")},
                        s.boot_video ? 1 + s.boot_intro : 0)
            .description = tr("The Xbox 360 opening while the dashboard starts");
        form_.add_choice(kButtons, tr("Buttons"), {"Xbox", "PlayStation"}, s.xbox_glyphs ? 0 : 1)
            .description = tr("How the dashboard names the controller's buttons");
        form_
            .add_choice(kEndless, tr("Endless scrolling"), {tr("Off"), tr("On")}, s.endless ? 1 : 0)
            .description = tr("After the last game comes the first again");
        form_.add_action(kControls, tr("Controls")).description =
            tr("What each button and key does");
        std::vector<std::string> names;
        int at = 0;
        for (const Language &one : context.languages)
        {
            if (one.code == s.language)
                at = static_cast<int>(names.size());
            names.push_back(one.name);
        }
        if (names.size() > 1)
            form_.add_choice(kLanguage, tr("Language"), std::move(names), at).description =
                tr("Games keep their own names");
        form_
            .add_choice(kAnimations, tr("Animations"),
                        {tr("On"), tr("Follow the system"), tr("Off")}, s.animations)
            .description = tr("The moving between screens. Follow the system does as the "
                              "computer is set");
        form_
            .add_choice(kAppUpdates, tr("Dashboard updates"),
                        {tr("Off"), tr("Tell me"), tr("Install")}, s.app_updates)
            .description = tr("What happens at the start when there is a new version");
        form_.add_action(kAppUpdateNow, tr("Look for a new version")).description =
            trf("This is version {0}", {context.version});
        {
            std::vector<std::string> times = {tr("Off")};
            for (int halves = 1; halves <= Settings::kMostNotice; ++halves)
                times.push_back(std::to_string(halves / 2) + (halves % 2 != 0 ? ".5" : "") + " s");
            form_.add_choice(kNotice, tr("Notification time"), std::move(times), s.notice_halves)
                .description = tr("How long a notification stays. A game that does not start "
                                  "is told even when they are off");
            // The row to try one is hidden; turn this on to bring it back.
            constexpr bool kOfferNoticeTest = false;
            if constexpr (kOfferNoticeTest)
                form_.add_action(kNoticeTest, tr("Test notification")).description =
                    tr("Shows one, to see how long it stays");
        }
        // A controller has no window to close.
        form_.add_action(kExit, tr("Exit to desktop")).description =
            tr("Close Xenia Dashboard");
        break;
    }
    case Role::dashboard:
        for (std::size_t i = 0; i < context.looks.size(); ++i)
        {
            const app::LookName &look = context.looks[i];
            ui::FormRow &row = form_.add_action(kLookRow + static_cast<int>(i), look.name);
            if (static_cast<int>(i) == context.look)
                row.text = tr("In use");
            row.description =
                (look.year.empty() ? "" : trf("From {0}. ", {look.year})) +
                tr("Tip: drag up or down with the mouse to switch on any screen");
        }
        // The NXE's background can be changed; the others draw their own.
        if (static_cast<std::size_t>(context.look) < context.looks.size() &&
            context.looks[static_cast<std::size_t>(context.look)].name == "NXE")
        {
            std::vector<std::string> names = {tr("Original")};
            for (int n = 1; n <= Settings::kWallpapers; ++n)
                names.push_back(std::to_string(n));
            form_.add_choice(kWallpaper, tr("Wallpaper"), std::move(names), s.wallpaper)
                .description = tr("The picture behind the NXE");
        }
        form_.add_action(kSetupStart, tr("Install wizard")).description =
            tr("Choose the dashboard, Xenia, the game folders and the covers again");
        break;
    case Role::metadata:
    {
        const std::vector<const MetadataSource *> sources = ordered_sources(prefs_);
        const auto add_no_square = [this]
        {
            form_
                .add_choice(kNoSquare, tr("No square picture"), {tr("Blur"), tr("Crop"), tr("Stretch")},
                            prefs_.square_fallback == "crop"      ? 1
                            : prefs_.square_fallback == "stretch" ? 2
                                                                  : 0)
                .description = tr("Blades' card and list, when no source has a square one");
        };
        switch (sub_)
        {
        case Sub::top:
            for (std::size_t i = 0; i < sources.size(); ++i)
                form_.add_action(kSourceRow + static_cast<int>(i), sources[i]->name).description =
                    tr("What it fetches");
            add_no_square();
            form_.add_action(kCoversAgain, tr("Download all covers again")).description =
                tr("Fetched covers are downloaded again. The pictures you chose stay");
            form_.add_action(kCleanUp, tr("Clean up pictures")).description =
                tr("Covers of games no longer in the library");
            break;
        case Sub::cleanup:
            if (cleaning_)
            {
                form_.add_value(kCleanInfo, tr("Deleting pictures"), cleaning_text()).description =
                    tr("You can go on using the dashboard");
                break;
            }
            if (leftovers_.files.empty())
            {
                form_.add_value(kCleanInfo, tr("Nothing to clean up"), "");
                break;
            }
            form_
                .add_value(kCleanInfo, tr("Games no longer in the library"),
                           leftovers_text(leftovers_))
                .description = tr("A drive not plugged in makes its games look gone");
            form_.add_action(kCleanNow, tr("Delete their pictures")).description =
                tr("Their covers, the ones you chose too");
            break;
        case Sub::source:
            if (source_ >= 0 && static_cast<std::size_t>(source_) < sources.size())
            {
                sources[static_cast<std::size_t>(source_)]->rows(form_, prefs_, context);
                form_.add_action(kMoveUp, tr("Move up")).description =
                    tr("Sources higher up win when two have a picture");
                form_.add_action(kMoveDown, tr("Move down")).description =
                    tr("Sources higher up win when two have a picture");
            }
            break;
        default:
            break;
        }
        break;
    }
    default:
        break;
    }
}

void SettingsScreen::open(app::Context &context, Role page, app::Feedback &feedback)
{
    page_ = page;
    sub_ = Sub::top;
    open_ = true;
    dirty_ = false;
    sure_ = false;
    typing_.close();
    if (page == Role::xenia)
    {
        // More asks for a game's page; the tile for the system's.
        game_ = context.engine.open_game;
        kind_ = context.engine.open_kind.empty() ? "settings" : context.engine.open_kind;
        context.engine.open_game.clear();
        context.engine.open_kind.clear();
        context.engine.view = {};
        context.engine.error.clear();
        seen_ = context.engine.revision;
        bool ask = true;
        if (kind_ == "about")
        {
            about_scroll_ = about_last_ = 0;
            orion::TitleFacts facts = context.engine.about;
            about_released_ = std::move(facts.released);
            facts.released.clear();
            about_file_.open(std::move(facts), feedback);
            // A PC game is in no catalogue of the console's.
            for (const library::Title &title : context.library.titles)
                ask = ask && !(title.id == game_ && title.pc);
        }
        if (ask)
            context.engine.ask(engine_ask(kind_ == "settings" ? "open" : kind_, game_));
        if (kind_ == "tu") // what comes back is the DLC and updates page
            kind_ = "content";
    }
    if (edits_prefs(page))
        prefs_ = orion::load_prefs(context.library.state_dir);
    build(context);
    form_.set_focus(0);
    if (page == Role::dashboard)
        form_.focus_row(kLookRow + context.look);
    feedback.play(audio::Cue::modal_open);
}

void SettingsScreen::close_quietly(app::Context &context)
{
    context.setup.away = false; // left by a swipe: the step is not done
    save(context);
    typing_.close();
    open_ = false;
    shown_ = 0.0f;
    previewing_ = false;
    preview_ = 0.0f;
}

void SettingsScreen::save(app::Context &context)
{
    if (!dirty_)
        return;
    dirty_ = false;
    // Only the page's own choices, over what is on disk now: other screens
    // (More's Rename, Move to) write to the same file while this one waits.
    orion::LibraryPrefs prefs = orion::load_prefs(context.library.state_dir);
    prefs.auto_art = prefs_.auto_art;
    prefs.art_discs = prefs_.art_discs;
    prefs.art_carts = prefs_.art_carts;
    prefs.art_square = prefs_.art_square;
    prefs.mame_names = prefs_.mame_names;
    prefs.square_systems = prefs_.square_systems;
    prefs.source_order = prefs_.source_order;
    prefs.grid_on = prefs_.grid_on;
    prefs.grid_covers = prefs_.grid_covers;
    prefs.grid_square = prefs_.grid_square;
    prefs.xenia_on = prefs_.xenia_on;
    prefs.xenia_names = prefs_.xenia_names;
    prefs.square_fallback = prefs_.square_fallback;
    if (orion::save_prefs(context.library.state_dir, prefs))
        context.metadata_changed = true;
}

void SettingsScreen::apply(app::Context &context, int id, ui::Event event, app::Feedback &feedback)
{
    if (sub_ == Sub::setup)
    {
        if (event == ui::Event::activated)
            apply_setup(context, id, feedback);
        return;
    }
    if (id == kSetupContinue)
    {
        if (event == ui::Event::activated)
        {
            open_ = false;
            feedback.play(audio::Cue::modal_close);
        }
        return;
    }
    if (page_ == Role::dashboard && id == kSetupStart)
    {
        if (event == ui::Event::activated)
        {
            context.setup = {0, false, true};
            open_ = false; // the next frame brings the first card
        }
        return;
    }
    if (page_ == Role::xenia)
    {
        apply_engine(context, id, event, feedback);
        return;
    }
    if (page_ == Role::metadata)
    {
        const auto set_no_square = [this]
        {
            static constexpr const char *kFallbacks[] = {"blur", "crop", "stretch"};
            const int at = form_.choice_index(kNoSquare);
            prefs_.square_fallback = kFallbacks[at >= 0 && at < 3 ? at : 0];
        };
        switch (sub_)
        {
        case Sub::top:
            if (id == kNoSquare) // a computer's, without the shapes' page
            {
                set_no_square();
                dirty_ = true;
                rest_ = 0.0f;
                return;
            }
            if (event != ui::Event::activated)
                return;
            if (id == kCoversAgain)
            {
                context.covers_again = true;
                // Said by the window as the run starts.
                (void)i18n::marked("Downloading the covers again");
                return;
            }
            if (id == kCleanUp)
            {
                sub_ = Sub::cleanup;
                if (!cleaning_)
                    leftovers_ = find_leftovers(context.library.state_dir, context.library.titles);
            }
            else
            {
                sub_ = Sub::source;
                source_ = id - kSourceRow;
            }
            build(context);
            form_.set_focus(0);
            return;
        case Sub::source:
        {
            const std::vector<const MetadataSource *> sources = ordered_sources(prefs_);
            if (source_ < 0 || static_cast<std::size_t>(source_) >= sources.size())
                return;
            const MetadataSource &source = *sources[static_cast<std::size_t>(source_)];
            if (id == kMoveUp || id == kMoveDown)
            {
                const int by = id == kMoveUp ? -1 : 1;
                if (!move_source(prefs_, source.id, by))
                {
                    feedback.play(audio::Cue::error);
                    return;
                }
                // The page follows its source to its new place.
                source_ += by;
                build(context);
                form_.focus_row(id);
                break;
            }
            if (source.id == std::string_view(orion::kSteamGridDb) &&
                id == kGridKeyRow)
            {
                field_ = Field::grid_key;
                typing_.open(tr("Key"), tr("SteamGridDB's API key"), "", 64, true);
                feedback.play(audio::Cue::modal_open);
                return;
            }
            source.act(form_, id, prefs_, context);
            break;
        }
        case Sub::cleanup:
            if (id != kCleanNow || event != ui::Event::activated)
                return;
            cleaner_.start(std::move(leftovers_));
            leftovers_ = {};
            cleaning_ = true;
            build(context);
            form_.set_focus(0);
            return;
        default:
            return;
        }
        dirty_ = true;
        rest_ = 0.0f;
        return;
    }
    if (page_ == Role::dashboard && id != kWallpaper)
    {
        if (event != ui::Event::activated)
            return;
        // Another one closes this as it is left; the one in use is kept.
        if (id - kLookRow != context.look)
            context.look_wanted = id - kLookRow;
        else
            open_ = false;
        return;
    }
    Settings &s = context.settings;
    switch (id)
    {
    case kMusic:
        s.music_volume = form_.choice_index(kMusic) == 1 ? Settings::kMusicLevel : 0;
        break;
    case kEffects:
        s.sfx_volume = form_.choice_index(kEffects);
        break;
    case kMenu:
        s.ui_volume = form_.choice_index(kMenu);
        break;
    case kLanguage:
    {
        const int choice = form_.choice_index(kLanguage);
        if (choice < 0 || static_cast<std::size_t>(choice) >= context.languages.size())
            return;
        s.language = context.languages[static_cast<std::size_t>(choice)].code;
        speak(context.languages, s.language);
        context.language_changed = true;
        // A game's discs are named as it is found.
        context.rescan_requested = true;
        build(context);
        form_.focus_row(kLanguage);
        break;
    }
    case kBootVideo:
    {
        const int choice = form_.choice_index(kBootVideo);
        s.boot_video = choice > 0;
        if (choice > 0)
            s.boot_intro = choice - 1;
        break;
    }
    case kControls:
        if (event == ui::Event::activated)
            context.help_wanted = true;
        return;
    case kExit:
        if (event == ui::Event::activated)
            context.request = {app::HostRequest::quit, {}, 0.0f};
        return;
    case kButtons:
        s.xbox_glyphs = form_.choice_index(kButtons) == 0;
        break;
    case kWindowMode:
        s.window_mode = form_.choice_index(kWindowMode);
        break;
    case kPcGames:
        s.pc_together = form_.choice_index(kPcGames) == 1;
        context.request = {app::HostRequest::toggle_pc, {}, 0.0f};
        break;
    case kAppUpdates:
        s.app_updates = form_.choice_index(kAppUpdates);
        break;
    case kAppUpdateNow:
        if (event == ui::Event::activated)
            context.request = {app::HostRequest::update_app, {}, 0.0f};
        return;
    case kWallpaper:
        s.wallpaper = form_.choice_index(kWallpaper);
        break;
    case kAnimations:
        s.animations = form_.choice_index(kAnimations);
        apply_motion(s);
        break;
    case kNoticeTest:
        context.test_notice = true;
        break;
    case kNotice:
        s.notice_halves = form_.choice_index(kNotice);
        break;
    case kCheckUpdates:
        s.check_updates = form_.choice_index(kCheckUpdates) == 1;
        break;
    case kDiscAnimation:
        s.disc_animation = form_.choice_index(kDiscAnimation) == 1;
        break;
    case kEndless:
        s.endless = form_.choice_index(kEndless) == 1;
        break;
    default:
        return;
    }
    context.settings_changed = true;
}

// On the boot video's row, with one chosen.
bool SettingsScreen::can_preview() const
{
    return open_ && page_ == Role::system && form_.focus_id() == kBootVideo &&
           form_.choice_index(kBootVideo) > 0;
}

bool SettingsScreen::update(app::Context &context, const InputFrame &input, const Entry *focused,
                            float dt, app::Feedback &feedback)
{
    shown_ = std::clamp(shown_ + (open_ ? dt : -dt) / fade_for_, 0.0f, 1.0f);
    constexpr float kPreviewFor = 0.3f;
    preview_ = std::clamp(preview_ + (previewing_ ? dt : -dt) / kPreviewFor, 0.0f, 1.0f);
    rest_ += dt;
    if (dirty_ && rest_ >= kSaveAfter)
        save(context);
    if (cleaning_)
        follow_cleaning(context, feedback);
    follow_engine(context);
    // The help, opened from here, changes the buttons too.
    if (open_ && page_ == Role::system &&
        (form_.choice_index(kButtons) == 0) != context.settings.xbox_glyphs)
    {
        const int focus = form_.focus();
        build(context);
        form_.set_focus(focus);
    }
    typing_.update(dt);
    if (open_ && page_ == Role::xenia)
    {
        for (const auto &[row, picture] : pictures_)
            context.thumbs.push_back(picture.first);
    }
    if (open_ && about())
    {
        about_file_.update();
        // Up and Down scroll the words; nothing else on it takes a press.
        if (!input.is_pressed(Action::back) && !input.is_pressed(Action::menu))
        {
            const int step = input.nav == Direction::down ? 2
                             : input.nav == Direction::up ? -2
                                                          : 0;
            const int to = std::clamp(about_scroll_ + step, 0, about_last_);
            if (to != about_scroll_)
                feedback.play(audio::Cue::focus);
            about_scroll_ = to;
            return true;
        }
    }
    if (!open_ && !context.engine.open_kind.empty())
    {
        open(context, Role::xenia, feedback);
        return true;
    }
    want_setup(context);
    if (!open_ && context.setup.step >= 0)
    {
        if (std::exchange(context.setup.away, false))
            advance_setup(context);
        if (context.setup.step >= 0)
        {
            show_setup(context, feedback);
            return true;
        }
    }
    follow_setup(context);
    if (open_ && typing_.is_open())
    {
        const Typing::Ended ended = typing_.handle(input, feedback);
        if (ended != Typing::Ended::no)
            feedback.play(audio::Cue::modal_close);
        if (ended == Typing::Ended::done)
            typed(context, feedback);
        return true;
    }
    if (!open_)
    {
        if (focused == nullptr || !is_page(focused->role) || !input.is_pressed(Action::confirm))
            return false;
        open(context, focused->role, feedback);
        return true;
    }
    if (sub_ == Sub::setup &&
        (input.is_pressed(Action::back) || input.is_pressed(Action::menu)))
    {
        back_setup(context, feedback);
        return true;
    }
    if (context.boot_preview_ended)
        previewing_ = false;
    if (can_preview() && input.is_pressed(Action::north))
    {
        previewing_ = !previewing_;
        feedback.play(previewing_ ? audio::Cue::select : audio::Cue::back);
        if (previewing_)
            context.boot_preview = form_.choice_index(kBootVideo);
        return true;
    }
    if (previewing_ && input.is_pressed(Action::back))
    {
        previewing_ = false;
        feedback.play(audio::Cue::back);
        return true;
    }
    if (input.is_pressed(Action::back) || input.is_pressed(Action::menu))
    {
        if (page_ == Role::xenia && !input.is_pressed(Action::menu) && back_engine(context))
        {
            feedback.play(audio::Cue::back);
            return true;
        }
        if (page_ == Role::metadata && sub_ != Sub::top && !input.is_pressed(Action::menu))
        {
            // Back to the tile's list, on the row this page came from.
            const int from = sub_ == Sub::cleanup ? kCleanUp : kSourceRow + source_;
            sub_ = Sub::top;
            build(context);
            form_.focus_row(from);
            feedback.play(audio::Cue::back);
            return true;
        }
        // A game's page was opened from More, and Back goes there.
        context.engine.back_to_more =
            page_ == Role::xenia && !game_.empty() && !input.is_pressed(Action::menu);
        save(context);
        open_ = false;
        previewing_ = false;
        feedback.play(audio::Cue::modal_close);
        return true;
    }
    const ui::Event event = form_.handle(input, feedback);
    if (event == ui::Event::changed || event == ui::Event::activated)
        apply(context, form_.changed_id(), event, feedback);
    // Left and Right go on to the other video; another row, or Off, ends it.
    previewing_ = previewing_ && can_preview();
    if (previewing_)
        context.boot_preview = form_.choice_index(kBootVideo);
    return true;
}

void SettingsScreen::typed(app::Context &context, app::Feedback &feedback)
{
    const std::string text = typing_.text();
    if (field_ == Field::xenia)
    {
        context.engine.ask(engine_ask("set", game_, setting_, -1, &text));
        return;
    }
    const std::string why =
        orion::write_service_key(context.library.state_dir, orion::kSteamGridDb, text);
    if (!why.empty())
    {
        feedback.play(audio::Cue::error);
        return;
    }
    if (!text.empty())
    {
        prefs_.grid_on = true;
        dirty_ = true;
        save(context); // at once: the covers are looked for now
        context.grid_refresh = true;
    }
    const int focus = form_.focus();
    build(context);
    form_.set_focus(focus);
}

std::string SettingsScreen::cleaning_text() const
{
    return std::to_string(cleaner_.done()) + " of " + std::to_string(cleaner_.total());
}

// The count on Clean up pictures' page, then what is left.
void SettingsScreen::follow_cleaning(const app::Context &context, app::Feedback &feedback)
{
    const bool shown = open_ && page_ == Role::metadata && sub_ == Sub::cleanup;
    if (cleaner_.busy())
    {
        if (shown)
            form_.set_value_text(kCleanInfo, cleaning_text());
        return;
    }
    cleaning_ = false;
    if (!shown)
        return;
    leftovers_ = find_leftovers(context.library.state_dir, context.library.titles);
    build(context);
    form_.set_focus(0);
    feedback.play(audio::Cue::saved);
}

// The page opened inside Metadata or Xenia Settings; empty on a tile's own page.
std::string SettingsScreen::sub_name() const
{
    if (sub_ == Sub::setup)
        return tr("Setup");
    if (!has_pages(page_) || sub_ == Sub::top)
        return page_ != Role::xenia     ? ""
               : kind_ == "patches"   ? tr("Game patches")
               : kind_ == "optimized" ? tr("Optimized settings")
               : kind_ == "content"   ? tr("DLC and updates")
               : kind_ == "achievements" ? tr("Achievements")
               : kind_ == "about" ? tr("About this game")
               : kind_ == "runner"    ? tr("Run with")
               : kind_ == "versions"  ? tr("Version and updates")
               : kind_ == "folders"   ? tr("Game folders")
                                      : "";
    if (sub_ == Sub::advanced)
        return tr("Advanced");
    if (sub_ == Sub::category)
        return category_name_;
    if (sub_ == Sub::cleanup)
        return tr("Clean up pictures");
    const std::vector<const MetadataSource *> sources = ordered_sources(prefs_);
    if (source_ >= 0 && static_cast<std::size_t>(source_) < sources.size())
        return sources[static_cast<std::size_t>(source_)]->name;
    return tr(page_name(page_));
}

SettingsPanel SettingsScreen::panel(const app::Context &context) const
{
    SettingsPanel out;
    out.page = page_;
    out.name = sub_name();
    if (sub_ == Sub::setup)
    {
        const int step = context.setup.step;
        out.name = sure_       ? tr("Skip setup?")
                   : step == 0 ? tr("Choose your dashboard")
                   : step == 1 ? tr("Set up Xenia")
                   : step == 2 ? tr("Game folders")
                               : tr("Download covers");
        const bool helper = context.engine.present;
        const int of = (helper ? 3 : 1) + (context.library.titles.empty() ? 0 : 1);
        const int at = step <= 0 ? 1 : helper ? std::min(step + 1, of) : of;
        if (!sure_)
            out.name += " (" + std::to_string(at) + "/" + std::to_string(of) + ")";
        out.above = tr("Setup");
    }
    else if (out.name.empty())
        out.name = tr(page_name(page_));
    else
        out.above = tr(page_name(page_));
    for (int i = 0; i < form_.row_count(); ++i)
    {
        const ui::FormRow &row = form_.row_at(i);
        SettingsPanel::Row shown;
        shown.label = row.label;
        shown.dim = row.disabled;
        shown.fixed = row.kind == ui::FormRowKind::value;
        switch (row.kind)
        {
        case ui::FormRowKind::toggle:
            shown.value = row.on ? tr("On") : tr("Off");
            shown.sideways = true;
            break;
        case ui::FormRowKind::choice:
            shown.value = form_.choice_text(row.id);
            shown.sideways = true;
            break;
        default:
            shown.value = row.text;
            break;
        }
        if (const auto found = pictures_.find(row.id);
            page_ == Role::xenia && found != pictures_.end())
        {
            shown.pictured = true;
            shown.faded = found->second.second;
            const auto thumb = context.library.thumbs.find(found->second.first);
            if (thumb != context.library.thumbs.end())
                shown.picture = thumb->second.texture;
        }
        out.rows.push_back(std::move(shown));
    }
    out.focus = form_.focus();
    out.description = form_.help_text();
    out.shown = shown_;
    out.previews = can_preview();
    out.previewing = previewing_;
    out.preview = preview_;
    if (page_ == Role::dashboard)
    {
        const int look = form_.focus_id() - kLookRow;
        if (look >= 0 && static_cast<std::size_t>(look) < context.look_pictures.size())
        {
            out.picture = context.look_pictures[static_cast<std::size_t>(look)];
            out.preview = out.picture != 0 ? 1.0f : 0.0f;
        }
    }
    return out;
}

void SettingsScreen::draw(gfx::DrawList &list, const app::Context &context) const
{
    if (shown_ <= 0.0f)
        return;
    if (about())
    {
        if (about_panel_)
        {
            AboutPage page = about_page(about_file_, about_released_, context.engine.view);
            page.waiting = context.engine.waiting && context.engine.view.categories.empty();
            page.scroll = about_scroll_;
            page.shown = shown_;
            // The cover as it is now: it may have arrived after the page opened.
            for (const library::Title &title : context.library.titles)
            {
                if (title.id != game_)
                    continue;
                const bool sharp = title.sharp_texture != 0;
                const int w = sharp ? title.sharp_width : title.icon_width;
                const int h = sharp ? title.sharp_height : title.icon_height;
                page.cover = sharp ? title.sharp_texture : title.texture;
                if (w > 0 && h > 0)
                    page.aspect = static_cast<float>(w) / static_cast<float>(h);
            }
            about_last_ = about_panel_(list, page);
        }
    }
    else if (panel_)
        panel_(list, panel(context));
    typing_.draw(list, context);
}

bool SettingsScreen::about() const
{
    return page_ == Role::xenia && kind_ == "about" && (open_ || shown_ > 0.0f);
}

void draw_row_picture(gfx::DrawList &list, const SettingsPanel::Row &row, float x, float y,
                      float side)
{
    if (row.picture == 0)
        list.rounded_rect({x, y, side, side}, 4.0f, gfx::Color::rgb(0x000000, 0.25f));
    else
        list.image(row.picture, {x, y, side, side}, gfx::kFullUv,
                   row.faded ? gfx::Color::rgb(0x808080, 0.6f) : gfx::Color::rgb(0xffffff), 4.0f);
}

int steps_to(const SettingsPanel &panel, int row)
{
    int steps = 0;
    for (int i = std::min(panel.focus, row) + 1; i <= std::max(panel.focus, row); ++i)
        steps += i >= 0 && !panel.rows[static_cast<std::size_t>(i)].fixed ? 1 : 0;
    return row < panel.focus ? -steps : steps;
}

void draw_preview(gfx::DrawList &list, std::uint32_t texture, const gfx::Rect &at)
{
    for (int i = 4; i >= 1; --i)
    {
        const float by = static_cast<float>(i) * 5.0f;
        list.rounded_rect({at.x - by, at.y - by + 4.0f, at.w + 2.0f * by, at.h + 2.0f * by},
                          by + 4.0f, gfx::Color::rgb(0x000000, 0.12f));
    }
    list.rounded_rect({at.x - 3.0f, at.y - 3.0f, at.w + 6.0f, at.h + 6.0f}, 5.0f,
                      gfx::Color::rgb(0xc3c5c7));
    list.rounded_rect(at, 2.0f, gfx::Color::rgb(0x000000));
    if (texture != 0)
        list.image(texture, at, gfx::kFullUv, gfx::Color::rgb(0xffffff));
}

std::string boot_folder(const std::string &assets, const Settings &settings)
{
    return assets + (settings.boot_intro == 1 ? "/boot-kinect" : "/boot");
}

} // namespace hui::looks
