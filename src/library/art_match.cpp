// ORION Media Center - Titles compared: a game's name folded, and text for a URL.
// Copyright (C) 2026 BlackBearReloaded
// Copyright (C) 2026 mfrafael
// SPDX-License-Identifier: GPL-3.0-or-later

#include "library/art_match.hpp"

#include <cctype>
#include <iterator>
#include <cstdio>

namespace hui::library
{

namespace
{

std::string lower(std::string_view text)
{
    std::string out(text);
    for (char &c : out)
        c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return out;
}

void replace_all(std::string &text, std::string_view from, std::string_view to)
{
    std::size_t at = text.find(from);
    while (at != std::string::npos)
    {
        text.replace(at, from.size(), to);
        at = text.find(from, at + to.size());
    }
}

} // namespace

std::string art_key(std::string_view name)
{
    // Tags out, then a scene release number in front.
    std::string text;
    int depth = 0;
    for (char c : name)
    {
        if (c == '(' || c == '[')
            ++depth;
        else if ((c == ')' || c == ']') && depth > 0)
            --depth;
        else if (depth == 0)
            text += c;
    }
    while (!text.empty() && text.front() == ' ')
        text.erase(0, 1);
    if (text.size() > 7 && std::isdigit(static_cast<unsigned char>(text[0])) != 0 &&
        std::isdigit(static_cast<unsigned char>(text[1])) != 0 &&
        std::isdigit(static_cast<unsigned char>(text[2])) != 0 &&
        std::isdigit(static_cast<unsigned char>(text[3])) != 0 && text.compare(4, 3, " - ") == 0)
        text.erase(0, 7);
    text = lower(text);
    // "Legend of Zelda, The - ..." and "The Legend of Zelda - ..." are one game.
    replace_all(text, ", the ", " ");
    if (text.size() >= 5 && text.compare(text.size() - 5, 5, ", the") == 0)
        text.erase(text.size() - 5);
    if (text.rfind("the ", 0) == 0)
        text.erase(0, 4);
    replace_all(text, "&", " and ");
    std::string key;
    for (char c : text)
    {
        if (std::isalnum(static_cast<unsigned char>(c)) != 0)
            key += c;
    }
    return key;
}

std::string other_numerals(std::string_view name)
{
    static constexpr std::string_view kRoman[] = {
        "",   "I",   "II",   "III", "IV", "V",   "VI",   "VII",   "VIII", "IX", "X",
        "XI", "XII", "XIII", "XIV", "XV", "XVI", "XVII", "XVIII", "XIX",  "XX"};
    std::string out;
    bool changed = false;
    std::size_t at = 0;
    while (at < name.size())
    {
        // A word goes up to a space or a comma, so "2.5" and "3D" are theirs.
        std::size_t end = name.find_first_of(" ,:", at);
        end = end == std::string_view::npos ? name.size() : end;
        const std::string_view word = name.substr(at, end - at);
        std::string other;
        for (std::size_t number = 2; at > 0 && number < std::size(kRoman); ++number)
        {
            const std::string figures = std::to_string(number);
            if (word == figures)
                other = kRoman[number];
            else if (word == kRoman[number] && word.size() > 1)
                other = figures;
        }
        changed = changed || !other.empty();
        out += other.empty() ? std::string(word) : other;
        if (end < name.size())
            out += name[end];
        at = end + 1;
    }
    return changed ? out : "";
}

std::string url_encode(std::string_view text)
{
    std::string out;
    for (char c : text)
    {
        const auto byte = static_cast<unsigned char>(c);
        if (std::isalnum(byte) != 0 || c == '-' || c == '_' || c == '.' || c == '~')
            out += c;
        else
        {
            char escaped[4];
            std::snprintf(escaped, sizeof(escaped), "%%%02X", byte);
            out += escaped;
        }
    }
    return out;
}

} // namespace hui::library
