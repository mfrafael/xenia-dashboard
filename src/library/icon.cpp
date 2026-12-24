// ORION Media Center - Title icons: decoding (no OpenGL here; see icon_upload.cpp).
// Copyright (C) 2026 BlackBearReloaded
// Copyright (C) 2026 mfrafael
// SPDX-License-Identifier: GPL-3.0-or-later

#include "library/icon.hpp"

#include "third_party/stb/image.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstring>

// WebP is decoded by libwebp where the build has it (the PS5's, from
// PacBrew); elsewhere a WebP file is refused like any unreadable picture.
#if defined(__PROSPERO__)
#include <webp/decode.h>
#define HUI_WEBP 1
#endif

namespace hui::library
{

const char *png_failure()
{
    const char *reason = stbi_failure_reason();
    return reason != nullptr ? reason : "unknown";
}

namespace
{

bool is_webp(std::string_view bytes)
{
    return bytes.size() > 12 && bytes.compare(0, 4, "RIFF") == 0 &&
           bytes.compare(8, 4, "WEBP") == 0;
}

// The decoded pixels (RGBA8), freed the way their decoder wants.
struct Pixels
{
    std::uint8_t *data = nullptr;
    bool webp = false;
    Pixels() = default;
    Pixels(const Pixels &) = delete;
    Pixels &operator=(const Pixels &) = delete;
    ~Pixels()
    {
        if (data == nullptr)
            return;
#if defined(HUI_WEBP)
        if (webp)
        {
            WebPFree(data);
            return;
        }
#endif
        stbi_image_free(data);
    }
};

} // namespace

bool decode_png(std::string_view bytes, int max_size, Image *out)
{
    *out = Image();
    if (bytes.empty() || bytes.size() > static_cast<std::size_t>(INT32_MAX) || max_size < 1)
        return false;
    int width = 0;
    int height = 0;
    int channels = 0;
    Pixels decoded;
    if (is_webp(bytes))
    {
#if defined(HUI_WEBP)
        decoded.webp = true;
        decoded.data = WebPDecodeRGBA(reinterpret_cast<const std::uint8_t *>(bytes.data()),
                                      bytes.size(), &width, &height);
#endif
    }
    else
        decoded.data =
            stbi_load_from_memory(reinterpret_cast<const stbi_uc *>(bytes.data()),
                                  static_cast<int>(bytes.size()), &width, &height, &channels, 4);
    const std::uint8_t *pixels = decoded.data;
    if (pixels == nullptr)
        return false;

    // The smallest whole factor that brings both sides within max_size.
    int factor = 1;
    while (width / factor > max_size || height / factor > max_size)
        ++factor;
    shrink_rgba(pixels, width, height, factor, out);
    return !out->rgba.empty();
}

Image blurred_thumbnail(const Image &image)
{
    Image out;
    if (image.width <= 0 || image.height <= 0 ||
        image.rgba.size() < static_cast<std::size_t>(image.width) * image.height * 4u)
        return out;
    const bool tall = image.height >= image.width;
    out.width = tall ? std::max(1, kBlurSide * image.width / image.height) : kBlurSide;
    out.height = tall ? kBlurSide : std::max(1, kBlurSide * image.height / image.width);
    out.rgba.resize(static_cast<std::size_t>(out.width) * out.height * 4u);
    // Each pixel the mean of up to 4 x 4 samples of its block of the picture.
    constexpr int kTaps = 4;
    for (int y = 0; y < out.height; ++y)
    {
        for (int x = 0; x < out.width; ++x)
        {
            int sum[4] = {0, 0, 0, 0};
            for (int j = 0; j < kTaps; ++j)
            {
                const int sy = std::min(image.height - 1,
                                        (y * kTaps + j) * image.height / (out.height * kTaps));
                for (int i = 0; i < kTaps; ++i)
                {
                    const int sx = std::min(image.width - 1,
                                            (x * kTaps + i) * image.width / (out.width * kTaps));
                    const std::uint8_t *p =
                        &image.rgba[(static_cast<std::size_t>(sy) * image.width + sx) * 4u];
                    for (int c = 0; c < 4; ++c)
                        sum[c] += p[c];
                }
            }
            std::uint8_t *q = &out.rgba[(static_cast<std::size_t>(y) * out.width + x) * 4u];
            for (int c = 0; c < 4; ++c)
                q[c] = static_cast<std::uint8_t>(sum[c] / (kTaps * kTaps));
        }
    }
    // Three box passes each way (radius 1, edges held): near a Gaussian.
    std::vector<std::uint8_t> line;
    const auto pass = [&out, &line](bool across)
    {
        const int count = across ? out.width : out.height;
        const int lines = across ? out.height : out.width;
        line.resize(static_cast<std::size_t>(count) * 4u);
        for (int l = 0; l < lines; ++l)
        {
            const auto at = [&](int k) -> std::uint8_t *
            {
                const int x = across ? k : l;
                const int y = across ? l : k;
                return &out.rgba[(static_cast<std::size_t>(y) * out.width + x) * 4u];
            };
            for (int k = 0; k < count; ++k)
            {
                const std::uint8_t *a = at(std::max(0, k - 1));
                const std::uint8_t *b = at(k);
                const std::uint8_t *c = at(std::min(count - 1, k + 1));
                for (int ch = 0; ch < 4; ++ch)
                    line[static_cast<std::size_t>(k) * 4u + ch] =
                        static_cast<std::uint8_t>((a[ch] + b[ch] + c[ch] + 1) / 3);
            }
            for (int k = 0; k < count; ++k)
            {
                std::uint8_t *b = at(k);
                for (int ch = 0; ch < 4; ++ch)
                    b[ch] = line[static_cast<std::size_t>(k) * 4u + ch];
            }
        }
    };
    for (int round = 0; round < 3; ++round)
    {
        pass(true);
        pass(false);
    }
    return out;
}

std::uint32_t edge_colour(const Image &image)
{
    if (image.width <= 0 || image.height <= 0 ||
        image.rgba.size() < static_cast<std::size_t>(image.width) * image.height * 4)
        return 0;
    const int columns = std::max(image.width / 12, 1);
    std::uint64_t sum[3] = {0, 0, 0};
    std::uint64_t weight = 0;
    for (int y = 0; y < image.height; ++y)
    {
        const std::uint8_t *row = image.rgba.data() + static_cast<std::size_t>(y) * image.width * 4;
        for (int x = 0; x < columns; ++x)
        {
            const std::uint8_t *pixel = row + x * 4;
            for (int c = 0; c < 3; ++c)
                sum[c] += static_cast<std::uint64_t>(pixel[c]) * pixel[3];
            weight += pixel[3];
        }
    }
    if (weight == 0)
        return 0;
    return static_cast<std::uint32_t>(((sum[0] / weight) << 16) | ((sum[1] / weight) << 8) |
                                      (sum[2] / weight));
}

void shrink_rgba(const std::uint8_t *pixels, int width, int height, int factor, Image *out)
{
    factor = std::max(factor, 1);
    out->width = width / factor;
    out->height = height / factor;
    if (out->width < 1 || out->height < 1)
    {
        *out = Image();
        return;
    }
    out->rgba.resize(static_cast<std::size_t>(out->width) * out->height * 4);
    if (factor == 1)
    {
        std::memcpy(out->rgba.data(), pixels, out->rgba.size());
    }
    else
    {
        const int area = factor * factor;
        for (int y = 0; y < out->height; ++y)
        {
            for (int x = 0; x < out->width; ++x)
            {
                int sum[4] = {0, 0, 0, 0};
                for (int dy = 0; dy < factor; ++dy)
                {
                    const std::uint8_t *row =
                        pixels +
                        (static_cast<std::size_t>(y * factor + dy) * width + x * factor) * 4;
                    for (int dx = 0; dx < factor * 4; ++dx)
                        sum[dx % 4] += row[dx];
                }
                std::uint8_t *to =
                    out->rgba.data() + (static_cast<std::size_t>(y) * out->width + x) * 4;
                for (int c = 0; c < 4; ++c)
                    to[c] = static_cast<std::uint8_t>((sum[c] + area / 2) / area);
            }
        }
    }
}

void note_shown(Library &library, const std::vector<int> &titles)
{
    if (titles.empty())
        return;
    ++library.seen_clock;
    for (const int at : titles)
    {
        if (at >= 0 && static_cast<std::size_t>(at) < library.titles.size())
            library.titles[static_cast<std::size_t>(at)].seen = library.seen_clock;
    }
}

std::vector<std::size_t> icons_to_release(const Library &library, std::size_t keep)
{
    std::vector<std::size_t> loaded;
    for (std::size_t i = 0; i < library.titles.size(); ++i)
    {
        if (library.titles[i].is_rom() && library.titles[i].texture != 0)
            loaded.push_back(i);
    }
    if (loaded.size() <= keep)
        return {};
    std::stable_sort(loaded.begin(), loaded.end(), [&](std::size_t a, std::size_t b)
                     { return library.titles[a].seen < library.titles[b].seen; });
    loaded.resize(loaded.size() - keep);
    std::erase_if(loaded,
                  [&](std::size_t at) { return library.titles[at].seen == library.seen_clock; });
    return loaded;
}

} // namespace hui::library
