// Xenia Dashboard - Tests of the emulator's settings on the settings screen.
// Copyright (C) 2026 mfrafael
// SPDX-License-Identifier: GPL-3.0-or-later

#include "library/json.hpp"
#include "looks/engine.hpp"

#include <gtest/gtest.h>

using hui::looks::engine_ask;
using hui::looks::EngineLink;

namespace
{

const char *const kView =
    R"({"view":{"title":"","game":"","kind":"settings","categories":[)"
    R"({"name":"Display","description":"Picture","rows":[)"
    R"({"id":"Display.fullscreen","label":"Fullscreen","description":"d","choices":["On","Off"],"choice":1},)"
    R"({"id":"Storage.content_root","label":"Content folder","description":"","text":"/a"},)"
    R"({"id":"download","label":"Download patches","description":""}]}]}})";

TEST(EngineAnswer, AViewIsReadRowByRow)
{
    EngineLink link;
    link.ask(engine_ask("open", ""));
    link.answer(kView);
    EXPECT_FALSE(link.waiting);
    EXPECT_EQ(link.revision, 1);
    EXPECT_TRUE(link.error.empty());
    ASSERT_EQ(link.view.categories.size(), 1u);
    const auto &rows = link.view.categories[0].rows;
    ASSERT_EQ(rows.size(), 3u);
    EXPECT_EQ(rows[0].choices, (std::vector<std::string>{"On", "Off"}));
    EXPECT_EQ(rows[0].choice, 1);
    EXPECT_TRUE(rows[1].typed);
    EXPECT_EQ(rows[1].text, "/a");
    EXPECT_FALSE(rows[2].typed);
    EXPECT_TRUE(rows[2].choices.empty());
}

TEST(EngineAnswer, AnErrorKeepsTheViewAndSaysWhy)
{
    EngineLink link;
    link.answer(kView);
    link.answer(R"({"error":"No Xenia is set up yet."})");
    EXPECT_EQ(link.error, "No Xenia is set up yet.");
    EXPECT_EQ(link.view.categories.size(), 1u);
    link.answer("not json");
    EXPECT_FALSE(link.error.empty());
    EXPECT_EQ(link.revision, 3);
}

TEST(EngineAsk, IsOneLineOfJson)
{
    const std::string text = "a \"b\" \\ c\n";
    const std::string line = engine_ask("set", "4D5307D5", "Storage.content_root", -1, &text);
    EXPECT_EQ(line.find('\n'), std::string::npos);
    hui::json::Value root;
    ASSERT_TRUE(hui::json::parse(line, &root)) << line;
    EXPECT_EQ(root["cmd"].string_or(""), "set");
    EXPECT_EQ(root["game"].string_or(""), "4D5307D5");
    EXPECT_EQ(root["text"].string_or(""), text);
    ASSERT_TRUE(hui::json::parse(engine_ask("set", "", "a.b", 2), &root));
    EXPECT_EQ(root["choice"].number_or(-1), 2);
}

} // namespace
