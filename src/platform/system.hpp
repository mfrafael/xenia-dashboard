// ORION Media Center - PS5 system services: logging, clock, splash screen.
// Copyright (C) 2026 BlackBearReloaded
// Copyright (C) 2026 mfrafael
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace hui::sys
{

// Monotonic time in microseconds.
std::int64_t monotonic_us();
// The largest piece of the console's graphics memory still free to the app,
// in bytes; 0 when it cannot be told.
std::size_t free_graphics_memory();

// Writes one line to the app log (stdout, redirected by runtime_shims.c) and
// mirrors it to klog so hardware runs can observe lifecycle markers live.
void log(const char *format, ...) __attribute__((format(printf, 1, 2)));

// Hides the system splash screen. Call once the first frame has been presented.
bool hide_splash_screen();

void sleep_us(std::uint32_t microseconds);

// The CPU cores the calling thread may run on, one bit each (bit 0 is core
// 0); 0 when unknown. A console thread starts where its parent may run, and
// two busy threads of the same fixed priority on one core take turns whole
// slices at a time: a frame waits for the other's slice.
std::uint64_t thread_cores();
// Keeps the calling thread to these cores; false if refused (or on a PC).
bool set_thread_cores(std::uint64_t cores);

// Never returns: keeps the title alive until the shell closes it. Returning
// from main or calling exit() is not safe for a native title.
[[noreturn]] void park();

// Ends the title the one way that is clean for a native app: the system is
// asked to close it (exit() and _Exit() end in the crash reporter instead).
// Parks if the request is refused.
[[noreturn]] void quit();

// True on the console, false in the PC builds (tests and pictures).
bool on_console();

// Streams an ELF to the console's ELF loader on this machine
// (127.0.0.1:port), which runs it outside any app. 0 when every byte was
// accepted, else the errno of what failed (-1 on a PC).
int send_payload(const std::string &elf, int port);

// A system notification (the pop-up at the top right), as the launch
// helper sends them; seen over Xiboca and over Settings alike. Nothing on
// a PC.
void notify(const std::string &text);

// Appends one line to /data/xiboca/art-trace.txt and syncs it, so the last
// line names the step a crash happened in. reset starts the file over.
// Nothing on a PC.
void art_trace(const char *step, bool reset = false);

// Fetches an https:// URL (or http:// on the local network) into *body (at most limit bytes),
// verifying the server's certificate. False with *error set
// otherwise, a page that is not 200 included. Blocking: call it from a
// worker thread. On a PC it always says there is no network.
bool http_get(const std::string &url, std::size_t limit, std::string *body, std::string *error);
// The same with request headers ("Authorization: Bearer <key>"), sent to the
// first address only: never on to wherever a redirect points.
bool http_get(const std::string &url, const std::vector<std::string> &headers, std::size_t limit,
              std::string *body, std::string *error);

// The same for a large file: written to `path` as it arrives (through
// <path>.part, renamed when complete), so it never sits in memory. Xiboca's
// heap is 128 MB; a release ZIP held in a string, doubling as it grows,
// does not fit beside everything else.
bool http_download(const std::string &url, const std::string &path, std::size_t limit,
                   std::string *error);
// The same with request headers (to the first address only).
bool http_download(const std::string &url, const std::vector<std::string> &headers,
                   const std::string &path, std::size_t limit, std::string *error);

// A POST of `body` (its Content-Type among the headers); the answer in
// *answer. Redirects are not followed.
bool http_post(const std::string &url, const std::vector<std::string> &headers,
               const std::string &body, std::size_t limit, std::string *answer, std::string *error);

// Plain http:// is allowed only to a server on the local network
// (core/local_host.hpp: a RomM server at home); anything else is https.

} // namespace hui::sys
