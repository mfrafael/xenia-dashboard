// Xenia Dashboard - The emulator's own settings, as the window hands them over.
// Copyright (C) 2026 mfrafael
// SPDX-License-Identifier: GPL-3.0-or-later
//
// The settings screen shows them; the window's helper (core/server.js) reads
// and writes Xenia's files. A look only knows labels and which choice is on.

#pragma once

#include "orion/title_details.hpp"

#include <string>
#include <string_view>
#include <vector>

namespace hui::looks
{

struct EngineRow
{
    std::string id;
    std::string label;
    std::string description;
    std::vector<std::string> choices; // Left and Right step through them
    int choice = 0;
    bool typed = false; // no choices: the value is typed
    std::string text;
    std::string icon;   // a picture file to draw on its row
    bool faded = false; // drawn dimmed (an achievement still locked)
    // Neither: a row to press (Download patches).
};

struct EngineCategory
{
    std::string name;
    std::string description;
    std::vector<EngineRow> rows;
};

struct EngineView
{
    std::string title; // the game's; empty for the system's settings
    std::string game;  // its id
    std::string kind;  // "settings", "patches", "optimized" or "versions"
    std::vector<EngineCategory> categories;
};

// What the window and the settings screen say to each other.
struct EngineLink
{
    bool present = false; // there is a helper to ask
    EngineView view;
    int revision = 0; // goes up with each answer
    std::string error;
    bool waiting = false;          // asked and not yet answered
    std::string progress;          // of a download under way ("40%")
    std::string notice;            // something to tell; the window takes it
    bool reload = false;           // the games list changed; the window takes it
    std::vector<std::string> asks; // lines for the helper, in order
    // More asks for a game's page: its id, and "settings" or "patches".
    std::string open_game;
    std::string open_kind;
    // Back left a page of a game: More takes it from there.
    bool back_to_more = false;
    // The games with a title update not installed, by id (core/update-check.js).
    std::vector<std::string> updates;
    orion::TitleFacts about; // for "about": the file, as More knows it

    void ask(std::string line)
    {
        asks.push_back(std::move(line));
        waiting = true;
    }
    // The helper's answer: a view, or what stopped it.
    void answer(std::string_view reply);
};

// A request's line. choice below zero and no text: neither is sent.
std::string engine_ask(std::string_view cmd, std::string_view game, std::string_view id = {},
                       int choice = -1, const std::string *text = nullptr);

} // namespace hui::looks
