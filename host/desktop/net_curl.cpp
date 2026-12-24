// Xenia Dashboard - The network and ZIP reading the covers need: libcurl and unzip.
// Copyright (C) 2026 mfrafael
// SPDX-License-Identifier: GPL-3.0-or-later

#include "platform/system.hpp"
#include "platform/zip_stream.hpp"

#include <SDL3/SDL.h>
#include <curl/curl.h>

#include <cstdio>
#include <string>
#include <vector>

namespace hui::sys
{
namespace
{

struct Sink
{
    std::string *body = nullptr;
    std::FILE *file = nullptr;
    std::size_t taken = 0, limit = 0;
};

std::size_t take(char *data, std::size_t size, std::size_t count, void *into)
{
    Sink &sink = *static_cast<Sink *>(into);
    const std::size_t bytes = size * count;
    if (sink.taken + bytes > sink.limit)
        return 0; // too large: curl stops with an error
    sink.taken += bytes;
    if (sink.body != nullptr)
        sink.body->append(data, bytes);
    else if (std::fwrite(data, 1, bytes, sink.file) != bytes)
        return 0;
    return bytes;
}

bool fetch(const std::string &url, const std::vector<std::string> &headers, Sink &sink,
           std::string *error)
{
    CURL *curl = curl_easy_init();
    if (curl == nullptr)
    {
        *error = "curl";
        return false;
    }
    curl_slist *list = nullptr;
    for (const std::string &header : headers)
        list = curl_slist_append(list, header.c_str());
    curl_easy_setopt(curl, CURLOPT_URL, url.c_str());
    curl_easy_setopt(curl, CURLOPT_HTTPHEADER, list);
    curl_easy_setopt(curl, CURLOPT_USERAGENT, "xenia-dashboard");
    curl_easy_setopt(curl, CURLOPT_PROTOCOLS_STR, "https");
#ifdef _WIN32
    // The certificates Windows trusts, and Mozilla's list beside the app: this
    // curl could not always read Windows' own.
    curl_easy_setopt(curl, CURLOPT_SSL_OPTIONS, static_cast<long>(CURLSSLOPT_NATIVE_CA));
    if (const char *base = SDL_GetBasePath(); base != nullptr)
        curl_easy_setopt(curl, CURLOPT_CAINFO, (std::string(base) + "cacert.pem").c_str());
#endif
    curl_easy_setopt(curl, CURLOPT_FOLLOWLOCATION, 1L);
    curl_easy_setopt(curl, CURLOPT_FAILONERROR, 1L);
    curl_easy_setopt(curl, CURLOPT_NOSIGNAL, 1L);
    curl_easy_setopt(curl, CURLOPT_CONNECTTIMEOUT, 15L);
    curl_easy_setopt(curl, CURLOPT_LOW_SPEED_LIMIT, 1L);
    curl_easy_setopt(curl, CURLOPT_LOW_SPEED_TIME, 30L);
    curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, take);
    curl_easy_setopt(curl, CURLOPT_WRITEDATA, &sink);
    const CURLcode code = curl_easy_perform(curl);
    if (code != CURLE_OK)
        *error = curl_easy_strerror(code);
    curl_slist_free_all(list);
    curl_easy_cleanup(curl);
    return code == CURLE_OK;
}

} // namespace

bool http_get(const std::string &url, const std::vector<std::string> &headers, std::size_t limit,
              std::string *body, std::string *error)
{
    body->clear();
    Sink sink{body, nullptr, 0, limit};
    return fetch(url, headers, sink, error);
}

bool http_get(const std::string &url, std::size_t limit, std::string *body, std::string *error)
{
    return http_get(url, {}, limit, body, error);
}

bool http_download(const std::string &url, const std::vector<std::string> &headers,
                   const std::string &path, std::size_t limit, std::string *error)
{
    const std::string part = path + ".part";
    std::FILE *file = std::fopen(part.c_str(), "wb");
    if (file == nullptr)
    {
        *error = "cannot write " + part;
        return false;
    }
    Sink sink{nullptr, file, 0, limit};
    const bool got = fetch(url, headers, sink, error);
    const bool closed = std::fclose(file) == 0;
    if (got && closed && std::rename(part.c_str(), path.c_str()) == 0)
        return true;
    std::remove(part.c_str());
    if (error->empty())
        *error = "cannot write " + path;
    return false;
}

bool http_download(const std::string &url, const std::string &path, std::size_t limit,
                   std::string *error)
{
    return http_download(url, {}, path, limit, error);
}

bool read_zip_entry(const std::string &zip, const std::string &entry,
                    const std::function<bool(std::string_view)> &each, std::string *error)
{
#ifdef _WIN32
    // The 7-Zip carried with the app (it opens Xenia Canary's .7z too).
    const char *base = SDL_GetBasePath();
    const std::string seven = std::string(base != nullptr ? base : "") + "7za.exe";
    const char *args[] = {seven.c_str(), "x", "-so", "--", zip.c_str(), entry.c_str(), nullptr};
#else
    const char *args[] = {"unzip", "-p", zip.c_str(), entry.c_str(), nullptr};
#endif
    SDL_Process *process = SDL_CreateProcess(args, true);
    if (process == nullptr)
    {
        *error = "cannot run unzip";
        return false;
    }
    SDL_IOStream *out = SDL_GetProcessOutput(process);
    std::vector<char> piece(1u << 16);
    bool wanted = out != nullptr;
    while (wanted)
    {
        const std::size_t got = SDL_ReadIO(out, piece.data(), piece.size());
        if (got > 0)
            wanted = each(std::string_view(piece.data(), got));
        else if (SDL_GetIOStatus(out) == SDL_IO_STATUS_NOT_READY)
            SDL_Delay(1);
        else
            break;
    }
    int code = 0;
    if (!wanted)
        SDL_KillProcess(process, true);
    const bool clean = SDL_WaitProcess(process, true, &code) && code == 0;
    SDL_DestroyProcess(process);
    if (wanted && clean)
        return true;
    *error = "cannot read " + entry + " in " + zip;
    return false;
}

} // namespace hui::sys
