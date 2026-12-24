// ORION Media Center - The app's words: English text, and sentences with blanks to fill.
// Copyright (C) 2026 BlackBearReloaded
// Copyright (C) 2026 mfrafael
// SPDX-License-Identifier: GPL-3.0-or-later

#include "core/i18n.hpp"

#include <atomic>
#include <cctype>
#include <memory>
#include <utility>
#include <vector>

namespace hui::i18n
{

namespace
{

std::atomic<const Words *> g_words{nullptr};

} // namespace

void set_words(Words words)
{
    // The ones before stay: another thread may still be reading them, and a
    // player changes language a few times at most.
    static std::vector<std::unique_ptr<const Words>> kept;
    if (words.empty())
    {
        g_words.store(nullptr);
        return;
    }
    kept.push_back(std::make_unique<const Words>(std::move(words)));
    g_words.store(kept.back().get());
}

std::string tr(std::string_view english)
{
    std::string text(english);
    if (const Words *words = g_words.load(); words != nullptr)
    {
        if (const auto said = words->find(text); said != words->end())
            return said->second;
    }
    return text;
}

std::string date_text(int year, int month, int day)
{
    static constexpr const char *kMonths[] = {
        marked("Jan"), marked("Feb"), marked("Mar"), marked("Apr"), marked("May"), marked("Jun"),
        marked("Jul"), marked("Aug"), marked("Sep"), marked("Oct"), marked("Nov"), marked("Dec")};
    if (month < 1 || month > 12)
        return "";
    return trf("{0} {1}, {2}", {tr(kMonths[month - 1]), std::to_string(day), std::to_string(year)});
}

std::string lowercase(std::string_view text)
{
    std::string out(text);
    for (std::size_t i = 0; i < out.size(); ++i)
    {
        const auto first = static_cast<unsigned char>(out[i]);
        if (first < 0x80)
        {
            out[i] = static_cast<char>(std::tolower(first));
            continue;
        }
        if (first < 0xC0 || first >= 0xE0 || i + 1 >= out.size())
            continue;
        // Two bytes: every capital the fonts have besides A to Z.
        unsigned code = (first & 0x1Fu) << 6 | (static_cast<unsigned char>(out[i + 1]) & 0x3Fu);
        if ((code >= 0xC0 && code <= 0xDE && code != 0xD7) || (code >= 0x391 && code <= 0x3A9) ||
            (code >= 0x410 && code <= 0x42F))
            code += 0x20;
        else if (code >= 0x400 && code <= 0x40F)
            code += 0x50;
        else if ((code >= 0x100 && code <= 0x137 && code != 0x130) ||
                 (code >= 0x14A && code <= 0x177))
            code |= 1u;
        else if ((code >= 0x139 && code <= 0x148) || (code >= 0x179 && code <= 0x17E))
            code += code % 2;
        out[i] = static_cast<char>(0xC0u | code >> 6);
        out[i + 1] = static_cast<char>(0x80u | (code & 0x3Fu));
        ++i;
    }
    return out;
}

std::string trf(std::string_view english, std::initializer_list<std::string_view> args)
{
    const std::string text = tr(english);
    const std::vector<std::string_view> values(args);
    std::string out;
    out.reserve(text.size() + 16);
    for (std::size_t i = 0; i < text.size(); ++i)
    {
        if (text[i] == '{' && i + 2 < text.size() && text[i + 2] == '}' && text[i + 1] >= '0' &&
            text[i + 1] <= '9')
        {
            const std::size_t index = static_cast<std::size_t>(text[i + 1] - '0');
            if (index < values.size())
            {
                out += values[index];
                i += 2;
                continue;
            }
        }
        out += text[i];
    }
    return out;
}

} // namespace hui::i18n
