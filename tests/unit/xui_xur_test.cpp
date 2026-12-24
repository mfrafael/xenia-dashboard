// Dashboard looks - XUR v5 reader tests, on the dashboard's own scenes.
// Copyright (C) 2026 mfrafael
// SPDX-License-Identifier: GPL-3.0-or-later

#include "xui/xur.hpp"

#include "core/save_file.hpp"

#include <gtest/gtest.h>

#include <string>

#ifndef HUI_SOURCE_DIR
#define HUI_SOURCE_DIR "."
#endif

namespace
{

using hui::xui::Document;
using hui::xui::Element;
using hui::xui::read_xur;

std::string scene_bytes(const char *name)
{
    std::string data;
    EXPECT_TRUE(
        hui::save::read_file(std::string(HUI_SOURCE_DIR) + "/assets/looks/blades/" + name, &data));
    return data;
}

int count_elements(const Element &e)
{
    int n = 1;
    for (const Element &child : e.children)
        n += count_elements(child);
    return n;
}

const Element *find_id(const Element &e, std::string_view id)
{
    if (e.id() == id)
        return &e;
    for (const Element &child : e.children)
    {
        if (const Element *found = find_id(child, id))
            return found;
    }
    return nullptr;
}

Document read_ok(const char *name)
{
    Document doc;
    std::string error;
    EXPECT_TRUE(read_xur(scene_bytes(name), &doc, &error)) << error;
    return doc;
}

TEST(Xur, ReadsTheMainSceneToTheEnd)
{
    const Document doc = read_ok("dashmain.xur");
    EXPECT_EQ(count_elements(doc.root), 129);
    EXPECT_EQ(doc.figures.size(), 12u);
}

TEST(Xur, ReadsTheGeneralSkin)
{
    const Document doc = read_ok("skin.xur");
    EXPECT_EQ(count_elements(doc.root), 2630);
    EXPECT_EQ(doc.figures.size(), 237u);
}

TEST(Xur, ReadsNamedFrames)
{
    const Document doc = read_ok("dashmain.xur");
    const Element *scene = find_id(doc.root, "RootScene");
    ASSERT_NE(scene, nullptr);
    const auto frame = [scene](std::string_view name)
    {
        for (const auto &f : scene->frames)
        {
            if (f.name == name)
                return f.frame;
        }
        return -1;
    };
    EXPECT_EQ(frame("1To2"), 1);
    EXPECT_EQ(frame("1To2End"), 21);
    EXPECT_EQ(frame("5CloseEnd"), 461);
}

TEST(Xur, ReadsTimelineKeys)
{
    const Document doc = read_ok("dashmain.xur");
    const Element *scene = find_id(doc.root, "RootScene");
    ASSERT_NE(scene, nullptr);
    const hui::xui::Timeline *line = nullptr;
    for (const auto &t : scene->timelines)
    {
        if (t.target == "blade_top_face ")
            line = &t;
    }
    ASSERT_NE(line, nullptr);
    int position = -1;
    int scale = -1;
    for (std::size_t i = 0; i < line->paths.size(); ++i)
    {
        if (line->paths[i] == "Position")
            position = static_cast<int>(i);
        if (line->paths[i] == "Scale")
            scale = static_cast<int>(i);
    }
    ASSERT_GE(position, 0);
    ASSERT_GE(scale, 0);
    ASSERT_EQ(line->keys[0].frame, 0);
    const auto *p = line->keys[0].values[position].vector();
    ASSERT_NE(p, nullptr);
    EXPECT_NEAR((*p)[0], 65.537f, 1e-3f);
    EXPECT_NEAR((*p)[1], 3.2407f, 1e-3f);
    bool found = false;
    for (const auto &key : line->keys)
    {
        if (key.frame != 20)
            continue;
        const auto *s = key.values[scale].vector();
        ASSERT_NE(s, nullptr);
        EXPECT_NEAR((*s)[0], 1.1f, 1e-5f);
        found = true;
    }
    EXPECT_TRUE(found);
}

TEST(Xur, ReadsAGradientFill)
{
    const Document doc = read_ok("skin.xur");
    const Element *wing = nullptr;
    for (const Element &visual : doc.root.children)
    {
        if (visual.id() == "wing" && !visual.children.empty())
            wing = &visual.children[0];
    }
    ASSERT_NE(wing, nullptr);
    const auto *fill = wing->props.find("Fill");
    ASSERT_NE(fill, nullptr);
    ASSERT_NE(fill->object(), nullptr);
    const auto *gradient = fill->object()->find("Gradient");
    ASSERT_NE(gradient, nullptr);
    ASSERT_NE(gradient->object(), nullptr);
    const auto *stops = gradient->object()->find("StopPos");
    ASSERT_NE(stops, nullptr);
    ASSERT_NE(stops->list(), nullptr);
    const auto &list = *stops->list();
    ASSERT_EQ(list.size(), 4u);
    const float want[] = {0.04f, 0.38f, 0.67f, 1.0f};
    for (int i = 0; i < 4; ++i)
        EXPECT_NEAR(*list[i].floating(), want[i], 0.01f);
}

TEST(Xur, RejectsATruncatedFile)
{
    const std::string data = scene_bytes("dashmain.xur");
    for (std::size_t cut = 0; cut < data.size(); cut += 997)
    {
        Document doc;
        std::string error;
        EXPECT_FALSE(read_xur(std::string_view(data).substr(0, cut), &doc, &error)) << cut;
    }
}

TEST(Xur, RejectsBadMagic)
{
    std::string data = scene_bytes("dashmain.xur");
    data[3] = 'C';
    Document doc;
    std::string error;
    EXPECT_FALSE(read_xur(data, &doc, &error));
    EXPECT_NE(error.find("magic"), std::string::npos) << error;
}

TEST(Xur, ReportsAnUnknownClass)
{
    std::string data = scene_bytes("dashmain.xur");
    std::string from;
    std::string to;
    for (char c : std::string("XuiNavButton"))
    {
        from += '\0';
        from += c;
    }
    to = from;
    to.back() = 'X';
    const std::size_t at = data.find(from);
    ASSERT_NE(at, std::string::npos);
    data.replace(at, from.size(), to);
    Document doc;
    std::string error;
    if (read_xur(data, &doc, &error))
    {
        bool reported = false;
        for (const auto &name : doc.unknown_classes)
            reported |= name == "XuiNavButtoX";
        EXPECT_TRUE(reported);
    }
    else
    {
        EXPECT_NE(error.find("XuiNavButtoX"), std::string::npos) << error;
    }
}

} // namespace
