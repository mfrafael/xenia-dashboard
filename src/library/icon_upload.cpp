// ORION Media Center - Title icons: uploading them as textures (needs OpenGL).
// Copyright (C) 2026 BlackBearReloaded
// Copyright (C) 2026 mfrafael
// SPDX-License-Identifier: GPL-3.0-or-later

#include "core/save_file.hpp"
#include "gfx/gl_batch.hpp"
#include "library/icon.hpp"
#include "library/picture_decoder.hpp"

#include <algorithm>
#include <string_view>
#include <unordered_map>
#include <utility>
#include <string>

namespace hui::library
{

namespace
{

// A launcher icon is a few hundred kilobytes; refuse anything absurd.
constexpr std::size_t kMaxFile = 8u << 20;

// A title's picture to the GPU, with its size, its edge colour and its
// soft copy.
void upload_icon(Title &title, const Image &image, gfx::GlBatch &batch)
{
    title.texture = batch.create_texture(image.width, image.height, image.rgba.data());
    title.icon_width = image.width;
    title.icon_height = image.height;
    title.edge_colour = edge_colour(image);
    title.edge_known = true;
    if (title.blur_texture != 0)
        batch.delete_texture(title.blur_texture);
    const Image soft = blurred_thumbnail(image);
    title.blur_texture =
        soft.width > 0 ? batch.create_texture(soft.width, soft.height, soft.rgba.data()) : 0u;
}

bool load_icon(Title &title, gfx::GlBatch &batch)
{
    if (title.icon.empty() || title.texture != 0)
        return false;
    std::string bytes;
    Image image;
    if (!save::read_file(title.icon, &bytes, kMaxFile) || !decode_png(bytes, kIconSize, &image))
    {
        title.unread_icon = title.icon;
        return false;
    }
    upload_icon(title, image, batch);
    return title.texture != 0;
}

} // namespace

int load_icons(Library &library, gfx::GlBatch &batch)
{
    int uploaded = 0;
    for (Title &title : library.titles)
    {
        if (!title.is_rom())
            uploaded += load_icon(title, batch) ? 1 : 0;
    }
    return uploaded;
}

void release_icons(Library &library, gfx::GlBatch &batch)
{
    for (const std::size_t at : icons_to_release(library, kKeptIcons))
    {
        Title &title = library.titles[at];
        batch.delete_texture(title.texture);
        if (title.blur_texture != 0)
            batch.delete_texture(title.blur_texture);
        title.texture = title.blur_texture = 0;
    }
}

int load_wanted_icons(Library &library, std::vector<std::string> *ids, gfx::GlBatch &batch,
                      int budget)
{
    int uploaded = 0;
    std::size_t done = 0;
    for (; done < ids->size() && uploaded < budget; ++done)
    {
        const std::string &id = (*ids)[done];
        const auto title = std::find_if(library.titles.begin(), library.titles.end(),
                                        [&](const Title &t) { return t.id == id; });
        if (title != library.titles.end() && title->texture == 0)
            uploaded += load_icon(*title, batch) ? 1 : 0;
    }
    ids->erase(ids->begin(), ids->begin() + static_cast<std::ptrdiff_t>(done));
    return uploaded;
}

// The titles to read a sharp copy of, with its size, the first of ids first.
// Those of titles not in ids are released. One read smaller than it is wanted
// now stays until the larger is there.
static std::vector<std::pair<Title *, int>> missing_sharp(Library &library,
                                                          const std::vector<std::string> &ids,
                                                          SharpSize size, gfx::GlBatch &batch)
{
    std::unordered_map<std::string_view, std::size_t> places;
    for (std::size_t i = ids.size(); i-- > 0;)
        places[ids[i]] = i;
    std::vector<std::pair<Title *, int>> missing(ids.size(), {nullptr, 0});
    for (Title &title : library.titles)
    {
        const auto place = places.find(title.id);
        if (place == places.end())
        {
            if (title.sharp_texture != 0)
                batch.delete_texture(title.sharp_texture);
            title.sharp_texture = 0;
            title.sharp_width = title.sharp_height = 0;
            continue;
        }
        const int wanted = place->second == 0 ? size.focus : size.others;
        if ((title.sharp_texture == 0 || title.sharp_size < wanted) && title.sharp_width >= 0 &&
            !title.icon.empty())
            missing[place->second] = {&title, wanted};
    }
    missing.erase(std::remove_if(missing.begin(), missing.end(),
                                 [](const auto &one) { return one.first == nullptr; }),
                  missing.end());
    return missing;
}

static void set_sharp(Title &title, const Image &image, int size, gfx::GlBatch &batch)
{
    if (title.sharp_texture != 0)
        batch.delete_texture(title.sharp_texture);
    title.sharp_texture =
        image.width > 0 ? batch.create_texture(image.width, image.height, image.rgba.data()) : 0u;
    title.sharp_width = title.sharp_texture != 0 ? image.width : -1;
    title.sharp_height = image.height;
    title.sharp_size = size;
}

int load_sharp_icons(Library &library, const std::vector<std::string> &ids, SharpSize size,
                     gfx::GlBatch &batch, int budget)
{
    int uploaded = 0;
    for (const auto &[title, wanted] : missing_sharp(library, ids, size, batch))
    {
        if (uploaded >= budget)
            break;
        std::string bytes;
        Image image;
        if (!save::read_file(title->icon, &bytes, kMaxFile) || !decode_png(bytes, wanted, &image))
            image = Image();
        set_sharp(*title, image, wanted, batch);
        uploaded += title->sharp_texture != 0 ? 1 : 0;
    }
    return uploaded;
}

void decode_pictures(const Library &library, DecodedPictures *out)
{
    for (std::size_t i = 0; i < library.titles.size(); ++i)
    {
        const Title &title = library.titles[i];
        if (title.is_rom() || title.icon.empty() || title.texture != 0)
            continue;
        std::string bytes;
        DecodedPictures::Icon icon;
        icon.title = i;
        if (save::read_file(title.icon, &bytes, kMaxFile) &&
            decode_png(bytes, kIconSize, &icon.picture))
            out->icons.push_back(std::move(icon));
    }
    // upload_decoded takes from the back: the first found goes first.
    std::reverse(out->icons.begin(), out->icons.end());
}

std::size_t upload_decoded(Library &library, DecodedPictures *decoded, gfx::GlBatch &batch,
                           int budget)
{
    for (; budget > 0 && !decoded->icons.empty(); --budget)
    {
        const DecodedPictures::Icon &icon = decoded->icons.back();
        if (icon.title < library.titles.size() && library.titles[icon.title].texture == 0)
        {
            Title &title = library.titles[icon.title];
            upload_icon(title, icon.picture, batch);
        }
        decoded->icons.pop_back();
    }
    return decoded->icons.size();
}

void load_disc(Library &library, const std::string &file, gfx::GlBatch &batch)
{
    if (file == library.disc_file)
        return;
    if (library.disc_texture != 0)
        batch.delete_texture(library.disc_texture);
    library.disc_texture = 0;
    library.disc_width = library.disc_height = 0;
    library.disc_file = file;
    std::string bytes;
    Image image;
    if (file.empty() || !save::read_file(file, &bytes, kMaxFile) ||
        !decode_png(bytes, kDiscSize, &image))
        return;
    library.disc_texture = batch.create_texture(image.width, image.height, image.rgba.data());
    library.disc_width = image.width;
    library.disc_height = image.height;
}

// A decoder's keys: the kind of picture ('i' icon, 's' sharp copy, 'q' square
// picture), a colon, the title's id; 't', a small copy, and the file's path.
void ask_wanted_icons(Library &library, std::vector<std::string> *ids, PictureDecoder &decoder)
{
    std::vector<std::string> waiting;
    for (const std::string &id : *ids)
    {
        const auto title = std::find_if(library.titles.begin(), library.titles.end(),
                                        [&](const Title &t) { return t.id == id; });
        if (title == library.titles.end() || title->texture != 0 || title->icon.empty())
            continue;
        const std::string key = "i:" + id;
        // One being decoded may be an older picture of it: asked again after.
        if (decoder.busy(key))
            waiting.push_back(id);
        else
            decoder.ask(key, title->icon, kIconSize);
    }
    *ids = std::move(waiting);
}

void ask_sharp_icons(Library &library, const std::vector<std::string> &ids, SharpSize size,
                     gfx::GlBatch &batch, PictureDecoder &decoder)
{
    // The decoder takes the last asked first: the focus, which leads the list.
    const auto missing = missing_sharp(library, ids, size, batch);
    for (auto one = missing.rbegin(); one != missing.rend(); ++one)
        decoder.ask("s:" + one->first->id, one->first->icon, one->second);
}

void ask_square_icons(Library &library, const std::vector<std::string> &ids, gfx::GlBatch &batch,
                      PictureDecoder &decoder)
{
    for (Title &title : library.titles)
    {
        if (std::find(ids.begin(), ids.end(), title.id) == ids.end())
        {
            if (title.square_texture != 0)
                batch.delete_texture(title.square_texture);
            title.square_texture = 0;
            if (title.square_width > 0)
                title.square_width = title.square_height = 0;
            continue;
        }
        if (title.square_texture == 0 && title.square_width >= 0 && !title.square_icon.empty())
            decoder.ask("q:" + title.id, title.square_icon, kIconSize);
    }
}

void ask_thumbs(Library &library, const std::vector<std::string> &paths, gfx::GlBatch &batch,
                PictureDecoder &decoder)
{
    for (auto thumb = library.thumbs.begin(); thumb != library.thumbs.end();)
    {
        if (std::find(paths.begin(), paths.end(), thumb->first) != paths.end())
        {
            ++thumb;
            continue;
        }
        if (thumb->second.texture != 0)
            batch.delete_texture(thumb->second.texture);
        thumb = library.thumbs.erase(thumb);
    }
    // The decoder takes the newest first: asked from the last to the first.
    for (auto path = paths.rbegin(); path != paths.rend(); ++path)
    {
        const Library::Thumb &thumb = library.thumbs[*path];
        if (thumb.texture == 0 && thumb.width >= 0)
            decoder.ask("t:" + *path, *path, kThumbSize);
    }
}

// A full cover takes some fifteen milliseconds to hand to the GPU, about all
// a frame has: one a frame, where three small ones still go together.
constexpr long kFramePixels = 3L * kIconSize * kIconSize;

int upload_pictures(Library &library, PictureDecoder &decoder, gfx::GlBatch &batch, int budget)
{
    int uploaded = 0;
    for (const PictureDecoder::Picture &picture : decoder.take(budget, kFramePixels))
    {
        if (picture.key.size() < 3)
            continue;
        const std::string id = picture.key.substr(2);
        const Image &image = picture.image;
        if (picture.key[0] == 't')
        {
            const auto thumb = library.thumbs.find(id);
            if (thumb == library.thumbs.end() || thumb->second.texture != 0)
                continue; // no longer wanted
            if (picture.ok)
                thumb->second.texture =
                    batch.create_texture(image.width, image.height, image.rgba.data());
            thumb->second.width = thumb->second.texture != 0 ? image.width : -1;
            thumb->second.height = image.height;
            ++uploaded;
            continue;
        }
        for (Title &title : library.titles)
        {
            if (title.id != id)
                continue;
            // A picture of a file the title no longer shows is dropped; what
            // it shows now is asked for on the next frame.
            switch (picture.key[0])
            {
            case 'i':
                if (title.texture != 0 || title.icon != picture.path)
                    break;
                if (!picture.ok)
                {
                    title.unread_icon = title.icon;
                    break;
                }
                upload_icon(title, image, batch);
                ++uploaded;
                break;
            case 's':
                if (title.sharp_width < 0 || title.icon != picture.path ||
                    (title.sharp_texture != 0 && title.sharp_size >= picture.max_size))
                    break;
                set_sharp(title, image, picture.max_size, batch);
                ++uploaded;
                break;
            case 'q':
                if (title.square_texture != 0 || title.square_width < 0 ||
                    title.square_icon != picture.path)
                    break;
                if (picture.ok)
                    title.square_texture =
                        batch.create_texture(image.width, image.height, image.rgba.data());
                title.square_width = title.square_texture != 0 ? image.width : -1;
                title.square_height = image.height;
                ++uploaded;
                break;
            default:
                break;
            }
        }
    }
    return uploaded;
}

} // namespace hui::library
