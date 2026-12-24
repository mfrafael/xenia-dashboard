// Xenia Dashboard - The emulator's own settings, as the window hands them over.
// Copyright (C) 2026 mfrafael
// SPDX-License-Identifier: GPL-3.0-or-later

#include "looks/engine.hpp"

#include "core/i18n.hpp"
#include "library/json.hpp"

#include <array>
#include <cstdio>

namespace hui::looks
{
namespace
{

std::string quoted(std::string_view text)
{
    std::string out = "\"";
    for (const char c : text)
    {
        if (c == '"' || c == '\\')
        {
            out += '\\';
            out += c;
        }
        else if (static_cast<unsigned char>(c) < 0x20)
        {
            std::array<char, 8> code{};
            std::snprintf(code.data(), code.size(), "\\u%04x", static_cast<unsigned>(c));
            out += code.data();
        }
        else
            out += c;
    }
    out += '"';
    return out;
}

EngineRow read_row(const json::Value &from)
{
    EngineRow row;
    row.id = from["id"].string_or("");
    row.label = from["label"].string_or("");
    row.description = from["description"].string_or("");
    for (const json::Value &one : from["choices"].elements())
        row.choices.push_back(one.string_or(""));
    row.choice = static_cast<int>(from["choice"].number_or(0));
    const std::string none = "\x01";
    const std::string text = from["text"].string_or(none);
    row.typed = text != none;
    if (row.typed)
        row.text = text;
    row.icon = from["icon"].string_or("");
    row.faded = from["faded"].bool_or(false);
    return row;
}

} // namespace

void EngineLink::answer(std::string_view reply)
{
    json::Value root;
    const bool read = json::parse(reply, &root);
    if (read && root["updates"].is_array())
    {
        updates.clear();
        for (const json::Value &one : root["updates"].elements())
            updates.push_back(one.string_or(""));
        return;
    }
    if (read)
    {
        const std::string far = root["progress"].string_or("");
        if (!far.empty())
        {
            progress = far;
            ++revision;
            return;
        }
        reload = reload || root["reload"].bool_or(false);
        const std::string text = root["notice"]["text"].string_or("");
        if (!text.empty())
        {
            std::vector<std::string> args;
            for (const json::Value &one : root["notice"]["args"].elements())
                args.push_back(one.string_or(""));
            const std::string first = args.empty() ? std::string() : args.front();
            notice = i18n::trf(text, {first});
        }
        // Nothing of a page in it: what is shown stays.
        if (root["error"].string_or("").empty() && root["view"]["kind"].string_or("").empty())
            return;
    }
    ++revision;
    waiting = false;
    progress.clear();
    error.clear();
    if (!read)
    {
        error = "The settings helper did not answer properly.";
        return;
    }
    const std::string why = root["error"].string_or("");
    if (!why.empty())
    {
        error = why;
        return;
    }
    const json::Value &from = root["view"];
    view = {};
    view.title = from["title"].string_or("");
    view.game = from["game"].string_or("");
    view.kind = from["kind"].string_or("");
    for (const json::Value &one : from["categories"].elements())
    {
        EngineCategory category;
        category.name = one["name"].string_or("");
        category.description = one["description"].string_or("");
        for (const json::Value &row : one["rows"].elements())
            category.rows.push_back(read_row(row));
        view.categories.push_back(std::move(category));
    }
}

std::string engine_ask(std::string_view cmd, std::string_view game, std::string_view id, int choice,
                       const std::string *text)
{
    std::string line = "{\"cmd\":" + quoted(cmd) + ",\"game\":" + quoted(game);
    if (!id.empty())
        line += ",\"id\":" + quoted(id);
    if (choice >= 0)
        line += ",\"choice\":" + std::to_string(choice);
    if (text != nullptr)
        line += ",\"text\":" + quoted(*text);
    return line + "}";
}

} // namespace hui::looks
