// Dashboard looks - The languages the app can speak: one file each, found by themselves.
// Copyright (C) 2026 mfrafael
// SPDX-License-Identifier: GPL-3.0-or-later

#include "looks/languages.hpp"

#include "core/save_file.hpp"
#include "library/json.hpp"

#include <algorithm>
#include <set>
#include <utility>

namespace hui::looks
{

namespace
{

constexpr std::size_t kMostBytes = 1u << 20;
constexpr std::string_view kEnding = ".json";

// The blanks of a sentence, "{0}" and on: a translation without one would
// lose a game's name, and one of its own would show its braces.
std::set<char> blanks(std::string_view text)
{
    std::set<char> found;
    for (std::size_t i = 0; i + 2 < text.size(); ++i)
    {
        if (text[i] == '{' && text[i + 2] == '}' && text[i + 1] >= '0' && text[i + 1] <= '9')
            found.insert(text[i + 1]);
    }
    return found;
}

} // namespace

bool read_language(std::string_view text, std::string *name, i18n::Words *words)
{
    // An editor on Windows may put a byte order mark in front.
    if (text.substr(0, 3) == "\xEF\xBB\xBF")
        text.remove_prefix(3);
    json::Value root;
    if (!json::parse(text, &root) || !root["words"].is_object())
        return false;
    *name = root["language"].string_or("");
    words->clear();
    for (const auto &[english, said] : root["words"].members())
    {
        std::string own = said.string_or("");
        if (!own.empty() && blanks(own) == blanks(english))
            words->insert_or_assign(english, std::move(own));
    }
    return !name->empty();
}

std::vector<Language> find_languages(const std::vector<std::string> &folders)
{
    std::vector<Language> found;
    for (const std::string &folder : folders)
    {
        for (const save::DirectoryEntry &entry : save::list_directory(folder))
        {
            if (entry.directory || entry.name.front() == '.' ||
                entry.name.size() <= kEnding.size() || !entry.name.ends_with(kEnding))
                continue;
            Language one;
            one.code = entry.name.substr(0, entry.name.size() - kEnding.size());
            one.path = folder + "/" + entry.name;
            std::string text;
            i18n::Words words;
            if (one.code == "en" || one.code.size() > 32 ||
                !save::read_file(one.path, &text, kMostBytes) ||
                !read_language(text, &one.name, &words))
                continue;
            std::erase_if(found, [&](const Language &other) { return other.code == one.code; });
            found.push_back(std::move(one));
        }
    }
    std::sort(found.begin(), found.end(), [](const Language &a, const Language &b)
              { return std::pair{a.name, a.code} < std::pair{b.name, b.code}; });
    found.insert(found.begin(), {"en", "English", ""});
    return found;
}

void speak(const std::vector<Language> &languages, const std::string &code)
{
    i18n::Words words;
    for (const Language &one : languages)
    {
        std::string text;
        std::string name;
        if (one.code == code && !one.path.empty() && save::read_file(one.path, &text, kMostBytes))
        {
            read_language(text, &name, &words);
            words.insert_or_assign(i18n::kOwnCode, code);
        }
    }
    i18n::set_words(std::move(words));
}

} // namespace hui::looks
