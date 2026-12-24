// Xenia Dashboard - One copy of the app at a time.
// Copyright (C) 2026 mfrafael
// SPDX-License-Identifier: GPL-3.0-or-later

#include "single.hpp"

#ifndef _WIN32 // single_windows.cpp there

#include <cerrno>
#include <cstring>
#include <fcntl.h>
#include <sys/file.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <unistd.h>

namespace hui::desktop
{

namespace
{
constexpr std::size_t kLongestToken = 512;

bool address_of(const std::string &path, sockaddr_un *address)
{
    *address = {};
    address->sun_family = AF_UNIX;
    if (path.size() >= sizeof(address->sun_path))
        return false;
    std::memcpy(address->sun_path, path.c_str(), path.size() + 1);
    return true;
}
} // namespace

Single::~Single()
{
    if (listen_ >= 0)
    {
        ::close(listen_);
        ::unlink(socket_.c_str());
    }
    if (lock_ >= 0)
        ::close(lock_);
}

bool Single::claim(const std::string &folder, const std::string &token)
{
    // Close-on-exec: a game started from here must not keep the lock.
    lock_ = ::open((folder + "/app.lock").c_str(), O_RDWR | O_CREAT | O_CLOEXEC, 0600);
    if (lock_ < 0)
        return true;
    socket_ = folder + "/app.sock";
    sockaddr_un address;
    const bool named = address_of(socket_, &address);
    const auto *generic = reinterpret_cast<const sockaddr *>(&address);
    if (::flock(lock_, LOCK_EX | LOCK_NB) != 0)
    {
        if (errno != EWOULDBLOCK)
            return true;
        if (const int out = ::socket(AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC, 0); out >= 0)
        {
            if (named && ::connect(out, generic, sizeof(address)) == 0 && !token.empty())
                (void)::send(out, token.data(), token.size(), MSG_NOSIGNAL);
            ::close(out);
        }
        ::close(lock_);
        lock_ = -1;
        return false;
    }
    if (!named)
        return true;
    ::unlink(socket_.c_str()); // one left by a copy that did not close
    listen_ = ::socket(AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC | SOCK_NONBLOCK, 0);
    if (listen_ >= 0 &&
        (::bind(listen_, generic, sizeof(address)) != 0 || ::listen(listen_, 4) != 0))
    {
        ::close(listen_);
        listen_ = -1;
    }
    return true;
}

std::optional<std::string> Single::asked()
{
    if (listen_ < 0)
        return std::nullopt;
    const int in = ::accept4(listen_, nullptr, nullptr, SOCK_CLOEXEC);
    if (in < 0)
        return std::nullopt;
    const timeval patience{0, 100'000};
    ::setsockopt(in, SOL_SOCKET, SO_RCVTIMEO, &patience, sizeof(patience));
    std::string token(kLongestToken, '\0');
    const ssize_t got = ::recv(in, token.data(), token.size(), 0);
    token.resize(got > 0 ? static_cast<std::size_t>(got) : 0);
    ::close(in);
    return token;
}

} // namespace hui::desktop

#endif
