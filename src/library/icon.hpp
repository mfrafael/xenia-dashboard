// ORION Media Center - Title icons: PNG files turned into textures for the covers.
// Copyright (C) 2026 BlackBearReloaded
// Copyright (C) 2026 mfrafael
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "library/library.hpp"

#include <cstdint>
#include <string_view>
#include <vector>

namespace hui::gfx
{
class GlBatch;
}

namespace hui::library
{

// Icons are kept at most this many pixels on a side: a cover is about 220
// virtual pixels wide, and a library of a hundred 512 x 512 icons would hold
// a hundred megabytes of textures.
constexpr int kIconSize = 256;

struct Image
{
    int width = 0;
    int height = 0;
    std::vector<std::uint8_t> rgba; // width * height * 4, top row first
};

// Decodes a PNG (any bit depth or colour type) to RGBA8 and box-filters it
// down by a whole factor until neither side exceeds max_size. False, with
// *out emptied, for anything that is not a readable PNG.
bool decode_png(std::string_view bytes, int max_size, Image *out);
// The colour a picture has along its left edge, 0xRRGGBB: the mean of its
// leftmost twelfth, transparent pixels left out. 0 for an empty picture.
// A sleeve nobody scanned prints its spine in it, so the spine belongs to
// the cover without a slice of the picture pulled across it.
std::uint32_t edge_colour(const Image &image);

// A soft copy of a picture for what shows around it when it does not fill
// its frame: at most kBlurSide pixels a side, its shape kept, averaged and
// then blurred, so that stretched by the GPU it reads as a blur. A few
// thousand samples, cheap enough to make as the picture is uploaded.
inline constexpr int kBlurSide = 32;
Image blurred_thumbnail(const Image &image);
// Box-filters RGBA8 pixels down by a whole factor (1: a plain copy) into *out.
void shrink_rgba(const std::uint8_t *pixels, int width, int height, int factor, Image *out);
// Why the last decode_png failed, as stb_image says it ("outofmem", ...).
const char *png_failure();

// Reads, decodes and uploads every title's icon (needs a GL context); titles
// whose icon is missing or broken keep texture 0. Returns the count uploaded.
// Games for an emulator are left out: there can be thousands, so their box
// art is uploaded only once a design wants it on screen (load_wanted_icons).
int load_icons(Library &library, gfx::GlBatch &batch);
// The icons of these titles (by id), when they have none uploaded yet, at
// most budget of them: each is read and decoded on the frame that draws, so
// a tab full of box art loads over a few frames instead of stalling one.
// What was loaded (or turned out to need nothing) leaves *ids; the rest wait
// for the next call.
int load_wanted_icons(Library &library, std::vector<std::string> *ids, gfx::GlBatch &batch,
                      int budget);

// The textures of a game's picture take some four megabytes of the console's
// graphics memory, however small it is (two for each, its soft copy's too), so
// only the games seen last keep theirs: going back a few screens waits for
// nothing, and going through thousands fills nothing.
constexpr std::size_t kKeptIcons = 240;
// The titles (places in library.titles) a look has in view this frame.
void note_shown(Library &library, const std::vector<int> &titles);
// The games to let go of so that at most `keep` have their picture, the one
// seen longest ago first; none that is in view now.
std::vector<std::size_t> icons_to_release(const Library &library, std::size_t keep);
void release_icons(Library &library, gfx::GlBatch &batch);

// Big covers (Cases view) are drawn from a sharp copy of the picture, up to
// this many pixels on a side, kept only for the few titles on screen.
constexpr int kSharpSize = 1024;
// The same for a grid that shows some two dozen at once (Metro): a tile's
// height on a 4K screen.
constexpr int kTileSize = 512;
// Makes the sharp copies match `ids`: releases those of titles not in it and
// uploads at most `budget` new ones (a decode is a few milliseconds; spread
// over frames, scrolling stays smooth). Returns how many it uploaded.
int load_sharp_icons(Library &library, const std::vector<std::string> &ids, SharpSize size,
                     gfx::GlBatch &batch, int budget);
// The start-up pictures read and decoded, with no OpenGL: what a worker
// thread can do of load_icons while the start screen moves. upload_decoded then makes the textures,
// a few per frame.
struct DecodedPictures
{
    struct Icon
    {
        std::size_t title = 0; // its place in library.titles
        Image picture;
    };
    std::vector<Icon> icons;
};
// What load_icons would load.
void decode_pictures(const Library &library, DecodedPictures *out);
// Uploads at most budget of them and lets them go; returns how many are
// left. library.titles must be as it was for decode_pictures.
std::size_t upload_decoded(Library &library, DecodedPictures *decoded, gfx::GlBatch &batch,
                           int budget);
// The one disc picture a design wants now (a file; empty for none) as
// Library::disc_texture: read once per file, and let go when another or
// none is wanted. A file that is not there or not a picture leaves it 0.
constexpr int kDiscSize = 512;
void load_disc(Library &library, const std::string &file, gfx::GlBatch &batch);

// The same with the reading and decoding on a PictureDecoder's thread
// (library/picture_decoder.hpp), so that no frame waits for a drive or a
// decode: these ask for what is missing (and release what is no longer
// wanted), upload_pictures makes textures of what has been decoded since,
// at most budget a frame. An icon still being decoded stays in *ids.
class PictureDecoder;
void ask_wanted_icons(Library &library, std::vector<std::string> *ids, PictureDecoder &decoder);
void ask_sharp_icons(Library &library, const std::vector<std::string> &ids, SharpSize size,
                     gfx::GlBatch &batch, PictureDecoder &decoder);
// Square pictures (Title::square_icon), for Blades' card and list.
void ask_square_icons(Library &library, const std::vector<std::string> &ids, gfx::GlBatch &batch,
                      PictureDecoder &decoder);
// Small copies of picture files, up to kThumbSize a side, in
// Library::thumbs: those of `paths` are read, the first first, and the
// others let go.
constexpr int kThumbSize = 384;
void ask_thumbs(Library &library, const std::vector<std::string> &paths, gfx::GlBatch &batch,
                PictureDecoder &decoder);
int upload_pictures(Library &library, PictureDecoder &decoder, gfx::GlBatch &batch, int budget);

} // namespace hui::library
