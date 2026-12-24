// Dashboard looks - The pictures the looks draw with, uploaded once.
// Copyright (C) 2026 mfrafael
// SPDX-License-Identifier: GPL-3.0-or-later

#include "looks/gallery.hpp"

#include "core/save_file.hpp"
#include "gfx/gl_batch.hpp"
#include "library/icon.hpp"
#include "platform/system.hpp"

namespace hui::looks
{

int load_gallery(gfx::GlBatch &batch, const std::string &assets)
{
    const std::string root = assets + "/looks";
    int loaded = 0;
    int failed = 0;
    for (const save::DirectoryEntry &look : save::list_directory(root))
    {
        if (!look.directory)
            continue;
        const std::string folder = root + "/" + look.name;
        for (const save::DirectoryEntry &file : save::list_directory(folder))
        {
            const std::string &name = file.name;
            if (file.directory || name.size() < 5 || name.compare(name.size() - 4, 4, ".png") != 0)
                continue;
            std::string bytes;
            library::Image image;
            // Wallpapers and floors are full-screen pictures: keep them whole.
            if (!save::read_file(folder + "/" + name, &bytes, 16u << 20) ||
                !library::decode_png(bytes, 4096, &image))
            {
                sys::log("[LOOKS] %s/%s: unreadable", look.name.c_str(), name.c_str());
                ++failed;
                continue;
            }
            Picture picture;
            picture.texture = batch.create_texture(image.width, image.height, image.rgba.data());
            picture.width = image.width;
            picture.height = image.height;
            store_picture(look.name + "/" + name.substr(0, name.size() - 4), picture);
            ++loaded;
        }
    }
    sys::log("[LOOKS] %d pictures, %d failed", loaded, failed);
    return failed;
}

} // namespace hui::looks
