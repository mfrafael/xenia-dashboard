// ORION Media Center - SteamGridDB: covers for games the other box art sources lack.
// Copyright (C) 2026 BlackBearReloaded
// Copyright (C) 2026 mfrafael
// SPDX-License-Identifier: GPL-3.0-or-later

#include "orion/steamgriddb.hpp"

#include "core/save_file.hpp"
#include "library/art_match.hpp"
#include "library/json.hpp"

#include <cctype>

namespace hui::orion
{

namespace
{

constexpr const char *kApi = "https://www.steamgriddb.com/api/v2";
constexpr std::size_t kMaxAnswer = 512u << 10;

std::string trim(std::string_view text)
{
    std::size_t start = 0;
    std::size_t end = text.size();
    while (start < end && std::isspace(static_cast<unsigned char>(text[start])) != 0)
        ++start;
    while (end > start && std::isspace(static_cast<unsigned char>(text[end - 1])) != 0)
        --end;
    return std::string(text.substr(start, end - start));
}

bool is_service_line(std::string_view line, std::string_view service, std::string *value)
{
    const std::size_t equals = line.find('=');
    if (line.empty() || line.front() == '#' || equals == std::string_view::npos ||
        trim(line.substr(0, equals)) != service)
        return false;
    if (value != nullptr)
        *value = trim(line.substr(equals + 1));
    return true;
}

} // namespace

std::string read_service_key(const std::string &state_dir, std::string_view service)
{
    std::string text;
    if (state_dir.empty() || !save::read_file(state_dir + "/keys.txt", &text, 64u << 10))
        return {};
    std::size_t start = 0;
    while (start < text.size())
    {
        std::size_t end = text.find('\n', start);
        end = end == std::string::npos ? text.size() : end;
        std::string value;
        if (is_service_line(trim(std::string_view(text).substr(start, end - start)), service,
                            &value))
            return value;
        start = end + 1;
    }
    return {};
}

std::string write_service_key(const std::string &state_dir, std::string_view service,
                              std::string_view key)
{
    if (state_dir.empty())
        return "no folder for keys.txt";
    const std::string value = trim(key);
    if (value.find_first_of("\r\n") != std::string::npos)
        return "a key is one line";
    std::string text;
    save::read_file(state_dir + "/keys.txt", &text, 64u << 10);
    std::string out;
    bool written = false;
    std::size_t start = 0;
    while (start < text.size())
    {
        std::size_t end = text.find('\n', start);
        end = end == std::string::npos ? text.size() : end;
        const std::string line = text.substr(start, end - start);
        start = end + 1;
        if (!is_service_line(trim(line), service, nullptr))
            out += line + "\n";
        else if (!written && !value.empty())
        {
            out += std::string(service) + " = " + value + "\n";
            written = true;
        }
    }
    if (out.empty())
        out = "# Xiboca's keys for other services, one a line.\n";
    if (!written && !value.empty())
        out += std::string(service) + " = " + value + "\n";
    return save::write_atomic(state_dir + "/keys.txt", out);
}

std::string grid_query(std::string_view name)
{
    std::string out;
    int depth = 0;
    for (const char c : name)
    {
        if (c == '(' || c == '[')
            ++depth;
        else if ((c == ')' || c == ']') && depth > 0)
            --depth;
        else if (depth == 0)
        {
            const bool space = std::isspace(static_cast<unsigned char>(c)) != 0 || c == '_';
            if (!space || (!out.empty() && out.back() != ' '))
                out += space ? ' ' : c;
        }
    }
    out = trim(out);
    // "Lanterns, The - Up" is "The Lanterns - Up" there.
    constexpr std::string_view kArticle = ", The";
    const std::size_t at = out.find(kArticle);
    if (at != std::string::npos && at > 0)
    {
        const std::string after = out.substr(at + kArticle.size());
        if (after.empty() || after.compare(0, 3, " - ") == 0)
            out = "The " + out.substr(0, at) + after;
    }
    return out;
}

std::string grid_search_url(std::string_view name)
{
    return std::string(kApi) + "/search/autocomplete/" + library::url_encode(grid_query(name));
}

std::string grid_covers_url(long long game, bool square)
{
    return std::string(kApi) + "/grids/game/" + std::to_string(game) +
           "?dimensions=" + (square ? "512x512,1024x1024" : "600x900,342x482,660x930") +
           "&mimes=image/png,image/jpeg&types=static&nsfw=false&humor=false";
}

bool parse_grid_search(std::string_view json, std::vector<long long> *games,
                       std::string *first_name)
{
    json::Value root;
    if (!json::parse(json, &root) || !root["success"].bool_or(false))
        return false;
    const json::Value &data = root["data"];
    for (std::size_t i = 0; i < data.size(); ++i)
    {
        const double id = data[i]["id"].number_or(0.0);
        if (id > 0.0 && games->empty() && first_name != nullptr)
            *first_name = data[i]["name"].string_or("");
        if (id > 0.0)
            games->push_back(static_cast<long long>(id));
    }
    return true;
}

bool parse_grid_covers(std::string_view json, std::vector<GridCover> *covers)
{
    json::Value root;
    if (!json::parse(json, &root) || !root["success"].bool_or(false))
        return false;
    const json::Value &data = root["data"];
    for (std::size_t i = 0; i < data.size(); ++i)
    {
        const json::Value &item = data[i];
        const std::string mime = item["mime"].string_or("");
        GridCover cover;
        cover.url = item["url"].string_or("");
        cover.thumb = item["thumb"].string_or("");
        if (cover.url.rfind("https://", 0) != 0 || (mime != "image/png" && mime != "image/jpeg"))
            continue;
        if (cover.thumb.rfind("https://", 0) != 0)
            cover.thumb = cover.url;
        covers->push_back(std::move(cover));
    }
    return true;
}

bool find_grid_covers(const HttpGetWith &get, const std::string &key, std::string_view name,
                      std::size_t most, std::vector<GridCover> *covers, std::string *error,
                      bool square, std::string *game)
{
    if (key.empty() || grid_query(name).empty())
    {
        *error = key.empty() ? "no SteamGridDB key" : "no name to search for";
        return false;
    }
    const std::vector<std::string> headers = {"Authorization: Bearer " + key};
    std::string body;
    if (!get(grid_search_url(name), headers, kMaxAnswer, &body, error))
        return false;
    std::vector<long long> games;
    if (!parse_grid_search(body, &games, game))
    {
        *error = "SteamGridDB's answer is not a search";
        return false;
    }
    if (games.empty())
        return true;
    if (!get(grid_covers_url(games.front(), square), headers, kMaxAnswer, &body, error))
        return false;
    std::vector<GridCover> found;
    if (!parse_grid_covers(body, &found))
    {
        *error = "SteamGridDB's answer has no covers";
        return false;
    }
    for (GridCover &cover : found)
    {
        if (covers->size() >= most)
            break;
        covers->push_back(std::move(cover));
    }
    return true;
}

} // namespace hui::orion
