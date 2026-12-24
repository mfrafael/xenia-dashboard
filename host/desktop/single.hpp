// Xenia Dashboard - One copy of the app at a time.
// Copyright (C) 2026 mfrafael
// SPDX-License-Identifier: GPL-3.0-or-later
//
// The first copy holds a lock in its state folder and listens on a socket
// there; a second one tells it to come forward and leaves.

#pragma once

#include <optional>
#include <string>

namespace hui::desktop
{

class Single
{
  public:
    Single() = default;
    ~Single();
    Single(const Single &) = delete;
    Single &operator=(const Single &) = delete;

    // True when this is the only copy (or that cannot be told: the app then
    // opens). False when another holds the folder; it was sent `token`, the
    // desktop's leave to raise a window.
    bool claim(const std::string &folder, const std::string &token);
    // Another copy asked since the last call: its token, which may be empty.
    std::optional<std::string> asked();

  private:
#ifdef _WIN32
    void *lock_ = nullptr;  // a mutex named for the folder
    void *asked_ = nullptr; // an event a second copy sets
#else
    int lock_ = -1;
    int listen_ = -1;
    std::string socket_;
#endif
};

} // namespace hui::desktop
