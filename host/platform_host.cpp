// ORION Media Center - Host (Linux/WSL) implementation of the system services.
// Copyright (C) 2026 BlackBearReloaded
// Copyright (C) 2026 mfrafael
// SPDX-License-Identifier: GPL-3.0-or-later

#include "platform/system.hpp"

#include "platform/zip_stream.hpp"

#include <cstdarg>
#include <cstdio>
#include <utility>
#include <mutex>
#include "desktop/notices.hpp"
#include <cstdlib>
#include <ctime>
#include <unistd.h>

namespace hui::sys
{

std::int64_t monotonic_us()
{
    timespec now{};
    clock_gettime(CLOCK_MONOTONIC, &now);
    return static_cast<std::int64_t>(now.tv_sec) * 1000000 + now.tv_nsec / 1000;
}

void log(const char *format, ...)
{
    va_list arguments;
    va_start(arguments, format);
    std::vfprintf(stderr, format, arguments);
    va_end(arguments);
    std::fputc('\n', stderr);
}

bool hide_splash_screen()
{
    return true;
}

void sleep_us(std::uint32_t microseconds)
{
    usleep(microseconds);
}

std::uint64_t thread_cores()
{
    return 0;
}

bool set_thread_cores(std::uint64_t)
{
    return false;
}

void park()
{
    std::exit(1);
}

void quit()
{
    std::exit(0);
}

bool on_console()
{
    return false;
}

void art_trace(const char *step, bool reset)
{
    (void)step;
    (void)reset;
}

#if !defined(HUI_DESKTOP) // the window has real ones (desktop/net_curl.cpp)
bool http_get(const std::string &url, std::size_t limit, std::string *body, std::string *error)
{
    (void)url;
    (void)limit;
    body->clear();
    *error = "the PC preview has no network";
    return false;
}

bool http_get(const std::string &url, const std::vector<std::string> &headers, std::size_t limit,
              std::string *body, std::string *error)
{
    (void)headers;
    return http_get(url, limit, body, error);
}

bool http_download(const std::string &url, const std::vector<std::string> &headers,
                   const std::string &path, std::size_t limit, std::string *error)
{
    (void)headers;
    return http_download(url, path, limit, error);
}

#endif

bool http_post(const std::string &url, const std::vector<std::string> &headers,
               const std::string &body, std::size_t limit, std::string *answer, std::string *error)
{
    (void)url;
    (void)headers;
    (void)body;
    (void)limit;
    answer->clear();
    *error = "the PC preview has no network";
    return false;
}

#if !defined(HUI_DESKTOP) // the window has real ones (desktop/net_curl.cpp)
bool http_download(const std::string &url, const std::string &path, std::size_t limit,
                   std::string *error)
{
    (void)url;
    (void)path;
    (void)limit;
    *error = "the PC preview has no network";
    return false;
}

#endif

#if !defined(HUI_DESKTOP) // the window has real ones (desktop/net_curl.cpp)
bool read_zip_entry(const std::string &zip, const std::string &entry,
                    const std::function<bool(std::string_view)> &each, std::string *error)
{
    (void)zip;
    (void)entry;
    (void)each;
    *error = "the PC preview reads no archives";
    return false;
}

#endif

namespace
{
std::mutex notice_lock;
std::string last_notice;
} // namespace

void notify(const std::string &text)
{
    {
        const std::lock_guard<std::mutex> held(notice_lock);
        last_notice = text;
    }
    std::fprintf(stderr, "[HUI] notification: %s\n", text.c_str());
}

int send_payload(const std::string &elf, int port)
{
    std::fprintf(stderr, "[HUI] payload of %zu bytes for port %d: not on a console\n", elf.size(),
                 port);
    return -1;
}

} // namespace hui::sys

namespace hui::desktop
{

std::string take_notice()
{
    const std::lock_guard<std::mutex> held(sys::notice_lock);
    return std::exchange(sys::last_notice, {});
}

} // namespace hui::desktop
