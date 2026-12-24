// Dashboard looks - Starting the title a tile stands for.
// Copyright (C) 2026 mfrafael
// SPDX-License-Identifier: GPL-3.0-or-later

#include "looks/launch.hpp"

#include "looks/content.hpp"
#include "looks/gallery.hpp"
#include "looks/launchbox.hpp"
#include "looks/more.hpp"
#include "looks/pointer.hpp"

#include "core/i18n.hpp"
#include "core/save_file.hpp"
#include "library/case_shapes.hpp"
#include "library/library.hpp"
#include "orion/prefs.hpp"
#include "platform/system.hpp"

#include <algorithm>
#include <tuple>
#include <utility>

#include <sys/stat.h>


namespace hui::looks
{
namespace
{

using i18n::tr;
using i18n::trf;

// The part of a picture that fills a shape (width / height): its middle
// across, and down from_top of what is left over (0.3: nearer its top,
// where a cover's title usually is).
std::pair<std::uint32_t, gfx::Rect> crop(const Art &art, float shape, float from_top = 0.5f)
{
    if (art.texture == 0)
        return {0u, gfx::kFullUv};
    const float picture = std::max(0.2f, art.aspect);
    gfx::Rect uv = art.uv;
    if (picture > shape)
    {
        const float keep = shape / picture;
        uv.x += uv.w * (1.0f - keep) * 0.5f;
        uv.w *= keep;
    }
    else
    {
        const float keep = picture / shape;
        uv.y += uv.h * (1.0f - keep) * from_top;
        uv.h *= keep;
    }
    return {art.texture, uv};
}

// A picture of the player's choosing, saved beside the covers.
std::string chosen_picture(const app::Context &context, const library::Title &title,
                           const char *folder, bool wanted)
{
    if (!wanted || context.library.state_dir.empty())
        return "";
    const std::string file =
        context.library.state_dir + "/launchbox-art/" + folder + "/" + title.id + ".png";
    struct stat info{};
    return ::stat(file.c_str(), &info) == 0 ? file : std::string();
}

// A game gets the launch scene; apps and programs do not, as in ORION.
bool has_scene(const app::Context &context, const library::Title &title)
{
    // A computer's player may turn it off (Settings, System).
    return !context.settings.reduced_motion &&
           context.settings.disc_animation &&
           (title.is_rom() || title.category == library::Category::game);
}

} // namespace

orion::LaunchGame scene_game(const app::Context &context, const Entry &entry,
                             const library::Title &title)
{
    const Art art = art_of(context, entry);
    // A computer's games name no system: they are Xbox 360's or the PC's.
    const library::CaseShape shape =
        library::case_shape_of(title.pc ? "" : "Microsoft - Xbox 360");
    orion::LaunchGame game;
    game.aspect = art.texture != 0 && art.aspect > 0.0f
                      ? art.aspect
                      : shape.width / std::max(shape.height, 1.0f);
    std::tie(game.cover, game.cover_uv) = crop(art, game.aspect);
    // A box is card, not plastic: what holds the cartridge inside is grey.
    game.plastic = gfx::Color::rgb(shape.kind == library::CaseKind::box ? 0x4b4e55 : shape.plastic);
    game.translucent = !title.pc;
    if (game.translucent)
    {
        game.machine_art = picture("launch/xbox360").texture;
        game.machine_open = picture("launch/xbox360-open").texture;
    }
    game.medium = orion::medium_of(title.system);
    game.machine = orion::machine_of(title.system);
    game.machine_body = gfx::Color::rgb(orion::machine_colour(title.system));
    const bool disc = game.medium == orion::Medium::disc;
    std::tie(game.print, game.print_uv) =
        crop(art, disc ? 1.0f : orion::LaunchScene::kLabelAspect, 0.3f);
    const library::CaseShape cartridge = library::cartridge_of(title.system);
    if (cartridge.kind == library::CaseKind::cartridge)
    {
        game.cartridge = gfx::Color::rgb(cartridge.plastic);
        game.cartridge_aspect = cartridge.height / std::max(cartridge.width, 1.0f);
    }
    return game;
}

std::string disc_picture(const app::Context &context, const library::Title &title)
{
    if (context.library.state_dir.empty())
        return "";
    return chosen_picture(context, title, launchbox::kDiscFolder,
                          orion::load_prefs(context.library.state_dir).art_discs);
}

std::string cart_picture(const app::Context &context, const library::Title &title)
{
    if (context.library.state_dir.empty())
        return "";
    return chosen_picture(context, title, launchbox::kCartFolder,
                          orion::load_prefs(context.library.state_dir).art_carts);
}

gfx::Rect label_uv(int width, int height)
{
    Art art;
    art.texture = 1;
    art.aspect = height > 0 ? static_cast<float>(width) / static_cast<float>(height) : 1.0f;
    return crop(art, orion::LaunchScene::kLabelAspect).second;
}

bool Launcher::take_question(Entry *entry)
{
    if (!asking_)
        return false;
    asking_ = false;
    *entry = asked_;
    return true;
}

bool Launcher::take_update_question(Entry *entry, int *disc)
{
    if (!updating_)
        return false;
    updating_ = false;
    *entry = asked_;
    *disc = update_disc_;
    return true;
}

void Launcher::press(app::Context &context, const Entry &entry, app::Feedback &feedback, int disc)
{
    if (playing())
        return;
    const std::vector<library::Title> &titles = context.library.titles;
    if (entry.action == EntryAction::add_game)
    {
        context.request = {app::HostRequest::add_game, {}, 0.0f};
        feedback.play(audio::Cue::select);
        return;
    }
    if (entry.title_at < 0 || entry.title_at >= static_cast<int>(titles.size()))
    {
        // A tile that opens nothing (an invented game); Settings' tiles
        // open their page before this (looks/settings_screen.hpp).
        feedback.play(audio::Cue::select);
        return;
    }
    library::Title title = titles[static_cast<std::size_t>(entry.title_at)];
    std::string file;
    if (title.discs.size() > 1)
    {
        if (disc < 0 || static_cast<std::size_t>(disc) >= title.discs.size())
        {
            asking_ = true;
            asked_ = entry;
            return;
        }
        file = title.discs[static_cast<std::size_t>(disc)].path;
        title.path = file;
    }
    if (!as_is_ && context.engine.present && title.update_pending)
    {
        updating_ = true;
        update_disc_ = disc;
        asked_ = entry;
        return;
    }
    // The window starts it, behind the launch scene.
    const bool scene = has_scene(context, title);
    if (scene)
    {
        scene_.begin(scene_game(context, entry, title));
        want_picture(context, title);
    }
    context.request = {app::HostRequest::launch, title.id,
                       scene ? orion::LaunchScene::kLength : 0.0f, file};
    feedback.play(audio::Cue::launch);
}

bool Launcher::look(app::Context &context, const Entry &entry, app::Feedback &feedback)
{
    const std::vector<library::Title> &titles = context.library.titles;
    if (playing() || entry.title_at < 0 ||
        entry.title_at >= static_cast<int>(titles.size()))
        return false;
    const library::Title &title = titles[static_cast<std::size_t>(entry.title_at)];
    if (!has_scene(context, title))
    {
        feedback.play(audio::Cue::error);
        return false;
    }
    scene_.open(scene_game(context, entry, title));
    want_picture(context, title);
    feedback.play(audio::Cue::toggle);
    return true;
}

void Launcher::want_picture(const app::Context &context, const library::Title &title)
{
    cartridge_ = orion::medium_of(title.system) != orion::Medium::disc;
    picture_ = cartridge_ ? cart_picture(context, title) : disc_picture(context, title);
}

void Launcher::update(app::Context &context, float dt)
{
    scene_.update(dt);
    if (!picture_.empty())
    {
        if (!scene_.running())
        {
            picture_.clear();
            context.disc_wanted.clear();
        }
        else
        {
            context.disc_wanted = picture_;
            const library::Library &library = context.library;
            if (library.disc_file == picture_ && library.disc_texture != 0)
            {
                if (cartridge_)
                    scene_.set_print(library.disc_texture,
                                     label_uv(library.disc_width, library.disc_height));
                else
                    scene_.set_disc_art(library.disc_texture);
            }
        }
    }
}

void Launcher::draw(gfx::DrawList &list) const
{
    if (playing())
        pointer::cover();
    scene_.draw(list);
}

} // namespace hui::looks
