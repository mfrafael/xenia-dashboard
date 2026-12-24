// Dashboard looks - The languages the app can speak: one file each, found by themselves.
// Copyright (C) 2026 mfrafael
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "core/i18n.hpp"

#include <string>
#include <string_view>
#include <vector>

namespace hui::looks
{

// A language file is <code>.json ("pt-BR.json"):
//   {"language": "Português (Brasil)", "words": {"Settings": "Configurações"}}
// docs/LANGUAGES.md says how to make one.
struct Language
{
    std::string code; // the file's name; "en" is the app's own
    std::string name; // in the language itself
    std::string path; // empty for English
};

// Reads a language file: false when it is not one. Words left empty, and
// those whose {0}, {1}... are not the English ones, are left out.
bool read_language(std::string_view text, std::string *name, i18n::Words *words);

// English, then the files of these folders by name. One in a later folder
// takes the place of the same code's in an earlier one.
std::vector<Language> find_languages(const std::vector<std::string> &folders);

// The app speaks it from now on; English when there is none by that code.
void speak(const std::vector<Language> &languages, const std::string &code);

} // namespace hui::looks
