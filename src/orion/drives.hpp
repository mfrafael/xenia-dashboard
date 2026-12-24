// ORION Media Center - The drives: which one a path is on, and how it is called.
// Copyright (C) 2026 BlackBearReloaded
// Copyright (C) 2026 mfrafael
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include <cstdint>
#include <string>

namespace hui::orion
{

// The drive a title's folder, image or game file is on, as a mount point
// ("/mnt/usb1"), "/data" for the console's own storage, or empty when the path
// says nothing (a title without one).
std::string drive_of(const std::string &path);

// A drive as Xiboca names it: "The console's storage", "Extended storage",
// "Extended storage 2", "USB drive 1" (usb0) ...; empty for no drive.
std::string drive_name(const std::string &root);

// A size as the drive rows show it: "512 MB", "312 GB", "1.8 TB" (powers of
// 1000, as drives are sold).
std::string format_bytes(std::uint64_t bytes);

} // namespace hui::orion
