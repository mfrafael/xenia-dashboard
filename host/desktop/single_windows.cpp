// Xenia Dashboard - One copy of the app at a time, on Windows.
// Copyright (C) 2026 mfrafael
// SPDX-License-Identifier: GPL-3.0-or-later

#include "single.hpp"

#ifdef _WIN32

#include <functional>
#define WIN32_LEAN_AND_MEAN
#include <windows.h>

namespace hui::desktop
{

Single::~Single()
{
    if (asked_ != nullptr)
        CloseHandle(asked_);
    if (lock_ != nullptr)
        CloseHandle(lock_);
}

bool Single::claim(const std::string &folder, const std::string &)
{
    const std::string name =
        "Local\\XeniaDashboard-" + std::to_string(std::hash<std::string>{}(folder));
    asked_ = CreateEventA(nullptr, FALSE, FALSE, (name + "-asked").c_str());
    lock_ = CreateMutexA(nullptr, FALSE, name.c_str());
    if (lock_ == nullptr || GetLastError() != ERROR_ALREADY_EXISTS)
        return true;
    // Another copy: this one may hand it the foreground.
    AllowSetForegroundWindow(ASFW_ANY);
    if (asked_ != nullptr)
        SetEvent(asked_);
    return false;
}

std::optional<std::string> Single::asked()
{
    if (asked_ == nullptr || WaitForSingleObject(asked_, 0) != WAIT_OBJECT_0)
        return std::nullopt;
    return std::string();
}

} // namespace hui::desktop

#endif
