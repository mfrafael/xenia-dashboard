// ORION Media Center - Tests: decoding title icons.
// Copyright (C) 2026 BlackBearReloaded
// Copyright (C) 2026 mfrafael
// SPDX-License-Identifier: GPL-3.0-or-later

#include "core/save_file.hpp"
#include "library/icon.hpp"

#include <gtest/gtest.h>

#include <cstdlib>

#include <algorithm>

#include <string>

namespace hui
{
namespace
{

// A 256 x 256 RGB PNG: a vertical gradient from (24, 18, 64) with an amber
// disc of (255, 196, 92) in the middle.
std::string starfall_icon()
{
    std::string bytes;
    EXPECT_TRUE(save::read_file(std::string(HUI_SOURCE_DIR) +
                                    "/tests/fixtures/library/homebrew/PPSA90101/sce_sys/icon0.png",
                                &bytes));
    return bytes;
}

const std::uint8_t *pixel(const library::Image &image, int x, int y)
{
    return image.rgba.data() + (static_cast<std::size_t>(y) * image.width + x) * 4;
}

TEST(Icon, DecodesToOpaqueRgbaTopRowFirst)
{
    library::Image image;
    ASSERT_TRUE(library::decode_png(starfall_icon(), 256, &image));
    EXPECT_EQ(image.width, 256);
    EXPECT_EQ(image.height, 256);
    ASSERT_EQ(image.rgba.size(), 256u * 256u * 4u);
    const std::uint8_t *corner = pixel(image, 0, 0);
    EXPECT_EQ(corner[0], 24);
    EXPECT_EQ(corner[1], 18);
    EXPECT_EQ(corner[2], 64);
    EXPECT_EQ(corner[3], 255); // RGB gains an opaque alpha
    const std::uint8_t *centre = pixel(image, 128, 128);
    EXPECT_EQ(centre[0], 255);
    EXPECT_EQ(centre[1], 196);
    EXPECT_EQ(centre[2], 92);
}

// Every picture takes two megabytes of the console's graphics memory, however
// small: only the games seen last keep theirs.
TEST(Icon, LetsGoOfTheGamesSeenLongestAgo)
{
    library::Library library;
    for (int i = 0; i < 6; ++i)
    {
        library::Title title;
        title.id = "rom-" + std::to_string(i);
        title.system = "Nintendo - Game Boy Advance";
        title.texture = i == 5 ? 0u : 10u + static_cast<unsigned>(i);
        library.titles.push_back(title);
    }
    library::Title installed;
    installed.id = "PPSA00001";
    installed.texture = 99;
    library.titles.push_back(installed);
    for (const int at : {2, 0, 1, 3, 4})
        library::note_shown(library, {at});
    library::note_shown(library, {0, 77, -1}); // seen again; and no such titles
    EXPECT_TRUE(library::icons_to_release(library, 5).empty());
    EXPECT_EQ(library::icons_to_release(library, 3), (std::vector<std::size_t>{2, 1}));
    // What is on the screen now stays, however many.
    library::note_shown(library, {0, 1, 2, 3, 4});
    EXPECT_TRUE(library::icons_to_release(library, 3).empty());
}

TEST(Icon, ShrinksByAWholeFactor)
{
    library::Image half;
    ASSERT_TRUE(library::decode_png(starfall_icon(), 128, &half));
    EXPECT_EQ(half.width, 128);
    EXPECT_EQ(half.height, 128);
    EXPECT_EQ(pixel(half, 64, 64)[0], 255);

    // 256 does not fit in 100 at a factor of 2; 3 gives 85.
    library::Image third;
    ASSERT_TRUE(library::decode_png(starfall_icon(), 100, &third));
    EXPECT_EQ(third.width, 85);
    EXPECT_EQ(third.height, 85);
}

// PS5SX2's covers are JPEGs (covers/<serial>.jpg): they decode too.
TEST(Icon, DecodesAJpeg)
{
    std::string bytes;
    ASSERT_TRUE(
        save::read_file(std::string(HUI_SOURCE_DIR) + "/tests/fixtures/images/cover.jpg", &bytes));
    library::Image image;
    ASSERT_TRUE(library::decode_png(bytes, 256, &image));
    EXPECT_EQ(image.width, 32);
    EXPECT_EQ(image.height, 16);
    const std::uint8_t *middle = pixel(image, 16, 8);
    EXPECT_NEAR(middle[0], 48, 4);
    EXPECT_NEAR(middle[1], 112, 4);
    EXPECT_NEAR(middle[2], 208, 4);
    EXPECT_EQ(middle[3], 255);
}

TEST(Icon, RefusesWhatIsNotAPng)
{
    library::Image image;
    EXPECT_FALSE(library::decode_png("", 256, &image));
    EXPECT_FALSE(library::decode_png("not a picture at all", 256, &image));
    std::string truncated = starfall_icon();
    truncated.resize(truncated.size() / 3);
    EXPECT_FALSE(library::decode_png(truncated, 256, &image));
    EXPECT_TRUE(image.rgba.empty());
    EXPECT_EQ(image.width, 0);
}

// The soft copy a cover is shown on when it does not fill its frame: a
// thumbnail of at most 32 pixels a side, its shape kept, blurred so that,
// stretched, it reads as a blur and not as squares.
TEST(BlurredThumbnail, SmallSoftAndOfTheSameShape)
{
    library::Image cover;
    cover.width = 300;
    cover.height = 420;
    cover.rgba.resize(static_cast<std::size_t>(cover.width * cover.height * 4));
    // A hard checkerboard of 20-pixel squares, black and white.
    for (int y = 0; y < cover.height; ++y)
    {
        for (int x = 0; x < cover.width; ++x)
        {
            const std::uint8_t v = ((x / 20 + y / 20) % 2) != 0 ? 255 : 0;
            std::uint8_t *p = &cover.rgba[static_cast<std::size_t>((y * cover.width + x) * 4)];
            p[0] = p[1] = p[2] = v;
            p[3] = 255;
        }
    }
    const library::Image thumb = library::blurred_thumbnail(cover);
    EXPECT_EQ(thumb.height, 32);
    EXPECT_NEAR(static_cast<float>(thumb.width), 32.0f * 300.0f / 420.0f, 1.0f);
    ASSERT_EQ(thumb.rgba.size(), static_cast<std::size_t>(thumb.width * thumb.height * 4));
    // No neighbours far apart: the squares melted into grey.
    int worst = 0;
    for (int y = 0; y < thumb.height; ++y)
    {
        for (int x = 1; x < thumb.width; ++x)
        {
            const int a = thumb.rgba[static_cast<std::size_t>((y * thumb.width + x) * 4)];
            const int b = thumb.rgba[static_cast<std::size_t>((y * thumb.width + x - 1) * 4)];
            worst = std::max(worst, std::abs(a - b));
        }
    }
    EXPECT_LT(worst, 40);
    EXPECT_EQ(thumb.rgba[3], 255);
}
} // namespace
} // namespace hui
