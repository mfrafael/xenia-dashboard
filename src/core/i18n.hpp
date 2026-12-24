// ORION Media Center - The app's words: English text, and sentences with blanks to fill.
// Copyright (C) 2026 BlackBearReloaded
// Copyright (C) 2026 mfrafael
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include <initializer_list>
#include <string>
#include <string_view>
#include <unordered_map>

namespace hui::i18n
{

// Text kept in a table to be shown later (tr(kNames[i])).
constexpr const char *marked(const char *english)
{
    return english;
}

// The words of another language, by the English ones.
using Words = std::unordered_map<std::string, std::string>;
// What tr() and trf() say from now on; empty for English. Any thread may be
// asking meanwhile.
void set_words(Words words);

// What tr() turns into the language's own code ("pt-BR"), for a web page.
inline constexpr const char *kOwnCode = "en";

// Every text shown goes through here: the language's own words for it, or
// the English ones where it has none.
std::string tr(std::string_view english);
// The same for a sentence with {0}, {1}... in it, filled with args; what is
// past the last arg stays.
std::string trf(std::string_view english, std::initializer_list<std::string_view> args);

// A day as "Mar 2, 2004", in the language's order; month from 1.
std::string date_text(int year, int month, int day);
// Small letters, accented Latin, Greek and Cyrillic ones too.
std::string lowercase(std::string_view text);

} // namespace hui::i18n
